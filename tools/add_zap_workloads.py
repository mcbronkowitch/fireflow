"""Appends ZAP's board workloads to shell/workloads.json (plan
2026-12-22-zap-rhythm-engine, Task 9), then run shell/gen_workloads.py.

The hunt's vectors never visit ZAP. Each entry here is one of the hunt's heavy
vectors with one deck's ENGINE pot turned to ZAP, so ZAP is measured against the
engine it replaces with everything else equal. `hot` also turns that deck's
knobs to the most work ZAP can be asked for: every step plays, at full RAND and
COLOR. GLTCH (LINK) and SQSH (LVL above its split) are named in the entry.
`evolve` (plan 2026-12-23-zap-evolve, Task 8) has VARY (MELODY) at full right as
well: every pass changes the rhythm, and rolls strike several times a step.
Existing ids do not move: entries not yet in the file are appended.

    python tools/add_zap_workloads.py            append what is missing
"""
import copy
import json
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
JSON = ROOT / "shell" / "workloads.json"
ZAP = 667                                    # slot 4 of 7: 4 / 6
HOT = {"DENSITY": 1000, "STEPS": 1000, "DEPTH": 1000, "COLOR": 1000}
EVOLVE = {**HOT, "MELODY": 1000}


def fx(glitch, squash):
    return {"LINK": 1000 if glitch else 0, "COMP": 1000 if squash else 600}


# name, base vector, deck -> that deck's rows
ENTRIES = [
    ("zap_synth_g0_s0", "SYNTH_SYNTH_top1", {"A": {**HOT, **fx(0, 0)}}),
    ("zap_synth_g1_s0", "SYNTH_SYNTH_top1", {"A": {**HOT, **fx(1, 0)}}),
    ("zap_synth_g0_s1", "SYNTH_SYNTH_top1", {"A": {**HOT, **fx(0, 1)}}),
    ("zap_synth_g1_s1", "SYNTH_SYNTH_top1", {"A": {**HOT, **fx(1, 1)}}),
    ("zap_synth_swap", "SYNTH_SYNTH_top1", {"A": {}}),
    ("wave_zap_swap", "WAVE_SYNTH_top2", {"B": {}}),
    ("zap_flow_kick", "SYNTH_SYNTH_top1", {"A": {"STEPS": 0, "DENSITY": 0, **fx(0, 1)}}),
    ("zap_flow_hot", "SYNTH_SYNTH_top1", {"A": {**HOT, "STEPS": 0, **fx(1, 1)}}),
    ("zap_zap_hot", "SYNTH_SYNTH_top1", {"A": {**HOT, **fx(1, 1)}, "B": {**HOT, **fx(1, 1)}}),
    ("zap_zap_noon", "r4_noon", {"A": {}, "B": {}}),
    ("zap_wave_hot", "SYNTH_WAVE_top1", {"A": {**HOT, **fx(1, 1)}}),
    ("wave_zap_hot", "WAVE_SYNTH_top2", {"B": {**HOT, **fx(1, 1)}}),
    ("wave_zap_rnd8", "WAVE_WAVE_rnd8", {"B": {**HOT, **fx(1, 1)}}),
    ("sampler_zap_hot1", "SAMPLER_SYNTH_top1", {"B": {**HOT, **fx(1, 1)}}),
    ("sampler_zap_hot2", "SAMPLER_WAVE_top1", {"B": {**HOT, **fx(1, 1)}}),
    ("bbd_zap_hot", "BBD_SYNTH_rnd4", {"B": {**HOT, **fx(1, 1)}}),
    ("body_zap_hot", "BODY_WAVE_rnd1", {"B": {**HOT, **fx(1, 1)}}),
    ("feed_zap_hot", "FEED_SYNTH_top2", {"B": {**HOT, **fx(1, 1)}}),
    ("zap_zap_evolve", "SYNTH_SYNTH_top1", {"A": {**EVOLVE, **fx(1, 1)}, "B": {**EVOLVE, **fx(1, 1)}}),
    ("wave_zap_evolve", "WAVE_SYNTH_top2", {"B": {**EVOLVE, **fx(1, 1)}}),
    ("sampler_zap_evolve", "SAMPLER_WAVE_top1", {"B": {**EVOLVE, **fx(1, 1)}}),
]


def make(doc):
    by = {w["name"]: w for w in doc["workloads"]}
    rows = doc["rows"]
    out = []
    for name, base, decks in ENTRIES:
        if name in by:
            continue
        b = by[base]
        v = list(b["rows_x1000"])
        said = []
        for deck, sets in decks.items():
            for row, x in {"ENGINE": ZAP, **sets}.items():
                v[rows.index("%s_%s" % (row, deck))] = x
                said.append("%s_%s=%d" % (row, deck, x))
        # A deck on ZAP records nothing and excites nothing; the other keeps
        # what the sweep gave it.
        keep = [d not in decks for d in "AB"]
        out.append({
            "name": name,
            "kind": "hand",
            "source": "%s with %s (tools/add_zap_workloads.py)" % (base, ", ".join(said)),
            "excite": [a and k for a, k in zip(b["excite"], keep)],
            "rec": [a and k for a, k in zip(b["rec"], keep)],
            "settle_blocks": b["settle_blocks"],
            "input": b["input"],
            "rows_x1000": v,
        })
    return out


def main():
    raw = JSON.read_bytes()
    crlf = b"\r\n" in raw
    doc = json.loads(raw)
    if doc["engine_slots"] != 7:
        raise SystemExit("ENG has %r slots, ZAP's pot value is for 7" % doc["engine_slots"])
    new = make(copy.deepcopy(doc))
    if not new:
        raise SystemExit("every entry is already in workloads.json")
    doc["workloads"].extend(new)
    # The file's own layout: one space of indent, number lists on one line.
    from pick_workloads import dumps
    text = dumps(doc) + "\n"
    JSON.write_bytes((text.replace("\n", "\r\n") if crlf else text).encode("utf-8"))
    print("%d workloads, %d new: ids %d..%d" % (len(doc["workloads"]), len(new),
          len(doc["workloads"]) - len(new), len(doc["workloads"]) - 1))


if __name__ == "__main__":
    sys.path.insert(0, str(Path(__file__).resolve().parent))
    main()
