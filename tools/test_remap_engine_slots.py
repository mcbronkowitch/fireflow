"""Host test for remap_engine_slots.py (plan 2026-12-22-zap-rhythm-engine Task 4
step 6): a six-slot fixture in, the seven-slot values out, a second pass
refused, the file's layout and newline style kept. Then the committed
shell/workloads.json itself, and -- given build/sweep.exe -- the tool's slot
order against the control law's own.

    python tools/test_remap_engine_slots.py [build/sweep.exe]

Plain script, exit code is the verdict. ctest passes the sweep binary; without
it the law check is reported as not run and the script fails, so a runner that
forgets the argument cannot pass.
"""
import copy, json, os, subprocess, sys

here = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, here)
import pick_workloads as pw
import remap_engine_slots as rm

FAILS = []


def check(name, cond, detail=""):
    print(("ok   " if cond else "FAIL ") + name + (("  -- " + detail) if not cond and detail else ""))
    if not cond:
        FAILS.append(name)


def refused(fn, needle):
    try:
        fn()
    except rm.RemapError as e:
        return needle in str(e)
    return False


# ---- the slot reading ------------------------------------------------------
def firsts(slots):
    out, prev = [], -1
    for x in range(1001):
        s = rm.slot_of(x, slots)
        if s != prev:
            out.append(x)
        prev = s
    return out


# Probed on the firmware's own arithmetic, round(float(x) * 0.001f * (slots - 1))
# in C++ (2026-12-22): where each slot begins on the six-slot pot and on the
# seven-slot one. Python's round() would begin the six-slot ones at 101, 300,
# 501, 700, 901.
check("six slots begin at 0, 100, 300, 500, 700, 900 (the firmware's rounding)",
      firsts(6) == [0, 100, 300, 500, 700, 900], repr(firsts(6)))
check("seven slots begin at 0, 84, 250, 417, 584, 750, 917",
      firsts(7) == [0, 84, 250, 417, 584, 750, 917], repr(firsts(7)))
check("a slot's own position reads as that slot, on six and on seven",
      all(rm.slot_of(rm.canonical(s, n), n) == s for n in (6, 7) for s in range(n)))
check("the seven positions are 0, 167, 333, 500, 667, 833, 1000",
      [rm.canonical(s, 7) for s in range(7)] == [0, 167, 333, 500, 667, 833, 1000])

# ---- one value ---------------------------------------------------------------
WANT = {0: 0, 200: 167, 400: 333, 600: 500, 800: 833, 1000: 1000,   # the sweep's six
        531: 500, 410: 333, 236: 167,                                # r4_noon, bastian
        99: 0, 100: 167, 299: 167, 300: 333, 499: 333, 500: 500,     # every boundary,
        699: 500, 700: 833, 899: 833, 900: 1000}                     # both sides
got = {x: rm.remap_value(x) for x in WANT}
check("the plan's formula on the stored values and on both sides of every boundary",
      got == WANT, repr({x: (got[x], WANT[x]) for x in WANT if got[x] != WANT[x]}))
check("every value keeps its engine: old slot's name == new slot's name, 0..1000",
      all(rm.OLD_ORDER[rm.slot_of(x, 6)] == rm.NEW_ORDER[rm.slot_of(rm.remap_value(x), 7)]
          for x in range(1001)))
check("no value lands on ZAP", all(rm.NEW_ORDER[rm.slot_of(rm.remap_value(x), 7)] != "ZAP"
                                   for x in range(1001)))
check("BBD and Sampler moved up by one, the four note engines stayed",
      [rm.slot_of(rm.remap_value(rm.canonical(s, 6)), 7) for s in range(6)] == [0, 1, 2, 3, 5, 6])
check("a value outside 0..1000 is refused",
      refused(lambda: rm.remap_value(1001), "outside") and refused(lambda: rm.remap_value(-1), "outside")
      and refused(lambda: rm.remap_value(True), "outside"))

# ---- a six-slot fixture ----------------------------------------------------
ROWS = ["ENGINE_A", "RATE_A", "ENGINE_B", "TIDE"]


def fixture():
    return {
        "about": "fixture", "row_count": 4, "rows": list(ROWS), "block": 96,
        "workloads": [
            {"name": "BBD_SAMPLER_top1", "kind": "top", "pair": ["BBD", "SAMPLER"],
             "rows_x1000": [800, 800, 1000, 600]},
            {"name": "FEED_SYNTH_corner", "kind": "corner", "pair": ["FEED", "SYNTH"],
             "rows_x1000": [600, 200, 0, 400]},
            {"name": "noon", "kind": "hand", "rows_x1000": [531, 500, 410, 1000]},
        ],
        "gestures": [
            {"name": "turn", "base": "noon", "blocks": 100, "steps": [
                {"block": 0, "row": 0, "value_x1000": 690},     # still Feed
                {"block": 4, "row": 0, "value_x1000": 700},     # the BBD from here
                {"block": 8, "row": 0, "value_x1000": 800},
                {"block": 12, "row": 3, "value_x1000": 800},    # TIDE: not an ENGINE row
                {"block": 16, "row": -1, "value_x1000": 0},     # a MOD key press
                {"block": 20, "row": 2, "value_x1000": 900},    # deck B onto the Sampler
                {"block": 24, "row": 1, "value_x1000": 600}]}], # RATE_A: untouched
    }


