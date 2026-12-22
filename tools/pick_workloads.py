"""Pick the board's workloads from the law-driven sweep (plan 2026-10-29-cpu-hunt-remote
Task 4, spec sections 5.1 and 5.2).

    python tools/pick_workloads.py SWEEP.csv... --top 5 --out shell/workloads.json

Per pairing (eng_a, eng_b) of the sweep CSVs (build/sweep.exe output): the
`--top` vectors by top8_mean_ns (the mean of the 8 slowest blocks; one block's
max_ns is a single sample of desktop noise) among those with silent_frac < 0.5,
plus every corner vector (`corner_*`, kept whatever their cost or silence).
Warns per pairing with fewer than --top loud rows or a silent corner; exits
non-zero when a pairing has no top entry at all. Each workload carries the
material the sweep loaded it with (excite, rec, settle_blocks, input). Then the hand-written
entries: the R4 all-noon frame as a workload, and the gestures of spec 5.2 as
row/value sequences at a fixed rate (GESTURES below). An existing --out file's
workloads with "kind": "hand" that this script does not write itself (e.g.
`bastian`, captured on the board in Task 7) are carried over, and so are the
kind "rnd" vectors tools/add_random_workloads.py appended (Task 9), in order.

Rows are the Rev A panel table's (shell/generated_panel_map.h), named from its
`// row N NAME` comments; values are x1000 of the normalised pot value, as
SHELL_PLAY_V prints them and apply_boot_patch_rows() reads them.
"""
import argparse, csv, json, os, re, sys
from collections import defaultdict

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
PANEL_MAP = os.path.join(ROOT, "shell", "generated_panel_map.h")
NOON_H = os.path.join(ROOT, "shell", "generated_boot_patch_noon.h")

# Gesture rate: a pot turned at 10 x1000 every 4 blocks -- full travel in 400
# blocks (0.8 s at 96 samples / 48 kHz). One rate for every turn, so the
# gestures are comparable with each other.
STEP_X1000 = 10
STEP_BLOCKS = 4
# Key pseudo-rows (no pot row exists for a key). Task 5 applies them through
# apply_key_edges() with the KeyMap's MOD bit, SHIFT held for KEY_SHIFT_MOD.
KEY_ROWS = {-1: "KEY_MOD", -2: "KEY_SHIFT_MOD"}
# The ENGINE pot: seven slots since ZAP took slot 4 on 2026-12-22
# (control/control_law.h: Synth, Wave, Body, Feed, Zap, BBD, Sampler), read as
# round(v * (ENGINE_SLOTS - 1)). The BBD's own position is 833; it was 800 on
# the six-slot pot. The file this script writes is stamped with the slot count
# (tools/remap_engine_slots.py re-mapped the six-slot one and refuses a
# stamped file; shell/gen_workloads.py refuses an unstamped one).
ENGINE_SLOTS = 7
BBD_SLOT = 5
BBD_X1000 = round(BBD_SLOT * 1000 / (ENGINE_SLOTS - 1))


def read_row_names(path=PANEL_MAP):
    names = {}
    for m in re.finditer(r"//\s*row\s+(\d+)\s+(\S+)", open(path, encoding="utf-8").read()):
        names[int(m.group(1))] = m.group(2)
    n = len(names)
    if sorted(names) != list(range(n)) or n == 0:
        sys.exit(f"{path}: row comments are not 0..N-1")
    return [names[i] for i in range(n)]


def read_noon(path=NOON_H):
    txt = open(path, encoding="utf-8").read()
    body = txt[txt.index("kBootPatchNoonRows"):]
    body = body[body.index("{") + 1: body.index("}")]
    body = re.sub(r"//[^\n]*", "", body)
    return [int(x) for x in re.findall(r"-?\d+", body)]


