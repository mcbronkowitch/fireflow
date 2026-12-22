"""Re-map the stored board workloads from six ENG slots to seven (plan
2026-12-22-zap-rhythm-engine Task 4 step 6).

    python tools/remap_engine_slots.py [--workloads shell/workloads.json] [--dry-run]

ZAP took ENG slot 4 on 2026-12-22 (control/control_law.h): Synth, Wave, Body,
Feed, Zap, BBD, Sampler. The ENGINE pot is read as round(v * (slots - 1)), so
every stored ENGINE row value -- x1000 of the normalised pot position, written
for six slots (BBD = 800) -- would now pick another slot: 600 (Feed) reads as
slot 4, ZAP. This tool rewrites them so that every workload and every gesture
plays the engines it played before:

    s  = the slot x read as on the six-slot pot
    s' = s if s < 4 else s + 1          (BBD 4 -> 5, Sampler 5 -> 6)
    x' = round(s' * 1000 / 6)           (the slot's own position on seven)

on the ENGINE_A / ENGINE_B rows of every workload, and on every gesture step
that sets one of those two rows (the steps a `turn` or a `set` on them was
expanded to). A turned ENGINE pot therefore becomes a staircase over the
slots' own positions: the engine swaps land on the blocks they landed on
before, and no gesture visits ZAP.

"The slot x read as" is the firmware's own arithmetic, not Python's round():
shell/boot_patch.cpp and shell/controls.cpp compute, in float,
round(float(x) * 0.001f * 5.f), half away from zero. Probed 2026-12-22 for
every x in 0..1000: the six slots begin at 0, 100, 300, 500, 700 and 900.
Python's round() rounds half to even and would put 100, 500 and 900 one slot
low -- and the ENGINE turn gestures pass through exactly those values.

The file is stamped "engine_slots": 7. A file that carries the key already is
refused, whatever its value: a second pass would turn every ZAP row (667)
into Feed. Before anything is written the tool checks that every workload with
a `pair` reads as that pair, before under six slots and after under seven,
and that every value it wrote reads as the slot it was written for.

The file keeps its layout (tools/pick_workloads.py's dumps()) and its newline
style: only the lines that hold a changed value, plus the stamp, differ. Then
run shell/gen_workloads.py.
"""
import argparse, json, math, os, struct, sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import pick_workloads as pw

OLD_SLOTS = 6
NEW_SLOTS = 7
INSERTED = 4                     # the slot ZAP took; every slot from here moves up
ENGINE_ROWS = ("ENGINE_A", "ENGINE_B")
# The ENG order, as control/control_law.h dispatches it. Held against the law
# itself by tools/test_remap_engine_slots.py (`sweep --list-engines`).
OLD_ORDER = ("SYNTH", "WAVE", "BODY", "FEED", "BBD", "SAMPLER")
NEW_ORDER = ("SYNTH", "WAVE", "BODY", "FEED", "ZAP", "BBD", "SAMPLER")
STAMP = "engine_slots"
NOTE = STAMP + "_note"
NOTE_TEXT = ("ENGINE rows and the gesture steps on them were re-mapped from six ENG slots to "
             "seven by tools/remap_engine_slots.py (ZAP took slot 4 on 2026-12-22): every "
             "workload and gesture plays the engines it played before, a turned ENGINE pot is a "
             "staircase over the slots' own positions, and no gesture visits ZAP. A gesture's "
             "`what` text that names 800 for the BBD means 833.")


class RemapError(Exception):
    pass


def _f32(x):
    return struct.unpack("<f", struct.pack("<f", x))[0]


def slot_of(x, slots):
    """The slot a stored row value reads as on a pot with `slots` positions:
    the firmware's float arithmetic (boot_patch.cpp, controls.cpp), where the
    product of two floats is exact in a double and rounded to float once."""
    v = _f32(_f32(float(x)) * _f32(0.001))
    y = _f32(v * float(slots - 1))
    return int(math.floor(y + 0.5))


def canonical(slot, slots):
    """The slot's own position, x1000, on a pot with `slots` positions."""
    return int(math.floor(slot * 1000.0 / (slots - 1) + 0.5))


def remap_value(x):
    if not isinstance(x, int) or isinstance(x, bool) or not 0 <= x <= 1000:
        raise RemapError("ENGINE value %r outside 0..1000" % (x,))
    s = slot_of(x, OLD_SLOTS)
    s2 = s if s < INSERTED else s + 1
    x2 = canonical(s2, NEW_SLOTS)
    if slot_of(x2, NEW_SLOTS) != s2:
        raise RemapError("%d was written for slot %d and reads as slot %d" % (x2, s2, slot_of(x2, NEW_SLOTS)))
    return x2