doc = fixture()
wl_counts, step_counts = rm.remap(doc)
check("workload ENGINE rows re-mapped, every other row untouched",
      [w["rows_x1000"] for w in doc["workloads"]]
      == [[833, 800, 1000, 600], [500, 200, 0, 400], [500, 500, 333, 1000]],
      repr([w["rows_x1000"] for w in doc["workloads"]]))
check("gesture steps on ENGINE rows re-mapped, other rows and key steps untouched",
      [(s["row"], s["value_x1000"]) for s in doc["gestures"][0]["steps"]]
      == [(0, 500), (0, 833), (0, 833), (3, 800), (-1, 0), (2, 1000), (1, 600)],
      repr([(s["row"], s["value_x1000"]) for s in doc["gestures"][0]["steps"]]))
check("block numbers and the gesture's length did not move",
      [s["block"] for s in doc["gestures"][0]["steps"]] == [0, 4, 8, 12, 16, 20, 24]
      and doc["gestures"][0]["blocks"] == 100)
check("the counts name every old -> new value",
      wl_counts == {(800, 833): 1, (1000, 1000): 1, (600, 500): 1, (0, 0): 1, (531, 500): 1,
                    (410, 333): 1}
      and step_counts == {(690, 500): 1, (700, 833): 1, (800, 833): 1, (900, 1000): 1},
      repr((wl_counts, step_counts)))
check("the file is stamped engine_slots 7, right behind rows",
      doc.get("engine_slots") == 7 and list(doc)[list(doc).index("rows") + 1] == "engine_slots"
      and isinstance(doc.get("engine_slots_note"), str))
check("a second pass is refused", refused(lambda: rm.remap(doc), "already carries"))
before = json.dumps(doc, sort_keys=True)
refused(lambda: rm.remap(doc), "already carries")
check("and the refusal changed nothing", json.dumps(doc, sort_keys=True) == before)
six = fixture()
six["engine_slots"] = 6
check("a file stamped with any slot count is refused, 6 included",
      refused(lambda: rm.remap(six), "already carries"))

bad = fixture()
bad["workloads"][0]["rows_x1000"][0] = 600          # the pair says BBD, the row reads Feed
check("a workload whose rows do not read as its pair is refused",
      refused(lambda: rm.remap(bad), "pair says BBD"))
bad = fixture()
bad["workloads"][1]["pair"] = ["ZAP", "SYNTH"]      # no six-slot file can hold ZAP
check("a six-slot file that names ZAP is refused", refused(lambda: rm.remap(bad), "pair says ZAP"))
bad = fixture()
bad["rows"][2] = "ENGINE_C"
check("a file without both ENGINE rows is refused", refused(lambda: rm.remap(bad), "ENGINE_A / ENGINE_B"))
bad = fixture()
bad["workloads"][2]["rows_x1000"].pop()
check("a vector that is not one value per row is refused", refused(lambda: rm.remap(bad), "per row"))
bad = fixture()
bad["gestures"][0]["steps"][0]["value_x1000"] = 1200
check("a gesture step outside 0..1000 is refused", refused(lambda: rm.remap(bad), "outside"))

# ---- the file: layout and newline style ----------------------------------------
lf = (pw.dumps(fixture()) + "\n").encode("utf-8")
crlf = lf.replace(b"\n", b"\r\n")
out_lf, _, _ = rm.remap_text(lf)
out_crlf, _, _ = rm.remap_text(crlf)
check("an LF file stays LF", b"\r" not in out_lf and out_lf.endswith(b"\n"))
check("a CRLF file stays CRLF, every line",
      out_crlf.count(b"\r\n") == out_crlf.count(b"\n") > 0 and out_crlf == out_lf.replace(b"\n", b"\r\n"))
a, b = lf.decode().split("\n"), out_lf.decode().split("\n")
added = [l for l in b if l not in a]
gone = [l for l in a if l not in b]
# Seven lines hold a changed value: three workload vectors (the fourth,
# [0, ...] on deck B of FEED_SYNTH, shares its line) and four gesture steps.
check("only the lines holding a changed ENGINE value differ, plus the two stamp lines",
      len(b) == len(a) + 2 and len(gone) == 7 and len(added) == 9
      and sum("engine_slots" in l for l in added) == 2
      and all("engine_slots" in l or "rows_x1000" in l or '"row": 0' in l or '"row": 2' in l
              for l in added),
      "%d lines -> %d, %d gone, %d new" % (len(a), len(b), len(gone), len(added)))
check("the written file parses to the re-mapped document", json.loads(out_lf.decode()) == doc)
check("a file in another layout is refused, not rewritten wholesale",
      refused(lambda: rm.remap_text(json.dumps(fixture(), indent=2).encode("utf-8")), "layout"))