def read_sweep(paths, n_rows):
    rows = []
    for p in paths:
        with open(p, newline="") as f:
            for r in csv.DictReader(f):
                vec = [int(r[f"row{i}"]) for i in range(n_rows)]
                if f"row{n_rows}" in r:
                    sys.exit(f"{p}: more row columns than the panel table's {n_rows}")
                for col in ("top8_mean_ns", "rep_spread", "excite_a", "excite_b", "rec_a",
                            "rec_b", "settle_blocks", "input"):
                    if col not in r:
                        sys.exit(f"{p}: no {col} column (a sweep.exe from before Task 4's fix round?)")
                rows.append({
                    "vector_id": r["vector_id"], "pair": (r["eng_a"], r["eng_b"]),
                    "p50_ns": float(r["p50_ns"]), "p99_ns": float(r["p99_ns"]),
                    "max_ns": float(r["max_ns"]), "top8_mean_ns": float(r["top8_mean_ns"]),
                    "rep_spread": float(r["rep_spread"]), "silent_frac": float(r["silent_frac"]),
                    "material": {"excite": [r["excite_a"] == "1", r["excite_b"] == "1"],
                                 "rec": [r["rec_a"] == "1", r["rec_b"] == "1"],
                                 "settle_blocks": int(r["settle_blocks"]),
                                 "input": r["input"]},
                    "rows_x1000": vec, "csv": os.path.basename(p)})
    return rows


def pick(sweep_rows, top, warn=print):
    """Per pairing: top `top` non-corner by top8_mean_ns (silent_frac < 0.5), then
    the corners. Warns when a pairing has fewer than `top` loud rows or a
    corner is silent; returns (workloads, pairings with no top entry)."""
    by_pair = defaultdict(list)
    for r in sweep_rows:
        by_pair[r["pair"]].append(r)
    out, empty = [], []
    for pair in sorted(by_pair):
        rs = by_pair[pair]
        tag = f"{pair[0]}_{pair[1]}"
        corners = sorted((r for r in rs if r["vector_id"].startswith("corner_")),
                         key=lambda r: r["vector_id"])
        loud = [r for r in rs if not r["vector_id"].startswith("corner_") and r["silent_frac"] < 0.5]
        loud.sort(key=lambda r: (-r["top8_mean_ns"], r["vector_id"]))
        if len(loud) < top:
            warn(f"warning: {tag}: only {len(loud)} non-silent rows for --top {top}")
        if not loud:
            empty.append(tag)
        for r in corners:
            if r["silent_frac"] >= 0.5:
                warn(f"warning: {tag}: {r['vector_id']} is silent (silent_frac {r['silent_frac']:.3f})")
        for k, r in enumerate(loud[:top], 1):
            out.append(_workload(f"{tag}_top{k}", "top", r, rank=k))
        for r in corners:
            out.append(_workload(f"{tag}_{r['vector_id']}", "corner", r))
    return out, empty


def _workload(name, kind, r, rank=None):
    w = {"name": name, "kind": kind, "pair": list(r["pair"]), "source": f"{r['csv']}:{r['vector_id']}",
         "desk_ns": {"p50": r["p50_ns"], "p99": r["p99_ns"], "max": r["max_ns"],
                     "top8_mean": r["top8_mean_ns"], "rep_spread": r["rep_spread"]},
         "silent_frac": r["silent_frac"]}
    w.update(r["material"])
    w["rows_x1000"] = r["rows_x1000"]
    if rank is not None:
        w["rank"] = rank
    return w


# ---- gestures (spec 5.2), written by hand ----------------------------------

def _turn(row, frm, to, at):
    """Steps turning `row` from `frm` to `to` at the fixed rate, from block `at`.
    Returns (steps, block after the last step)."""
    steps, v, b = [], frm, at
    d = STEP_X1000 if to >= frm else -STEP_X1000
    while v != to:
        v = min(v + d, to) if d > 0 else max(v + d, to)
        steps.append({"block": b, "row": row, "value_x1000": v})
        b += STEP_BLOCKS
    return steps, b


def _seq(base, *moves):
    """moves: ("turn", row, to) | ("set", row, value) | ("key", row) | ("hold", blocks).
    Turns start from the row's current value (base, then earlier moves)."""
    cur, steps, b = list(base), [], 0
    for m in moves:
        if m[0] == "turn":
            s, b = _turn(m[1], cur[m[1]], m[2], b)
            steps += s
            cur[m[1]] = m[2]
        elif m[0] == "set":
            steps.append({"block": b, "row": m[1], "value_x1000": m[2]})
            cur[m[1]] = m[2]
            b += STEP_BLOCKS
        elif m[0] == "key":
            steps.append({"block": b, "row": m[1], "value_x1000": 0})
            b += STEP_BLOCKS
        elif m[0] == "hold":
            b += m[1]
    return steps, b


