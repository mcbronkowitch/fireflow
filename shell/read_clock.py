"""Reads the clock readout (SHELL_CLOCK_PROBE=1) and says how well the board
follows a clock patched into CLOCK.

Call:
    python read_clock.py PORT capture.txt [seconds]   # record (default 60), analyse
    python read_clock.py --file capture.txt

Two kinds of line. SHELL_CLK is what the firmware saw: one per audio block with
an edge, with the block number, the law's tempo and the beat phase before and
after the pulse. SHELL_CLKE is the CLOCK pin itself, watched by the foreground:
the edge lies between the DWT stamps lo and hi. Only edges bracketed within
FINE_US count as measured; the others fell under the callback or a print.

Times are in the board's own crystal, so the source's absolute tempo carries
that crystal's error (some 10 ppm); every jitter figure does not.
"""
import re
import statistics as st
import sys
import time
from pathlib import Path

CORE_HZ = 480_000_000
SR = 48000.0
BLOCK_S = 96 / SR
WRAP = 1 << 32
TICK_HZ = 60e6          # shell/edge_age.h, kEdgeTickHz
FINE_US = 5.0

CLK = re.compile(r"SHELL_CLK n=(\d+) blk=(\d+) cyc=(\d+) f=(\d+) bpm=(-?\d+) "
                 r"fpb=(\d+) b=(-?\d+) a=(-?\d+)(?: t=(-?\d+))?")
CLKE = re.compile(r"SHELL_CLKE v=([01]) lo=(\d+) hi=(\d+)")


def record(port, path, seconds):
    import serial
    with serial.Serial(port, 115200, timeout=0.2) as s, open(path, "wb") as f:
        end = time.time() + seconds
        while time.time() < end:
            f.write(s.read(4096))


def parse(text):
    """(recs, edges). Every time is in seconds on the DWT scale, unwrapped by
    the block count: the counter wraps every 8.9 s."""
    recs, raw = [], []
    for line in text.splitlines():
        m = CLK.search(line)
        if m:
            n, blk, cyc, f, bpm, fpb, b, a = map(int, m.groups()[:8])
            recs.append(dict(n=n, blk=blk, cyc=cyc, f=f, bpm=bpm / 1e4, fpb=fpb / 100.0,
                             b=b / 1e6, a=a / 1e6,
                             age=int(m[9]) / TICK_HZ if m[9] and m[9] != "-1" else None))
        m = CLKE.search(line)
        if m:
            raw.append((len(recs), int(m[1]), int(m[2]), int(m[3])))
    if not recs:
        return [], []
    b0, c0 = recs[0]["blk"], recs[0]["cyc"]

    def unwrap(cyc, near):
        return cyc + WRAP * round((near - cyc) / WRAP)

    for r in recs:
        r["t"] = unwrap(r["cyc"], c0 + (r["blk"] - b0) * BLOCK_S * CORE_HZ) / CORE_HZ
    edges = []
    for k, v, lo, hi in raw:
        near = recs[min(k, len(recs) - 1)]["t"] * CORE_HZ
        hi_u = unwrap(hi, near)
        edges.append(dict(v=v, hi=hi_u / CORE_HZ, w=((hi - lo) % WRAP) / CORE_HZ))
    return recs, edges


def fit(xs, ys):
    mx, my = st.fmean(xs), st.fmean(ys)
    k = sum((x - mx) * (y - my) for x, y in zip(xs, ys)) / sum((x - mx) ** 2 for x in xs)
    return k, my - k * mx, [y - (my + k * (x - mx)) for x, y in zip(xs, ys)]


def spread(ms):
    return "rms %.3f ms, min %+.3f, max %+.3f, p-p %.3f" % (
        st.pstdev(ms), min(ms), max(ms), max(ms) - min(ms))