# ---- pick_workloads: what it writes from now on -------------------------------------
check("pick_workloads aims the BBD swap at the BBD's own seven-slot position",
      pw.ENGINE_SLOTS == rm.NEW_SLOTS and pw.BBD_SLOT == rm.NEW_ORDER.index("BBD")
      and pw.BBD_X1000 == rm.canonical(pw.BBD_SLOT, pw.ENGINE_SLOTS) == 833)
names = ["ENGINE_A", "ENGINE_B", "TIDE", "PULL", "MORPH", "REV_MIX_A", "REV_MIX_B", "RATE_A",
         "SHAPE_A", "FLUX_A", "RATE_B", "SHAPE_B"]
base = [531, 410] + [500] * (len(names) - 2)
gs = {g["name"]: g for g in pw.gestures(names, "noon", base)}
for deck, name in enumerate(("bbd_swap_A", "bbd_swap_B")):
    vals = [s["value_x1000"] for s in gs[name]["steps"] if s["row"] == deck]
    check("%s turns to 833 and back, and says so" % name,
          max(vals) == 833 and vals[-1] == base[deck] and "(833)" in gs[name]["what"]
          and "800" not in gs[name]["what"]
          and rm.NEW_ORDER[rm.slot_of(max(vals), 7)] == "BBD", repr((max(vals), gs[name]["what"])))

# ---- the committed file -----------------------------------------------------------------
path = os.path.join(pw.ROOT, "shell", "workloads.json")
with open(path, "rb") as f:
    raw = f.read()
live = json.loads(raw.decode("utf-8"))
check("shell/workloads.json is stamped engine_slots 7", live.get("engine_slots") == 7,
      repr(live.get("engine_slots")))
check("and the tool refuses it", refused(lambda: rm.remap(copy.deepcopy(live)), "already carries"))
check("it kept pick_workloads' layout",
      pw.dumps(live) + "\n" == raw.decode("utf-8").replace("\r\n", "\n"))
idx = [live["rows"].index(n) for n in rm.ENGINE_ROWS]
paired = [w for w in live["workloads"] if "pair" in w]
wrong = [(w["name"], w["pair"], [w["rows_x1000"][r] for r in idx]) for w in paired
         if [rm.NEW_ORDER[rm.slot_of(w["rows_x1000"][r], 7)] for r in idx] != w["pair"]]
check("all 324 swept workloads read as their own pair on the seven-slot pot",
      len(paired) == 324 and not wrong, "%d paired, wrong: %r" % (len(paired), wrong[:3]))
# Entries of tools/add_zap_workloads.py came after the re-mapping; one of their
# decks is on ZAP by design.
zap = [w for w in live["workloads"] if "tools/add_zap_workloads.py" in w.get("source", "")]
values = sorted({w["rows_x1000"][r] for w in live["workloads"] if w not in zap for r in idx})
check("every re-mapped workload's ENGINE rows sit on a slot's own position, none on ZAP",
      set(values) <= {0, 167, 333, 500, 833, 1000}, repr(values))
check("every ZAP workload has a deck on ZAP",
      zap and all(any(w["rows_x1000"][r] == 667 for r in idx) for w in zap), "%d" % len(zap))
steps = [s["value_x1000"] for g in live["gestures"] for s in g["steps"] if s["row"] in idx]
check("so does every gesture step on an ENGINE row",
      len(steps) == 533 and set(steps) <= {0, 167, 333, 500, 833, 1000},
      "%d steps, values %r" % (len(steps), sorted(set(steps))))
by = {w["name"]: w for w in live["workloads"]}
check("r4_noon still plays FEED / BODY and bastian WAVE / SYNTH",
      [rm.NEW_ORDER[rm.slot_of(by["r4_noon"]["rows_x1000"][r], 7)] for r in idx] == ["FEED", "BODY"]
      and [rm.NEW_ORDER[rm.slot_of(by["bastian"]["rows_x1000"][r], 7)] for r in idx] == ["WAVE", "SYNTH"])

# ---- the slot order against the control law itself ----------------------------------------
if len(sys.argv) == 2:
    r = subprocess.run([os.path.abspath(sys.argv[1]), "--list-engines"], capture_output=True, text=True)
    check("sweep --list-engines exits 0", r.returncode == 0, r.stderr.strip())
    lines = [l.split(",") for l in r.stdout.strip().splitlines()[1:]] if r.returncode == 0 else []
    check("the law's ENG order is the tool's NEW_ORDER, slot by slot",
          [l[3] for l in lines] == list(rm.NEW_ORDER), repr([l[3] for l in lines]))
    check("the law's own row value for each slot is the tool's position for it",
          [int(l[1]) for l in lines] == [rm.canonical(s, rm.NEW_SLOTS) for s in range(rm.NEW_SLOTS)],
          repr([l[1] for l in lines]))
else:
    check("the law check ran (pass build/sweep.exe as the one argument)", False)

print("\n%d failed" % len(FAILS) if FAILS else "\nall ok")
sys.exit(1 if FAILS else 0)