def gestures(row_names, base_name, base):
    idx = {n: i for i, n in enumerate(row_names)}
    def r(n):
        if n not in idx:
            sys.exit(f"gesture row {n} is not in the panel table")
        return idx[n]
    defs = [
        ("engine_turn_A", "ENGINE A from its base to the left stop, to the right stop and back: every slot, every engine swap",
         [("turn", r("ENGINE_A"), 0), ("turn", r("ENGINE_A"), 1000), ("turn", r("ENGINE_A"), base[r("ENGINE_A")])]),
        ("engine_turn_B", "ENGINE B the same way",
         [("turn", r("ENGINE_B"), 0), ("turn", r("ENGINE_B"), 1000), ("turn", r("ENGINE_B"), base[r("ENGINE_B")])]),
        ("tide_sweep", "TIDE to the left stop, to the right stop and back",
         [("turn", r("TIDE"), 0), ("turn", r("TIDE"), 1000), ("turn", r("TIDE"), base[r("TIDE")])]),
        ("pull_sweep", "PULL to the left stop, to the right stop and back",
         [("turn", r("PULL"), 0), ("turn", r("PULL"), 1000), ("turn", r("PULL"), base[r("PULL")])]),
        ("morph_sweep", "MORPH to the left stop, to the right stop and back",
         [("turn", r("MORPH"), 0), ("turn", r("MORPH"), 1000), ("turn", r("MORPH"), base[r("MORPH")])]),
        ("bbd_swap_A", f"deck A turned onto the BBD slot ({BBD_X1000}), held 2000 blocks, turned back; "
                       "from a base left of ZAP the turn passes through ZAP",
         [("turn", r("ENGINE_A"), BBD_X1000), ("hold", 2000), ("turn", r("ENGINE_A"), base[r("ENGINE_A")])]),
        ("bbd_swap_B", f"deck B turned onto the BBD slot ({BBD_X1000}), held 2000 blocks, turned back "
                       "(fault R2's move); from a base left of ZAP the turn passes through ZAP",
         [("turn", r("ENGINE_B"), BBD_X1000), ("hold", 2000), ("turn", r("ENGINE_B"), base[r("ENGINE_B")])]),
        ("reverb_clear", "both REV_MIX sends closed (the room sleeps and clears over 32 ticks), held 1000 blocks, REV_MIX_A reopened in one step",
         [("turn", r("REV_MIX_A"), 0), ("turn", r("REV_MIX_B"), 0), ("hold", 1000),
          ("set", r("REV_MIX_A"), base[r("REV_MIX_A")]), ("hold", 1000)]),
        ("mod_clear", "MOD latched, six pots turned to the right stop (they write depth twins), MOD released, held 1000 blocks, SHIFT + MOD clears the layer",
         [("key", -1), ("turn", r("RATE_A"), 1000), ("turn", r("SHAPE_A"), 1000), ("turn", r("FLUX_A"), 1000),
          ("turn", r("RATE_B"), 1000), ("turn", r("SHAPE_B"), 1000), ("turn", r("REV_MIX_A"), 1000),
          ("key", -1), ("hold", 1000), ("key", -2), ("hold", 1000)]),
    ]
    out = []
    for name, what, moves in defs:
        steps, end = _seq(base, *moves)
        used = sorted({s["row"] for s in steps})
        out.append({
            "name": name, "base": base_name, "what": what,
            "rate": {"x1000_per_step": STEP_X1000, "blocks_per_step": STEP_BLOCKS},
            "blocks": end,
            "rows": [{"row": u, "name": KEY_ROWS.get(u) or row_names[u]} for u in used],
            "steps": steps})
    return out