def remap(doc):
    """Re-maps `doc` in place and returns the counts {(old, new): n} of the
    workload row values and of the gesture step values it touched."""
    if STAMP in doc:
        raise RemapError("the file already carries \"%s\": %r -- it is not a six-slot file, "
                         "a second pass would turn ZAP into Feed" % (STAMP, doc[STAMP]))
    rows = doc.get("rows")
    if not isinstance(rows, list) or any(n not in rows for n in ENGINE_ROWS):
        raise RemapError("the file's `rows` name no ENGINE_A / ENGINE_B")
    idx = [rows.index(n) for n in ENGINE_ROWS]
    wl_counts, step_counts = {}, {}

    for i, w in enumerate(doc.get("workloads") or []):
        vec = w.get("rows_x1000")
        if not isinstance(vec, list) or len(vec) != len(rows):
            raise RemapError("workload %d (%s): not one value per row" % (i, w.get("name")))
        pair = w.get("pair")
        for deck, r in enumerate(idx):
            old = vec[r]
            new = remap_value(old)
            if pair is not None:
                was = OLD_ORDER[slot_of(old, OLD_SLOTS)]
                now = NEW_ORDER[slot_of(new, NEW_SLOTS)]
                if was != pair[deck] or now != pair[deck]:
                    raise RemapError("workload %d (%s) deck %s: pair says %s, the row read %s "
                                     "and would read %s" % (i, w.get("name"), "AB"[deck],
                                                            pair[deck], was, now))
            vec[r] = new
            wl_counts[(old, new)] = wl_counts.get((old, new), 0) + 1

    for gi, g in enumerate(doc.get("gestures") or []):
        for st in g.get("steps") or []:
            if st.get("row") in idx:
                old = st["value_x1000"]
                new = remap_value(old)
                st["value_x1000"] = new
                step_counts[(old, new)] = step_counts.get((old, new), 0) + 1

    # The stamp, right behind `rows`, so the file's tail does not move.
    items = list(doc.items())
    doc.clear()
    for k, v in items:
        doc[k] = v
        if k == "rows":
            doc[STAMP] = NEW_SLOTS
            doc[NOTE] = NOTE_TEXT
    return wl_counts, step_counts


def newline_of(raw):
    """The file's newline style, from its bytes: CRLF only when every line
    ends that way."""
    crlf = raw.count(b"\r\n")
    return "\r\n" if crlf and crlf == raw.count(b"\n") else "\n"


def remap_text(raw):
    """bytes of a six-slot workloads.json -> (bytes of the seven-slot file,
    workload counts, step counts). The newline style and the layout are the
    input's; a file whose layout is not pick_workloads.dumps() is refused,
    because rewriting it would change every line."""
    nl = newline_of(raw)
    text = raw.decode("utf-8")
    doc = json.loads(text)
    if pw.dumps(doc) + "\n" != text.replace("\r\n", "\n"):
        raise RemapError("the file's layout is not pick_workloads.dumps(): a rewrite would "
                         "touch lines that hold no ENGINE value")
    wl_counts, step_counts = remap(doc)
    out = (pw.dumps(doc) + "\n").replace("\n", nl)
    return out.encode("utf-8"), wl_counts, step_counts


def _print_counts(title, counts, per_value):
    changed = sum(n for (a, b), n in counts.items() if a != b)
    print("%s: %d values, %d changed" % (title, sum(counts.values()), changed))
    if per_value:
        for (a, b), n in sorted(counts.items()):
            print("  %4d -> %4d  x%d%s" % (a, b, n, "" if a != b else "  (unchanged)"))
        return
    # A ramp has hundreds of distinct values: one line per target position.
    per = {}
    for (a, b), n in counts.items():
        lo, hi, k, c = per.get(b, (a, a, 0, 0))
        per[b] = (min(lo, a), max(hi, a), k + n, c + (n if a != b else 0))
    for b in sorted(per):
        lo, hi, k, c = per[b]
        print("  %4d..%4d -> %4d  x%d (%d changed)" % (lo, hi, b, k, c))


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--workloads", default=os.path.join(pw.ROOT, "shell", "workloads.json"))
    ap.add_argument("--dry-run", action="store_true", help="report, write nothing")
    a = ap.parse_args(argv)
    with open(a.workloads, "rb") as f:
        raw = f.read()
    try:
        out, wl_counts, step_counts = remap_text(raw)
    except RemapError as e:
        print("remap_engine_slots: %s" % e, file=sys.stderr)
        return 2
    _print_counts("workload ENGINE rows", wl_counts, per_value=True)
    _print_counts("gesture ENGINE steps", step_counts, per_value=False)
    if a.dry_run:
        print("%s: dry run, nothing written" % a.workloads)
        return 0
    with open(a.workloads, "wb") as f:
        f.write(out)
    print("%s: re-mapped to %d ENG slots (newline %s); now run shell/gen_workloads.py"
          % (a.workloads, NEW_SLOTS, "CRLF" if newline_of(raw) == "\r\n" else "LF"))
    return 0


if __name__ == "__main__":
    sys.exit(main())