def analyse(text, out=sys.stdout):
    recs, edges = parse(text)
    p = lambda *a: print(*a, file=out)
    clk = [r for r in recs if r["f"] & 1]
    if len(clk) < 4:
        p("fewer than four CLOCK edges: nothing to judge (%d)" % len(clk))
        return 1
    lost_lines = sum(b["n"] - a["n"] - 1 for a, b in zip(recs, recs[1:]))
    p("board: %d CLOCK edges, %d taken as pulses, %d RESET edges, %d clock losses, "
      "%d records missing" % (len(clk), sum(1 for r in clk if r["f"] & 4),
                             sum(1 for r in recs if r["f"] & 2),
                             sum(1 for r in recs if r["f"] & 8), lost_lines))
    blk_s = [(b["blk"] - a["blk"]) * BLOCK_S for a, b in zip(clk, clk[1:])]
    med = st.median(blk_s)
    odd = [d for d in blk_s if abs(d / med - 1) > 0.2]
    p("intervals (block stamps): median %.1f ms, %d of %d off by more than 20 %%%s" % (
        med * 1e3, len(odd), len(blk_s),
        ": " + " ".join("%.0f" % (d * 1e3) for d in odd[:12]) if odd else ""))

    # The beat index of every edge, counted along the edges so a missed one
    # leaves a gap instead of shifting the rest.
    idx = [0]
    for d in blk_s:
        idx.append(idx[-1] + max(1, round(d / med)))
    ts = [r["t"] for r in clk]
    slope, icpt, res = fit(idx, ts)
    p("block stamps against a straight line: %s" % spread([1e3 * x for x in res]))

    # The timer capture: every edge's own time, not only the watched ones.
    cap = [(i, r["t"] - r["age"], r["age"]) for i, r in zip(idx, clk) if r["age"] is not None]
    if len(cap) >= 4:
        kc, _, rc = fit([i for i, _, _ in cap], [t for _, t, _ in cap])
        p("captured edges: %d of %d, %.4f per minute, source jitter %s" % (
            len(cap), len(clk), 60 / kc, spread([1e3 * x for x in rc])))
        p("edge to block (captured): mean %.3f ms, min %.3f, max %.3f" % (
            1e3 * st.fmean([a for *_, a in cap]), 1e3 * min(a for *_, a in cap),
            1e3 * max(a for *_, a in cap)))
        dev = [1e6 * ((r["t"] - e["hi"]) - r["age"]) for r in clk if r["age"] is not None
               for e in edges if e["v"] == 0 and e["w"] * 1e6 <= FINE_US
               and -1e-4 < r["t"] - e["hi"] < 1.5 * BLOCK_S]
        if dev:
            p("captured against the watched pin: %d edges, mean %+.2f us, p-p %.2f" % (
                len(dev), st.fmean(dev), max(dev) - min(dev)))

    fine = [e for e in edges if e["v"] == 0 and e["w"] * 1e6 <= FINE_US]
    fi, ft, late = [], [], []
    for e in fine:
        # The block that took this edge starts within one block after it.
        c = [k for k, t in enumerate(ts) if -1e-4 <= t - e["hi"] <= 1.5 * BLOCK_S]
        if c:
            fi.append(idx[c[0]]); ft.append(e["hi"]); late.append(1e3 * (ts[c[0]] - e["hi"]))
    p("pin edges seen: %d falling (%d within %.0f us, %d matched to a block)" % (
        sum(1 for e in edges if e["v"] == 0), len(fine), FINE_US, len(fi)))
    if len(set(fi)) >= 4:
        k, _, r = fit(fi, ft)
        p("SOURCE: %.4f per minute, jitter against a straight line %s" % (
            60 / k, spread([1e3 * x for x in r])))
        p("edge to block: mean %.3f ms, min %.3f, max %.3f" % (
            st.fmean(late), min(late), max(late)))
    else:
        k = slope
        p("SOURCE: %.4f per minute (from block stamps)" % (60 / k))
    highs = [(a, b) for a, b in zip(edges, edges[1:]) if a["v"] == 0 and b["v"] == 1]
    if highs:
        w = [1e3 * (b["hi"] - a["hi"]) for a, b in highs]
        p("pulse width at the jack: median %.2f ms, min %.3f, max %.2f" % (
            st.median(w), min(w), max(w)))

    # The law counts samples and calls them 1/48000 s; the codec's clock is a
    # little off against the core clock, so its BPM is in sample time. That is
    # right for the engine, which runs on the same samples.
    blk = (recs[-1]["t"] - recs[0]["t"]) / (recs[-1]["blk"] - recs[0]["blk"])
    p("sample rate on the core clock: %.1f Hz, so the source is %.4f in the engine's time" % (
        96 / blk, 60 / k * SR * blk / 96))
    pulses = [r for r in clk if r["f"] & 4]
    full = pulses[8:]
    if len(full) >= 3:
        bpm = [r["bpm"] for r in full]
        p("tempo handed to the engine: mean %.4f, min %.4f, max %.4f, biggest step %.4f" % (
            st.fmean(bpm), min(bpm), max(bpm),
            max(abs(b - a) for a, b in zip(bpm, bpm[1:]))))
        corr = [1e3 * ((r["a"] - r["b"] + 0.5) % 1.0 - 0.5) * r["fpb"] / SR for r in full]
        p("beat correction at each pulse: mean %+.3f ms, %s" % (st.fmean(corr), spread(corr)))
    return 0


def main(argv):
    if len(argv) >= 2 and argv[0] == "--file":
        return analyse(Path(argv[1]).read_text(encoding="utf-8", errors="replace"))
    if len(argv) < 2:
        print(__doc__)
        return 2
    record(argv[0], argv[1], float(argv[2]) if len(argv) > 2 else 60.0)
    return analyse(Path(argv[1]).read_text(encoding="utf-8", errors="replace"))


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