def dumps(x, ind=0):
    """JSON with one line per flat list / flat object (a vector, a step), so
    the file diffs per workload rather than per number."""
    flat = lambda v: not isinstance(v, (list, dict))
    if isinstance(x, list) and all(flat(v) for v in x):
        return json.dumps(x)
    if isinstance(x, dict) and all(flat(v) for v in x.values()):
        return json.dumps(x)
    pad, pad1 = " " * ind, " " * (ind + 1)
    if isinstance(x, list):
        return "[\n" + ",\n".join(pad1 + dumps(v, ind + 1) for v in x) + "\n" + pad + "]"
    if isinstance(x, dict):
        return "{\n" + ",\n".join(f"{pad1}{json.dumps(k)}: {dumps(v, ind + 1)}"
                                  for k, v in x.items()) + "\n" + pad + "}"
    return json.dumps(x)


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("csv", nargs="+")
    ap.add_argument("--top", type=int, default=5)
    ap.add_argument("--out", required=True)
    ap.add_argument("--sweep-note", default="",
                    help="how the CSVs were produced (seconds, reps, input), stored in the JSON")
    a = ap.parse_args(argv)

    names = read_row_names()
    n = len(names)
    sweep_rows = read_sweep(a.csv, n)
    picked, empty = pick(sweep_rows, a.top, warn=lambda m: print(m, file=sys.stderr))
    if empty:
        sys.exit(f"no top entry (every non-corner row silent) for: {', '.join(empty)}")

    noon = read_noon()
    if len(noon) != n:
        sys.exit(f"generated_boot_patch_noon.h has {len(noon)} rows, the panel table {n}")
    # r4_noon was not swept; its material follows the sweep's rule for its
    # engines (ENGINE_A row 531 -> 3.186 -> slot 3 FEED, ENGINE_B row 410 ->
    # 2.46 -> slot 2 BODY on the seven-slot pot, the engines the six-slot one
    # read them as: neither BBD nor SAMPLER), with the sweep's input. The
    # committed JSON holds 500 / 333 here since tools/remap_engine_slots.py.
    hand = [{"name": "r4_noon", "kind": "hand",
             "source": "shell/generated_boot_patch_noon.h (fault R4's all-noon frame, captured on Rev A #1)",
             "excite": [False, False], "rec": [False, False], "settle_blocks": 500,
             "input": "noise", "rows_x1000": noon}]
    mine = {w["name"] for w in hand}
    if os.path.exists(a.out):
        old = json.load(open(a.out, encoding="utf-8"))
        carried = [w for w in old.get("workloads", [])
                   if w.get("kind") in ("hand", "rnd") and w["name"] not in mine]
        # Their ENGINE rows are pot positions for the old file's slot count.
        if carried and old.get("engine_slots") != ENGINE_SLOTS:
            sys.exit(f"{a.out}: engine_slots is {old.get('engine_slots')!r}, not {ENGINE_SLOTS}; its "
                     f"{len(carried)} hand/rnd workloads would be carried over onto other engines "
                     "(run tools/remap_engine_slots.py on it first)")
        hand += carried

    doc = {
        "about": ("Board workloads for the remote CPU hunt (spec 2026-10-29-cpu-hunt-remote "
                  "sections 5.1/5.2). GENERATED by tools/pick_workloads.py from the law-driven "
                  "sweep (build/sweep.exe); hand entries are kind=hand and the gestures. "
                  "rows_x1000: one value per kRevaTable row, x1000 of the normalised pot value. "
                  "Gesture steps: at `block` (from the gesture's start) set `row` to "
                  "`value_x1000` through the pot path; row -1 = a MOD key press, row -2 = "
                  "SHIFT held + MOD press (clear_mod_layer). `bastian` is captured in Task 7. "
                  "Per-workload material, as the sweep applied it at load: `excite` [deck A, "
                  "deck B] = excite_other_deck set at load and held across the engine switch "
                  "(apply_excite_hold; the BBD decks); `rec` [A, B] = REC latched from the load "
                  "through the settle and released at its end (the SAMPLER decks); "
                  "`settle_blocks` = untimed blocks after the load (2500 with a SAMPLER deck, "
                  "else 500); `input` = what the sweep fed the audio input: `noise` = xorshift32 "
                  "white noise through a one-pole low-pass (y += 0.2 (w - y)), times 0.6, the "
                  "same on L and R, restarted at every load (about -12 dBFS peak); `silence` = "
                  "zeros. Ranking: `rank` orders a pairing's tops by desk_ns.top8_mean (the "
                  "mean of the 8 slowest blocks after the per-block minimum over reps)."),
        "table": "kRevaTable (shell/generated_panel_map.h)",
        "row_count": n,
        "rows": names,
        "engine_slots": ENGINE_SLOTS,
        "block": 96,
        "sample_rate": 48000,
        "sweep": {"csv": sorted({os.path.basename(p) for p in a.csv}), "top": a.top,
                  "note": a.sweep_note},
        "workloads": picked + hand,
        "gestures": gestures(names, "r4_noon", noon),
    }
    os.makedirs(os.path.dirname(os.path.abspath(a.out)), exist_ok=True)
    with open(a.out, "w", encoding="utf-8", newline="\n") as f:
        f.write(dumps(doc) + "\n")
    pairs = sorted({tuple(w["pair"]) for w in picked})
    print(f"{a.out}: {len(picked)} swept workloads over {len(pairs)} pairings, "
          f"{len(hand)} hand, {len(doc['gestures'])} gestures")
    return 0


if __name__ == "__main__":
    sys.exit(main())
