#!/usr/bin/env python3
"""Guard rails for the generated Fireflow panel.

Runs the generator in-process and asserts the things that must never drift:
the param/input/output enum ORDER (patch compatibility), the panel geometry
(nothing overlaps, nothing falls off the plate) and the target coordinates of
the 2026-07-18 faceplate redesign.

No pytest in this environment -- plain asserts, exit code says it all.
Run from host/vcv/:  python res/test_panel.py
"""
import os, sys, math, re

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gen_panel as g

FAILS = []


def check(cond, msg):
    if not cond:
        FAILS.append(msg)

def host_source():
    """What Rack runs: Fireflow.cpp plus the control law it calls (spec
    2026-10-09-rev-a-p6b1). Source scrapes that used to read pushParams
    read both, so a moved line is still found where it now lives."""
    here = os.path.dirname(os.path.abspath(__file__))
    parts = [os.path.join(here, "..", "src", "Fireflow.cpp"),
             os.path.join(here, "..", "..", "..", "control", "control_law.h")]
    return "\n".join(open(p, encoding="utf-8").read() for p in parts)


def approx(a, b, tol=0.02):
    return abs(a - b) <= tol


def ctl(enum):
    for c in g.RUNTIME_PANEL_PARAMS + g.INPUTS + g.OUTPUTS:
        if c.enum == enum:
            return c
    raise KeyError(enum)


# --- the frozen contract: enum ORDER defines param ids in every saved patch ---
# DETUNE_A/B moved from the trailing hidden pair into the templated per-part
# block (spec 2026-08-09 hw-control-reduction task 10: DETUNE returns to the
# panel, filling the STEP pad's freed PAD_X[2] slot) -- patch compatibility is
# a non-goal for this plan, so every id from DETUNE_A onward shifted, and
# PART_STRIDE grew from 19 to 20 (the templated block gained one control; the
# total param COUNT is unchanged, only its position within PARAMS moved).
# SPOT, MASTER_DRIVE, REV_SMEAR, REV_MOD and DRIVE_A/B are gone entirely
# (task 9): the first four became fixed-by-ear constants in pushParams, SPOT
# is a genuine feature loss, and DRIVE_A/B was dead menu-only patch state
# that never reached the engine. HIDDEN_PARAMS is now empty, so DRIVE_A/B's
# old trailing pair is simply gone, not replaced. REV_MOD came back on
# 2026-10-19 as an appended id (spec 2026-10-18 root-and-wobl-knobs), not in
# its old slot -- see the ROOT/WOBL block after PAN below.
# PACE (spec 2026-08-12 modulation-pace) is APPENDED_PANEL_PARAMS' first
# member, appended after PANEL_PARAMS + HIDDEN_PARAMS, so it now trails
# SHUFFLE as the last ParamId.
PARAM_ORDER = [
    'RATE_A', 'SHAPE_A', 'DENSITY_A', 'SMOOTH_A', 'RANGE_A', 'MELODY_A',
    'MOD_A', 'TUNE_A', 'ATTACK_A', 'DECAY_A', 'RES_A', 'SUB_A', 'SOURCE_A',
    'FLUX_A', 'GRIT_A', 'COMP_A', 'STEPS_A', 'ENGINE_A', 'DETUNE_A',
    'SONG_A',
    'RATE_B', 'SHAPE_B', 'DENSITY_B', 'SMOOTH_B', 'RANGE_B', 'MELODY_B',
    'MOD_B', 'TUNE_B', 'ATTACK_B', 'DECAY_B', 'RES_B', 'SUB_B', 'SOURCE_B',
    'FLUX_B', 'GRIT_B', 'COMP_B', 'STEPS_B', 'ENGINE_B', 'DETUNE_B',
    'SONG_B',
    'MORPH', 'TEMPO', 'COUPLE', 'SCALE', 'DRIFT',
    'REV_SIZE', 'REV_DECAY', 'REV_TONE',
    'REV_DIFF', 'CHOKE', 'FILT_A', 'FILT_B', 'TIDE',
    'FLUXRATE_A', 'FLUXRATE_B', 'FLUXFB_A', 'FLUXFB_B', 'COLOR_A', 'COLOR_B',
    'LINK_A', 'LINK_B', 'STAGES_A', 'STAGES_B',
    'REC_A', 'REC_B', 'REV_MIX_A', 'REV_MIX_B',
    'SHUFFLE', 'PACE',
    # Appended 2026-08-19, so every id above keeps its number.
    'DEPTH_A', 'DEPTH_B',
    # PULL (spec 2026-07-19 pull-chord-gravity, task 6): appended last in
    # APPENDED_PANEL_PARAMS, after DEPTH_A/B, so every id above keeps its
    # number -- the 49 MOD_LAYER_PARAMS ids behind it all shift by one
    # (accepted, dev alpha).
    'PULL',
    # PAN (spec 2026-08-30 pan): appended last in APPENDED_PANEL_PARAMS,
    # after PULL, so every id above keeps its number -- the mod layer ids
    # behind it all shift by two (accepted, dev alpha).
    'PAN_A', 'PAN_B',
    # ROOT per deck and WOBL (spec 2026-10-18 root-and-wobl-knobs): the three
    # reserved plate pots become parameters, appended last in
    # APPENDED_PANEL_PARAMS after PAN_B, so every id above keeps its number
    # -- the mod layer ids behind them all shift by three (accepted, dev
    # alpha). None of the three has a MOD depth.
    'ROOT_A', 'ROOT_B', 'REV_MOD',
    # MOD latch layer (spec 2026-08-22-mod-latch-layer-design.md): MODBTN
    # then one depth pair per deck target (MOD_DECK_TARGETS order), then one
    # depth per center target (MOD_CENTER_TARGETS order). Appended after
    # PULL, PAN and ROOT/WOBL, so every id above keeps its number.
    'MODBTN',
    'MODD_SOURCE_A', 'MODD_SOURCE_B', 'MODD_DEPTH_A', 'MODD_DEPTH_B',
    'MODD_FILT_A', 'MODD_FILT_B', 'MODD_FLUX_A', 'MODD_FLUX_B',
    'MODD_FLUXFB_A', 'MODD_FLUXFB_B', 'MODD_REV_MIX_A', 'MODD_REV_MIX_B',
    'MODD_RATE_A', 'MODD_RATE_B', 'MODD_SHAPE_A', 'MODD_SHAPE_B',
    'MODD_DENSITY_A', 'MODD_DENSITY_B', 'MODD_SMOOTH_A', 'MODD_SMOOTH_B',
    'MODD_RANGE_A', 'MODD_RANGE_B', 'MODD_MELODY_A', 'MODD_MELODY_B',
    'MODD_SUB_A', 'MODD_SUB_B', 'MODD_DETUNE_A', 'MODD_DETUNE_B',
    'MODD_ATTACK_A', 'MODD_ATTACK_B', 'MODD_DECAY_A', 'MODD_DECAY_B',
    'MODD_RES_A', 'MODD_RES_B', 'MODD_COLOR_A', 'MODD_COLOR_B',
    'MODD_TUNE_A', 'MODD_TUNE_B', 'MODD_LINK_A', 'MODD_LINK_B',
    'MODD_COMP_A', 'MODD_COMP_B', 'MODD_PAN_A', 'MODD_PAN_B',
    'MODD_MORPH', 'MODD_REV_SIZE', 'MODD_REV_DECAY', 'MODD_REV_TONE',
    'MODD_REV_DIFF', 'MODD_TIDE',
]
PARAM_TIPS = [
    'RATE', 'SHAPE', 'DENS', 'SMTH', 'RANGE', 'Variation', 'MOD', 'TUNE',
    'ATK', 'DEC', 'RES', 'SUB', 'SOURCE', 'FLUX', 'GRIT', 'Level / Comp', 'STPS',
    'ENG', 'Detune', 'SONG',
    'RATE', 'SHAPE', 'DENS', 'SMTH', 'RANGE', 'Variation', 'MOD', 'TUNE',
    'ATK', 'DEC', 'RES', 'SUB', 'SOURCE', 'FLUX', 'GRIT', 'Level / Comp', 'STPS',
    'ENG', 'Detune', 'SONG',
    'MORPH', 'TEMPO', 'FREE|GRID', 'SCALE', 'DRIFT',
    'SIZE', 'DECAY', 'TONE', 'DIFF', 'CHOKE',
    'FILT', 'FILT', 'TIDE', 'FLUX time', 'FLUX time', 'FFB', 'FFB',
    'COLOR', 'COLOR', 'LINK', 'LINK', 'BBD Bend', 'BBD Bend', 'REC', 'REC',
    'Room send', 'Room send',
    'SHUFL', 'PACE',
    # DPTH per deck (2026-08-19). Rack name, not the plate caption -- the
    # faceplate prints DPTH, the tooltip says what the knob is. Task 8
    # retired the FEED-only tip: the knob broadcasts to all six engines now
    # (Tasks 2-7), so a tooltip naming FEED alone would lie on the other
    # five decks.
    'MOTION lane base', 'MOTION lane base',
    # PULL (spec 2026-07-19 pull-chord-gravity, task 6): Ctl's
    # tip-defaults-to-label rule, same as CHOKE, so the tip is just "PULL".
    'PULL',
    # PAN (spec 2026-08-30 pan): a real tip, given explicitly by the Ctl row
    # rather than left to default-to-label, same reason DPTH's is -- "PAN"
    # alone would not say what the knob does.
    'Deck balance', 'Deck balance',
    # ROOT/WOBL (spec 2026-10-18 root-and-wobl-knobs). ROOT: tip-defaults-
    # to-label; its Rack tooltip is the configSwitch name "Root" with the note
    # names (Fireflow.cpp), not this tip. WOBL: a real tip, like PAN's, since
    # "WOBL" alone does not say what the knob does.
    'ROOT', 'ROOT', 'Reverb wobble',
    # MOD latch layer: MODBTN carries a real tooltip; the 50 depth knobs are
    # unlabelled widgetless-in-Rack SMKNOBs (Task 5/6 draw them on the HW
    # panel only), so Ctl's tip-defaults-to-label rule leaves every one of
    # them "".
    'MOD layer latch',
    '', '', '', '', '', '', '', '', '', '', '', '',
    '', '', '', '', '', '', '', '', '', '', '', '',
    '', '', '', '', '', '', '', '', '', '', '', '',
    '', '', '', '', '', '', '', '', '', '', '', '', '', '',
]
INPUT_ORDER = ['IN_L', 'IN_R', 'CLOCK', 'RESET']
OUTPUT_ORDER = ['OUT_L', 'OUT_R', 'PITCH_A', 'GATE_A', 'PITCH_B', 'GATE_B']
LIGHT_ORDER = ['GATE_A_L', 'GATE_B_L', 'REC_A_L', 'REC_B_L']


def test_enum_order():
    """Patch compatibility. If this fails, every saved .vcv breaks."""
    check([c.enum for c in g.PARAMS] == PARAM_ORDER, "PARAMS order changed")
    # PACE was the trailing id until 2026-08-19; the four FEED params were
    # appended behind it. What the gate protects is that appending NEVER
    # renumbers what came before, so it pins the boundary rather than the
    # last name: everything up to PACE, in order, then the new block.
    check(PARAM_ORDER[:PARAM_ORDER.index('PACE') + 1][-1] == 'PACE',
          "PACE moved out of the legacy tail -- ids above it renumbered")
    check(PARAM_ORDER[PARAM_ORDER.index('PACE') + 1:PARAM_ORDER.index('PACE') + 3]
          == ['DEPTH_A', 'DEPTH_B'],
          "the appended block after PACE changed")
    # PULL (spec 2026-07-19 pull-chord-gravity, task 6): appended after
    # DEPTH_A/B for the same reason -- everything above (through DEPTH_B)
    # keeps its number.
    check(PARAM_ORDER[PARAM_ORDER.index('DEPTH_B') + 1] == 'PULL',
          "PULL moved out of the appended tail -- ids above it renumbered")
    # PAN (spec 2026-08-30 pan): appended after PULL for the same reason --
    # everything above (through PULL) keeps its number.
    check(PARAM_ORDER[PARAM_ORDER.index('PULL') + 1:PARAM_ORDER.index('PULL') + 3]
          == ['PAN_A', 'PAN_B'],
          "PAN moved out of the appended tail -- ids above it renumbered")
    # ROOT/WOBL (spec 2026-10-18 root-and-wobl-knobs): appended after PAN
    # for the same reason -- everything above (through PAN_B) keeps its
    # number.
    check(PARAM_ORDER[PARAM_ORDER.index('PAN_B') + 1:PARAM_ORDER.index('PAN_B') + 4]
          == ['ROOT_A', 'ROOT_B', 'REV_MOD'],
          "ROOT/WOBL moved out of the appended tail -- ids above it renumbered")
    # MOD latch layer (spec 2026-08-22): appended after ROOT/WOBL for the
    # same reason -- everything above (through REV_MOD) keeps its number.
    check(PARAM_ORDER[PARAM_ORDER.index('REV_MOD') + 1] == 'MODBTN',
          "MODBTN moved out of the appended tail -- ids above it renumbered")
    check(PARAM_ORDER[-1] == 'MODD_TIDE',
          "the mod-layer block is no longer the persistent tail")
    check([c.enum for c in g.INPUTS] == INPUT_ORDER, "INPUTS order changed")
    check([c.enum for c in g.OUTPUTS] == OUTPUT_ORDER, "OUTPUTS order changed")
    check([c.enum for c in g.LIGHTS] == LIGHT_ORDER, "LIGHTS order changed")
    # 19 -> 20 (task 10, spec 2026-08-09 hw-control-reduction): DETUNE_A/B
    # moved from the trailing hidden pair into the templated per-part block,
    # one extra control per deck. The total param COUNT is unchanged (they
    # were already counted, in HIDDEN_PARAMS) -- only their stride position.
    check(g.PART_STRIDE == 20, f"PART_STRIDE is {g.PART_STRIDE}, must be 20")


def test_hw_mod_inputs_are_appended_ids_not_42hp_widgets():
    """FireflowHW's MOD1–MOD4 jacks share the InputId enum so Rack can host
    the ports; they are not drawn on the 42 HP panel and must append after
    RESET so saved patches keep the original four input ids."""
    want = [f"MOD{i}_A" for i in range(1, 5)] + [f"MOD{i}_B" for i in range(1, 5)]
    check([c.enum for c in g.HW_MOD_INPUTS] == want,
          f"HW_MOD_INPUTS drifted: {[c.enum for c in g.HW_MOD_INPUTS]}")
    h = g.header()
    check("static const PanelCtl kHwModInputCtls[]" in h,
          "generated header has no kHwModInputCtls")
    check("RESET,\n    MOD1_A," in h, "MOD1_A is not appended after RESET")
    kinput = h.split("static const PanelCtl kInputCtls[] = {")[1].split("};")[0]
    check("{MOD1_A," not in kinput, "MOD jacks leaked into the 42 HP kInputCtls")
    check("MOD1" not in g.svg(), "MOD jacks leaked onto the 42 HP plate")
    here = os.path.dirname(os.path.abspath(__file__))
    cpp = host_source()
    check("kHwModInputCtls" in cpp, "Fireflow.cpp does not config the HW MOD inputs")
    # Hard-wired since 2026-12-12: pushParams() hands the eight jacks to the
    # law in jack order, deck A then deck B -- the order control::CvJack
    # (FILT, TIMB, DEC, LVL) is indexed by. A swapped pair here is a swapped
    # pair of destinations, and nothing else would notice.
    flat = "".join(cpp.split())
    check("{{MOD1_A,MOD2_A,MOD3_A,MOD4_A},{MOD1_B,MOD2_B,MOD3_B,MOD4_B}}" in flat,
          "pushParams() does not list the MOD jacks in jack order per deck")
    check("opt.cv[p][j]=clamp(inputs[kModJack[p][j]].getVoltage()"
          "/control::kCvVoltsPerTravel,-1.f,1.f);" in flat,
          "pushParams() does not hand the MOD jacks to the law as +-1 knob travel")


def test_source_and_hidden_detune_partition():
    """SOURCE owns the former DTUN widgets; DETUNE is a real panel knob again
    (spec 2026-08-09 hw-control-reduction task 10 -- out of HIDDEN_PARAMS and
    into the templated per-part block, "bei drones ist das sehr stark").
    DRIVE_A/B, the last HIDDEN_PARAMS resident, is retired outright (task 9):
    it was menu-only patch state that never reached the engine, so
    HIDDEN_PARAMS is now empty -- no widgetless patch state survives at all."""
    visible = [c.enum for c in g.PANEL_PARAMS]
    hidden = [c.enum for c in g.HIDDEN_PARAMS]
    check("SOURCE_A" in visible and "SOURCE_B" in visible,
          "SOURCE controls must stay visible")
    check("DETUNE_A" in visible and "DETUNE_B" in visible,
          "DETUNE must be a visible panel control")
    check(hidden == [], f"HIDDEN_PARAMS is not empty: {hidden!r}")
    check("DRIVE_A" not in visible and "DRIVE_B" not in visible,
          "dead DRIVE_A/B leaked into panel controls")
    appended = [c.enum for c in g.APPENDED_PANEL_PARAMS]
    mod_layer = [c.enum for c in g.MOD_LAYER_PARAMS]
    check([c.enum for c in g.PARAMS] == visible + hidden + appended + mod_layer,
          "complete ParamId order must preserve declared partitions")
    h = g.header()
    check(h.count("{DETUNE_A, WK_SMKNOB,") == 1
          and h.count("{DETUNE_B, WK_SMKNOB,") == 1,
          "DETUNE must be a real widget in kParamCtls")
    check("{DRIVE_A," not in h and "{DRIVE_B," not in h,
          "dead DRIVE_A/B leaked into kParamCtls")


def test_time_knob_replaces_div_and_mult():
    """DIV and MULT described one quantity. One notched knob does it, and the
    modulation sink keeps a neutral base so CV can still bend the tape."""
    import gen_panel as gp
    names = {c.enum for c in gp.PARAMS}
    check("FLUXTIME_A" not in names and "FLUXTIME_B" not in names,
          "the MULT knobs still exist")
    rate = [c for c in gp.PARAMS if c.enum == "FLUXRATE_A"][0]
    check(rate.label == "TIME", f"FLUXRATE_A still prints {rate.label!r}")
    here = os.path.dirname(os.path.abspath(__file__))
    cpp = host_source()
    check("spky::FXT_FLUX_TIME, 0.5f" in cpp,
          "the flux-time modulation base is not pinned to neutral")
    check("FLUXTIME_A" not in cpp, "Fireflow.cpp still references FLUXTIME_A")


def test_bbd_pitch_flux_time_collections():
    """The three generator views keep saved ParamIds, Rack widgets, and the
    static Synth preview independently intentional. FLUXTIME_A/B (MULT) is
    retired (task 6, spec 2026-08-09 hw-control-reduction), and TIME
    (FLUXRATE_A/B, unchanged ParamId) is the only surviving delay-time
    widget. APPENDED_PANEL_PARAMS was empty from task 6 until PACE (spec
    2026-08-12 modulation-pace) became its first member; DEPTH_A/B, PULL,
    PAN_A/B and now ROOT_A/B + REV_MOD followed."""
    persistent = [c.enum for c in g.PARAMS]
    runtime = [c.enum for c in g.RUNTIME_PANEL_PARAMS]
    static = [c.enum for c in g.STATIC_PANEL_PARAMS]
    check([c.enum for c in g.APPENDED_PANEL_PARAMS]
          == ['PACE', 'DEPTH_A', 'DEPTH_B', 'PULL', 'PAN_A', 'PAN_B',
              'ROOT_A', 'ROOT_B', 'REV_MOD'],
          "APPENDED_PANEL_PARAMS changed")
    check("FLUXTIME_A" not in persistent and "FLUXTIME_B" not in persistent,
          "FLUXTIME must not survive as a saved ParamId")
    # PAN (spec 2026-08-30 pan) is appended after PULL, ahead of the mod
    # layer, AND it added a MOD_DECK_TARGETS row of its own -- so unlike
    # PULL's own arrival, this one moves both ends: PAN_A/B push DEPTH_A/B
    # and PULL two further from the tail, and PAN's own MODD_PAN_A/B (deck
    # loop runs before the fixed MOD_CENTER_TARGETS tail) grow
    # MOD_LAYER_PARAMS by two, so PAN_A/B sit exactly MOD_LAYER_PARAMS'
    # new length + 2 from the end -- PAN now holds the role PULL held
    # before it: the last appended pair directly ahead of the mod layer's
    # fixed-length tail.
    # ROOT_A/B + REV_MOD (spec 2026-10-18 root-and-wobl-knobs) took that
    # role from PAN: three ids appended after PAN_B with NO mod-layer row of
    # their own, so the 51-id mod layer is unchanged and everything ahead of
    # it moves three further from the end.
    check(persistent[-59:-57] == ['DEPTH_A', 'DEPTH_B'],
          "the appended FEED block moved out of its slot ahead of PULL")
    check(persistent[-57] == 'PULL',
          "PULL moved out of its slot ahead of PAN")
    check(persistent[-56:-54] == ['PAN_A', 'PAN_B'],
          "PAN moved out of its slot ahead of ROOT/WOBL")
    check(persistent[-54:-51] == ['ROOT_A', 'ROOT_B', 'REV_MOD'],
          "ROOT/WOBL moved out of its slot ahead of the mod layer")
    # MOD latch layer (spec 2026-08-22) is appended after PULL, PAN and
    # ROOT/WOBL, so it is now the persistent tail instead.
    check(persistent[-1] == 'MODD_TIDE',
          "the appended mod-layer block is not the persistent tail")
    check(all(e in runtime for e in ('STAGES_A', 'STAGES_B',
                                      'FLUXRATE_A', 'FLUXRATE_B')),
          "runtime table lacks PITCH or TIME widgets")
    check('STAGES_A' not in static and 'STAGES_B' not in static,
          "static preview contains the BBD-only PITCH widgets")
    check(all(e in static for e in ('ATTACK_A', 'ATTACK_B',
                                     'FLUXRATE_A', 'FLUXRATE_B')),
          "static Synth preview lacks ATK or TIME")
    check(g.PARAMS == g.PANEL_PARAMS + g.HIDDEN_PARAMS
                      + g.APPENDED_PANEL_PARAMS + g.MOD_LAYER_PARAMS,
          "persistent ParamId order no longer matches the declared partitions")
    check(not any(c.enum in runtime for c in g.HIDDEN_PARAMS),
          "menu-only DRIVE leaked into runtime widgets")
    check(persistent == PARAM_ORDER, "legacy ParamId order changed")

    header = g.header()
    for suffix in ('_A', '_B'):
        check(header.count(f"{{STAGES{suffix}, WK_SMKNOB,") == 1,
              f"generated header lacks runtime PITCH{suffix} row")
        check(header.count(f"{{FLUXRATE{suffix}, WK_KNOBI,") == 1,
              f"generated header lacks runtime TIME{suffix} row")
    check("FLUXTIME" not in header,
          "generated header still carries FLUXTIME")


def test_readme_matches_the_caption_table():
    """Every word the generator prints must be findable in the manual, and no
    retired word may still be presented as current."""
    here = os.path.dirname(os.path.abspath(__file__))
    with open(os.path.join(here, "..", "README.md"), encoding="utf-8") as f:
        readme = f.read()
    for _target, _driver, words in g.DYNAMIC_CAPTIONS:
        for word in set(words):
            check(word in readme, f"README never mentions the caption {word!r}")
    for word in ("BEND", "TIME", "SEND", "PUSH"):
        check(word in readme, f"README never mentions the caption {word!r}")
    # The STGS-to-BEND migration sentence names the retired `STGS` label on
    # purpose (test_bbd_pitch_and_tape_time_user_documentation requires it
    # verbatim) -- it explains STGS is gone, it does not present STGS as a
    # live caption, so it is excluded here the same way that test excludes it.
    migration = re.compile(r"the visible `STGS`\s+label is gone")
    unmigrated = migration.sub("", readme)
    for stale in ("`STGS`", "`MELO` / `SCAN`", "`SUB` / `LEN`"):
        check(stale not in unmigrated,
              f"README still presents the retired {stale}")


def test_source_and_detune_user_documentation():
    """The VCV README must explain the contextual SOURCE control and the
    independent constant detune spread users configure from the menu."""
    here = os.path.dirname(os.path.abspath(__file__))
    with open(os.path.join(here, "..", "README.md"), encoding="utf-8") as f:
        readme = f.read()
    for term in ("TIMB", "FRAME", "ORG", "6 ct"):
        check(term in readme, f"VCV README does not document {term}")
    check(
        re.search(
            r"Detune\b[^.\n]*\bindependent of SOURCE\b",
            readme,
            flags=re.IGNORECASE,
        ) is not None,
        "VCV README must state that Detune is independent of SOURCE",
    )


def test_bbd_pitch_and_tape_time_user_documentation():
    """The README must match the BBD/BEND faceplate contract and still
    explain the retired MULT knob's surviving modulation sink (task 6,
    spec 2026-08-09 hw-control-reduction)."""
    here = os.path.dirname(os.path.abspath(__file__))
    with open(os.path.join(here, "..", "README.md"), encoding="utf-8") as f:
        readme = f.read()
    check("BBD BEND" in readme, "README omits the BBD BEND faceplate slot")
    check("Freeze Attack" in readme, "README omits menu-only BBD Freeze Attack")
    check("MULT" in readme and "x0.25" in readme and "x4" in readme,
          "README omits the retired tape multiplier's surviving mod sink")
    migration = re.compile(r"the visible `STGS`\s+label is gone")
    check(migration.search(readme) is not None,
          "README omits the STGS-to-BEND migration explanation")
    check("STGS" not in migration.sub("", readme),
          "README still presents STGS outside the migration explanation")


def test_source_and_detune_documentation_has_no_legacy_surface_contract():
    """The old visible-DTUN and SOURCE-coupled-detune claims must not return."""
    here = os.path.dirname(os.path.abspath(__file__))
    with open(os.path.join(here, "..", "README.md"), encoding="utf-8") as f:
        readme = f.read()
    with open(os.path.join(here, "..", "..", "..", "docs", "roadmap.md"),
              encoding="utf-8") as f:
        roadmap = f.read()
    for legacy in (
            "SUB and DTUN give up their Synth jobs in the Sampler.",
            "Synth keeps both.",
    ):
        check(legacy not in readme, f"VCV README retains legacy claim: {legacy}")
    check(
        re.search(
            r"dialing in SUB ahead of time audibly detunes the\s+Synth that's still playing\.",
            readme,
        ) is None,
        "VCV README retains the legacy SUB-detunes-Synth claim",
    )
    for legacy, message in (
            (r"wie SUB\s+und DTUN es schon taten\.",
             "VCV README retains DTUN as a sampler-bound control"),
            (r"aus Konsistenz mit SUB und\s+DTUN:",
             "VCV README retains DTUN as a sampler control alias"),
    ):
        check(re.search(legacy, readme) is None, message)
    for legacy in (
            "(ATK DEC FILT RES SUB DTUN)",
            "Morphagene-style surface (DENS, SCAN, NEW, LEN/ORG)",
    ):
        check(legacy not in roadmap, f"roadmap retains legacy surface: {legacy}")


def test_param_runtime_tip_contract():
    """Faceplate captions may change, but Rack parameter names/tooltips may not."""
    got = [c.tip for c in g.PARAMS]
    check(got == PARAM_TIPS,
          "parameter runtime tip contract changed: "
          + repr([(c.enum, c.tip, want) for c, want in zip(g.PARAMS, PARAM_TIPS)
                  if c.tip != want]))
    ids = {c.enum: i for i, c in enumerate(g.PARAMS)}
    check(PARAM_TIPS[ids["LINK_A"]:ids["STAGES_B"] + 1]
          == ['LINK', 'LINK', 'BBD Bend', 'BBD Bend'],
          "BBD Bend runtime tips drifted")
    # ROOT_A/B + REV_MOD (spec 2026-10-18 root-and-wobl-knobs) were appended
    # after PAN with no mod-layer row, so everything ahead of the 51-id mod
    # layer sits three slots further from the end than it did.
    check(PARAM_TIPS[-59:-57] == ['MOTION lane base', 'MOTION lane base'],
          "the appended DPTH tip moved out of its slot ahead of PULL")
    check(PARAM_TIPS[-60] == 'PACE',
          "PACE must sit at the end of the legacy runtime tips (spec 2026-08-12 "
          "modulation-pace)")
    # PULL (task 6) sits directly ahead of PAN, one slot further from the end
    # than DPTH's pair.
    check(PARAM_TIPS[-57] == 'PULL',
          "PULL's tooltip moved out of its slot ahead of PAN")
    # PAN (spec 2026-08-30 pan) sat directly ahead of the mod layer's
    # fixed-length tail until ROOT/WOBL; MODBTN's distance from the end moved
    # when PAN added a MOD_DECK_TARGETS row, growing the mod layer by two.
    check(PARAM_TIPS[-56:-54] == ['Deck balance', 'Deck balance'],
          "PAN's tooltip moved out of its slot ahead of ROOT/WOBL")
    # ROOT/WOBL now sit directly ahead of the mod layer. MODBTN's distance
    # from the end did NOT move this time: none of the three has a depth.
    check(PARAM_TIPS[-54:-51] == ['ROOT', 'ROOT', 'Reverb wobble'],
          "ROOT/WOBL's tooltips moved out of their slot ahead of the mod layer")
    # MOD latch layer (spec 2026-08-22) is appended after ROOT/WOBL, so its
    # own tips (MODBTN's real tooltip, then 50 blank SMKNOB tips) are now the
    # trailing runtime tips.
    check(PARAM_TIPS[-51] == 'MOD layer latch',
          "MODBTN's tooltip is not the first mod-layer runtime tip")
    check(PARAM_TIPS[-1] == '',
          "the mod-layer block's tip is not the trailing runtime tip")
    for enum, caption, tip in (
            ("FLUX_A", "MIX", "FLUX"), ("FLUX_B", "MIX", "FLUX"),
            ("FLUXRATE_A", "TIME", "FLUX time"),
            ("FLUXRATE_B", "TIME", "FLUX time"),
            ("FLUXFB_A", "FB", "FFB"), ("FLUXFB_B", "FB", "FFB")):
        c = ctl(enum)
        check(c.label == caption and c.tip == tip,
              f"{enum}: caption/tip {c.label!r}/{c.tip!r}, "
              f"want {caption!r}/{tip!r}")


def test_link_stages_params():
    """LINK/STAGES are appended at the end of PARAMS, not templated into
    part_controls() -- appending keeps PART_STRIDE unchanged so SONG_A/B,
    every part-B id and every already-appended tail param keep their id.
    LINK took over the panel slot DRIVE, then DRAG, used to hold, renamed
    in place (spec 2026-07-28 flux-link) exactly as DRIVE -> DRAG was
    renamed in place the same day, and DUST -> DRIVE was renamed in place
    on 2026-07-27, which is itself where STAGES came from (DUST/ROT,
    spec 2026-07-27 flux-bbd-delay): the POSITIONS are what saved patches
    depend on, and they did not move. DRIVE itself became hidden patch state
    -- see test_source_and_hidden_detune_partition for that half. The literal
    PART_STRIDE number is pinned once, in test_enum_order -- this test only
    needs the live value to prove LINK/STAGES sit past both templated part
    blocks."""
    ids = {c.enum: i for i, c in enumerate(g.PARAMS)}
    for e in ("LINK_A", "LINK_B", "STAGES_A", "STAGES_B"):
        check(e in ids, f"{e} missing")
        check(ids[e] >= 2 * g.PART_STRIDE, f"{e} must be appended, not templated")
    # The rename must not have reordered them: COLOR_B then LINK_A, LINK_B,
    # STAGES_A, STAGES_B, then REC_A. A reorder here silently remaps every
    # saved patch's two FLUX voicing knobs onto each other.
    check(ids["LINK_A"] == ids["COLOR_B"] + 1, "LINK_A must follow COLOR_B")
    check(ids["STAGES_B"] + 1 == ids["REC_A"], "REC_A must follow STAGES_B")


def test_link_stages_kind():
    """LINK/STAGES must render as the small knob (GLYPH_R[SMKNOB] = 3.0 mm),
    not the big knob (4.2 mm) -- a SMKNOB->BIGKNOB typo still clears
    test_no_overlap's minimum spacing by 0.43 mm, so it would ship silently
    without a kind pin of its own. Read the generated header string, not
    g.PARAMS' in-memory `.kind`."""
    h = g.header()
    for enum in ("LINK_A", "LINK_B", "STAGES_A", "STAGES_B"):
        check(h.count(f"{{{enum}, WK_SMKNOB,") == 1,
              f"{enum} is not WK_SMKNOB in the generated header")


def test_rec_params():
    """REC is appended, not templated -- appending keeps PART_STRIDE unchanged
    so every saved .vcv keeps its param ids (the literal number is pinned once,
    in test_enum_order). Same guard shape as test_link_stages_params, and the
    kind is pinned the same way test_link_stages_kind pins LINK/STAGES: a LATCH
    that silently became an SMBTN would still clear test_no_overlap (identical
    radius), so the kind needs its own check."""
    ids = {c.enum: i for i, c in enumerate(g.PARAMS)}
    for e in ("REC_A", "REC_B"):
        check(e in ids, f"{e} missing")
        check(ids[e] >= 2 * g.PART_STRIDE, f"{e} must be appended, not templated")
    check(ids["REC_A"] > ids["STAGES_B"], "REC must append AFTER the existing tail")
    h = g.header()
    for e in ("REC_A", "REC_B"):
        check(h.count(f"{{{e}, WK_LATCH,") == 1,
              f"{e} is not WK_LATCH in the generated header")


def test_reverb_mix_params():
    """REV_MIX_A/B are appended (not templated) so PART_STRIDE stays unchanged
    (the literal number is pinned once, in test_enum_order), and they carry
    the 'SEND' label as the FX top row's 4th slot -- the shared centre
    REV_MIX is gone."""
    ids = {c.enum: i for i, c in enumerate(g.PARAMS)}
    check('REV_MIX' not in ids, "the shared centre REV_MIX must be removed")
    for e in ("REV_MIX_A", "REV_MIX_B"):
        check(e in ids, f"{e} missing")
        check(ids[e] >= 2 * g.PART_STRIDE, f"{e} must be appended, not templated")
        check(ctl(e).label == "SEND", f"{e} label must be 'SEND'")
    h = g.header()
    for e in ("REV_MIX_A", "REV_MIX_B"):
        check(h.count(f"{{{e}, WK_SMKNOB,") == 1,
              f"{e} is not WK_SMKNOB in the generated header")


def test_no_overlap():
    """No two glyphs may touch -- Rack widgets would steal each other's clicks."""
    all_c = g.RUNTIME_PANEL_PARAMS + g.INPUTS + g.OUTPUTS
    for i, a in enumerate(all_c):
        ra = g.GLYPH_R[a.kind]
        for b in all_c[i + 1:]:
            if {a.enum, b.enum} in ({'ATTACK_A', 'STAGES_A'},
                                    {'ATTACK_B', 'STAGES_B'}):
                continue
            rb = g.GLYPH_R[b.kind]
            d = math.hypot(a.x - b.x, a.y - b.y)
            check(d >= ra + rb - 0.001,
                  f"{a.enum} and {b.enum} overlap (d={d:.2f} < {ra + rb:.2f})")


def test_on_panel():
    """Every glyph stays 2 mm inside the plate."""
    for c in g.RUNTIME_PANEL_PARAMS + g.INPUTS + g.OUTPUTS + g.LIGHTS:
        check(2.0 <= c.x <= g.W - 2.0 and 2.0 <= c.y <= g.Hh - 2.0,
              f"{c.enum} off panel at ({c.x:.2f}, {c.y:.2f})")


def test_panel_size():
    check(approx(g.W, 213.36) and approx(g.Hh, 128.5), "panel is no longer 42HP")


def test_label_metadata_exists():
    """Every labelled control resolves to an absolute label placement."""
    for c in g.RUNTIME_PANEL_PARAMS + g.INPUTS + g.OUTPUTS:
        if not c.label:
            continue
        x, y, anchor, size, colour = g.label_of(c)
        check(anchor in ("middle", "start", "end"),
              f"{c.enum}: bad anchor {anchor!r}")
        check(size > 0, f"{c.enum}: label size {size}")
        check(colour.startswith("#"), f"{c.enum}: label colour {colour!r}")


def test_label_defaults_match_todays_layout():
    """The default rule must reproduce the pre-redesign placement exactly."""
    for c in g.RUNTIME_PANEL_PARAMS + g.INPUTS + g.OUTPUTS:
        if not c.label or c.lbl is not None:
            continue
        x, y, anchor, size, colour = g.label_of(c)
        check(approx(x, c.x), f"{c.enum}: default label x {x} != {c.x}")
        check(anchor == "middle", f"{c.enum}: default anchor {anchor!r}")
        check(colour == g.INK, f"{c.enum}: default colour {colour!r}")


def test_header_carries_label_columns():
    """The C++ table must ship the label placement, not recompute it."""
    h = g.header()
    check("XY lbl; unsigned char anchor; float lblSize; unsigned lblRgb;" in h,
          "PanelCtl has no label placement columns")
    check(h.count("{RATE_A, WK_BIGKNOB,") == 1, "kParamCtls lost RATE_A")


# --- 2026-07-18 redesign: target coordinates, read off layout-b-v7.html -------
ORBIT_A = {           # enum -> (knob x, knob y, label x, label y, anchor)
    'RATE_A':    (39.500,  9.000, 39.500,  3.000, 'middle'),
    'DENSITY_A': (55.891, 14.966, 59.876, 10.216, 'start'),
    'SMOOTH_A':  (64.613, 30.072, 70.718, 29.695, 'start'),
    'SHAPE_A':   (61.584, 47.250, 66.607, 52.350, 'start'),
    'MOD_A':     (48.222, 58.462, 50.205, 66.112, 'middle'),
    'RANGE_A':   (30.778, 58.462, 28.795, 66.112, 'middle'),
    'MELODY_A':  (17.416, 47.250, 12.393, 52.350, 'end'),
    'TUNE_A':    (14.387, 30.072,  8.282, 29.695, 'end'),
    'COLOR_A':   (23.109, 14.966, 19.124, 10.216, 'end'),
}


def test_layout_constants():
    check(approx(g.RING_CX_A, 39.5), f"RING_CX_A {g.RING_CX_A}, want 39.5")
    check(approx(g.RING_CY, 34.5), f"RING_CY {g.RING_CY}, want 34.5")
    check(approx(g.KNOB_R, 25.5), f"KNOB_R {g.KNOB_R}, want 25.5")
    # Fourth column 2026-08-19: DPTH, with a free slot below it (the EDGE
    # knob, removed 2026-08-20). It breaks the 10.5 mm pitch of the first
    # three and has to -- FLUXRATE_A sits at 44.25 and a SMKNOB pair needs
    # 6.0 mm, so a column on pitch (40.75) fails by 2.5.
    check(g.VOICE_X == [9.25, 19.75, 30.25, 37.25], f"VOICE_X {g.VOICE_X}")
    check(g.FX_TOP == [44.25, 54.75, 65.25, 75.75], f"FX_TOP {g.FX_TOP}")
    check(g.FX_BOT == g.FX_TOP, f"FX rows disagree: {g.FX_TOP} / {g.FX_BOT}")


def test_quiet_technical_tokens():
    want = {
        "GROUP_STROKE": 0.30,
        "GROUP_FILL_OPACITY": 0.45,
        "SECTOR_R_IN": 20.50,
        "SECTOR_R_OUT": 31.00,
        "SECTOR_OPACITY": 0.045,
        "PLAY_FIELD_OPACITY": 0.25,
    }
    for name, expected in want.items():
        actual = getattr(g, name, None)
        check(actual is not None, f"{name} is missing")
        if actual is not None:
            check(approx(actual, expected), f"{name} {actual}, want {expected}")

    box = g.group_box(4.0, 72.4, 31.5, 24.5, "VOICE")
    check(f'fill="{g.PAPER_DEEP}" fill-opacity="0.45"' in box,
          "group box must use PAPER_DEEP at fill-opacity 0.45")
    check(f'stroke="{g.LINE}" stroke-width="0.30"' in box,
          "group box must use LINE at stroke-width 0.30")
    wedge = g.wedge_svg(g.RING_CX_A, -16.0, 96.0, g.GREEN, False)
    check('A 31.000 31.000' in wedge and 'A 20.500 20.500' in wedge,
          "sector wedge must use the 31.00 / 20.50 mm annulus")
    check('opacity="0.045"' in wedge,
          "sector wedge must use opacity 0.045")


def test_orbit_positions():
    for enum, (kx, ky, lx, ly, anchor) in ORBIT_A.items():
        c = ctl(enum)
        check(approx(c.x, kx) and approx(c.y, ky),
              f"{enum} knob at ({c.x:.2f}, {c.y:.2f}), want ({kx}, {ky})")
        ax, ay, aanchor, size, colour = g.label_of(c)
        check(approx(ax, lx) and approx(ay, ly),
              f"{enum} label at ({ax:.2f}, {ay:.2f}), want ({lx}, {ly})")
        check(aanchor == anchor, f"{enum} anchor {aanchor!r}, want {anchor!r}")
        check(approx(size, 1.9), f"{enum} label size {size}, want 1.9")


def test_orbit_mirrors():
    """Part B is part A mirrored -- including the flipped label anchors."""
    flip = {'start': 'end', 'end': 'start', 'middle': 'middle'}
    for enum, (kx, ky, lx, ly, anchor) in ORBIT_A.items():
        b = ctl(enum[:-2] + '_B')
        check(approx(b.x, g.W - kx) and approx(b.y, ky),
              f"{b.enum} knob at ({b.x:.2f}, {b.y:.2f}), want ({g.W - kx:.2f}, {ky})")
        ax, ay, aanchor, _, _ = g.label_of(b)
        check(approx(ax, g.W - lx) and approx(ay, ly),
              f"{b.enum} label at ({ax:.2f}, {ay:.2f}), want ({g.W - lx:.2f}, {ly})")
        check(aanchor == flip[anchor],
              f"{b.enum} anchor {aanchor!r}, want {flip[anchor]!r}")


def test_no_label_between_knob_and_ring():
    """The point of radial labels: no caption falls inside the LED ring's reach."""
    for suffix, cx in (('_A', g.RING_CX_A), ('_B', g.W - g.RING_CX_A)):
        for base in ORBIT_A:
            c = ctl(base[:-2] + suffix)
            lx, ly, _, _, _ = g.label_of(c)
            d = math.hypot(lx - cx, ly - g.RING_CY)
            check(d > g.KNOB_R + 4.2,
                  f"{c.enum} label sits inside the orbit (d={d:.2f})")


def test_sector_captions():
    want = [(70.00, 8.20, 'MOTION'), (70.00, 67.00, 'TIMBRE'),
            (9.00, 8.20, 'PITCH'),
            (g.W - 70.00, 8.20, 'MOTION'), (g.W - 70.00, 67.00, 'TIMBRE'),
            (g.W - 9.00, 8.20, 'PITCH')]
    got = [(x, y, t) for (x, y, sz, sp, col, an, t) in g.TEXTS
           if t in ('MOTION', 'TIMBRE', 'PITCH')]
    check(len(got) == 6, f"{len(got)} sector captions, want 6")
    for wx, wy, wt in want:
        check(any(approx(x, wx) and approx(y, wy) and t == wt for x, y, t in got),
              f"sector caption {wt} missing at ({wx:.2f}, {wy})")


FX_FIELDS_A = {
    "FLUX_TOP":    (39.0, 73.6, 31.0, 10.0, "#dfe5dc"),
    "ROOM":        (70.5, 73.6, 10.5, 10.0, "#e8e0d4"),
    "FLUX_BOTTOM": (39.0, 84.4, 21.0, 11.3, "#dfe5dc"),
    "GRIT":        (60.5, 84.4, 20.5, 11.3, "#e6ddd1"),
}


def test_fx_fields_are_exact_mirrors():
    check(len(g.FX_FIELDS) == 8, f"{len(g.FX_FIELDS)} FX fields, want 8")
    for name, (x, y, w, h, fill) in FX_FIELDS_A.items():
        a = next((f for f in g.FX_FIELDS if not f[0] and f[1] == name), None)
        b = next((f for f in g.FX_FIELDS if f[0] and f[1] == name), None)
        check(a is not None and b is not None, f"{name}: missing A or B field")
        if a is None or b is None:
            continue
        _, _, ax, ay, aw, ah, af = a
        _, _, bx, by, bw, bh, bf = b
        check(all(approx(v, want) for v, want in
                  zip((ax, ay, aw, ah), (x, y, w, h))),
              f"{name} A geometry {a[2:6]}")
        check(approx(bx, g.W - x - w) and approx(by, y)
              and approx(bw, w) and approx(bh, h),
              f"{name} B is not mirrored: {b[2:6]}")
        check(af == fill and bf == fill, f"{name} fill {af}/{bf}, want {fill}")


def test_fx_fields_render_in_explicit_layer():
    s = g.svg()
    group_svgs = [g.group_box(x, y, w, h, name)
                  for (x, y, w, h, name, _colour) in g.GROUPS]
    field_svgs = [g.fx_field_svg(field) for field in g.FX_FIELDS]
    well_svgs = [
        (f'<rect x="{g.mm(bx + 1.4)}" y="{g.mm(g.JACK_BOX_Y + 1.6)}" '
         f'width="{g.mm(g.JACK_BOX_W - 2.8)}" '
         f'height="{g.mm(g.JACK_BOX_H - 3.2)}" rx="1.2" fill="{g.WELL}"/>')
        for (bx, _lg, _col, well, _items) in g.JACK_GROUPS if well
    ]
    control_svgs = [
        g.knob_svg(c) for c in g.STATIC_PANEL_PARAMS
        if c.kind in (g.BIGKNOB, g.KNOBC, g.SMKNOB, g.KNOBI)
    ]

    last_group_end = max(s.index(box) + len(box) for box in group_svgs)
    first_well_or_control = min(
        s.index(item) for item in well_svgs + control_svgs)
    field_spans = []
    for field, rendered in zip(g.FX_FIELDS, field_svgs):
        check(s.count(rendered) == 1,
              f"{field[1]} {'B' if field[0] else 'A'} field must render once")
        if rendered in s:
            start = s.index(rendered)
            field_spans.append((start, start + len(rendered)))

    check(len(field_spans) == len(g.FX_FIELDS),
          f"{len(field_spans)} rendered FX fields, want {len(g.FX_FIELDS)}")
    if field_spans:
        check(last_group_end < min(start for start, _end in field_spans),
              "FX fields must render after every group box")
        check(max(end for _start, end in field_spans) < first_well_or_control,
              "FX fields must render before wells and controls")


def test_play_mode_fields_are_exact_mirrors():
    fields = getattr(g, "PLAY_FIELDS", [])
    check(len(fields) == 2, f"{len(fields)} PLAY fields, want 2")
    if len(fields) != 2:
        return

    a = next((field for field in fields if not field[0]), None)
    b = next((field for field in fields if field[0]), None)
    check(a is not None and b is not None, "PLAY fields must contain A and B")
    if a is None or b is None:
        return

    _, ax, ay, aw, ah = a
    _, bx, by, bw, bh = b
    check(all(approx(v, want) for v, want in
              zip((ax, ay, aw, ah), (5.0, 99.6, 29.0, 10.6))),
          f"PLAY A field {a[1:]}")
    check(approx(bx, g.W - ax - aw) and approx(by, ay)
          and approx(bw, aw) and approx(bh, ah),
          f"PLAY B is not mirrored: {b[1:]}")

    render = getattr(g, "play_field_svg", None)
    check(callable(render), "play_field_svg is missing")
    if not callable(render):
        return
    s = g.svg()
    rendered = [render(field) for field in fields]
    for field, field_svg in zip(fields, rendered):
        check(s.count(field_svg) == 1,
              f"PLAY {'B' if field[0] else 'A'} field must render once")
        check(f'fill="{g.PAPER_DEEP}"' in field_svg
              and 'rx="1.0"' in field_svg
              and 'fill-opacity="0.25"' in field_svg,
              f"PLAY field style is wrong: {field_svg}")

    fx_end = max(s.index(g.fx_field_svg(field)) + len(g.fx_field_svg(field))
                 for field in g.FX_FIELDS)
    play_spans = [(s.index(field_svg), s.index(field_svg) + len(field_svg))
                  for field_svg in rendered if field_svg in s]
    first_control = min(
        s.index(g.knob_svg(c)) for c in g.STATIC_PANEL_PARAMS
        if c.kind in (g.BIGKNOB, g.KNOBC, g.SMKNOB, g.KNOBI)
    )
    if len(play_spans) == len(fields):
        check(fx_end < min(start for start, _end in play_spans),
              "PLAY fields must render after every FX field")
        check(max(end for _start, end in play_spans) < first_control,
              "PLAY fields must render before controls")


def test_no_knob_wears_a_printed_collar():
    """The accent collar moved from the plate onto the knob widget (2026-08-30):
    FfKnob draws it, so the orbit and MORPH lose their printed one too, or the
    panel would carry two collars per knob. Nothing prints at c.r + 0.85 now."""
    s = g.svg()
    for c in g.RUNTIME_PANEL_PARAMS:
        needle = f'cx="{g.mm(c.x)}" cy="{g.mm(c.y)}" r="{g.mm(c.r + 0.85)}"'
        check(needle not in s, f"{c.enum} still draws a printed collar")
    morph = ctl('MORPH')
    check(f'A {g.mm(morph.r + 0.85)} {g.mm(morph.r + 0.85)}' not in s,
          "MORPH still draws its printed two-tone collar arcs")


def test_both_panels_use_the_house_port():
    """The stock PJ301MPort's chrome ring was the last piece of Rack's own
    component library left on either plate, and it fell out of the picture
    once the knobs stopped being stock (2026-08-30). FfPort replaces it at
    the same footprint, so cable ends land where they always did."""
    here = os.path.dirname(os.path.abspath(__file__))
    cpp = host_source()
    check("PJ301MPort" not in cpp, "a stock PJ301MPort is still built")
    for needle, label in (("createInputCentered<FfPort>", "inputs"),
                          ("createOutputCentered<FfPort>", "outputs")):
        # one call site per panel, and both panels must agree
        check(cpp.count(needle) == 2,
              f"{label} must be built as FfPort on both panels "
              f"(found {cpp.count(needle)} of 2)")


def test_both_panels_use_the_house_pad():
    """The last stock components on either plate were the buttons: a round
    VCVLatch sitting on an 8 mm printed square. FfPad covers its own bed and
    joins the knob/jack family (2026-08-30)."""
    here = os.path.dirname(os.path.abspath(__file__))
    cpp = host_source()
    for stock in ("VCVLatch", "VCVButton"):
        check(stock not in cpp, f"a stock {stock} is still built")
    check(re.search(r"struct\s+EngineCycleLatch\s*:\s*FfPadLatch", cpp),
          "EngineCycleLatch no longer rides on the house pad")
    # REC is slot-visible on both panels; the mixin must wrap the house pad
    check(cpp.count("SlotVisible<FfPadLatch>") == 2,
          f"REC must be a slot-visible house pad on both panels "
          f"(found {cpp.count('SlotVisible<FfPadLatch>')} of 2)")


def test_both_panels_use_the_house_light():
    """The LEDs were the last stock parts: a saturated Rack yellow over a
    plate that had already printed the right tint underneath. FfLight keeps
    Rack's own ModuleLightWidget shape and only takes its colours from
    kLightAccent (2026-08-30). REC stays red -- record-is-red is a device
    convention, not Rack's, and that LED reports real writing."""
    here = os.path.dirname(os.path.abspath(__file__))
    cpp = host_source()
    for stock in ("YellowLight", "RedLight", "MediumLight", "SmallLight"):
        check(stock not in cpp, f"a stock {stock} is still built")
    check(cpp.count("SamplerOnly<FfLight>") == 2,
          f"REC must be a sampler-only house light on both panels "
          f"(found {cpp.count('SamplerOnly<FfLight>')} of 2)")

    src = open(os.path.join(here, "..", "src", "generated_panel.hpp"),
               encoding="utf-8").read()
    m = re.search(r"static const FfAccent kLightAccent\[\] = \{(.*?)\n\};",
                  src, re.S)
    check(m is not None, "kLightAccent table missing from generated_panel.hpp")
    if m:
        rows = re.findall(r"\{\s*(0x[0-9A-F]+)\s*,\s*(0x[0-9A-F]+)\s*\}", m.group(1))
        check(len(rows) == len(g.LIGHTS),
              f"kLightAccent has {len(rows)} rows, want {len(g.LIGHTS)}")
        for c, (a, b) in zip(g.LIGHTS, rows):
            want = g.rgb(g.LED_REC if c.enum in ("REC_A_L", "REC_B_L")
                         else g.side_accent(c.x))
            check(a == want and b == want,
                  f"{c.enum} light accent {a}/{b} is not {want}")
    check("kLightAccent desynced" in src, "kLightAccent has no length static_assert")
    # the amber LED housing was chosen to sit under a yellow Rack light; with
    # the light no longer yellow it has to go neutral or it tints every LED
    check("#1a1206" not in g.svg(), "the amber LED housing is still printed")


def test_knob_accent_table():
    """FfKnob's collar and pointer colour arrives as data, not as a literal:
    kParamAccent is parallel to kParamCtls and carries two colours per row.
    They differ on exactly one control -- MORPH, the bridge knob, which has
    worn both side colours since the 2026-07-18 faceplate."""
    src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)),
                            "..", "src", "generated_panel.hpp"),
               encoding="utf-8").read()
    m = re.search(r"static const FfAccent kParamAccent\[\] = \{(.*?)\n\};",
                  src, re.S)
    check(m is not None, "kParamAccent table missing from generated_panel.hpp")
    if m:
        rows = re.findall(r"\{\s*(0x[0-9A-F]+)\s*,\s*(0x[0-9A-F]+)\s*\}", m.group(1))
        check(len(rows) == len(g.RUNTIME_PANEL_PARAMS),
              f"kParamAccent has {len(rows)} rows, "
              f"want {len(g.RUNTIME_PANEL_PARAMS)}")
        two_tone = []
        for c, (a, b) in zip(g.RUNTIME_PANEL_PARAMS, rows):
            if c.enum == 'MORPH':
                check(a == g.rgb(g.GREEN) and b == g.rgb(g.COPPER),
                      f"MORPH accent {a}/{b} is not GREEN/COPPER")
            else:
                want = g.rgb(g.side_accent(c.x))
                check(a == want and b == want,
                      f"{c.enum} accent {a}/{b} is not its side accent {want}")
            if a != b:
                two_tone.append(c.enum)
        check(two_tone == ['MORPH'],
              f"two-tone collars on {two_tone}, want MORPH alone")
    check("kParamAccent desynced" in src, "kParamAccent has no length static_assert")


LOWER_A = {   # enum -> (x, y)   part A; part B is W - x
    'ATTACK_A': (9.25, 77.30), 'STAGES_A': (9.25, 77.30),
    'FILT_A': (19.75, 77.30), 'SUB_A': (30.25, 77.30),
    'DECAY_A': (9.25, 89.40), 'RES_A': (19.75, 89.40), 'SOURCE_A': (30.25, 89.40),
    'FLUXRATE_A': (44.25, 77.30), 'FLUX_A': (54.75, 77.30),
    'FLUXFB_A': (65.25, 77.30), 'REV_MIX_A': (75.75, 77.30),
    'LINK_A': (44.25, 89.40),
    'GRIT_A': (65.25, 89.40), 'COMP_A': (75.75, 89.40),
    'ENGINE_A': (10.00, 103.60),
    'STEPS_A': (37.00, 103.60),
    'SONG_A': (67.00, 103.60),
}


def test_lower_half_positions():
    for enum, (x, y) in LOWER_A.items():
        c = ctl(enum)
        check(approx(c.x, x) and approx(c.y, y),
              f"{enum} at ({c.x:.2f}, {c.y:.2f}), want ({x}, {y})")
        b = ctl(enum[:-2] + '_B')
        check(approx(b.x, g.W - x) and approx(b.y, y),
              f"{b.enum} at ({b.x:.2f}, {b.y:.2f}), want ({g.W - x:.2f}, {y})")

    for suffix in ('_A', '_B'):
        attack, pitch = ctl('ATTACK' + suffix), ctl('STAGES' + suffix)
        check((attack.x, attack.y) == (pitch.x, pitch.y),
              f"{suffix}: ATK/PITCH do not share coordinates")


def test_static_synth_preview_excludes_bbd_pitch():
    """The generated SVG must remain the Synth-only preview when runtime
    PITCH overlays ATK in Rack."""
    svg = g.svg()
    check('>STGS</text>' not in svg, "static SVG still exposes STGS")
    check(svg.count('>ATK</text>') == 2,
          "static preview must show two ATK captions")
    check(svg.count('font-size="1.9">TIME</text>') == 2,
          "static preview must show two TIME captions")
    check('font-size="1.9">BEND</text>' not in svg,
          "static preview must not overlay BEND on ATK")


def test_rec_off_sampler_leaves_no_static_artifacts():
    """The removed-REC-pad defect (spec 2026-08-03 rec-artifacts): hiding the
    runtime REC widget at runtime does not erase what the SVG painted
    underneath it. The static preview must never paint the REC pad's white
    key bed or the REC LED's dark housing -- those are exactly what a player
    sees left behind on any non-Sampler deck -- nor print the REC caption.
    Modeled on test_static_synth_preview_excludes_bbd_pitch, which pins the
    same "runtime-only control must not leak into the static plate" shape for
    STAGES/PITCH."""
    svg = g.svg()
    check('>REC<' not in svg, "static SVG still prints the REC caption")

    pad_r = g.GLYPH_R[g.LATCH]
    for x in (g.REC_X, g.W - g.REC_X):
        bed = (f'<rect x="{g.mm(x - pad_r)}" y="{g.mm(g.PLAY_Y - pad_r)}" '
               f'width="{g.mm(2 * pad_r)}" height="{g.mm(2 * pad_r)}" '
               f'rx="1.0" fill="{g.WHITE}"/>')
        check(bed not in svg, f"REC pad key bed still painted at x={x:.3f}")

    led_r = g.GLYPH_R[g.LIGHT]
    for x in (g.REC_LED_X, g.W - g.REC_LED_X):
        housing = (f'<circle cx="{g.mm(x)}" cy="{g.mm(g.PLAY_Y)}" '
                   f'r="{g.mm(led_r)}" fill="#1a1206" stroke="#3a2c12" '
                   f'stroke-width="0.25"/>')
        check(housing not in svg, f"REC LED housing still painted at x={x:.3f}")


def test_static_lights_excludes_rec_but_lights_keeps_all_four():
    """LIGHTS (all four, in the frozen order) still drives kLightCtls in the
    generated header -- the C++ centres its LED rings on kLightCtls[0..1], so
    the gate lights must keep indices 0 and 1 (see the comment above LIGHTS).
    STATIC_LIGHTS is a second, SVG-only view that drops the two REC entries,
    the same relationship STATIC_PANEL_PARAMS already has to
    RUNTIME_PANEL_PARAMS for STAGES_A/B."""
    check([c.enum for c in g.LIGHTS] == LIGHT_ORDER,
          "LIGHTS must keep all four entries in the frozen order")
    static_lights = getattr(g, "STATIC_LIGHTS", None)
    check(static_lights is not None, "gen_panel has no STATIC_LIGHTS list")
    if static_lights is None:
        return
    check([c.enum for c in static_lights] == ['GATE_A_L', 'GATE_B_L'],
          "STATIC_LIGHTS must contain only the two gate lights, in order")

    h = g.header()
    check("static const PanelCtl kLightCtls[] = {" in h,
          "generated header lost kLightCtls")
    body = h.split("static const PanelCtl kLightCtls[] = {", 1)[1]
    body = body.split("};", 1)[0]
    row_ids = [row.strip().lstrip("{").split(",", 1)[0]
               for row in body.strip().splitlines() if row.strip()]
    check(row_ids == LIGHT_ORDER,
          f"kLightCtls row order is {row_ids}, want {LIGHT_ORDER}")


def test_hw_only_lights_are_in_the_enum_but_not_in_the_table():
    """The two widgets share one Fireflow module class, so LightId must
    carry every lamp on either panel. The TABLES must not: kLightCtls is
    what FireflowWidget loops to create widgets, so anything appended there
    would be drawn on the large panel at hardware coordinates. Same split
    the eight HW-only CV jacks already use (emit_enum INPUTS +
    HW_MOD_INPUTS, emit_table kInputCtls INPUTS)."""
    extra = getattr(g, "HW_ONLY_LIGHTS", None)
    check(extra is not None, "gen_panel has no HW_ONLY_LIGHTS list")
    if extra is None:
        return
    check(len(g.LIGHTS) + len(extra) == 17,
          f"expected 17 lights in the enum, got {len(g.LIGHTS)} + {len(extra)}")
    names = {c.enum for c in g.LIGHTS}
    for c in extra:
        check(c.enum not in names, f"{c.enum} is in both lists")
    check("CAP_A_L" not in {c.enum for c in extra},
          "CAP_A_L is back: the capture sequencer was deleted 2026-07-14")


def test_light_ids_do_not_collide_with_param_ids():
    """LightId and ParamId are separate enums that both start at 0, and the
    C++ indexes lights[] and params[] with them. A comment in Fireflow.cpp
    (REC_A_L == 2 == DENSITY_A) has been the only thing standing between
    that and a silent mix-up. Assert the shapes instead: every light id must
    be reachable in lights[], and NUM_LIGHTS must cover the whole list."""
    all_lights = list(g.LIGHTS) + list(g.HW_ONLY_LIGHTS)
    check(len(all_lights) == len(set(c.enum for c in all_lights)),
          "duplicate light enum name")
    param_names = {c.enum for c in g.RUNTIME_PANEL_PARAMS}
    for c in all_lights:
        check(c.enum not in param_names,
              f"{c.enum} is both a light and a parameter name")


def test_song_control_contract():
    """SONG swallowed FORM and the NEW pad (spec 2026-08-09
    hw-control-reduction task 3): the frozen final slot exposes one integer
    knob that walks a 14-rung ladder through (Principle, SongMode) and
    re-rolls the phrase on every rung change. The ladder's own ORDER is
    taste, pinned by test_song_ladder.cpp's structural checks, not here --
    this only pins the mechanism: composed labels, forwarded set_form/
    set_song, and that FORM no longer has its own switch."""
    for suffix in ("_A", "_B"):
        song = ctl("SONG" + suffix)
        check(song.kind == g.KNOBI,
              f"{song.enum} kind is {song.kind}, want snapped integer knob")
        check(song.label == "SONG" and song.tip == "SONG",
              f"{song.enum} caption/tip is {song.label!r}/{song.tip!r}, want SONG")

    here = os.path.dirname(os.path.abspath(__file__))
    cpp = host_source()
    check('configSwitch(c.id, 0.f, 4.f, init, "Form",' not in cpp,
          "FORM must no longer be its own Rack switch")
    song_words = """
static const char* kFormWords[] = {
    "TWO MOTIFS", "ONE + VAR", "HIERARCHICAL",
    "CALL / RESPONSE", "OSTINATO"};
static const char* kSongWords[] = {
    "AAAB", "ABAB", "ABBB", "BUILD",
    "ROTATE", "MIRROR", "OFF"};"""
    check(compact_cpp(song_words) in compact_cpp(cpp),
          "SONG's composed labels must keep the five Form and seven Song words")
    compose_loop = """
for (int i = 0; i < spky::kSongLadderCount; ++i) {
    const spky::SongRung& r = spky::song_ladder_at(i);
    rungs.push_back(std::string(kFormWords[r.form]) +
                    " / " + kSongWords[r.song]);
}"""
    check(compact_cpp(compose_loop) in compact_cpp(cpp),
          "SONG labels must be composed from the ladder table itself, "
          "not written out by hand beside it")
    song_switch = """
configSwitch(c.id, rangeOf(c.id).lo, rangeOf(c.id).hi,
             init, "Song", rungs);"""
    check(compact_cpp(song_switch) in compact_cpp(cpp),
          "SONG must be a snapped Rack switch spanning the whole ladder")
    check("inst.set_form(p, r.form);" in cpp,
          "Rack SONG parameter is not forwarded to Instrument::set_form")
    check("inst.set_song(p, r.song);" in cpp,
          "Rack SONG parameter is not forwarded to Instrument::set_song")


def test_song_user_documentation():
    """The host README describes the SONG ladder that replaced the
    independent FORM/SONG/NEW controls."""
    here = os.path.dirname(os.path.abspath(__file__))
    with open(os.path.join(here, "..", "README.md"), encoding="utf-8") as f:
        readme = f.read()
    for term in ("TWO MOTIFS", "ONE + VAR", "HIERARCHICAL",
                 "CALL / RESPONSE", "OSTINATO", "AAAB", "ABAB", "ABBB",
                 "BUILD", "ROTATE", "MIRROR", "OFF"):
        check(term in readme, f"VCV README does not document {term}")
    check("STEP · SONG" in readme,
          "VCV README does not document the PLAY-row order")
    check(re.search(r"\bTRIG\b[^.\n]*(?:button|control|pad)", readme,
                    flags=re.IGNORECASE) is None,
          "VCV README still presents TRIG as an available control")
    check("## FORM, SONG, and NEW" not in readme,
          "VCV README still titles a section after the retired FORM/NEW controls")
    check("NEW always queues a fresh A/B pair" not in readme,
          "VCV README still describes NEW as its own gesture")


def test_song_knob_swallows_form_and_new():
    """FORM and the NEW pad are gone; SONG walks the curated ladder and
    re-rolls the phrase on every rung change."""
    import gen_panel as gp
    names = {c.enum for c in gp.PARAMS}
    for dead in ("FORM_A", "FORM_B", "NEWPHRASE_A", "NEWPHRASE_B"):
        check(dead not in names, f"{dead} still exists")
    here = os.path.dirname(os.path.abspath(__file__))
    cpp = host_source()
    check("song_ladder.h" in cpp, "the host does not include the ladder")
    # Debouncing itself lives in song_rung_state.hpp (spky::hyst_step under
    # the hood, dependency-free, unit-tested by test_song_rung_state.cpp) --
    # the review fix that also stops a RESTORED rung from firing a re-roll.
    check("song_rung_state.hpp" in cpp,
          "the host does not include the rung tracker")
    check("songRung[p].tick(" in cpp, "the host does not debounce the SONG pot")
    check("inst.new_phrase(p)" in cpp, "the host never re-rolls")
    check("FORM_A" not in cpp, "Fireflow.cpp still references FORM_A")


def test_steps_left_the_fx_row():
    """STPS is a sequencer parameter -- it belongs in PLAY, not in FX."""
    s = ctl('STEPS_A')
    check(approx(s.y, 103.60), f"STEPS_A at y {s.y:.2f}, want 103.60 (PLAY row)")


def test_part_group_boxes():
    want = [(4.0, 72.4, 31.5, 24.5, 'VOICE'), (38.0, 72.4, 44.0, 24.5, 'FX'),
            (4.0, 98.6, 78.0, 12.6, 'PLAY')]
    for (x, y, w, h, name) in want:
        check(any(approx(gx, x) and approx(gy, y) and approx(gw, w)
                  and approx(gh, h) and gn == name
                  for (gx, gy, gw, gh, gn, _c) in g.GROUPS),
              f"part-A group {name} missing at ({x}, {y}, {w}, {h})")
        bx = g.W - x - w
        check(any(approx(gx, bx) and approx(gy, y) and gn == name
                  for (gx, gy, gw, gh, gn, _c) in g.GROUPS),
              f"part-B group {name} missing at x {bx:.2f}")


def test_group_legend_geometry():
    """Legend chip rides the top border, text sits 5 mm in from the left."""
    s = g.svg()
    for (x, y, w, h, name, colour) in g.GROUPS:
        cw = 1.35 * len(name) + 2.5
        chip = (f'<rect x="{g.mm(x + 5.0 - cw / 2)}" y="{g.mm(y - 1.3)}" '
                f'width="{g.mm(cw)}" height="2.6" fill="{g.PAPER}"/>')
        check(chip in s, f"legend chip for {name} missing/misplaced")
        check(any(approx(tx, x + 5.0) and approx(ty, y + 0.75) and t == name
                  for (tx, ty, sz, sp, col, an, t) in g.TEXTS),
              f"legend text for {name} missing at ({x + 5.0:.2f}, {y + 0.75:.2f})")


def test_pad_backplates_are_gone():
    check('width="72.4" height="11.9"' not in g.svg(),
          "the old pad backplate is still drawn")


CENTER = {   # enum -> (x offset from CX, y)
    'MORPH': (-7.0, 21.5), 'TIDE': (11.0, 21.5),
    'TEMPO': (9.0, 42.0),
    'COUPLE': (-9.0, 54.0), 'SHUFFLE': (9.0, 54.0),
    'SCALE': (-10.5, 68.0), 'CHOKE': (0.0, 68.0), 'DRIFT': (10.5, 68.0),
    # SETTLE retired (task 8, spec 2026-08-09 hw-control-reduction): the
    # pad's job moved to DRIFT's own left stop. SPOT and MASTER_DRIVE
    # retired (task 9): the whole ROW_DUO2 row (78.0) was empty -- no
    # regrouping. PULL took its centre slot; ROOT_A/ROOT_B (spec 2026-10-18
    # root-and-wobl-knobs) take its two outer slots, each under the DUO
    # control it belongs with: ROOT_A under SCALE, ROOT_B under DRIFT.
    'ROOT_A': (-10.5, 78.0), 'PULL': (0.0, 78.0), 'ROOT_B': (10.5, 78.0),
    'REV_SIZE': (-10.5, 94.0), 'REV_TONE': (0.0, 94.0),
    # REV_SMEAR and REV_MOD retired (task 9). REV_MOD came back as WOBL
    # (spec 2026-10-18 root-and-wobl-knobs) in its own freed R-column slot
    # (10.5, 104.5); SMEAR's (10.5, 94.0) stays empty -- no regrouping.
    'REV_DECAY': (-10.5, 104.5), 'REV_DIFF': (0.0, 104.5),
    'REV_MOD': (10.5, 104.5),
}


def test_center_positions():
    for enum, (dx, y) in CENTER.items():
        try:
            c = ctl(enum)
        except KeyError:
            check(False, f"{enum} missing from center controls")
            continue
        want_x = g.CX + dx
        check(approx(c.x, want_x) and approx(c.y, y),
              f"{enum} at ({c.x:.2f}, {c.y:.2f}), want ({want_x:.2f}, {y})")


def test_root_tooltip_names_the_note():
    """ROOT is a 12-detent KNOBI (spec 2026-10-18 root-and-wobl-knobs §6).
    configControls() gives an unknown KNOBI the generic "Steps" label, so
    ROOT needs its own branch: a configSwitch named "Root" over the twelve
    note names, C at the left stop, B at the right, sharps, English -- and
    the snapshot default, like every other control."""
    cpp = open(os.path.join(os.path.dirname(os.path.abspath(__file__)),
                            "..", "src", "Fireflow.cpp"), encoding="utf-8").read()
    head = "c.id == ROOT_A || c.id == ROOT_B"
    check(cpp.count(head) == 1,
          f"Fireflow.cpp: expected exactly one ROOT branch, found {cpp.count(head)}")
    if cpp.count(head) != 1:
        return
    branch = compact_cpp(cpp.split(head, 1)[1].split(";", 1)[0])
    notes = '{"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"}'
    check(branch.startswith(")configSwitch(c.id,"),
          "the ROOT branch is not a configSwitch")
    check(',init,"Root",' + notes in branch,
          f"the ROOT branch does not name the twelve notes from the snapshot "
          f"default: {branch!r}")
    # The branch must sit ahead of the STEPS fallback, or it is unreachable.
    check(cpp.index(head) < cpp.index('init, "Steps")'),
          "the ROOT branch sits after the STEPS fallback")


def test_reinit_pushes_the_root_before_init():
    """Part::init latches the song offset from the root the quantizer holds
    (spec 2026-10-18 root-and-wobl-knobs §2.1), and Instrument::init does not
    reset that root. So reinit() must push each deck's ROOT from the CURRENT
    params before inst.init(): on Initialize Rack has already reset the params,
    and without the push init latched the pre-Initialize root -- the factory
    patch then played transposed until the next rebuild (final review,
    finding 1: from D/G, offsets +2/-5 at roots 0/0). An SR change or a patch
    open latches the patch's own root the same way."""
    cpp = open(os.path.join(os.path.dirname(os.path.abspath(__file__)),
                            "..", "src", "Fireflow.cpp"), encoding="utf-8").read()
    body = cpp_scope(cpp, "void reinit(float sr)")
    check(body is not None, "Fireflow.cpp: no reinit(float sr) found")
    if body is None:
        return
    body = compact_cpp(body)
    init = "inst.init(sr,fxmem);"
    check(body.count(init) == 1,
          f"reinit(): expected exactly one {init}, found {body.count(init)}")
    if body.count(init) != 1:
        return
    for deck, param in (("PART_A", "ROOT_A"), ("PART_B", "ROOT_B")):
        push = (f"inst.set_root(spky::{deck},"
                f"(int)std::round(params[{param}].getValue()));")
        check(push in body, f"reinit() does not push {param}: want {push}")
        if push in body:
            check(body.index(push) < body.index(init),
                  f"reinit() pushes {param} after inst.init() -- init has "
                  f"already latched the stale root by then")


def clock_law_wiring_issues(cpp):
    """Return the ways Fireflow.cpp strays from the shared CLOCK/RESET law
    (spec 2026-10-19 clock-and-reset-jacks §6, §7, §8.4). The module used to
    time CLOCK itself: 60 * sampleRate / clkSamples counted samples between
    Schmitt edges, so a 120 BPM clock read as double (§3), and the tempo came
    from a jack connection test the board cannot make. Now control::ClockLaw
    owns tempo, pulses and the restart, and the hosts only forward its events.
    """
    issues = []
    process = cpp_scope(cpp, "void process(const ProcessArgs& args) override")
    reinit = cpp_scope(cpp, "void reinit(float sr)")
    push = cpp_scope(cpp, "void pushParams()")
    unbypass = cpp_scope(cpp, "void onUnBypass(const UnBypassEvent& e) override")
    for label, block in (("process()", process), ("reinit(float sr)", reinit),
                         ("pushParams()", push),
                         ("onUnBypass(const UnBypassEvent&)", unbypass)):
        if block is None:
            issues.append(f"Fireflow.cpp: no {label} found")
    # A missing scope fails its own checks below as well, so one run lists
    # everything that is wrong.
    flat = compact_cpp(cpp)
    process, reinit = compact_cpp(process or ""), compact_cpp(reinit or "")
    push, unbypass = compact_cpp(push or ""), compact_cpp(unbypass or "")

    # The old measurement is gone, not merely unused.
    if "clkSamples" in flat:
        issues.append("clkSamples is still in Fireflow.cpp: the sample count "
                      "between Schmitt edges belongs to control::ClockLaw")
    if "60.f*curSr/clkSamples" in flat:
        issues.append("the old tempo formula 60.f * curSr / clkSamples is back")

    # One law call per sample, with the Schmitt edges and the knob going in.
    if "clockLaw.step(1," not in process:
        issues.append("process() does not call clockLaw.step(1, ...) per sample")
    # No connection test: an unplugged jack reads 0 V, never edges, and times
    # out exactly like the board. The test may not gate the clock or the reset.
    for jack in ("CLOCK", "RESET"):
        if f"inputs[{jack}].isConnected()" in flat:
            issues.append(f"inputs[{jack}].isConnected() gates the law: both "
                          f"hosts run the law with no connection test (spec 6)")

    # The law's events drive the engine, pulse before restart so a same-call
    # pulse is the 1 the restart lands on. The flag's counted pulse (the
    # start from stop after a RESET, §10) takes clock_pulse_counted(), the
    # firmware's line exactly.
    pulse = re.search(r"if\((\w+)\.pulse\)\1\.counted\?inst\.clock_pulse_counted\(\)"
                      r":inst\.clock_pulse\(\);", process)
    restart = re.search(
        r"if\((\w+)\.restart\)inst\.restart\(\1\.restart_age\);", process)
    if not pulse:
        issues.append("process() does not call inst.clock_pulse() from the "
                      "law's pulse flag, or clock_pulse_counted() when it is "
                      "counted")
    if not restart:
        issues.append("process() does not call inst.restart(restart_age) from "
                      "the law's restart flag")
    if pulse and restart and pulse.start() > restart.start():
        issues.append("process() restarts before it pulses: the restart must "
                      "follow the pulse it belongs to")
    # "Resync to bar" stays the bar-only reset (§5).
    if "resyncReq.exchange(false))inst.reset_transport();" not in process:
        issues.append("the menu's Resync to bar no longer calls "
                      "inst.reset_transport()")
    # (The CLK / RST lamps come from the law's lamp flags; that wiring is
    # pinned in engine_cycle_wiring_issues, beside the rest of the LED seam.)

    # Tempo: the law's latched measurement reaches the control law unchanged.
    if "opt.measured_bpm=lastClockOut.measured_bpm;" not in push:
        issues.append("pushParams() does not hand lastClockOut.measured_bpm "
                      "to Options")

    # A discontinuity drops the period history: reinit (boot, sample-rate
    # change, patch open) and un-bypass.
    if "clockLaw.init(sr);" not in reinit:
        issues.append("reinit() does not call clockLaw.init(sr)")
    if "clockLaw.discontinuity();" not in unbypass:
        issues.append("onUnBypass() does not call clockLaw.discontinuity()")
    # The Schmitt triggers forget their level at both discontinuities too, or
    # a jack that went high while the module was bypassed (or before reinit)
    # reads as an edge on the first sample: a RESET there restarts at once.
    for trig in ("clockTrig", "resetTrig"):
        if f"{trig}.reset();" not in reinit:
            issues.append(f"reinit() does not call {trig}.reset()")
        if f"{trig}.reset();" not in unbypass:
            issues.append(f"onUnBypass() does not call {trig}.reset()")
    return issues


def test_clock_and_reset_run_through_the_shared_law():
    cpp = open(os.path.join(os.path.dirname(os.path.abspath(__file__)),
                            "..", "src", "Fireflow.cpp"), encoding="utf-8").read()
    for issue in clock_law_wiring_issues(cpp):
        check(False, issue)


def test_clock_law_guard_rejects_representative_regressions():
    cpp = open(os.path.join(os.path.dirname(os.path.abspath(__file__)),
                            "..", "src", "Fireflow.cpp"), encoding="utf-8").read()
    if clock_law_wiring_issues(cpp):
        return          # the wiring test reports it; mutating a bad file proves nothing
    for label, old, new in (
            ("the old tempo measurement",
             "opt.measured_bpm = lastClockOut.measured_bpm;",
             "opt.measured_bpm = 60.f * curSr / clkSamples;"),
            ("a connection test on CLOCK",
             "clockTrig.process(",
             "inputs[CLOCK].isConnected() && clockTrig.process("),
            ("a missing restart",
             "inst.restart(", "inst.restart_unused("),
            ("the counted flag ignored",
             "lastClockOut.counted ? inst.clock_pulse_counted() : inst.clock_pulse()",
             "inst.clock_pulse()"),
            ("no un-bypass discontinuity",
             "clockLaw.discontinuity();", ""),
            ("no law reset in reinit",
             "clockLaw.init(sr);", ""),
            ("a RESET trigger that keeps its level across reinit",
             "resetTrig.reset();\n        // init() put", "// init() put"),
            ("a CLOCK trigger that keeps its level across un-bypass",
             "clockLaw.discontinuity();\n        clockTrig.reset();",
             "clockLaw.discontinuity();")):
        check(old in cpp, f"guard self-test: {label}: anchor not found in "
                          f"Fireflow.cpp: {old!r}")
        if old not in cpp:
            continue
        check(clock_law_wiring_issues(cpp.replace(old, new, 1)) != [],
              f"clock-law guard accepts {label}")


def test_center_group_boxes():
    want = [(13.0, 19.5, 'BLEND'), (35.0, 25.0, 'TIMING'),
            (62.5, 22.5, 'DUO'), (87.5, 23.7, 'ROOM')]
    for (y, h, name) in want:
        check(any(approx(gx, g.CX - 20.5) and approx(gy, y) and approx(gw, 41.0)
                  and approx(gh, h) and gn == name
                  for (gx, gy, gw, gh, gn, _c) in g.GROUPS),
              f"centre group {name} missing at y {y} (h {h}, x {g.CX - 20.5:.2f})")


def test_center_card_is_gone():
    check('width="42.0" height="100.0"' not in g.svg(),
          "the full-height centre card is still drawn")


def test_old_eyebrow_texts_are_gone():
    """TIMING/ROOM are group legends now, not free-floating eyebrows."""
    for (x, y, sz, sp, col, an, t) in g.TEXTS:
        if t in ('TIMING', 'ROOM'):
            check(approx(sz, 1.8) and approx(x, g.CX - 20.5 + 5.0),
                  f"{t} is still the old eyebrow (size {sz} at x {x:.2f})")


def test_room_is_flush_with_play():
    """Spec §6: ROOM's bottom edge lines up with the PLAY boxes."""
    room = next((gr for gr in g.GROUPS if gr[4] == 'ROOM'), None)
    play = next((gr for gr in g.GROUPS if gr[4] == 'PLAY'), None)
    check(room is not None, "ROOM group missing from g.GROUPS")
    check(play is not None, "PLAY group missing from g.GROUPS")
    if room is not None and play is not None:
        check(approx(room[1] + room[3], play[1] + play[3]),
              f"ROOM ends at {room[1] + room[3]:.2f}, PLAY at {play[1] + play[3]:.2f}")


JACKS = {   # enum -> (x, y, label, white label?)
    'PITCH_A': (12.95, 118.4, 'PIT',  True),
    'GATE_A':  (24.45, 118.4, 'GATE', True),
    'IN_L':    (55.25, 118.4, 'L',    False),
    'IN_R':    (66.75, 118.4, 'R',    False),
    'CLOCK':   (100.93, 118.4, 'CLK', False),
    'RESET':   (112.43, 118.4, 'RST', False),
    'OUT_L':   (146.61, 118.4, 'L',   True),
    'OUT_R':   (158.11, 118.4, 'R',   True),
    'GATE_B':  (188.91, 118.4, 'GATE', True),
    'PITCH_B': (200.41, 118.4, 'PIT',  True),
}


def test_jack_positions_and_labels():
    for enum, (x, y, label, white) in JACKS.items():
        c = ctl(enum)
        check(approx(c.x, x) and approx(c.y, y),
              f"{enum} at ({c.x:.2f}, {c.y:.2f}), want ({x}, {y})")
        check(c.label == label, f"{enum} label {c.label!r}, want {label!r}")
        lx, ly, anchor, size, colour = g.label_of(c)
        check(approx(ly, 124.8), f"{enum} label y {ly:.2f}, want 124.8")
        check(approx(size, 1.8), f"{enum} label size {size}, want 1.8")
        want_col = g.WHITE if white else g.INK
        check(colour == want_col,
              f"{enum} label colour {colour}, want {want_col}")


def test_jack_groups():
    want = [(7.2, 'CV A', g.GREEN), (49.5, 'IN', g.MUTED),
            (g.CX - 11.5, 'CLOCK', g.MUTED), (g.W - 72.5, 'OUT', g.MUTED),
            (g.W - 30.2, 'CV B', g.COPPER)]
    for (x, name, colour) in want:
        check(any(approx(gx, x) and approx(gy, 112.6) and approx(gw, 23.0)
                  and approx(gh, 14.4) and gn == name and gc == colour
                  for (gx, gy, gw, gh, gn, gc) in g.GROUPS),
              f"jack group {name} missing at x {x:.2f}")


def test_output_wells():
    """Spec §7: output groups get a dark inner well; inputs stay on paper."""
    s = g.svg()
    for (x, has_well) in ((7.2, True), (49.5, False), (g.CX - 11.5, False),
                          (g.W - 72.5, True), (g.W - 30.2, True)):
        well = (f'<rect x="{g.mm(x + 1.4)}" y="{g.mm(112.6 + 1.6)}" '
                f'width="{g.mm(20.2)}" height="{g.mm(11.2)}" rx="1.2" '
                f'fill="{g.WELL}"/>')
        check((well in s) == has_well,
              f"well at x {x:.2f}: expected {has_well}")


def test_header_carries_tooltips():
    h = g.header()
    check('const char* tip;' in h, "PanelCtl has no tip column")
    check('"L", ' in h and '"IN L"' in h,
          "IN_L lost its 'IN L' tooltip while its panel label became 'L'")


def test_no_printed_screw_holes():
    """Rack draws real screw widgets in the corners; the printed circles never
    lined up with them (spec 2026-07-18, panel furniture)."""
    check('fill="#d8d0bf"' not in g.svg(), "printed screw-hole circles are back")


def test_group_count():
    """3 part groups x 2 + 4 centre + 5 jack = 15 fieldsets."""
    check(len(g.GROUPS) == 15, f"{len(g.GROUPS)} groups, want 15")
    names = sorted(n for (_x, _y, _w, _h, n, _c) in g.GROUPS)
    check(names == sorted(['VOICE', 'FX', 'PLAY'] * 2 +
                          ['BLEND', 'TIMING', 'DUO', 'ROOM'] +
                          ['CV A', 'IN', 'CLOCK', 'OUT', 'CV B']),
          f"unexpected group set: {names}")


def test_every_label_is_reachable():
    """Nothing may be drawn off-plate or under a neighbouring box edge."""
    for c in g.RUNTIME_PANEL_PARAMS + g.INPUTS + g.OUTPUTS:
        if not c.label:
            continue
        lx, ly, _a, size, _col = g.label_of(c)
        check(1.0 <= lx <= g.W - 1.0 and 1.0 <= ly <= g.Hh - 1.0,
              f"{c.enum} label off panel at ({lx:.2f}, {ly:.2f})")


# --- one word, one meaning ----------------------------------------------------
# Everything a player reads inside deck A's half plus the shared centre. Deck B
# is an exact mirror (test_all_deck_local_geometry_is_exactly_mirrored), so it
# contributes no word deck A does not already have.
#
# Jack captions are deliberately OUT of scope: PIT/GATE/L/R each appear twice
# across the five jack groups, and gen_panel's JACK_GROUPS comment records why
# that is correct -- the coloured wells and their legends disambiguate them.
# Their group LEGENDS are in scope, because those are read as ordinary words.
def dynamic_words_for(base):
    """State-dependent words for a control base, [] when it has none.

    Tolerates gen_panel having no DYNAMIC_CAPTIONS table yet, so this guard
    can land before the table it will eventually cover."""
    for target, _driver, words in getattr(g, "DYNAMIC_CAPTIONS", ()):
        if target == base:
            return list(words)
    return []


def printed_words():
    """word -> list of origins, for everything drawn in deck A + centre."""
    out = {}

    def add(word, origin):
        out.setdefault(word, []).append(origin)

    jacks = {c.enum for c in g.INPUTS + g.OUTPUTS}
    for c in g.RUNTIME_PANEL_PARAMS:
        if not c.label or c.enum.endswith('_B') or c.enum in jacks:
            continue
        base = c.enum[:-2] if c.enum.endswith('_A') else c.enum
        # A control's own states may repeat a word (e.g. ATTACK is ATK in
        # four of its five engine states) -- that is one meaning said
        # several times, not a collision, so dedupe before recording it.
        for word in set(dynamic_words_for(base) or [c.label]):
            add(word, base)

    # Deck B's three mirrored fieldsets repeat deck A's legends verbatim;
    # every other box (centre + jack groups) is its own word.
    mirrored = {(round(x, 3), round(y, 3))
                for (x, y, _w, _h, _n, _c) in g.part_groups(True)}
    for (x, y, _w, _h, name, _col) in g.GROUPS:
        if (round(x, 3), round(y, 3)) in mirrored:
            continue
        add(name, 'group legend')

    for (name, _a0, _a1, _cap) in g.SECTORS:
        add(name, 'sector eyebrow')
    return out


def test_every_printed_word_is_unique():
    """No word may name two different things on one plate.

    This is the guard that would have stopped RATE/RATE (orbit macro vs FLUX
    division) and GRIT/GRIT (mode pad vs mix knob) from ever being written."""
    for word, origins in sorted(printed_words().items()):
        check(len(origins) == 1,
              f"{word!r} is printed {len(origins)}x: {', '.join(origins)}")


def test_dynamic_caption_table_is_well_formed():
    """Every row targets a real control, is driven by a real control, and
    carries one word per state of its driver."""
    table = getattr(g, "DYNAMIC_CAPTIONS", None)
    check(table is not None, "gen_panel has no DYNAMIC_CAPTIONS table")
    if table is None:
        return
    enums = {c.enum for c in g.RUNTIME_PANEL_PARAMS}
    driver_states = {"ENGINE": 7}   # one word per ENG slot (control_law.h)
    for target, driver, words in table:
        for suffix in ("_A", "_B"):
            check(target + suffix in enums,
                  f"DYNAMIC_CAPTIONS targets unknown control {target + suffix}")
            check(driver + suffix in enums,
                  f"DYNAMIC_CAPTIONS driven by unknown control {driver + suffix}")
        check(driver in driver_states,
              f"{target}: driver {driver!r} has no known state count")
        check(len(words) == driver_states.get(driver, -1),
              f"{target}: {len(words)} words for a {driver} driver")
        check(len(words) <= g.DYN_WORDS_MAX,
              f"{target}: {len(words)} words exceeds the header's "
              f"word[{g.DYN_WORDS_MAX}]")
        check(all(w and w.isupper() for w in words),
              f"{target}: captions must be non-empty upper case: {words}")


def test_static_label_is_the_tables_first_word():
    """The plate's resting caption and the table's state-0 word are the same
    thing said twice; they may never disagree."""
    for target, _driver, words in getattr(g, "DYNAMIC_CAPTIONS", ()):
        for suffix in ("_A", "_B"):
            c = ctl(target + suffix)
            check(c.label == words[0],
                  f"{c.enum} label {c.label!r} != table word[0] {words[0]!r}")


def test_printed_second_words_are_gone():
    """SCAN and LEN were printed on every engine and true on one. The whole
    inline-alias machinery goes with them."""
    words = [t[-1] for t in g.TEXTS]
    for stale in ("SCAN", "LEN", "ORG", "FRAME", "MATL"):
        check(stale not in words,
              f"{stale!r} is still a static kPanelTexts entry")
    for gone in ("sampler_texts", "SAMPLER_LBL", "SAMPLER_GAP",
                 "SAMPLER_RADIAL", "MONO_ADV", "text_w", "mirror_label",
                 "mirror_anchor", "SOURCE_CAPTIONS"):
        check(not hasattr(g, gone),
              f"gen_panel still carries the retired {gone}")


def test_header_carries_the_dynamic_caption_table():
    """Rack must read the words, never hold its own copy."""
    h = g.header()
    check("struct DynCaption { int id; int driverId; int count; "
          "const char* words[7]; };" in h,
          "generated header has no DynCaption struct")
    check("static const DynCaption kDynCaptions[]" in h,
          "generated header has no kDynCaptions table")
    rows = 2 * len(g.DYNAMIC_CAPTIONS)
    check(h.count("{SUB_A, ENGINE_A, 7, {") == 1,
          "SUB_A is not bound to its own deck's ENG")
    check(h.count("{SUB_B, ENGINE_B, 7, {") == 1,
          "SUB_B is not bound to its own deck's ENG")
    # The word a slot shows is the word of the engine the law runs there:
    # ZAP's column is index 4, the BBD's 5, the Sampler's 6 (control_law.h).
    check('{SUB_A, ENGINE_A, 7, {"SUB", "SUB", "EXCIT", "SUB", "NOISE", '
          '"INPUT", "LEN"}}' in h,
          "SUB's words are not in ENG order Synth/Wave/Body/Feed/Zap/BBD/Sampler")
    body = h.split("static const DynCaption kDynCaptions[] = {")[1].split("};")[0]
    check(body.count("},") == rows,
          f"kDynCaptions has {body.count('},')} rows, want {rows}")


def test_config_wires_tip_not_label():
    """The generated header carries a real tooltip in `tip` (see
    test_header_carries_tooltips), but a header can be correct while the C++
    that reads it quietly regresses -- e.g. `configInput(c.id, c.label)`
    still compiles, still passes every other test here, and only shows up
    when a human hovers a jack in Rack and sees "L" instead of "IN L". This
    guard reads the actual C++ source so that regression fails the suite
    instead of waiting for a human to notice (spec 2026-07-18, Task 6 review)."""
    here = os.path.dirname(os.path.abspath(__file__))
    cpp = host_source()
    check("const std::string lbl = c.tip;" in cpp,
          "parameter configuration is not wired to c.tip")
    check("configInput(c.id, c.tip)" in cpp,
          "configInput is not wired to c.tip -- jack tooltips will show panel labels")
    check("configOutput(c.id, c.tip)" in cpp,
          "configOutput is not wired to c.tip -- jack tooltips will show panel labels")


def test_grit_is_one_bipolar_knob():
    """The SAT pad is gone: sign picks the mode, magnitude is the mix, and
    a dead zone around zero makes 'off' reachable on a real pot."""
    import gen_panel as gp
    names = {c.enum for c in gp.PARAMS}
    check("GRITMODE_A" not in names and "GRITMODE_B" not in names,
          "GRITMODE pads still exist")
    grit_a = [c for c in gp.PARAMS if c.enum == "GRIT_A"][0]
    check(grit_a.kind == gp.KNOBC, "GRIT_A is not a bipolar knob")
    grit_b = [c for c in gp.PARAMS if c.enum == "GRIT_B"][0]
    check(grit_b.kind == gp.KNOBC, "GRIT_B is not a bipolar knob")
    check(all(row[0] != "GRITMODE" for row in gp.DYNAMIC_CAPTIONS),
          "GRITMODE still has a dynamic caption")
    here = os.path.dirname(os.path.abspath(__file__))
    cpp = host_source()
    check("spky::GritMode::Reduce" in cpp and "spky::GritMode::Drive" in cpp,
          "the host no longer names both grit modes")
    check("kGritDead" in cpp, "no dead zone around grit zero")
    check("GRITMODE_A" not in cpp, "Fireflow.cpp still references GRITMODE_A")


def test_couple_knob_carries_both_worlds():
    """SYNC was the right-hand end of COUPLE's own axis. Two zones, each
    sweeping couple 0..1, so neither world loses its spread."""
    import gen_panel as gp
    names = {c.enum for c in gp.PARAMS}
    check("SYNC" not in names, "the SYNC switch still exists")
    here = os.path.dirname(os.path.abspath(__file__))
    cpp = host_source()
    check("kCoupleZoneSplit" in cpp, "no zone split constant in the host")
    check("inst.set_sync(" in cpp, "the host never sets sync any more")
    check("params[SYNC]" not in cpp, "Fireflow.cpp still reads a SYNC param")


def test_grit_dead_zone_and_mix_formula_agree_across_host_and_bench():
    """The bipolar-GRIT dead zone and its sign/magnitude mapping exist in
    two places: Fireflow.cpp (what Rack actually runs) and
    bench/audition/init_patch.cpp (the only copy a doctest can reach --
    Fireflow.cpp lives inside a Rack Module, unreachable from the engine
    test suite). tests/test_seed_audition_init.cpp exercises the mapping,
    but it can only ever prove the BENCH copy is right; nothing stops the
    Fireflow.cpp copy from silently drifting away from it. This scrapes
    both files' source text and requires the dead-zone constant's value and
    the mix formula to match exactly, so a hand-edit to only one copy fails
    loudly here instead of shipping a Rack build that disagrees with its
    own test coverage.

    Each extraction below is asserted to find exactly one match per file --
    zero matches (the extraction quietly finding nothing) is treated as a
    failure, not a pass, per the review that asked for this test: a
    scraper that matches nothing must not report success.

    Deliberately NOT a call to consolidate the two copies into a shared
    helper: FLUX's per-param push is duplicated between these same two
    files the same way, on purpose (spec 2026-08-09 hw-control-reduction
    task 4 review) -- this test polices the duplication, it does not
    remove it.
    """
    here = os.path.dirname(os.path.abspath(__file__))
    host_cpp = host_source()
    bench_path = os.path.join(here, "..", "..", "..", "bench", "audition",
                               "init_patch.cpp")
    with open(bench_path, encoding="utf-8") as f:
        bench_cpp = f.read()

    def dead_zone_value(source, label):
        matches = re.findall(r"kGritDead\s*=\s*([\d.]+f?)", source)
        check(len(matches) == 1,
              f"{label}: expected exactly one kGritDead declaration, "
              f"found {len(matches)} ({matches!r})")
        return matches[0].rstrip("f") if len(matches) == 1 else None

    host_dead = dead_zone_value(host_cpp, "Fireflow.cpp")
    bench_dead = dead_zone_value(bench_cpp, "bench/audition/init_patch.cpp")
    if host_dead is not None and bench_dead is not None:
        check(float(host_dead) == float(bench_dead),
              f"kGritDead disagrees: Fireflow.cpp={host_dead} "
              f"bench/audition/init_patch.cpp={bench_dead}")

    needles = {
        "sign-picks-mode ternary": compact_cpp(
            "gritKnob<0.f?spky::GritMode::Reduce:spky::GritMode::Drive"),
        "dead-zone mix formula": compact_cpp(
            "gritMag<=kGritDead?0.f:(gritMag-kGritDead)/(1.f-kGritDead)"),
    }
    host_n, bench_n = compact_cpp(host_cpp), compact_cpp(bench_cpp)
    for label, needle in needles.items():
        check(host_n.count(needle) == 1,
              f"Fireflow.cpp: expected exactly one {label}, found "
              f"{host_n.count(needle)} matching {needle!r}")
        check(bench_n.count(needle) == 1,
              f"bench/audition/init_patch.cpp: expected exactly one "
              f"{label}, found {bench_n.count(needle)} matching {needle!r}")


def test_detune_is_a_panel_control_with_a_square_taper():
    """DETUNE leaves the context menu. The taper keeps the first ~20 cents
    usable instead of squeezing them into a fifth of the travel."""
    import gen_panel as gp
    names = {c.enum for c in gp.PARAMS}
    check("DETUNE_A" in names and "DETUNE_B" in names, "DETUNE is missing")
    det = [c for c in gp.PARAMS if c.enum == "DETUNE_A"][0]
    check(det.label != "", "DETUNE_A still has the menu-only empty label")
    check((det.x, det.y) != (0.0, 0.0), "DETUNE_A still sits at the menu origin")
    here = os.path.dirname(os.path.abspath(__file__))
    cpp = host_source()
    check("detKnob * detKnob" in cpp, "the detune taper is not quadratic")


def test_detune_taper_agrees_across_host_and_bench():
    """The quadratic DETUNE taper (v*v feeding set_voice_detune, spec
    2026-08-09 hw-control-reduction task 10) exists in two places:
    Fireflow.cpp (what Rack actually runs) and bench/audition/init_patch.cpp
    (the only copy a doctest can reach -- Fireflow.cpp lives inside a Rack
    Module, unreachable from the engine test suite). Same house pattern as
    test_grit_dead_zone_and_mix_formula_agree_across_host_and_bench: scrape
    both files' source text with a len(matches) == 1 guard so a hand-edit to
    only one copy fails loudly, without consolidating the duplication away.

    The needle is the compacted multiplication itself, which does not appear
    in either file's prose comments (checked so this cannot false-match a
    comment describing the taper rather than implementing it)."""
    here = os.path.dirname(os.path.abspath(__file__))
    host_cpp = host_source()
    bench_path = os.path.join(here, "..", "..", "..", "bench", "audition",
                               "init_patch.cpp")
    with open(bench_path, encoding="utf-8") as f:
        bench_cpp = f.read()

    needle = "detKnob*detKnob"
    host_n, bench_n = compact_cpp(host_cpp), compact_cpp(bench_cpp)
    check(host_n.count(needle) == 1,
          f"Fireflow.cpp: expected exactly one quadratic detune taper, "
          f"found {host_n.count(needle)} matching {needle!r}")
    check(bench_n.count(needle) == 1,
          f"bench/audition/init_patch.cpp: expected exactly one quadratic "
          f"detune taper, found {bench_n.count(needle)} matching {needle!r}")


def cpp_scope(source, anchor):
    """Return the braced C++ declaration beginning at *anchor*.

    The host guard deliberately inspects the owning declaration rather than a
    whole translation unit: a stale duplicate elsewhere must not make wiring
    appear correct.
    """
    start = source.find(anchor)
    if start < 0:
        return None
    opening = source.find("{", start)
    if opening < 0:
        return None
    depth = 0
    for pos in range(opening, len(source)):
        if source[pos] == "{":
            depth += 1
        elif source[pos] == "}":
            depth -= 1
            if depth == 0:
                return source[start:pos + 1]
    return None


def compact_cpp(source):
    return re.sub(r"\s+", "", source)


def engine_cycle_wiring_issues(cpp, makefile, led_law):
    """Return scoped ENG integration regressions found in host source."""
    issues = []
    latch = cpp_scope(cpp, "struct EngineCycleLatch : FfPadLatch")
    shades = cpp_scope(cpp, "static const NVGcolor kEngineShades[]")
    config = cpp_scope(cpp, "void configControls()")
    push = cpp_scope(cpp, "Events _tick(")
    # The factory autoload stayed in VCV when pushParams moved to
    # control/control_law.h (spec 2026-10-09-rev-a-p6b1 §4.1): the law calls
    # hooks.after_engine() where the autoload used to sit, and VcvHooks holds
    # the autoload itself.
    hooks = cpp_scope(cpp, "struct VcvHooks {")
    process = cpp_scope(cpp, "void process(const ProcessArgs& args) override")
    ring = cpp_scope(cpp, "struct SpkyRing : Widget")
    widget = cpp_scope(cpp, "FireflowWidget(Fireflow* module)")
    # REC's engine-id gate lives in led_law.hpp's fill() since spec
    # 2026-08-16 led-feedback task 7 -- process() now only calls the law and
    # copies the result, so the exact-sampler-id and sampler-only checks
    # below read that scope instead of process().
    rec_fill = cpp_scope(led_law, "inline void fill(")

    for label, block in (("latch", latch), ("shade table", shades),
                         ("config", config),
                         ("parameter push", push), ("factory hook", hooks),
                         ("process", process),
                         ("sampler ring", ring), ("widget", widget),
                         ("REC LED", rec_fill)):
        if block is None:
            issues.append(f"ENG {label} scope is missing")
    if issues:
        return issues

    # The bounds-check mutation below (state < kShadeCount -> <=) proves the
    # *indexing* can go red, but nothing previously pinned the shade table's
    # actual colours -- a fifth (or wrong) RGBA tuple here would draw the
    # wrong ring colour for an entire engine and no guard would notice.
    got_shades = [compact_cpp(s) for s in re.findall(r"nvgRGBA\([^)]*\)", shades)]
    want_shades = [
        "nvgRGBA(0,0,0,0)",            # Synth
        "nvgRGBA(120,210,255,145)",    # Wave
        "nvgRGBA(160,255,150,140)",    # Body
        "nvgRGBA(230,140,110,140)",    # Feed
        "nvgRGBA(255,240,110,140)",    # Zap
        "nvgRGBA(230,140,255,140)",    # BBD
        "nvgRGBA(255,174,92,105)",     # Sampler
    ]
    if got_shades != want_shades:
        issues.append(
            f"kEngineShades colours are {got_shades!r}, want {want_shades!r}")

    latch_expected = """
struct EngineCycleLatch : FfPadLatch {
    void drawLayer(const DrawArgs& args, int layer) override {
        FfPadLatch::drawLayer(args, layer);
        if (layer != 1) return;
        engine::ParamQuantity* pq = getParamQuantity();
        if (!pq) return;
        const int state = static_cast<int>(std::round(pq->getValue()));
        if (state == 0) return;
        constexpr int kShadeCount = sizeof(kEngineShades) / sizeof(kEngineShades[0]);
        const NVGcolor color = kEngineShades[
            state >= 0 && state < kShadeCount ? state : kShadeCount - 1];
        const Vec c = box.size.div(2.f);
        nvgBeginPath(args.vg);
        nvgCircle(args.vg, c.x, c.y, 5.2f);
        nvgStrokeWidth(args.vg, 1.4f);
        nvgStrokeColor(args.vg, color);
        nvgStroke(args.vg);
    }
}"""
    if compact_cpp(latch) != compact_cpp(latch_expected):
        issues.append("ENG latch must contain only the specified drawLayer overlay")

    engine_config = """
else if (c.id == ENGINE_A || c.id == ENGINE_B) {
    configSwitch(c.id, rangeOf(c.id).lo, rangeOf(c.id).hi, init, "Engine",
                 {"Synth", "Wave", "Body", "Feed", "Zap",
                  "BBD", "Sampler"});
    getParamQuantity(c.id)->snapEnabled = true;
}"""
    if compact_cpp(config).count(compact_cpp(engine_config)) != 1:
        issues.append("ENG config must be one snapped Synth/Wave/Body/Feed/Zap/BBD/Sampler 0..6 branch")

    engine_widget = """
case WK_LATCH:
    if (c.id == ENGINE_A || c.id == ENGINE_B) {
        auto* pad = createParamCentered<EngineCycleLatch>(pos, module, c.id);
        pad->setAccent(kParamAccent[i]);
        addParam(pad);
    }
    else if (c.id == REC_A || c.id == REC_B) {
        auto* pad = createParamCentered<SlotVisible<FfPadLatch>>(
            pos, module, c.id);
        pad->fireflow = module;
        pad->ctlId = c.id;
        pad->setAccent(kParamAccent[i]);
        addParam(pad);
    }
    else {
        auto* pad = createParamCentered<FfPadLatch>(pos, module, c.id);
        pad->setAccent(kParamAccent[i]);
        addParam(pad);
    }
    break;"""
    if compact_cpp(widget).count(compact_cpp(engine_widget)) != 1:
        issues.append("only ENGINE_A/B may use EngineCycleLatch; REC uses a "
                      "slot-visible FfPadLatch; other latches use FfPadLatch "
                      "directly -- and every pad gets its accent row")
    if widget.count("createParamCentered<EngineCycleLatch>") != 1:
        issues.append("widget must create exactly one EngineCycleLatch branch")

    push_n = compact_cpp(push)
    dispatch = """
const int eng = static_cast<int>(std::round(pp(ENGINE_A, p)));
const spky::EngineId id =
    eng == 0 ? spky::ENGINE_SYNTH :
    eng == 1 ? spky::ENGINE_WAVE :
    eng == 2 ? spky::ENGINE_BODY :
    eng == 3 ? spky::ENGINE_FEED :
    eng == 4 ? spky::ENGINE_ZAP :
    eng == 5 ? spky::ENGINE_BBD :
    opt.deck[p].test_tone ? spky::ENGINE_TEST_TONE : spky::ENGINE_SAMPLER;
inst.set_engine(p, id);"""
    if push_n.count(compact_cpp(dispatch)) != 1:
        issues.append("ENG dispatch must exactly preserve Synth/Wave/Body/Feed/Zap/BBD/Sampler/test-tone states")
    hooks_n = compact_cpp(hooks)
    factory = "if(eng==6&&!m->smp[p].testTone&&inst.sampler_empty(p)&&!m->factoryTried[p]){"
    if hooks_n.count(factory) != 1:
        issues.append("factory autoload must be restricted to ENG state 6 (Sampler)")
    if push_n.count("hooks.after_engine(p,eng,inst);") != 1:
        issues.append("the control law must hand ENG to the host's factory hook exactly once")

    sampler_id = "inst.engine_id(p)==spky::ENGINE_SAMPLER"
    want_rec = ("constboolwantRec=prm(p?REC_B:REC_A)>0.5f&&" +
                sampler_id + ";")
    sampler_part = "constboolsamplerPart=" + sampler_id + ";"
    if push_n.count(want_rec) != 1:
        issues.append("REC must be gated by the exact sampler engine id")
    if push_n.count(sampler_part) != 1:
        issues.append("sampler controls must use one exact samplerPart engine-id gate")
    for required in ("if(samplerPart)inst.sampler_scan(p,mvp(MELODY_A,p));",
                     "if(samplerPart){",
                     "inst.set_target_active(p,spky::LANE_PITCH,!samplerPart);"):
        if required not in push_n:
            issues.append("a sampler-only pushParams control escaped samplerPart gating")
            break
    new_punch = """
if (_songRung[p].tick(songNorm, spky::kSongLadderCount)) {
    inst.new_phrase(p);          // turn the knob, get a new melody
    // Fires once per rung detent; inherited the retired NEW
    // pad's Sampler punch. Whether every detent should punch, or
    // only some, is still an open by-ear question -- on this
    // plan's listening checklist.
    if (samplerPart) inst.sampler_punch(p);
}"""
    if push_n.count(compact_cpp(new_punch)) != 1:
        issues.append("SONG's rung change must rebuild A/B and additionally punch the Sampler")
    if "triggerTrig" in push or "trigger_manual" in push:
        issues.append("removed TRIG behavior remains in pushParams")
    if any(bad in push_n + hooks_n
           for bad in ("eng>0", "eng!=0", "eng>=1", "eng>=5", "eng>4",
                       "eng>=6", "eng>5", "eng==1||eng==2")):
        issues.append("pushParams has a boolean ENG alternative that can route Wave as Sampler")

    rec_fill_n = compact_cpp(rec_fill)
    rec_sampler_id = "inst.engine_id(part)==spky::ENGINE_SAMPLER"
    rec_sampler = "constboolsampler=" + rec_sampler_id + ";"
    if rec_fill_n.count(rec_sampler) != 1:
        issues.append("REC LED must use the exact sampler engine id")
    if "elseif(sampler&&!inst.sampler_empty(part))" not in rec_fill_n:
        issues.append("REC LED fill state must remain sampler-only")

    # The one seam this round is about: process() must actually drive the
    # panel through the law, not just declare the members that could.
    process_n = compact_cpp(process)
    if ("spkyled::fill(inst,ledPanel,dt,spkyled::kLedSteps,in,ledDuty);"
            ) not in process_n:
        issues.append("process must drive the panel through the LED law")
    # The CLK / RST lamps are fed by the jack edges, nothing else.
    for want in ("in.mod_latched=params[MODBTN].getValue()>0.5f;",
                 "in.clock_pulse=clockSeen;", "in.reset_pulse=resetSeen;",
                 # latched from the shared clock law's lamp flags, one per
                 # jack (spec 2026-10-19 clock-and-reset-jacks §2.3)
                 "clockSeen|=lastClockOut.clock_lamp;",
                 "resetSeen|=lastClockOut.reset_lamp;"):
        if want not in process_n:
            issues.append("process must hand the jack pulses to the LED law: " + want)

    ring_n = compact_cpp(ring)
    if ring_n.count("if(module&&module->inst.engine_id(part)==spky::ENGINE_SAMPLER){") != 1:
        issues.append("sampler ring display must use the exact sampler engine id")

    cpp_n = compact_cpp(cpp)
    if "ppb(ENGINE_A,p)" in cpp_n or "eng2" in cpp:
        issues.append("legacy boolean ENG routing remains")
    if makefile.count("$(REPO)/engine/synth/wt_bank.cpp") != 1:
        issues.append("VCV build must link wt_bank.cpp exactly once")
    return issues


def test_engine_cycle_host_wiring():
    """ENG keeps its saved 0/1 meanings and exposes Wave at 2 without any
    boolean sampler routing that would mistake Wave for Sampler."""
    here = os.path.dirname(os.path.abspath(__file__))
    cpp = host_source()
    with open(os.path.join(here, "..", "Makefile")) as f:
        makefile = f.read()
    with open(os.path.join(here, "..", "..", "..", "control", "led_law.hpp")) as f:
        led_law = f.read()

    for issue in engine_cycle_wiring_issues(cpp, makefile, led_law):
        check(False, issue)


def test_engine_cycle_guard_rejects_representative_regressions():
    """The source guard must fail when a scoped ENG behavior regresses."""
    here = os.path.dirname(os.path.abspath(__file__))
    cpp = host_source()
    with open(os.path.join(here, "..", "Makefile")) as f:
        makefile = f.read()
    with open(os.path.join(here, "..", "..", "..", "control", "led_law.hpp")) as f:
        led_law = f.read()

    mutations = [
        ("createParamCentered<EngineCycleLatch>",
         "createParamCentered<VCVLatch>", "widget"),
        ("state >= 0 && state < kShadeCount",
         "state >= 0 && state <= kShadeCount", "latch"),
        ("nvgRGBA(230, 140, 255, 140),  // BBD: violet",
         "nvgRGBA(230, 140, 255, 141),  // BBD: violet", "shade values"),
        ("if (eng == 6 && !m->smp[p].testTone",
         "if (eng > 0 && !m->smp[p].testTone", "factory"),
        # The slot the autoload fires on is the Sampler's own: one slot down
        # is the BBD, which must never load the factory drone.
        ("if (eng == 6 && !m->smp[p].testTone",
         "if (eng == 5 && !m->smp[p].testTone", "factory on the BBD slot"),
        ("eng == 4 ? spky::ENGINE_ZAP :\n",
         "", "ZAP slot dropped from the dispatch"),
        ("const bool samplerPart = inst.engine_id(p) == spky::ENGINE_SAMPLER;",
         "const bool samplerPart = eng > 0;", "sampler"),
        ("if (samplerPart) inst.sampler_punch(p);",
         "inst.sampler_punch(p);", "SONG sampler punch"),
        ("inst.new_phrase(p);          // turn the knob, get a new melody",
         "if (!samplerPart) inst.new_phrase(p);          // turn the knob, get a new melody",
         "SONG phrase rebuild"),
        ("spkyled::fill(inst, ledPanel, dt, spkyled::kLedSteps, in, ledDuty);",
         "spkyledFillDisabled(inst, ledPanel, dt, spkyled::kLedSteps, in, ledDuty);",
         "process no longer drives the panel through the LED law"),
        ("in.clock_pulse = clockSeen;", "in.clock_pulse = false;",
         "process no longer hands the CLOCK edge to the LED law"),
        ("in.reset_pulse = resetSeen;", "in.reset_pulse = false;",
         "process no longer hands the RESET edge to the LED law"),
    ]
    for before, after, label in mutations:
        mutated = cpp.replace(before, after, 1)
        check(engine_cycle_wiring_issues(mutated, makefile, led_law),
              f"ENG guard accepted a {label} regression")

    # REC's gate lives in led_law.hpp since task 7; mutate that file instead
    # of cpp to prove the relocated checks can still go red.
    led_law_mutations = [
        ("const bool sampler = inst.engine_id(part) == spky::ENGINE_SAMPLER;",
         "const bool sampler = true;", "REC LED sampler-id"),
        ("else if (sampler && !inst.sampler_empty(part))",
         "else if (sampler)", "REC LED fill-state"),
    ]
    for before, after, label in led_law_mutations:
        mutated = led_law.replace(before, after, 1)
        check(engine_cycle_wiring_issues(cpp, makefile, mutated),
              f"ENG guard accepted a {label} regression")


def test_variation_is_gated_off_the_sampler():
    """MELODY is one knob with one meaning per engine: VARY off the Sampler,
    SCAN on it. Variation parks at LOOP there -- the same shape as the
    LANE_SIZE gate that parks at 0.5f off the Sampler."""
    here = os.path.dirname(os.path.abspath(__file__))
    cpp = host_source()
    push = cpp_scope(cpp, "Events _tick(")
    check(push is not None, "pushParams scope is missing")
    if push is None:
        return
    n = compact_cpp(push)
    check(n.count("inst.set_variation(") == 1,
          "set_variation must be pushed exactly once")
    # mvp(), not pp(), since the MOD latch layer (spec 2026-08-22): VARY owns
    # a mod depth, so both of its meanings read the knob through the layer.
    check("inst.set_variation(p,samplerPart?0.f:mvp(MELODY_A,p));" in n,
          "set_variation must park at LOOP on a Sampler deck")
    if "constboolsamplerPart=" in n and "inst.set_variation(" in n:
        check(n.index("constboolsamplerPart=") < n.index("inst.set_variation("),
              "set_variation must run after samplerPart resolves this tick's engine")
    check("if(samplerPart)inst.sampler_scan(p,mvp(MELODY_A,p));" in n,
          "sampler_scan must stay gated on the same samplerPart")


def source_detune_wiring_issues(cpp):
    """Return regressions in the stable SOURCE/panel-DETUNE host boundary.

    DETUNE moved out of the context menu and onto the panel (spec 2026-08-09
    hw-control-reduction task 10): it is a normal templated kParamCtls
    control now, read with the strided pp() accessor like every other
    per-part knob, squared before it reaches the engine. SOURCE's own
    routing is untouched by that move -- this function still polices both
    boundaries in one place because a wrong-lane mutation historically
    touched either side."""
    issues = []
    config = cpp_scope(cpp, "void configControls()")
    push = cpp_scope(cpp, "Events _tick(")
    # appendContextMenu is a two-line delegator now (the menu body was
    # lifted into the free function appendFireflowMenu so both widgets can
    # share it) -- anchor on the function that actually holds the content,
    # not the delegator, or this scope is an almost-empty string and every
    # check below it is vacuous (review finding IMPORTANT 2).
    menu = cpp_scope(cpp, "static void appendFireflowMenu(Menu* menu, Fireflow* m)")
    detune_quantity = cpp_scope(cpp, "struct DetuneQuantity : ParamQuantity")
    for label, block in (("configuration", config), ("parameter push", push)):
        if block is None:
            issues.append(f"SOURCE/Detune {label} scope is missing")
    if issues:
        return issues

    if detune_quantity is None:
        issues.append("DetuneQuantity scope is missing")
    else:
        expected_quantity = (
            "structDetuneQuantity:ParamQuantity{std::stringgetDisplayValueString()override{"
            "constfloatv=getValue();"
            # BANK on a ZAP deck: the zone number, before the cents.
            "if(on_zap_deck(*this,DETUNE_B))returnstring::f(\"bank%d\","
            "1+std::min(spky::zap_cfg::kBanks-1,(int)(v*spky::zap_cfg::kBanks)));"
            "returnstring::f(\"%.1fct\","
            "v*v*spky::SynthEngine::kDetuneCeilCt);}}")
        if compact_cpp(detune_quantity) != expected_quantity:
            issues.append("DetuneQuantity must display the squared taper's cents")

    config_n = compact_cpp(config)
    for required, label in (
        ("elseif(c.id==DETUNE_A||c.id==DETUNE_B)",
         "DETUNE_A/B need their own configControls branch"),
        ("configParam<DetuneQuantity>(c.id,rangeOf(c.id).lo,rangeOf(c.id).hi,init,lbl);",
         "DETUNE must be configured as a normalized persistent Rack parameter"),
        ("if(c.id==SOURCE_A||c.id==SOURCE_B)",
         "SOURCE controls need their own stable Rack names"),
        (compact_cpp(
            'auto* source = configParam(c.id, rangeOf(c.id).lo, rangeOf(c.id).hi, init, '
            'c.id == SOURCE_A ? "SOURCE A" : "SOURCE B");'
            'source->description = "Controls Synth TIMB, Wave FRAME, Body '
            'MATL, Feed BOND, Zap CLANG, BBD DRIVE or Sampler ORG according to the '
            'selected engine.";'),
         "SOURCE A/B need stable names and a "
         "TIMB/FRAME/ORG/MATL/DRIVE/BOND/CLANG description"),
    ):
        if required not in config_n:
            issues.append(label)

    push_n = compact_cpp(push)
    # Through cvk() since 2026-12-12: MOD2 is TIMB's jack, on every engine.
    source_base = ("inst.set_target_base(p,spky::LANE_SOURCE,"
                   "cvk(pp(SOURCE_A,p),SOURCE_A,p,CV_TIMB));")
    # mvp(), not pp(), since the MOD latch layer (spec 2026-08-22 §3b): the
    # depth term lands in KNOB space, BEFORE the square, so the same depth is
    # worth the same fraction of the knob at every position.
    detune_read = "constfloatdetKnob=mvp(DETUNE_A,p);"
    detune_push = "inst.set_voice_detune(p,detKnob*detKnob);"
    if push_n.count(source_base) != 1:
        issues.append("SOURCE must set LANE_SOURCE once for every engine")
    if push_n.count(detune_read) != 1:
        issues.append("DETUNE must be read once per deck with the strided mvp() accessor")
    if push_n.count(detune_push) != 1:
        issues.append("DETUNE must feed voice detune through the squared taper")
    if "set_voice_detune(p,mvp(DETUNE_A,p))" in push_n or \
       "set_voice_detune(p,pp(DETUNE_A,p))" in push_n:
        issues.append("DETUNE must not reach the engine linearly -- the taper is squared")
    if "set_voice_detune(p,pp(SOURCE_A,p))" in push_n:
        issues.append("SOURCE must not feed voice detune")
    if "if(samplerPart){inst.set_target_base(p,spky::LANE_SOURCE," in push_n:
        issues.append("SOURCE base must not be gated on samplerPart")

    # DETUNE's context-menu submenu is gone with the menu-only shape it used
    # to share with DRIVE; a well-meaning revert re-adding it would silently
    # bring back a second, disagreeing way to set the same parameter.
    menu_n = compact_cpp(menu) if menu is not None else ""
    if 'createSubmenuItem("DetuneA"' in menu_n or \
       'createSubmenuItem("DetuneB"' in menu_n:
        issues.append("DETUNE must not still have a context-menu submenu "
                       "now that it is a panel control")
    return issues


def test_source_detune_host_wiring():
    """SOURCE owns LANE_SOURCE on every engine; DETUNE is a strided panel
    control that reaches the engine through the squared taper."""
    here = os.path.dirname(os.path.abspath(__file__))
    cpp = host_source()
    for issue in source_detune_wiring_issues(cpp):
        check(False, issue)


def test_source_detune_guard_rejects_representative_regressions():
    """The source guard must catch wrong lane routing and independently a
    detune taper that regressed to linear or to the old menu-only shape, not
    merely recognize today's source."""
    here = os.path.dirname(os.path.abspath(__file__))
    cpp = host_source()
    mutations = [
        ("pp(SOURCE_A, p)", "pp(DETUNE_A, p)", "SOURCE lane"),
        ("const float detKnob = mvp(DETUNE_A, p);\n"
         "                inst.set_voice_detune(p, detKnob * detKnob);",
         "inst.set_voice_detune(p, mvp(DETUNE_A, p));", "linear detune taper"),
        ("c.id == DETUNE_A || c.id == DETUNE_B",
         "c.id == DETUNE_A", "Detune B configControls branch"),
        ("Synth TIMB, Wave FRAME, Body MATL, Feed BOND, Zap CLANG, BBD DRIVE or Sampler ORG",
         "Synth COLOR, Sampler POSITION, Wave START, or Body SHAPE",
         "SOURCE description"),
        ("string::f(\"%.1f ct\",\n            v * v * spky::SynthEngine::kDetuneCeilCt);",
         "string::f(\"%.1f ct\",\n            v * spky::SynthEngine::kDetuneCeilCt);",
         "Detune display taper"),
    ]
    for before, after, label in mutations:
        check(before in cpp, f"fixture drifted: {label!r} needle not found")
        mutated = cpp.replace(before, after, 1)
        check(source_detune_wiring_issues(mutated),
              f"SOURCE/Detune guard accepted a {label} regression")


def strip_cpp_comments(source):
    """Drop // and /* */ comments.

    Load-bearing for the guard below: Fireflow.cpp's own STAGES comment spells
    out `pp(STAGES_A, p)` as the thing NOT to write, so a scan of the raw text
    would report the prose that documents the rule as a violation of it.
    """
    source = re.sub(r"/\*.*?\*/", " ", source, flags=re.S)
    source = re.sub(r"//[^\n]*", " ", source)
    return source


def strided_accessor_issues(cpp):
    """Return every pp()/ppb()/mvp() call whose base id is not part-strided,
    PLUS every inline `* PART_STRIDE` offset built outside pp()'s/mvp()'s own
    definitions.

    `pp(baseA, part)` is `params[baseA + part * PART_STRIDE]`, so it is only
    correct for the ids the generator templates into the PART_A block. For any
    APPENDED id the arithmetic lands somewhere else entirely, and the file's
    own static_assert block can only say so in prose -- a static_assert cannot
    see a call site. This is that rule made mechanical.

    The hazard is not theoretical and it is not merely an out-of-range read.
    Measured 2026-08-22 while implementing the MOD latch layer: DPTH pushed
    LANE_MOTION's base as `pp(DEPTH_A, p)`, and with DEPTH_A = 69 and
    PART_STRIDE = 20 that resolves to index 89 -- `MODD_DENSITY_B`. Before the
    layer appended its 49 params, index 89 was simply past the end of the
    params vector (undefined); after, deck B's LANE_MOTION base silently
    followed deck B's DENS mod depth. Every other appended pair in this file
    is already read as `params[p ? X_B : X_A]` (the REC precedent); DPTH was
    the one that missed, and nothing could catch it.

    The valid-base set is derived from the generator (`g.PART_A`), never from
    a hardcoded id threshold, so the next appended block is covered the day it
    lands without touching this guard.

    The accessor-name scan above only sees the bug when it is spelled
    `pp(NAME, ...)` / `ppb(NAME, ...)` / `mvp(NAME, ...)`. A call site that
    hand-builds the same offset instead -- `params[COLOR_A + p *
    PART_STRIDE].getValue()` -- is the identical hazard in a spelling the
    name-based scan walks straight past, and it is not even limited to
    appended ids: ANY call site that reaches for `* PART_STRIDE` directly is
    bypassing the one place (pp()/mvp()) that is allowed to do that
    arithmetic, so the fix-round-2 addition below flags every such site
    unconditionally, not just ones naming an appended id. pp()'s own body and
    mvp()'s own body (the strided twin -- it must build the same offset
    before handing off to mv()) are the two legitimate uses of this
    arithmetic in the whole file, so both are carved out before the scan.
    """
    issues = []
    strided = {c.enum for c in g.PART_A}
    known = {c.enum for c in g.PARAMS}
    body = strip_cpp_comments(cpp)
    # mvp() is pp()'s MOD-layer twin (spec 2026-08-22) and carries exactly the
    # same stride arithmetic, so it is held to exactly the same rule.
    for accessor in ("pp", "ppb", "mvp"):
        pattern = r"(?<![A-Za-z0-9_])" + accessor + r"\(\s*([A-Za-z_][A-Za-z0-9_]*)\s*,"
        for m in re.finditer(pattern, body):
            name = m.group(1)
            if name not in known:
                continue      # a local, a parameter name, or a non-ParamId arg
            if name not in strided:
                issues.append(
                    f"{accessor}({name}, ...) reads an APPENDED param id "
                    f"through the part stride -- {name} is not in the "
                    f"templated PART_A block, so the arithmetic lands on "
                    f"another param. Read it as params[p ? {name[:-2]}_B : "
                    f"{name[:-2]}_A] instead (the REC precedent)."
                    if name.endswith(("_A", "_B")) else
                    f"{accessor}({name}, ...) reads an APPENDED param id "
                    f"through the part stride -- {name} is not in the "
                    f"templated PART_A block.")

    # Fix round 2: inline stride arithmetic outside pp()'s/mvp()'s own bodies.
    # Carve out those two definitions -- the only legitimate uses -- before
    # scanning the rest of the file for the same `* PART_STRIDE` spelling.
    exclude = []
    for anchor in ("float pp(int baseA, int part) const",
                   "float mvp(int baseA, int part) const"):
        scope = cpp_scope(body, anchor)
        if scope is not None:
            start = body.find(anchor)
            exclude.append((start, start + len(scope)))
    for m in re.finditer(r"\*\s*(?:ffctl::)?PART_STRIDE|PART_STRIDE\s*\*", body):
        pos = m.start()
        if any(s <= pos < e for s, e in exclude):
            continue      # pp()'s or mvp()'s own definition
        issues.append(
            "inline `* PART_STRIDE` arithmetic outside pp()/mvp() -- read "
            "the param through pp()/ppb()/mvp() (part-strided ids) or an "
            "explicit params[p ? X_B : X_A] (appended ids), never by "
            "hand-building the stride offset at the call site.")
    return issues


def test_appended_params_are_never_read_through_the_part_stride():
    """No appended ParamId is read via pp()/ppb()/mvp() anywhere in the host,
    and no call site hand-builds a `* PART_STRIDE` offset instead of calling
    one of those accessors (fix round 2)."""
    here = os.path.dirname(os.path.abspath(__file__))
    cpp = host_source()
    for issue in strided_accessor_issues(cpp):
        check(False, issue)


def test_strided_accessor_guard_rejects_representative_regressions():
    """The guard must reject a real appended-id read, not merely recognize
    today's source. The first two fixtures rewrite an explicit
    `params[p ? X_B : X_A]` read -- the correct shape -- back into the
    strided accessor that caused the measured DPTH bug. The third rewrites
    the same correct shape into a hand-built stride offset instead of an
    accessor call -- the identical hazard in the spelling the accessor-name
    scan cannot see (fix round 2)."""
    here = os.path.dirname(os.path.abspath(__file__))
    cpp = host_source()
    mutations = [
        ("prm(p ? DEPTH_B : DEPTH_A)",
         "pp(DEPTH_A, p)", "DPTH read through the stride"),
        ("prm(p ? STAGES_B : STAGES_A)",
         "pp(STAGES_A, p)", "STAGES read through the stride"),
        ("prm(p ? DEPTH_B : DEPTH_A)",
         "prm(DEPTH_A + p * PART_STRIDE)",
         "DPTH read via a hand-built stride offset"),
    ]
    for before, after, label in mutations:
        check(before in cpp, f"fixture drifted: {label!r} needle not found")
        mutated = cpp.replace(before, after, 1)
        check(strided_accessor_issues(mutated),
              f"strided-accessor guard accepted a {label} regression")


def feed_host_wiring_issues(cpp):
    """Return regressions in the three re-points a FEED deck needs.

    All three are BEHAVIOURAL and all three are SILENT when reverted, which
    is the whole reason they are gated by source text: a FEED deck whose
    DETUNE knob stops writing LANE_SIZE simply has a dead SPREAD control,
    and one whose LANE_MOTION base is never written sits on Part's
    compiled-in 0.5 with no way to reach DEPTH's ends.
    """
    issues = []
    push = cpp_scope(cpp, "Events _tick(")
    if push is None:
        return ["FEED wiring: parameter push scope is missing"]
    push_n = compact_cpp(push)

    if "constboolfeedPart=inst.engine_id(p)==spky::ENGINE_FEED;" not in push_n:
        issues.append("FEED deck detection must read the dispatched engine_id")
    # mvp(), not pp(), since the MOD latch layer (spec 2026-08-22 §4): a
    # conditional face follows its FACE, so DTUN stays modulated on the one
    # engine where its value lands on a lane base instead of the voice.
    if "elseif(feedPart){inst.set_target_base(p,spky::LANE_SIZE,mvp(DETUNE_A,p));}" \
            not in push_n:
        issues.append("DETUNE must write LANE_SIZE's base as SPREAD on a FEED deck")
    if "inst.set_target_base(p,spky::LANE_SIZE,mvp(DETUNE_A,p)*mvp(DETUNE_A,p))" in push_n:
        issues.append("SPREAD must reach LANE_SIZE raw -- FEED owns its own curve, "
                      "and DetuneQuantity's square would compress the "
                      "single-digit region the spec reserves for it")
    if "if(inst.engine_id(p)!=spky::ENGINE_FEED){" not in push_n:
        issues.append("set_voice_detune must be gated off on a FEED deck, where "
                      "that knob is SPREAD and reaches the engine elsewhere")
    if "inst.set_target_base(p,spky::LANE_MOTION," not in push_n:
        issues.append("LANE_MOTION's base must be written, or DEPTH's ends are "
                      "unreachable from the panel")
    # The explicit ternary, not pp(DEPTH_A, p): DEPTH_A/B are APPENDED ids, so
    # the stride accessor read params[89] for deck B (measured 2026-08-22 --
    # see strided_accessor_issues above). This needle now pins the SHAPE of the
    # read as well as its presence, and the deck-B id is part of that shape.
    if ("inst.set_target_base(p,spky::LANE_MOTION,"
            "prm(p?DEPTH_B:DEPTH_A));") not in push_n:
        issues.append("DPTH must write LANE_MOTION's base on EVERY engine, on "
                      "BOTH decks -- each engine reads that lane as something "
                      "(width, drift, scatter, feedback, FM index); a "
                      "per-engine ternary here is what made five of them "
                      "unreachable, and pp() on this APPENDED id is what made "
                      "deck B read another param entirely")
    if "feedPart?pp(DEPTH_A,p)" in push_n or \
       "feedPart?prm(p?DEPTH_B:DEPTH_A)" in push_n:
        issues.append("the FEED-only ternary on LANE_MOTION's base is back")
    return issues


def _read_float(rel_path_parts, name):
    """Read a `constexpr float NAME = VALUE;` literal out of an engine
    source file (header or .cpp -- BBD's constants live in a .cpp on
    purpose, for internal linkage, spec 2026-08-19 voice-knobs-dpth-edge
    task 8). rel_path_parts is a tuple of path components under the repo
    root, e.g. ("engine", "feed", "feed_config.h"). Returns None (not an
    exception) when the file or the name is missing, so a caller can assert
    on absence the same way it asserts on a wrong value -- the generalised
    form of the parser this file has used since _feed_cfg_floats()."""
    here = os.path.dirname(os.path.abspath(__file__))
    path = os.path.join(here, "..", "..", "..", *rel_path_parts)
    try:
        with open(path, encoding="utf-8") as f:
            text = f.read()
    except OSError:
        return None
    m = re.search(r"(?:static\s+)?constexpr\s+float\s+" + re.escape(name) +
                  r"\s*=\s*([0-9.]+)f", text)
    return float(m.group(1)) if m else None


def _feed_cfg_floats():
    """kDepthBase, read from the engine header."""
    out = {}
    for name in ("kDepthBase",):
        v = _read_float(("engine", "feed", "feed_config.h"), name)
        check(v is not None, f"feed_config.h has no {name}")
        out[name] = v
    return out


def test_feed_shipped_defaults_are_the_engine_constants():
    """DPTH's neutral position is feed_cfg::kDepthBase -- the knob IS the
    LANE_MOTION base, so the engine constant and the knob's neutral have to
    be the same number or "untouched" means two different things on the two
    sides of the host.

    Until 2026-08-21 this case required BOTH decks to boot there, so that
    introducing the knob could not change how an existing patch sounded.
    That migration is over: FM-INIT.vcvm dials deck A to 0.365333289 on
    purpose, and a rule that forbids the factory patch from using a shipped
    knob is not a rule worth keeping. What is still worth guarding is the
    relationship the case is named for -- deck B sits exactly ON the engine
    constant, so this goes red if kDepthBase moves without the snapshot
    following it (or the reverse), which is the silent failure. Deck A's
    departure is pinned against the transcribed preset value in
    test_sampler_preset_init_snapshot, not here.
    """
    cfg = _feed_cfg_floats()
    want_depth = cfg["kDepthBase"]
    got_b = g.INIT_DEFAULTS["DEPTH_B"]
    check(abs(got_b - want_depth) < 1e-6,
          f"DEPTH_B boots at {got_b}, not feed_cfg::kDepthBase "
          f"({want_depth})")
    got_a = g.INIT_DEFAULTS["DEPTH_A"]
    check(abs(got_a - 0.365333289) < 1e-6,
          f"DEPTH_A boots at {got_a}, not the approved FM-INIT.vcvm value "
          f"(0.365333289) -- if the factory patch really changed, move this "
          f"number and the one in test_sampler_preset_init_snapshot together")


def test_feed_host_wiring():
    """The FEED deck's three lane/engine re-points are present and correctly shaped."""
    here = os.path.dirname(os.path.abspath(__file__))
    cpp = host_source()
    for issue in feed_host_wiring_issues(cpp):
        check(False, issue)


def test_feed_host_wiring_guard_rejects_representative_regressions():
    """Each of the four ways the FEED wiring can be reverted is caught."""
    here = os.path.dirname(os.path.abspath(__file__))
    cpp = host_source()
    mutations = [
        ("} else if (feedPart) {\n"
         "                inst.set_target_base(p, spky::LANE_SIZE,   mvp(DETUNE_A, p));\n",
         "} else if (false) {\n"
         "                inst.set_target_base(p, spky::LANE_SIZE,   mvp(DETUNE_A, p));\n",
         "SPREAD re-point removed"),
        ("            inst.set_target_base(p, spky::LANE_MOTION,\n"
         "                                 prm(p ? DEPTH_B : DEPTH_A));",
         "",
         "LANE_MOTION base write removed"),
        ("            inst.set_target_base(p, spky::LANE_MOTION,\n"
         "                                 prm(p ? DEPTH_B : DEPTH_A));",
         "            inst.set_target_base(p, spky::LANE_MOTION,\n"
         "                                 feedPart ? prm(p ? DEPTH_B : DEPTH_A)\n"
         "                                          : 0.5f);",
         "the FEED-only ternary restored"),
        ("            if (inst.engine_id(p) != spky::ENGINE_FEED) {",
         "            if (true) {",
         "DETUNE gate removed"),
    ]
    for before, after, label in mutations:
        check(before in cpp, f"fixture drifted: {label!r} needle not found")
        mutated = cpp.replace(before, after, 1)
        check(feed_host_wiring_issues(mutated),
              f"FEED wiring guard accepted a {label} regression")


def flux_time_wiring_issues(cpp):
    """Return regressions in FLUX TIME's Rack-to-FX boundary.

    FLUXTIME_A/B (MULT) is retired (task 6, spec 2026-08-09
    hw-control-reduction): FLUXRATE_A/B, renamed TIME, is now the only
    panel path to the tape's delay time, reading its raw 0..11 detent index
    directly instead of round-tripping through flux_division_index(). The
    modulation sink MULT used to feed, FXT_FLUX_TIME, survives pinned to a
    hard-coded neutral base so CV and the mod lanes can still bend the tape.
    """
    issues = []
    quantity = cpp_scope(cpp, "struct FluxRateQuantity : ParamQuantity")
    config = cpp_scope(cpp, "void configControls()")
    push = cpp_scope(cpp, "Events _tick(")
    if "struct FluxTimeQuantity" in cpp:
        issues.append("FluxTimeQuantity must be retired along with the MULT knob")
    if "FLUXTIME_A" in cpp or "FLUXTIME_B" in cpp:
        issues.append("Fireflow.cpp still references a retired FLUXTIME id")
    expected_display = '''
std::string getDisplayValueString() override {
    int k = spky::kFluxRateOffset + (int)std::lround(getValue());
    return spky::kDivisions[k].name;
}'''
    if quantity is None or compact_cpp(expected_display) not in compact_cpp(quantity):
        issues.append("FluxRateQuantity must read the raw detent index directly")
    if quantity and "flux_division_index" in quantity:
        issues.append("FluxRateQuantity still round-trips through flux_division_index")
    if config is None or config.count("configParam<FluxRateQuantity>") != 1:
        issues.append("FLUXRATE is not configured through FluxRateQuantity")
    if config and "configParam<FluxTimeQuantity>" in config:
        issues.append("configControls still configures a retired FluxTimeQuantity")
    expected_config = """
else if (c.id == FLUXRATE_A || c.id == FLUXRATE_B)
    configParam<FluxRateQuantity>(
        c.id, rangeOf(c.id).lo, rangeOf(c.id).hi,
        init, lbl);
"""
    if config is None or compact_cpp(expected_config) not in compact_cpp(config):
        issues.append("TIME's configParam<FluxRateQuantity> call drifted "
                      "(range, initParamDefault-sourced default, or lbl)")
    expected_rate_push = """
inst.set_flux_rate(p, (int)std::lround(
    prm(p ? FLUXRATE_B : FLUXRATE_A)));
"""
    if push is None or compact_cpp(expected_rate_push) not in compact_cpp(push):
        issues.append("TIME does not push its raw index to set_flux_rate")
    expected_base = """
inst.set_fx_target_base(p, spky::FXT_FLUX_TIME, 0.5f);
"""
    if push is None or compact_cpp(expected_base) not in compact_cpp(push):
        issues.append("FXT_FLUX_TIME must be pinned to the neutral 0.5 base")
    # STAGES on a BBD deck, 0.5f on every other engine (pitch-range-law spec
    # section 3.6: a BBD visit must not leave STAGES as a note deck's centre).
    pitch = """
inst.set_target_base(p, spky::LANE_PITCH,
    bbdPart ? prm(p ? STAGES_B : STAGES_A) : 0.5f);
"""
    push_n = compact_cpp(push) if push else ""
    if push is None or push_n.count(compact_cpp(pitch)) != 1:
        issues.append("STAGES must route exactly once to BBD LANE_PITCH, 0.5f otherwise")
    if "set_fx_target_base(p,spky::FXT_FLUX_TIME,params[p?STAGES_B:STAGES_A]" in push_n:
        issues.append("STAGES is coupled to the tape TIME target")
    if "constboolbbdPart=inst.engine_id(p)==spky::ENGINE_BBD;" not in push_n:
        issues.append("LANE_PITCH routing lacks the bbdPart flag that picks STAGES on BBD, 0.5f otherwise")
    return issues


def test_flux_time_host_wiring():
    """TIME reads its raw detent index and FXT_FLUX_TIME stays pinned neutral."""
    here = os.path.dirname(os.path.abspath(__file__))
    cpp = host_source()
    for issue in flux_time_wiring_issues(cpp):
        check(False, issue)


def test_flux_time_guard_rejects_representative_regressions():
    """The TIME guard rejects realistic deck, target, index, and default bugs."""
    here = os.path.dirname(os.path.abspath(__file__))
    cpp = host_source()
    mutations = [
        ("prm(p ? FLUXRATE_B : FLUXRATE_A)",
         "prm(p ? FLUXRATE_A : FLUXRATE_A)", "deck B id"),
        ("spky::FXT_FLUX_TIME, 0.5f", "spky::FXT_FLUX_FB, 0.5f", "FX target"),
        ("int k = spky::kFluxRateOffset + (int)std::lround(getValue());",
         "int k = spky::kFluxRateOffset + spky::flux_division_index(getValue());",
         "reintroduced flux_division_index round-trip"),
        ("configParam<FluxRateQuantity>(\n"
         "                            c.id, rangeOf(c.id).lo, rangeOf(c.id).hi,\n"
         "                            init, lbl);",
         "configParam<FluxRateQuantity>(\n"
         "                            c.id, rangeOf(c.id).lo, rangeOf(c.id).hi,\n"
         "                            0.f, lbl);",
         "hard-coded default"),
    ]
    for before, after, label in mutations:
        check(before in cpp, f"fixture for {label!r} did not match current source")
        mutated = cpp.replace(before, after, 1)
        check(flux_time_wiring_issues(mutated),
              f"TIME guard accepted a {label} regression")


# Derived, not hand-copied: the branch's whole point is that caption words
# live in one place (DYNAMIC_CAPTIONS), so the guard that checks no caption
# word is typed into the C++ must draw from that same table, not a second
# transcription of it that a later DYNAMIC_CAPTIONS row can silently outrun.
# BEND/TIME/SEND/PUSH are static (never state-dependent) captions with no
# DYNAMIC_CAPTIONS row of their own, so they're added explicitly. DIV/MULT
# retired with FLUXRATE_A/B's rename to TIME (task 6, spec 2026-08-09
# hw-control-reduction).
CAPTION_WORDS = tuple(sorted(
    {w for _t, _d, words in g.DYNAMIC_CAPTIONS for w in words}
    | {"BEND", "TIME", "SEND", "PUSH"}))


def caption_wiring_issues(cpp):
    """Return regressions in the one-table-drives-every-caption contract."""
    issues = []
    panel = cpp_scope(cpp, "struct PanelText : Widget")
    if panel is None:
        issues.append("PanelText scope is missing")
        return issues
    panel_n = compact_cpp(panel)

    for word in CAPTION_WORDS:
        if f'"{word}"' in cpp:
            issues.append(f"caption word {word!r} is typed into the C++; "
                          "every word belongs in gen_panel.py")
    for gone in ("sourceCaption(", "sourceCaptionAt(", "attackPitchCaptionAt("):
        if gone in cpp:
            issues.append(f"the retired per-control helper {gone} is back")
    if "for(constauto&d:kDynCaptions)" not in panel_n:
        issues.append("PanelText must resolve captions from kDynCaptions")
    if "module->params[d.driverId].getValue()" not in panel_n:
        issues.append("a dynamic caption must read its own driver parameter")
    if panel_n.count("ctlVisible(module,t[i].id)") != 1:
        issues.append("the caption loop must skip a control that is not the "
                      "one occupying its slot")
    if "Fireflow*module;explicitPanelText(Fireflow*m):module(m){}" not in panel_n:
        issues.append("PanelText must retain its Fireflow module pointer")

    # Not in the brief's verbatim body, added because the mutation test below
    # (also verbatim) mutates the construction site, not the struct scope --
    # without this check that mutation passes uncaught. See task-3 report.
    widget = cpp_scope(cpp, "FireflowWidget(Fireflow* module)")
    if widget is None:
        issues.append("FireflowWidget scope is missing")
    else:
        widget_n = compact_cpp(widget)
        if widget_n.count("newPanelText(module)") != 1:
            issues.append("FireflowWidget must construct PanelText with its module")
    return issues


def test_caption_host_wiring():
    here = os.path.dirname(os.path.abspath(__file__))
    cpp = host_source()
    for issue in caption_wiring_issues(cpp):
        check(False, issue)


def dynamic_flag_issues(cpp):
    """Return regressions in the `dynamic` flag that keeps the caption lookup
    from crossing id spaces.

    PanelCtl.id is a ParamId in kParamCtls but an Input/OutputId in
    kInputCtls/kOutputCtls -- three separate enums that all start at 0.
    MELODY_A (ParamId 5) and GATE_B (OutputId 5) share that number for
    exactly that reason, and the frozen enum order (test_enum_order) forbids
    "fixing" it by moving either id -- every saved .vcv keeps its ids. The
    numbers coinciding is not itself a bug: a guard that only compared the
    raw numbers (pids[target] not in jack-id-set) would fail on
    MELODY_A/GATE_B forever, fix or no fix, since nothing in Fireflow.cpp can
    change what number gen_panel.py assigns either one. What must never
    happen is the caption lookup treating that coincidence as the same slot
    -- so this guard pins the `dynamic` flag that keeps it from doing so:
    kParamCtls resolves dynamic captions, kInputCtls and kOutputCtls never do.
    """
    issues = []
    panel = cpp_scope(cpp, "struct PanelText : Widget")
    if panel is None:
        issues.append("PanelText scope is missing")
        return issues
    panel_n = compact_cpp(panel)
    for required, label in (
        ("captions(kParamCtls,sizeof(kParamCtls)/sizeof(kParamCtls[0]),true);",
         "kParamCtls must resolve dynamic captions (dynamic=true)"),
        ("captions(kInputCtls,sizeof(kInputCtls)/sizeof(kInputCtls[0]),false);",
         "kInputCtls must not resolve captions as ParamIds (dynamic=false)"),
        ("captions(kOutputCtls,sizeof(kOutputCtls)/sizeof(kOutputCtls[0]),false);",
         "kOutputCtls must not resolve captions as ParamIds (dynamic=false)"),
        ("if(dynamic&&!ctlVisible(module,t[i].id))continue;",
         "ctlVisible must be gated on dynamic, or an Input/OutputId reaches it"),
        ("dynamic?caption(t[i]):t[i].label",
         "caption() must be gated on dynamic, or an Input/OutputId reaches it"),
    ):
        if required not in panel_n:
            issues.append(label)
    return issues


def test_dynamic_lookup_stays_inside_the_param_id_space():
    here = os.path.dirname(os.path.abspath(__file__))
    cpp = host_source()
    for issue in dynamic_flag_issues(cpp):
        check(False, issue)


def test_dynamic_flag_guard_rejects_representative_regressions():
    """The dynamic-flag guard rejects reverting to unconditional resolution,
    not merely recognizing today's source."""
    here = os.path.dirname(os.path.abspath(__file__))
    cpp = host_source()
    mutations = [
        ("captions(kInputCtls,  sizeof(kInputCtls)  / sizeof(kInputCtls[0]),  false);",
         "captions(kInputCtls,  sizeof(kInputCtls)  / sizeof(kInputCtls[0]),  true);",
         "kInputCtls resolved as dynamic"),
        ("captions(kOutputCtls, sizeof(kOutputCtls) / sizeof(kOutputCtls[0]), false);",
         "captions(kOutputCtls, sizeof(kOutputCtls) / sizeof(kOutputCtls[0]), true);",
         "kOutputCtls resolved as dynamic"),
        ("if (dynamic && !ctlVisible(module, t[i].id)) continue;",
         "if (!ctlVisible(module, t[i].id)) continue;",
         "ctlVisible ungated"),
        ("dynamic ? caption(t[i]) : t[i].label",
         "caption(t[i])",
         "caption() ungated"),
    ]
    for before, after, label in mutations:
        mutated = cpp.replace(before, after, 1)
        check(dynamic_flag_issues(mutated),
              f"dynamic-flag guard accepted a {label} regression")


def test_caption_guard_rejects_representative_regressions():
    here = os.path.dirname(os.path.abspath(__file__))
    cpp = host_source()
    mutations = [
        ("for (const auto& d : kDynCaptions)", "for (const auto& d : kParamCtls)",
         "table binding"),
        ("module->params[d.driverId].getValue()",
         "module->params[ENGINE_A].getValue()", "per-deck driver binding"),
        ("new PanelText(module)", "new PanelText(nullptr)", "widget module"),
        ("if (dynamic && !ctlVisible(module, t[i].id)) continue;", "",
         "shared-slot caption skip"),
    ]
    for before, after, label in mutations:
        mutated = cpp.replace(before, after, 1)
        check(caption_wiring_issues(mutated),
              f"caption guard accepted a {label} regression")


def attack_pitch_wiring_issues(cpp):
    """Return regressions in the engine-exclusive shared VOICE control."""
    issues = []
    rounded = cpp_scope(
        cpp, "static int roundedEngineState(Fireflow* module, int engineId)")
    selected = cpp_scope(
        cpp, "static bool isBbdSelected(Fireflow* module, int engineId)")
    visible = cpp_scope(cpp, "static bool ctlVisible(Fireflow* m, int id)")
    exclusive = cpp_scope(cpp, "struct SlotVisible : W")
    widget = cpp_scope(cpp, "FireflowWidget(Fireflow* module)")
    # Same re-anchor as source_detune_wiring_issues above: appendContextMenu
    # is now a two-line delegator, the Freeze Attack submenu lives in
    # appendFireflowMenu (review finding IMPORTANT 2).
    menu = cpp_scope(cpp, "static void appendFireflowMenu(Menu* menu, Fireflow* m)")

    expected_rounded = """
static int roundedEngineState(Fireflow* module, int engineId) {
    return module
        ? static_cast<int>(std::round(module->params[engineId].getValue()))
        : 0;
}"""
    expected_selected = """
static bool isBbdSelected(Fireflow* module, int engineId) {
    return roundedEngineState(module, engineId) == 5;
}"""
    if rounded is None or compact_cpp(rounded) != compact_cpp(expected_rounded):
        issues.append("roundedEngineState must round Rack ENG state and preview as Synth")
    if selected is None or compact_cpp(selected) != compact_cpp(expected_selected):
        issues.append("isBbdSelected must recognize only rounded BBD state 5")

    # The ATTACK/STAGES exclusivity rule used to live on the widget itself
    # (engineId/bbdOnly); it now lives in ctlVisible, in the same place the
    # REC/Sampler rule lives, so pin the arms here instead of the retired
    # fields.
    if visible is None:
        issues.append("ctlVisible scope is missing")
    else:
        n = compact_cpp(visible)
        for arm in ("caseATTACK_A:return!isBbdSelected(m,ENGINE_A);",
                    "caseATTACK_B:return!isBbdSelected(m,ENGINE_B);",
                    "caseSTAGES_A:returnisBbdSelected(m,ENGINE_A);",
                    "caseSTAGES_B:returnisBbdSelected(m,ENGINE_B);"):
            if arm not in n:
                issues.append(f"ctlVisible has no ATTACK/STAGES arm: {arm}")

    for label, scope in (("SlotVisible", exclusive),
                         ("context menu", menu)):
        if scope is None:
            issues.append(f"{label} scope is missing")
        elif "inst.engine_id(" in scope:
            issues.append(f"{label} must use Rack ENG state, not inst.engine_id()")
    exclusive_n = compact_cpp(exclusive) if exclusive else ""
    expected_exclusive = """
struct SlotVisible : W {
    Fireflow* fireflow = nullptr;
    int ctlId = 0;

    void step() override {
        this->setVisible(ctlVisible(fireflow, ctlId));
        W::step();
    }
}"""
    if exclusive_n != compact_cpp(expected_exclusive):
        issues.append("SlotVisible must call setVisible from ctlVisible")
    if re.search(r"\bvisible\s*=", exclusive or ""):
        issues.append("SlotVisible must not write Widget::visible directly")

    widget_n = compact_cpp(widget) if widget else ""
    for required, label in (
        ("if(c.id==ATTACK_A||c.id==ATTACK_B||c.id==STAGES_A||c.id==STAGES_B)",
         "ATTACK/STAGES need the exclusive widget branch"),
        ("createParamCentered<SlotVisible<FfKnobSmall>>(pos,module,c.id)",
         "ATTACK/STAGES must use SlotVisible<FfKnobSmall> at their generated position"),
        ("knob->ctlId=c.id;",
         "the shared VOICE widget must set ctlId from the control's own id"),
    ):
        if required not in widget_n:
            issues.append(label)

    menu_n = compact_cpp(menu) if menu else ""
    for part, engine_id, attack_id in (
            ("A", "ENGINE_A", "ATTACK_A"),
            ("B", "ENGINE_B", "ATTACK_B")):
        required = compact_cpp(
            f'if (isBbdSelected(m, {engine_id})) {{'
            f'menu->addChild(createSubmenuItem("BBD {part} — Freeze Attack", "", '
            f'[m](Menu* sub) {{sub->addChild(new ParamMenuSlider('
            f'm->getParamQuantity({attack_id})));}}));}}')
        if menu_n.count(required) != 1:
            issues.append(f"BBD {part} Freeze Attack must bind matching ATTACK state conditionally")
    return issues


def test_attack_pitch_host_wiring():
    """The shared VOICE slot, caption, and menu follow rounded Rack ENG state."""
    here = os.path.dirname(os.path.abspath(__file__))
    cpp = host_source()
    for issue in attack_pitch_wiring_issues(cpp):
        check(False, issue)


def test_attack_pitch_guard_rejects_representative_regressions():
    """The shared VOICE guard rejects state, deck, visibility, and menu bugs."""
    here = os.path.dirname(os.path.abspath(__file__))
    cpp = host_source()
    mutations = [
        ("static int roundedEngineState(Fireflow* module, int engineId)",
         "static int roundedEngineState(const Fireflow* module, int engineId)",
         "Rack Param const incompatibility"),
        ("static bool isBbdSelected(Fireflow* module, int engineId)",
         "static bool isBbdSelected(const Fireflow* module, int engineId)",
         "BBD helper const incompatibility"),
        ("static_cast<int>(std::round(module->params[engineId].getValue()))",
         "static_cast<int>(module->params[engineId].getValue())", "ENG rounding"),
        ("case ATTACK_B: return !isBbdSelected(m, ENGINE_B);",
         "case ATTACK_B: return !isBbdSelected(m, ENGINE_A);",
         "part B widget ENG"),
        ("case STAGES_B: return  isBbdSelected(m, ENGINE_B);",
         "case STAGES_B: return  isBbdSelected(m, ENGINE_A);",
         "STAGES B exclusivity"),
        ("static_cast<int>(std::round(module->params[engineId].getValue()))\n"
         "        : 0;",
         "static_cast<int>(std::round(module->params[engineId].getValue()))\n"
         "        : 5;", "preview fallback"),
        ("return roundedEngineState(module, engineId) == 5;",
         "return roundedEngineState(module, engineId) == 4;",
         "BBD helper on ZAP's slot"),
        ("this->setVisible(ctlVisible(fireflow, ctlId));",
         "visible = true;", "direct overlap visibility"),
        ("getParamQuantity(ATTACK_B)",
         "getParamQuantity(ATTACK_A)", "part B menu quantity"),
    ]
    for before, after, label in mutations:
        mutated = cpp.replace(before, after, 1)
        check(attack_pitch_wiring_issues(mutated),
              f"ATTACK/PITCH guard accepted a {label} regression")


def rec_visibility_issues(cpp):
    """REC may not be offered on an engine where pushParams ignores it."""
    issues = []
    visible = cpp_scope(cpp, "static bool ctlVisible(Fireflow* m, int id)")
    widget = cpp_scope(cpp, "FireflowWidget(Fireflow* module)")
    if visible is None:
        issues.append("ctlVisible scope is missing")
    else:
        n = compact_cpp(visible)
        for arm in ("caseREC_A:returnsamplerDeck(m,ENGINE_A);",
                    "caseREC_B:returnsamplerDeck(m,ENGINE_B);"):
            if arm not in n:
                issues.append(f"ctlVisible has no Sampler arm: {arm}")
    if widget is None:
        issues.append("widget scope is missing")
    else:
        n = compact_cpp(widget)
        if "SlotVisible<FfPadLatch>" not in n:
            issues.append("REC is not built as a slot-visible latch")
        if "SlotVisible<FfKnobSmall>" not in n:
            issues.append("the ATTACK/STAGES pair must use the same mixin")
    return issues


def test_rec_visibility_host_wiring():
    here = os.path.dirname(os.path.abspath(__file__))
    cpp = host_source()
    for issue in rec_visibility_issues(cpp):
        check(False, issue)


def test_rec_visibility_guard_rejects_representative_regressions():
    here = os.path.dirname(os.path.abspath(__file__))
    cpp = host_source()
    mutations = [
        ("case REC_B: return samplerDeck(m, ENGINE_B);",
         "case REC_B: return samplerDeck(m, ENGINE_A);",
         "part B ENG binding"),
        ("SlotVisible<FfPadLatch>", "FfPadLatch", "slot-visible latch"),
    ]
    for before, after, label in mutations:
        mutated = cpp.replace(before, after, 1)
        check(rec_visibility_issues(mutated),
              f"REC visibility guard accepted a {label} regression")


def rec_light_visibility_issues(cpp):
    """The REC LED widgets must hide off-Sampler by asking about the deck's
    ENGINE param id, never a light id: LightId and ParamId are different
    enums that both start at 0, and REC_A_L (LightId 2) collides numerically
    with DENSITY_A (ParamId 2) -- REC_B_L (3) with SMOOTH_A (3). Passing a
    light id into ctlVisible would silently ask about the wrong control, the
    same shape of bug the caption lookup shipped last week (see
    dynamic_flag_issues). samplerDeck is the one shared predicate the pad's
    ctlVisible arm and the LED's SamplerOnly mixin must both call, so the two
    rules cannot drift apart the way test_sampler_deck_predicate_is_single_
    source_of_truth pins separately."""
    issues = []
    visible = cpp_scope(cpp, "static bool ctlVisible(Fireflow* m, int id)")
    mixin = cpp_scope(cpp, "struct SamplerOnly : W")
    widget = cpp_scope(cpp, "FireflowWidget(Fireflow* module)")
    if visible is None:
        issues.append("ctlVisible scope is missing")
    else:
        n = compact_cpp(visible)
        for bad in ("REC_A_L", "REC_B_L", "GATE_A_L", "GATE_B_L"):
            if bad in n:
                issues.append(f"ctlVisible must never be asked about a light id: {bad}")
    if mixin is None:
        issues.append("SamplerOnly<W> scope is missing")
    else:
        expected_mixin = compact_cpp("""
struct SamplerOnly : W {
    Fireflow* fireflow = nullptr;
    int engineId = ENGINE_A;

    void step() override {
        this->setVisible(samplerDeck(fireflow, engineId));
        W::step();
    }
}""")
        if compact_cpp(mixin) != expected_mixin:
            issues.append("SamplerOnly<W> must call setVisible from samplerDeck, "
                          "parallel to SlotVisible/ctlVisible")
    if widget is None:
        issues.append("widget scope is missing")
    else:
        n = compact_cpp(widget)
        if "SamplerOnly<FfLight>" not in n:
            issues.append("REC lights must be built as SamplerOnly<FfLight>")
        if "led->engineId=(c.id==REC_A_L)?ENGINE_A:ENGINE_B;" not in n:
            issues.append("each deck's REC light must bind its own ENGINE_* id")
    return issues


def test_rec_light_visibility_host_wiring():
    here = os.path.dirname(os.path.abspath(__file__))
    cpp = host_source()
    for issue in rec_light_visibility_issues(cpp):
        check(False, issue)


def test_rec_light_visibility_guard_rejects_representative_regressions():
    here = os.path.dirname(os.path.abspath(__file__))
    cpp = host_source()
    mutations = [
        ("led->engineId = (c.id == REC_A_L) ? ENGINE_A : ENGINE_B;",
         "led->engineId = (c.id == REC_A_L) ? ENGINE_A : ENGINE_A;",
         "deck-B light bound to the wrong deck's ENGINE"),
        ("SamplerOnly<FfLight>", "FfLight",
         "REC light built with the bare widget type"),
    ]
    for before, after, label in mutations:
        mutated = cpp.replace(before, after, 1)
        check(rec_light_visibility_issues(mutated),
              f"REC light visibility guard accepted a {label} regression")


def test_sampler_deck_predicate_is_single_source_of_truth():
    """'This deck is running the Sampler' must be written exactly once --
    samplerDeck -- so the REC pad's ctlVisible arm and the REC LED's
    SamplerOnly mixin read the same rule instead of two copies that a later
    edit can silently desync (the ablation-verdict-discipline lesson: an
    unmeasured duplicate is how a residue gets mislabeled)."""
    here = os.path.dirname(os.path.abspath(__file__))
    cpp = host_source()
    check(cpp.count("static bool samplerDeck(Fireflow* m, int engineId)") == 1,
          "samplerDeck must have exactly one definition")
    # Slot 6 since ZAP took slot 4 (2026-12-22); 5 is the BBD's now.
    matches = re.findall(r"roundedEngineState\([^)]*\)\s*==\s*6", cpp)
    check(len(matches) == 1,
          f"'roundedEngineState(...) == 6' must appear exactly once, found {len(matches)}")
    scope = cpp_scope(cpp, "static bool samplerDeck(Fireflow* m, int engineId)")
    if matches and scope is not None:
        check(matches[0] in scope,
              "the lone '== 6' Sampler comparison must live inside samplerDeck")


def test_shuffle_host_wiring():
    """Rack pushes the appended shared knob into the instrument once per
    control update, before either deck can enter STEP and latch that
    control-tick's groove value. The init value lives in init_patch.hpp."""
    here = os.path.dirname(os.path.abspath(__file__))
    cpp = host_source()
    check("inst.set_shuffle(prm(SHUFFLE));" in cpp,
          "Rack SHUFFLE param is not wired to Instrument::set_shuffle")
    shuffle_push = cpp.index("inst.set_shuffle(prm(SHUFFLE));")
    first_step_push = cpp.index("inst.set_step(")
    check(shuffle_push < first_step_push,
          "Rack must push shared SHUFFLE before either FLOW->STEP transition")


def test_sampler_preset_init_snapshot():
    """The approved init values, pinned by NAME. A control that leaves the
    panel takes its entry with it; nothing below it moves. Also covers the
    init-snapshot header's other invariants: no obsolete remembered-form
    state, Fireflow.cpp wiring, and the schema-migration/factory-asset
    contract, none of which the name-based refactor should touch."""
    import gen_panel as gp
    here = os.path.dirname(os.path.abspath(__file__))
    header_path = os.path.join(here, "..", "src", "init_patch.hpp")
    if not os.path.isfile(header_path):
        check(False, "init_patch.hpp missing")
        return
    with open(header_path) as f:
        header = f.read()
    approved = {
        # Transcribed from NewInit.vcvm (2026-08-29), the preset Bastian
        # approved. A second, independent copy of the numbers in gen_panel's
        # INIT_DEFAULTS -- that is what makes this a test: a later hand-edit to
        # either table, or to the generated header, has to disagree with this
        # one. NewInit revises FM-INIT.vcvm (2026-08-21) rather than replacing
        # it: 12 entries below moved, the rest are FM-INIT's.
        #
        # SMOOTH_A/B are plain transcriptions. Under the FF_hw_Init.vcvm
        # snapshot they were the one DERIVED pair, converted by hand from the
        # old absolute-seconds slew law; every snapshot since was saved from a
        # module already running the interval-relative law, so there is nothing
        # left to convert. tests/test_smooth_law.cpp keeps the old patch as its
        # own fixture and stays the gate on the law itself.
        #
        # The MOD-layer depths are NOT transcribed here. They are pinned in
        # test_mod_layer below, where the dead-zone pre-image arithmetic that
        # makes sense of them already lives.
        # RATE_A/B: the preset stored 0.112000011 / 0.163855359 ("2 bars" /
        # "1 bar"); since the RATE window was reshaped on 2026-11-04 those
        # rungs sit at noon and at noon + 1/12.
        "RATE_A": 0.5,
        "SHAPE_A": 0.0,
        "DENSITY_A": 0.604819179,
        "SMOOTH_A": 0.0,
        "RANGE_A": 0.0,
        "MELODY_A": 0.687999368,
        "MOD_A": 0.856628835,
        "TUNE_A": 0.500000179,
        "ATTACK_A": 0.685333312,
        "DECAY_A": 0.609333158,
        "RES_A": 0.0,
        "SUB_A": 0.209333256,
        "SOURCE_A": 0.0,
        "FLUX_A": 0.0,
        "GRIT_A": 0.0,
        # Both decks sit past kLvlCompSplit (0.6), so the level clamps to
        # unity on both and the rest is compressor amount. They no longer
        # share one: deck B is at the top of travel (kCompTop, 0.7 exactly),
        # deck A came off it here and lands at 0.576158. Set by ear on the
        # kCompShape taper.
        "COMP_A": 0.889155984,
        "STEPS_A": 0.0,
        # 3 == Feed. Deck B is Wave (1). No BODY and no SAMPLER deck boots in
        # this patch. (5 and 2 before the 2026-10-28 ENG reorder.)
        "ENGINE_A": 3.0,
        # 0 on deck A, and on a FEED deck DETUNE is also the LANE_SIZE base
        # (SPREAD), so that base boots at 0 too.
        "DETUNE_A": 0.0,
        # Ladder rung 0 == {TwoMotif, Off}. Both decks sit on rung 0 here.
        "SONG_A": 0.0,
        "RATE_B": 0.583333313,
        "SHAPE_B": 0.0,
        "DENSITY_B": 0.386746973,
        "SMOOTH_B": 0.971359313,
        "RANGE_B": 0.0,
        "MELODY_B": 0.671083927,
        "MOD_B": 0.710844219,
        "TUNE_B": 0.304799974,  # -11.712 st; was 0.174666643 before TUNE's left half reached -30 st
        "ATTACK_B": 1.0,
        "DECAY_B": 1.0,
        "RES_B": 0.539999962,
        "SUB_B": 0.662666559,
        "SOURCE_B": 0.404000044,
        "FLUX_B": 0.650667071,
        "GRIT_B": 0.0,
        "COMP_B": 1.0,
        # 8 == step mode with eight steps: the first factory patch that boots a
        # deck stepped on purpose (deck A stays in FLOW).
        "STEPS_B": 8.0,
        "ENGINE_B": 1.0,
        "DETUNE_B": 0.455999434,
        "SONG_B": 0.0,
        # Centre to within a float32 hair: both decks equally in the mix,
        # where FM-INIT leaned to A at 0.384.
        "MORPH": 0.499999762,
        # Off the tempo floor for the first time: 40 + 0.197333470 * 200
        # == 79.47 BPM.
        "TEMPO": 0.197333470,
        "COUPLE": 1.0,
        # 6 == Minor pentatonic, the first factory patch outside the modes
        # group. Fireflow.cpp's WK_KNOBI branch has to READ this value -- it
        # once hard-coded SCALE_LYDIAN, and the module then booted a different
        # scale than the snapshot named; the check below still guards that.
        "SCALE": 6.0,
        # Inside the 0.02 SETL zone, i.e. drift parked at exactly 0.
        "DRIFT": 0.0,
        "REV_SIZE": 0.885333359,
        "REV_DECAY": 0.785541177,
        "REV_TONE": 1.0,
        "REV_DIFF": 0.634667158,
        "CHOKE": 0.0,
        "FILT_A": -0.302811146,
        "FILT_B": -0.064000070,
        "TIDE": 0.1,
        "FLUXRATE_A": 1.0,
        "FLUXRATE_B": 1.0,
        "FLUXFB_A": 0.426666766,
        "FLUXFB_B": 0.790665507,
        "COLOR_A": 1.0,
        "COLOR_B": 0.687095642,
        "LINK_A": 0.0,
        "LINK_B": 0.0,
        # BBD-only, and neither deck boots BBD: stored panel state, not sound.
        "STAGES_A": 1.0,
        "STAGES_B": 0.0,
        "REC_A": 0.0,
        "REC_B": 0.0,
        "REV_MIX_A": 0.772287607,
        "REV_MIX_B": 0.789153814,
        "SHUFFLE": 0.0,
        # Below x1 (0.5): the modulation clock boots slowed down. 0.1 is
        # 32^-0.8 == x1/16 exactly (pace_mult, mod/divisions.h).
        "PACE": 0.099999927,
        # The LANE_MOTION base per deck -- dialled on A, neutral on B.
        "DEPTH_A": 0.365333289,
        "DEPTH_B": 0.5,
        # Centre = off, same reason as CHOKE: a cross-deck control that is on
        # at boot is a surprise, not a feature (spec 2026-07-19
        # pull-chord-gravity, task 6).
        "PULL": 0.0,
        # Centre = unpanned, same reason as PULL: an audible move at boot
        # would be a surprise, not a feature (spec 2026-08-30 pan).
        "PAN_A": 0.0,
        "PAN_B": 0.0,
        "MODD_PAN_A": 0.0,
        "MODD_PAN_B": 0.0,
        # Not in NewInit.vcvm -- these three were reserved pots when it was
        # saved. Typed here from spec 2026-10-18 root-and-wobl-knobs §2:
        # both decks boot in C (0), so today's songs are unchanged, and WOBL
        # boots at the 0.15 the law pinned as a constant until then. The
        # loop below SKIPS names the generator does not know, so leaving
        # these out would have stayed green -- they are here on purpose.
        "ROOT_A": 0.0,
        "ROOT_B": 0.0,
        "REV_MOD": 0.15,
    }
    for name, want in approved.items():
        if name not in gp.INIT_DEFAULTS:
            continue          # control retired by a later task -- see the plan
        check(abs(gp.INIT_DEFAULTS[name] - want) < 1e-6,
              f"{name} init default drifted: {gp.INIT_DEFAULTS[name]} != {want}")

    check("kInitLastBasis" not in header,
          "obsolete remembered-form init state remains")

    cpp = host_source()
    check('#include "init_patch.hpp"' in cpp,
          "Fireflow.cpp does not include the init snapshot")
    check("const float init = initParamDefault(c.id);" in cpp,
          "configControls does not read the indexed init snapshot")
    # SCALE was the one control whose configParam ignored `init` and passed a
    # scale constant, so the module's boot scale and the snapshot could
    # disagree -- and did, for as long as INIT_DEFAULTS said 2 (Mixolydian)
    # while the panel booted Lydian. Read the branch's CODE only: the comment
    # above it names the old constant on purpose.
    scale_branch = cpp.split("configParam<ScaleQuantity>", 1)[1].split(";", 1)[0]
    scale_code = "\n".join(ln for ln in scale_branch.splitlines()
                           if not ln.strip().startswith("//"))
    check("SCALE_LYDIAN" not in scale_code,
          "SCALE's default is hard-coded again instead of read from the snapshot")
    check("init," in scale_code,
          "SCALE's configParam no longer passes the snapshot default")
    check("defaultFor(" not in cpp,
          "legacy split defaultFor table still exists")

    check("lastBasis[" not in cpp,
          "obsolete remembered-form runtime state remains")

    on_reset = cpp.split("void onReset() override {", 1)[1]
    on_reset = on_reset.split("// --- persistence", 1)[0]
    check("smp[p] = SamplerPartState{};" in on_reset,
          "Initialize does not reset sampler edit state")
    check("inst.sampler_clear(p);" in on_reset,
          "Initialize does not empty sampler audio before factory autoload")

    check('json_object_set_new(root, "formSongVersion", json_integer(1));' in cpp,
          "new patches do not carry the FORM/SONG schema marker")
    check('json_object_set_new(root, "linkVersion", json_integer(1));' in cpp,
          "new patches do not carry the LINK schema marker")
    check('json_object_get(root, "formSongVersion")' in cpp,
          "FORM/SONG migration does not check the schema marker")
    check('json_object_get(data, "linkVersion")' in cpp,
          "LINK migration does not check its independent marker")
    check('void fromJson(json_t* module_root) override' in cpp,
          "legacy LINK does not capture raw module params before Rack clamps them")
    check(cpp.count('Module::fromJson(module_root);') == 1,
          "module-level loader must call Rack's base loader exactly once")
    if ('json_object_get(module_root, "params")' in cpp
            and 'Module::fromJson(module_root);' in cpp):
        check(cpp.index('json_object_get(module_root, "params")') <
              cpp.index('Module::fromJson(module_root);'),
              "legacy LINK raw params are read after Rack clamps them")
    check('migrate_legacy_link((float)json_number_value(value_json))' in cpp,
          "legacy LINK migration does not use the raw numeric patch value")
    if ('Module::fromJson(module_root);' in cpp
            and 'params[p ? LINK_B : LINK_A].setValue(migrated[p])' in cpp):
        check(cpp.index('Module::fromJson(module_root);') <
              cpp.index('params[p ? LINK_B : LINK_A].setValue(migrated[p])'),
              "legacy LINK migration is not applied after Rack's base restore")
    check('json_object_get(root, "lastBasis")' in cpp,
          "legacy lastBasis state is not read for migration")
    check('json_object_get(root, "principle")' in cpp,
          "older legacy principle state is not read for migration")
    check("is_modern_form_song_version(" in cpp
          and "version && json_is_integer(version)" in cpp,
          "schema marker type/version is not validated")
    check("json_is_array(bases)" in cpp and "json_is_array(principles)" in cpp
          and "json_is_integer(basis)" in cpp
          and "json_is_integer(principle)" in cpp,
          "legacy arrays and values are not type-checked")
    check("params[p ? SONG_B : SONG_A].setValue((float)rung);" in cpp,
          "legacy FORM value is not migrated onto a matching SONG ladder rung")
    check("spky::song_ladder_at(i).form == migrated.form" in cpp,
          "legacy FORM migration no longer searches the ladder for a match")
    check('configParam<LinkQuantity>(c.id, rangeOf(c.id).lo, rangeOf(c.id).hi, init, lbl);' in cpp,
          "LINK is not configured as unipolar THIN")
    check('return v > 0.005f ? string::f("thin %.0f %%", 100.f * v) : "off";' in cpp,
          "LINK does not display only thin percentage or off")
    check('if (on_zap_deck(*this, LINK_B))\n'
          '            return v > 0.f ? string::f("glitch %.0f %%", 100.f * v) : "off";' in cpp,
          "LINK does not read as GLTCH on a ZAP deck")
    check('configParam<LevelQuantity>(c.id, rangeOf(c.id).lo, rangeOf(c.id).hi, init, lbl);' in cpp,
          "LVL does not carry the quantity that names its squash half")
    check('if (!on_zap_deck(*this, COMP_B)) return ParamQuantity::getDisplayValueString();' in cpp
          and 'string::f("squash %.0f %%", 100.f * (v - split) / (1.f - split))' in cpp,
          "LVL does not read as SQSH on a ZAP deck, and only there")
    check('"drag %.0f %%"' not in cpp,
          "LINK still displays the removed DRAG behavior")
    check('migrate_legacy_link(params[id].getValue())' not in cpp,
          "LINK migration incorrectly reads Rack-clamped parameter values")

    makefile_path = os.path.join(here, "..", "Makefile")
    with open(makefile_path) as f:
        makefile = f.read()
    check("res/factory.wav" in makefile,
          "factory.wav is not included in the VCV distribution")


MONO_ADV = 0.6          # advance width of the monospace face, in ems


def text_w(s, size_mm):
    return len(s) * MONO_ADV * size_mm


def text_span(x, anchor, text, size):
    width = text_w(text, size)
    if anchor == 'end':
        return x - width, x
    if anchor == 'middle':
        return x - width / 2.0, x + width / 2.0
    return x, x + width


def wedge_points(svg):
    """Return the four annulus-corner points from a generated wedge path."""
    pattern = re.compile(
        r'(?:M|L)\s+([0-9.]+)\s+([0-9.]+)|'
        r'A\s+[0-9.]+\s+[0-9.]+\s+0\s+[01]\s+[01]\s+'
        r'([0-9.]+)\s+([0-9.]+)')
    points = []
    for match in pattern.finditer(svg):
        x = match.group(1) or match.group(3)
        y = match.group(2) or match.group(4)
        points.append((float(x), float(y)))
    return points


def test_all_deck_local_geometry_is_exactly_mirrored():
    """One property guard covers every deck-local glyph, label, and field."""
    flip = {'start': 'end', 'end': 'start', 'middle': 'middle'}

    params = {c.enum: c for c in g.RUNTIME_PANEL_PARAMS}
    a_params = [c for c in g.RUNTIME_PANEL_PARAMS if c.enum.endswith('_A')]
    check(len(a_params) > 0, "no deck-A parameters found")
    for a in a_params:
        b_name = a.enum[:-2] + '_B'
        b = params.get(b_name)
        check(b is not None, f"{a.enum}: missing mirror {b_name}")
        if b is None:
            continue
        check(a.kind == b.kind and a.label == b.label,
              f"{a.enum}/{b.enum}: kind or caption differs")
        check(approx(b.x, g.W - a.x) and approx(b.y, a.y),
              f"{a.enum}/{b.enum}: control coordinates are not mirrored")
        al = g.label_of(a)
        bl = g.label_of(b)
        check(approx(bl[0], g.W - al[0]) and approx(bl[1], al[1]),
              f"{a.enum}/{b.enum}: primary label coordinates are not mirrored")
        check(bl[2] == flip[al[2]],
              f"{a.enum}/{b.enum}: anchors {al[2]!r}/{bl[2]!r} are not mirrored")
        check(approx(bl[3], al[3]) and bl[4] == al[4],
              f"{a.enum}/{b.enum}: primary label styling differs")

    lights = {c.enum: c for c in g.LIGHTS}
    for a in (c for c in g.LIGHTS if c.enum.endswith('_A_L')):
        b_name = a.enum[:-4] + '_B_L'
        b = lights.get(b_name)
        check(b is not None, f"{a.enum}: missing mirror {b_name}")
        if b is not None:
            check(a.kind == b.kind and approx(b.x, g.W - a.x) and approx(b.y, a.y),
                  f"{a.enum}/{b.enum}: light coordinates are not mirrored")

    for name, a0, a1, _caption in g.SECTORS:
        a_points = wedge_points(g.wedge_svg(g.RING_CX_A, a0, a1, g.GREEN, False))
        b_points = wedge_points(
            g.wedge_svg(g.W - g.RING_CX_A, a0, a1, g.COPPER, True))
        want_b = sorted((round(g.W - x, 3), round(y, 3)) for x, y in a_points)
        got_b = sorted((round(x, 3), round(y, 3)) for x, y in b_points)
        check(len(a_points) == 4 and got_b == want_b,
              f"{name}: sector path points are not mirrored")

    for a, b in zip(g.part_groups(False), g.part_groups(True)):
        check(approx(b[0], g.W - a[0] - a[2]) and b[1:] == a[1:],
              f"{a[4]}: group record is not mirrored")

    for name in (field[1] for field in g.part_fx_fields(False)):
        a = next(field for field in g.FX_FIELDS if not field[0] and field[1] == name)
        b = next(field for field in g.FX_FIELDS if field[0] and field[1] == name)
        check(approx(b[2], g.W - a[2] - a[4]) and b[3:] == a[3:],
              f"{name}: FX field record is not mirrored")

    a, b = g.PLAY_FIELDS
    check(not a[0] and b[0] and approx(b[1], g.W - a[1] - a[3])
          and b[2:] == a[2:],
          "PLAY field records are not mirrored")


def test_dynamic_caption_geometry_for_every_state():
    """Every state-dependent word stays inside its fieldset and clear of the
    neighbouring glyphs and captions, on both decks. A caption that is only
    correct in one state is not correct."""
    voice_a = next(gr for gr in g.GROUPS if gr[4] == "VOICE" and gr[0] < g.CX)
    voice_b = next(gr for gr in g.GROUPS if gr[4] == "VOICE" and gr[0] > g.CX)

    def label_box(c, word):
        x, y, anchor, size, _colour = g.label_of(c)
        left, right = text_span(x, anchor, word, size)
        return left, y - size, right, y + size * 0.25

    def boxes_clear(a, b, gap=0.0):
        al, at, ar, ab = a
        bl, bt, br, bb = b
        return ar + gap <= bl or br + gap <= al or ab + gap <= bt or bb + gap <= at

    for target in ("SOURCE", "SUB", "DECAY", "RES", "FILT", "ATTACK"):
        words = g.dynamic_words(target)
        for suffix, box in (("_A", voice_a), ("_B", voice_b)):
            source = ctl(target + suffix)
            for state, word in enumerate(words):
                bounds = label_box(source, word)
                left, top, right, bottom = bounds
                check(left >= box[0] + 0.5 and right <= box[0] + box[2] - 0.5
                      and top >= box[1] + 0.5 and bottom <= box[1] + box[3] - 0.5,
                      f"{target}{suffix} state {state} {word} leaves VOICE: {bounds}")
                for base in ("ATTACK", "DECAY", "RES", "SUB", "FILT", "SOURCE"):
                    if base == target:
                        continue
                    other = ctl(base + suffix)
                    # Caption rectangle against the neighbouring circular control.
                    near_x = min(max(other.x, left), right)
                    near_y = min(max(other.y, top), bottom)
                    distance = math.hypot(near_x - other.x, near_y - other.y)
                    check(distance >= g.GLYPH_R[other.kind] + 0.3,
                          f"{target}{suffix} {word} crowds {other.enum} control")
                    widest = max(g.dynamic_words(base) or [other.label], key=len)
                    other_bounds = label_box(other, widest)
                    check(boxes_clear(bounds, other_bounds, 0.8),
                          f"{target}{suffix} {word} crowds {other.enum} label")


def test_panel_texts_stay_on_the_plate():
    for t in g.TEXTS:
        check(1.0 <= t[0] <= g.W - 1.0 and 1.0 <= t[1] <= g.Hh - 1.0,
              f"panel text {t[-1]!r} off plate at ({t[0]:.2f}, {t[1]:.2f})")


def test_header_carries_text_anchor():
    """The SVG preview and Rack must align these the same way; the C++ can only
    do that if the generated table ships the anchor."""
    h = g.header()
    check("unsigned char anchor; const char* str;" in h,
          "PanelTxt has no anchor column")
    here = os.path.dirname(os.path.abspath(__file__))
    cpp = host_source()
    check("alignOf(t.anchor)" in cpp,
          "the kPanelTexts draw loop ignores the anchor column")


def test_vcv_tape_memory_is_heap_backed_stereo_storage():
    here = os.path.dirname(os.path.abspath(__file__))
    cpp = host_source()
    check('std::vector<float> echoMem[spky::PART_COUNT][2];' in cpp,
          "VCV tape memory is not heap-backed stereo storage")
    check('float echo[spky::PART_COUNT][spky::Flux::kMaxSamples]' not in cpp,
          "VCV still embeds the tape arena by value in every Module")


def test_steps_knob_carries_the_mode():
    """STEP's pad is gone: 0 on the STEPS knob IS flow mode, and the host
    derives the boolean from the count instead of reading a second control."""
    import gen_panel as gp
    names = {c.enum for c in gp.PARAMS}
    check("STEP_A" not in names and "STEP_B" not in names,
          "STEP pads still exist")
    steps = [c for c in gp.PARAMS if c.enum == "STEPS_A"]
    check(len(steps) == 1 and steps[0].kind == gp.KNOBI,
          "STEPS_A missing or no longer an integer knob")
    cpp = host_source()
    # The range now lives in the generated table (control/params.hpp), which
    # configControls() reads; check both ends of that hand-off.
    check(gp.param_range(steps[0]) == ("0.f", "16.f", True),
          "STEPS is not generated over 0..16")
    check('configParam(c.id, rangeOf(c.id).lo, rangeOf(c.id).hi, init, "Steps")' in cpp,
          "STEPS is not configured from the range table")
    check("inst.set_step(p, steps > 0, steps)" in cpp,
          "set_step no longer derives its mode from the count")
    check("STEP_A" not in cpp, "Fireflow.cpp still references STEP_A")


def test_init_defaults_are_generated_from_names():
    """init_patch.hpp is emitted from INIT_DEFAULTS, keyed by param name, so
    removing a param cannot leave a stale positional value behind."""
    import gen_panel as gp
    here = os.path.dirname(os.path.abspath(__file__))
    header = open(os.path.join(here, "..", "src", "init_patch.hpp")).read()
    check("GENERATED by res/gen_panel.py" in header,
          "init_patch.hpp is not marked generated")
    missing = [c.enum for c in gp.PARAMS if c.enum not in gp.INIT_DEFAULTS]
    check(not missing, f"params without an INIT_DEFAULTS entry: {missing}")
    extra = [k for k in gp.INIT_DEFAULTS if k not in {c.enum for c in gp.PARAMS}]
    check(not extra, f"INIT_DEFAULTS entries for params that do not exist: {extra}")
    for c in gp.PARAMS:
        check(f"// {c.enum}\n" in header or f"// {c.enum}" in header,
              f"{c.enum} missing from the emitted table")

    # The checks above only look for the NAME comments and the marker string
    # -- none of them read the numbers the emitter actually wrote. Parse the
    # real kInitParamDefaults[] out of the header (the array the firmware
    # indexes by ParamId) and check both its values AND its order against
    # INIT_DEFAULTS/PARAMS, so an emitter bug (bad lookup, transposed line,
    # precision loss) can't silently ship a wrong array while every check
    # above still passes.
    match = re.search(r"kInitParamDefaults\[\]\s*=\s*\{(.*?)\};", header, re.DOTALL)
    check(match is not None, "kInitParamDefaults array missing from init_patch.hpp")
    if match is not None:
        entries = []
        for line in match.group(1).splitlines():
            m = re.match(r"\s*([-0-9.eE]+)f?,\s*//\s*(\w+)", line)
            if m:
                entries.append((m.group(2), float(m.group(1))))
        want_order = [c.enum for c in gp.PARAMS]
        got_order = [name for name, _ in entries]
        check(got_order == want_order,
              f"kInitParamDefaults order drifted from PARAMS order: "
              f"{got_order} != {want_order}")
        for name, value in entries:
            if name in gp.INIT_DEFAULTS:
                check(abs(value - gp.INIT_DEFAULTS[name]) < 1e-6,
                      f"kInitParamDefaults[{name}] emitted {value}, "
                      f"INIT_DEFAULTS has {gp.INIT_DEFAULTS[name]}")


def test_comp_knob_is_level_then_compressor():
    """COMP was a volume control in practice. The knob says so now, and the
    compressor lives in its top two fifths with make-up."""
    import gen_panel as gp
    comp = [c for c in gp.PARAMS if c.enum == "COMP_A"][0]
    check(comp.label == "LVL", f"COMP_A still prints {comp.label!r}")
    here = os.path.dirname(os.path.abspath(__file__))
    cpp = host_source()
    check("kLvlCompSplit" in cpp, "no zone split constant in the host")
    check("inst.set_part_level(" in cpp, "the host never sets a part level")


def test_lvl_comp_split_and_formulas_agree_across_host_and_bench():
    """LVL/COMP's zone split (kLvlCompSplit/kCompTop) and its level/comp
    formulas exist in two places: Fireflow.cpp (what Rack actually runs) and
    bench/audition/init_patch.cpp (the only copy a doctest can reach --
    Fireflow.cpp lives inside a Rack Module, unreachable from the engine test
    suite). This scrapes both files' source text and requires the split
    constants' values and both formulas to match exactly, so a hand-edit to
    only one copy fails loudly here instead of shipping a Rack build that
    disagrees with its own test coverage.

    Each extraction below is asserted to find exactly one match per file --
    zero matches (the extraction quietly finding nothing) is treated as a
    failure, not a pass: a scraper that matches nothing must not report
    success.

    Deliberately NOT a call to consolidate the two copies into a shared
    helper -- the codebase mirrors this logic on purpose (see the GRIT
    dead-zone guard above, same pattern).
    """
    here = os.path.dirname(os.path.abspath(__file__))
    host_cpp = host_source()
    bench_path = os.path.join(here, "..", "..", "..", "bench", "audition",
                               "init_patch.cpp")
    with open(bench_path, encoding="utf-8") as f:
        bench_cpp = f.read()

    def const_value(source, name, label):
        matches = re.findall(name + r"\s*=\s*([\d.]+f?)", source)
        check(len(matches) == 1,
              f"{label}: expected exactly one {name} declaration, "
              f"found {len(matches)} ({matches!r})")
        return matches[0].rstrip("f") if len(matches) == 1 else None

    for const in ("kLvlCompSplit", "kCompTop", "kCompShape"):
        host_v = const_value(host_cpp, const, "Fireflow.cpp")
        bench_v = const_value(bench_cpp, const, "bench/audition/init_patch.cpp")
        if host_v is not None and bench_v is not None:
            check(float(host_v) == float(bench_v),
                  f"{const} disagrees: Fireflow.cpp={host_v} "
                  f"bench/audition/init_patch.cpp={bench_v}")

    needles = {
        "level formula": compact_cpp(
            "std::min(1.f,lvlKnob/kLvlCompSplit)"),
        "comp formula": compact_cpp(
            "lvlKnob<=kLvlCompSplit?0.f:kCompTop*std::pow("
            "(lvlKnob-kLvlCompSplit)/(1.f-kLvlCompSplit),kCompShape)"),
    }
    host_n, bench_n = compact_cpp(host_cpp), compact_cpp(bench_cpp)
    for label, needle in needles.items():
        check(host_n.count(needle) == 1,
              f"Fireflow.cpp: expected exactly one {label}, found "
              f"{host_n.count(needle)} matching {needle!r}")
        check(bench_n.count(needle) == 1,
              f"bench/audition/init_patch.cpp: expected exactly one "
              f"{label}, found {bench_n.count(needle)} matching {needle!r}")


def test_comp_zone_makeup_rises_evenly_across_its_travel():
    """The LVL/COMP knob's top zone must not dump its loudness into the last
    few degrees of travel.

    Comp::update_curve makes make-up gain strongly superlinear in the amount,
    so mapping the zone linearly concentrates the gain at the top: at the
    original 0.8 split with a linear ramp, one twentieth of knob travel was
    worth 1.1 dB at the bottom of the zone and 5.7 dB at the very top, which
    is why the knob felt like it pulled away at the end.

    This recomputes the actual curve from BOTH sides -- the zone constants
    scraped from Fireflow.cpp and the make-up law's coefficients scraped from
    engine/fx/comp.cpp -- and requires the per-step loudness to stay in a
    narrow band. It therefore fails if either the host mapping or the engine's
    compressor law drifts away from the other, which a formula-text scrape
    alone cannot see. Every extraction asserts exactly one match: a scraper
    that finds nothing must not report success.
    """
    here = os.path.dirname(os.path.abspath(__file__))

    def one(source, pattern, label):
        matches = re.findall(pattern, source)
        check(len(matches) == 1,
              f"{label}: expected exactly one match for {pattern!r}, "
              f"found {len(matches)} ({matches!r})")
        return float(matches[0].rstrip("f")) if len(matches) == 1 else None

    host = host_source()
    with open(os.path.join(here, "..", "..", "..", "engine", "fx", "comp.cpp"),
              encoding="utf-8") as f:
        comp = f.read()

    split = one(host, r"kLvlCompSplit\s*=\s*([\d.]+f?)", "Fireflow.cpp")
    top = one(host, r"kCompTop\s*=\s*([\d.]+f?)", "Fireflow.cpp")
    shape = one(host, r"kCompShape\s*=\s*([\d.]+f?)", "Fireflow.cpp")
    # comp.cpp's make-up law: _thr_db = -32 * a, ratio = 1 + 9 * a * a,
    # _makeup_db = -_thr_db * (1 - 1/ratio) * kMakeupComp.
    thr = one(comp, r"_thr_db\s*=\s*-([\d.]+f?)\s*\*\s*a;", "comp.cpp")
    rat = one(comp, r"ratio\s*=\s*1\.f\s*\+\s*([\d.]+f?)\s*\*\s*a\s*\*\s*a;",
              "comp.cpp")
    mk = one(comp, r"kMakeupComp\s*=\s*([\d.]+f?)", "comp.cpp")
    if None in (split, top, shape, thr, rat, mk):
        return

    def makeup_db(a):
        return thr * a * (1.0 - 1.0 / (1.0 + rat * a * a)) * mk

    # Walk the zone in steps of 1/20th of the FULL knob travel -- the unit the
    # hand feels, not a fraction of the zone, so a narrower zone is correctly
    # punished for being steeper.
    kStep = 0.05
    steps = int(round((1.0 - split) / kStep))
    check(steps >= 4,
          f"the comp zone is only {1.0 - split:.2f} of travel ({steps} steps "
          f"of {kStep}) -- too narrow to distribute make-up evenly")
    if steps < 2:
        return
    db = [makeup_db(top * (i / steps) ** shape) for i in range(steps + 1)]
    deltas = [db[i + 1] - db[i] for i in range(steps)]

    check(max(deltas) <= 3.0,
          f"the steepest 1/20th of LVL/COMP travel is worth "
          f"{max(deltas):.2f} dB of make-up (limit 3.0) -- the top of the "
          f"knob jumps in loudness")
    check(max(deltas) / min(deltas) <= 2.0,
          f"make-up is unevenly distributed across the comp zone: steepest "
          f"step {max(deltas):.2f} dB vs shallowest {min(deltas):.2f} dB, "
          f"ratio {max(deltas) / min(deltas):.2f} (limit 2.0)")


def test_couple_zone_split_and_formula_agree_across_host_and_bench():
    """COUPLE's zone split (kCoupleZoneSplit) and its two-zone formula --
    below the split SYNC is off and couple sweeps 0..1 in the FREE world,
    above it SYNC is on and couple sweeps 0..1 in the GRID world -- exist in
    two places: Fireflow.cpp (what Rack actually runs) and
    bench/audition/init_patch.cpp (the only copy a doctest can reach --
    Fireflow.cpp lives inside a Rack Module, unreachable from the engine test
    suite). This scrapes both files' source text and requires the split
    constant's value and the formula to match exactly, so a hand-edit to only
    one copy fails loudly here instead of shipping a Rack build that
    disagrees with its own test coverage.

    Each extraction below is asserted to find exactly one match per file --
    zero matches (the extraction quietly finding nothing) is treated as a
    failure, not a pass: a scraper that matches nothing must not report
    success.

    Deliberately NOT a call to consolidate the two copies into a shared
    helper -- the codebase mirrors this logic on purpose (see the GRIT
    dead-zone and LVL/COMP guards above, same pattern).
    """
    here = os.path.dirname(os.path.abspath(__file__))
    host_cpp = host_source()
    bench_path = os.path.join(here, "..", "..", "..", "bench", "audition",
                               "init_patch.cpp")
    with open(bench_path, encoding="utf-8") as f:
        bench_cpp = f.read()

    def const_value(source, name, label):
        matches = re.findall(name + r"\s*=\s*([\d.]+f?)", source)
        check(len(matches) == 1,
              f"{label}: expected exactly one {name} declaration, "
              f"found {len(matches)} ({matches!r})")
        return matches[0].rstrip("f") if len(matches) == 1 else None

    host_v = const_value(host_cpp, "kCoupleZoneSplit", "Fireflow.cpp")
    bench_v = const_value(bench_cpp, "kCoupleZoneSplit",
                           "bench/audition/init_patch.cpp")
    if host_v is not None and bench_v is not None:
        check(float(host_v) == float(bench_v),
              f"kCoupleZoneSplit disagrees: Fireflow.cpp={host_v} "
              f"bench/audition/init_patch.cpp={bench_v}")

    needles = {
        "zone test": compact_cpp("grid=coupleKnob>=kCoupleZoneSplit"),
        "two-zone formula": compact_cpp(
            "grid?(coupleKnob-kCoupleZoneSplit)/(1.f-kCoupleZoneSplit)"
            ":coupleKnob/kCoupleZoneSplit"),
    }
    host_n, bench_n = compact_cpp(host_cpp), compact_cpp(bench_cpp)
    for label, needle in needles.items():
        check(host_n.count(needle) == 1,
              f"Fireflow.cpp: expected exactly one {label}, found "
              f"{host_n.count(needle)} matching {needle!r}")
        check(bench_n.count(needle) == 1,
              f"bench/audition/init_patch.cpp: expected exactly one "
              f"{label}, found {bench_n.count(needle)} matching {needle!r}")


def test_drift_knob_settles_at_its_left_stop():
    """SETL was drift-to-zero plus a glide. It lives at the end of the axis
    it always belonged to, and fires once on entry, not every tick."""
    import gen_panel as gp
    check("SETTLE" not in {c.enum for c in gp.PARAMS},
          "the SETL pad still exists")
    here = os.path.dirname(os.path.abspath(__file__))
    cpp = host_source()
    check("kDriftSettleZone" in cpp, "no settle zone constant in the host")
    check("driftSettled" in cpp, "settle is not edge-triggered")
    check("params[SETTLE]" not in cpp, "Fireflow.cpp still reads a SETTLE param")


def test_drift_settle_zone_and_formula_agree_across_host_and_bench():
    """DRIFT's settle zone (kDriftSettleZone) and its zone-mapped formula --
    at or below the zone the knob is the old SETL pad's left stop and drift
    is pinned to 0, above it drift sweeps 0..1 across the rest of the axis --
    exist in two places: Fireflow.cpp (what Rack actually runs) and
    bench/audition/init_patch.cpp (the only copy a doctest can reach --
    Fireflow.cpp lives inside a Rack Module, unreachable from the engine test
    suite). This scrapes both files' source text and requires the zone
    constant's value and the formula to match exactly, so a hand-edit to only
    one copy fails loudly here instead of shipping a Rack build that
    disagrees with its own test coverage.

    Each extraction below is asserted to find exactly one match per file --
    zero matches (the extraction quietly finding nothing) is treated as a
    failure, not a pass: a scraper that matches nothing must not report
    success.

    Deliberately NOT a call to consolidate the two copies into a shared
    helper -- the codebase mirrors this logic on purpose (see the GRIT
    dead-zone, LVL/COMP and COUPLE guards above, same pattern). The bench
    copy deliberately does NOT call inst.settle(): apply_init_patch() applies
    a snapshot once, so there is no "edge" to detect (see
    bench/audition/init_patch.cpp's comment at the DRIFT block).
    """
    here = os.path.dirname(os.path.abspath(__file__))
    host_cpp = host_source()
    bench_path = os.path.join(here, "..", "..", "..", "bench", "audition",
                               "init_patch.cpp")
    with open(bench_path, encoding="utf-8") as f:
        bench_cpp = f.read()

    def const_value(source, name, label):
        matches = re.findall(name + r"\s*=\s*([\d.]+f?)", source)
        check(len(matches) == 1,
              f"{label}: expected exactly one {name} declaration, "
              f"found {len(matches)} ({matches!r})")
        return matches[0].rstrip("f") if len(matches) == 1 else None

    host_v = const_value(host_cpp, "kDriftSettleZone", "Fireflow.cpp")
    bench_v = const_value(bench_cpp, "kDriftSettleZone",
                           "bench/audition/init_patch.cpp")
    if host_v is not None and bench_v is not None:
        check(float(host_v) == float(bench_v),
              f"kDriftSettleZone disagrees: Fireflow.cpp={host_v} "
              f"bench/audition/init_patch.cpp={bench_v}")

    needles = {
        "zone-mapped formula": compact_cpp(
            "(driftKnob-kDriftSettleZone)/(1.f-kDriftSettleZone)"),
    }
    host_n, bench_n = compact_cpp(host_cpp), compact_cpp(bench_cpp)
    for label, needle in needles.items():
        check(host_n.count(needle) == 1,
              f"Fireflow.cpp: expected exactly one {label}, found "
              f"{host_n.count(needle)} matching {needle!r}")
        check(bench_n.count(needle) == 1,
              f"bench/audition/init_patch.cpp: expected exactly one "
              f"{label}, found {bench_n.count(needle)} matching {needle!r}")


def test_fixed_values_and_dead_controls():
    """PUSH and SMEAR become constants; SPOT dies; DRIVE_A/B was never
    wired to anything and leaves with its menu entry. WOBL (REV_MOD) was a
    constant too until spec 2026-10-18 root-and-wobl-knobs gave it its knob
    back, so it is no longer on the dead list."""
    import gen_panel as gp
    names = {c.enum for c in gp.PARAMS}
    for dead in ("MASTER_DRIVE", "SPOT", "REV_SMEAR",
                 "DRIVE_A", "DRIVE_B"):
        check(dead not in names, f"{dead} still exists")
    check(gp.HIDDEN_PARAMS == [], "HIDDEN_PARAMS is not empty")
    here = os.path.dirname(os.path.abspath(__file__))
    cpp = host_source()
    check("set_master_drive(0.40f)" in cpp, "PUSH is not pinned to 0.40")
    check("DriveQuantity" not in cpp, "the dead Drive quantity is still here")
    check("inst.spot()" not in cpp, "SPOT is still wired in the host")


def test_fixed_values_agree_across_host_and_bench():
    """PUSH/SMEAR/WOBL lost their knobs (spec 2026-08-09 hw-control-reduction
    task 9, "push steht immer auf 0.4", "smear ... 0.3 sowas", "wobbel fest
    auf .1 - .2") and became literal constants at the two call sites that used
    to read a param: Fireflow.cpp (what Rack actually runs) and
    bench/audition/init_patch.cpp (the only copy a doctest can reach --
    Fireflow.cpp lives inside a Rack Module, unreachable from the engine test
    suite). This scrapes both files' source text and requires the literals
    to match exactly (two since WOBL got its knob back, spec 2026-10-18
    root-and-wobl-knobs -- its reads are pinned below the loop instead), so
    a hand-edit to only one copy fails loudly
    here instead of shipping a Rack build that disagrees with its own test
    coverage.

    Each extraction below is asserted to find exactly one match per file --
    zero matches (the extraction quietly finding nothing) is treated as a
    failure, not a pass: a scraper that matches nothing must not report
    success.

    Deliberately NOT a call to consolidate the two copies into a shared
    helper -- the codebase mirrors this logic on purpose (see the GRIT
    dead-zone, LVL/COMP, COUPLE and DRIFT guards above, same pattern).
    """
    here = os.path.dirname(os.path.abspath(__file__))
    host_cpp = host_source()
    bench_path = os.path.join(here, "..", "..", "..", "bench", "audition",
                               "init_patch.cpp")
    with open(bench_path, encoding="utf-8") as f:
        bench_cpp = f.read()

    def call_value(source, fn, label):
        matches = re.findall(re.escape(fn) + r"\(([\d.]+)f?\)", source)
        check(len(matches) == 1,
              f"{label}: expected exactly one {fn}(...) call with a literal "
              f"argument, found {len(matches)} ({matches!r})")
        return matches[0] if len(matches) == 1 else None

    for fn, want in (("set_master_drive", 0.40),
                      ("set_reverb_smear", 0.30)):
        host_v = call_value(host_cpp, fn, "Fireflow.cpp")
        bench_v = call_value(bench_cpp, fn, "bench/audition/init_patch.cpp")
        if host_v is not None and bench_v is not None:
            check(float(host_v) == float(bench_v),
                  f"{fn} disagrees: Fireflow.cpp={host_v} "
                  f"bench/audition/init_patch.cpp={bench_v}")
            check(float(host_v) == want,
                  f"{fn} is {host_v}, want {want} (spec 2026-08-09 "
                  f"hw-control-reduction task 9)")

    # WOBL left the literal list (spec 2026-10-18 root-and-wobl-knobs §2.2):
    # both copies now read the REV_MOD parameter, and its 0.15 boot value
    # lives in the init snapshot (the `approved` dict pins it). Each read is
    # required exactly once, and no literal set_reverb_mod(...) may survive
    # in either copy -- a constant left behind beside the read would win or
    # lose depending on which line runs last.
    law_path = os.path.join(here, "..", "..", "..", "control",
                            "control_law.h")
    with open(law_path, encoding="utf-8") as f:
        law_n = compact_cpp(f.read())
    bench_n = compact_cpp(bench_cpp)
    for label, src, needle in (
            ("control/control_law.h", law_n, "set_reverb_mod(prm(REV_MOD))"),
            ("bench/audition/init_patch.cpp", bench_n,
             "set_reverb_mod(value(REV_MOD))")):
        n = src.count(compact_cpp(needle))
        check(n == 1, f"{label}: expected exactly one {needle}, found {n}")
    for label, src in (("Fireflow.cpp + control_law.h", host_cpp),
                       ("bench/audition/init_patch.cpp", bench_cpp)):
        lits = re.findall(r"set_reverb_mod\(([\d.]+)f?\)", src)
        check(lits == [], f"{label}: WOBL is still a literal: {lits!r}")


def test_mod_layer():
    """Spec 2026-08-22 mod-latch-layer: 50 depth targets + MODBTN appended
    LAST, engine-backed inits carried over, everything else 0 unless the
    factory patch dials it (gen_panel's INIT_MOD_KNOBS). PAN (spec
    2026-08-30 pan) is deck target #22, added after this test's own count
    was written -- the arithmetic below (2*deck + cent) still derives the
    total, only the pinned numbers moved."""
    deck = g.MOD_DECK_TARGETS
    cent = g.MOD_CENTER_TARGETS
    check(len(deck) == 22, f"deck targets: {len(deck)} != 22")
    check(len(cent) == 6, f"center targets: {len(cent)} != 6")
    # the appended block is PARAMS' tail, MODBTN first
    tail = [c.enum for c in g.PARAMS[-(1 + 2 * len(deck) + len(cent)):]]
    check(tail[0] == "MODBTN", f"tail starts {tail[0]}, not MODBTN")
    for base, _k, _s, _i in deck:
        check(f"MODD_{base}_A" in tail and f"MODD_{base}_B" in tail,
              f"MODD_{base} pair missing from PARAMS tail")
    for base, _k, _s, _i in cent:
        check(f"MODD_{base}" in tail, f"MODD_{base} missing from PARAMS tail")
    # inits: engine-backed carry the booted _tdepth values, all else 0 --
    # except where the factory patch dials a HOST depth on top. Since
    # 2026-08-22 mod-sh-split the DEPTH and the KNOB POSITION are two
    # different numbers -- depth_of() dead-zones noon and rescales the rest,
    # so INIT_DEFAULTS stores the PRE-IMAGE (0.7 -> 0.712) and the engine
    # still receives 0.7. The table's own init stays the depth; only the
    # stored default is the pre-image, and it is checked through the
    # generator's own inverse so the two cannot drift apart here.
    want = {"SOURCE": 1.0, "DEPTH": 0.7, "FILT": 0.55}
    # Retyped from NewInit.vcvm (2026-08-29), not read back from
    # g.INIT_MOD_KNOBS: this is the second, independent copy that makes the
    # check a test, the same role the `approved` dict plays for the panel
    # values. A preset stores knob space already, so these are raw knob
    # positions with no pre-image arithmetic applied -- which is also why
    # only HOST faces may appear here (checked below): a dialled TDEPTH or
    # FXDEPTH face would have to be a pre-image and would silently disagree
    # with the loop above it.
    dialled = {
        "MODD_SUB_B": 0.885333300,
        "MODD_DETUNE_A": 0.298666626,
        "MODD_DETUNE_B": 0.250666678,
        "MODD_MORPH": 0.279517978,
        "MODD_REV_DIFF": 0.442666322,
    }
    check(set(g.INIT_MOD_KNOBS) == set(dialled),
          f"INIT_MOD_KNOBS names moved: {sorted(g.INIT_MOD_KNOBS)}")
    for name, v in dialled.items():
        check(abs(g.INIT_DEFAULTS[name] - v) < 1e-9,
              f"INIT_DEFAULTS[{name}] != {v}")
    engine_backed = {f"MODD_{b}{sfx}" for b, k, _s, _i in deck
                     if k != "HOST" for sfx in ("_A", "_B")}
    engine_backed |= {f"MODD_{b}" for b, k, _s, _i in cent if k != "HOST"}
    for name in dialled:
        check(name not in engine_backed,
              f"{name} is engine-backed: a dialled default must be a "
              f"_depth_knob pre-image, not a raw knob position")
    for base, kind, _s, init in deck:
        expect = want.get(base, 0.0)
        check(abs(init - expect) < 1e-9, f"{base} init {init} != {expect}")
        knob = g._depth_knob(expect)
        for sfx in ("_A", "_B"):
            name = f"MODD_{base}{sfx}"
            if name in dialled:
                continue
            check(abs(g.INIT_DEFAULTS[name] - knob) < 1e-9,
                  f"INIT_DEFAULTS[{name}] != {knob}")
    # and the pre-image really is the inverse: the arithmetic here is the
    # generator's, so this pins the numbers the C++ side asserts too
    # (tests/test_mod_layer.cpp: 0.7 -> 0.712, 0.55 -> 0.568, 1.0 -> 1.0).
    check(abs(g._depth_knob(0.7) - 0.712) < 1e-9, "0.7 pre-image != 0.712")
    check(abs(g._depth_knob(0.55) - 0.568) < 1e-9, "0.55 pre-image != 0.568")
    check(g._depth_knob(1.0) == 1.0, "1.0 pre-image != 1.0")
    check(g._depth_knob(0.0) == 0.0, "noon pre-image != 0")
    for base, _k, _s, init in cent:
        check(init == 0.0, f"center {base} table init must be 0")
        if f"MODD_{base}" not in dialled:
            check(g.INIT_DEFAULTS[f"MODD_{base}"] == 0.0,
                  f"center {base} boots off noon without being dialled")
    check(g.INIT_DEFAULTS["MODBTN"] == 0.0, "MODBTN boots unlatched")
    # the pitch anchor: no target may sit on LANE_PITCH via the engine table
    for base, kind, slot, _i in deck + cent:
        if kind == "TDEPTH":
            check(slot != 2, f"{base}: TDEPTH on LANE_PITCH is forbidden (anchor)")
    # excluded faces never grew a depth
    for base in ("GRIT", "FLUXRATE", "STAGES", "MOD", "TEMPO", "SHUFFLE",
                 "PACE", "DRIFT", "COUPLE", "CHOKE", "SCALE", "STEPS",
                 "SONG", "ENGINE", "REC",
                 # spec 2026-10-18 root-and-wobl-knobs §5: ROOT joins SCALE;
                 # WOBL has no MOD_CENTER_TARGETS row.
                 "ROOT", "REV_MOD"):
        check(f"MODD_{base}_A" not in g.INIT_DEFAULTS
              and f"MODD_{base}" not in g.INIT_DEFAULTS,
              f"excluded face {base} has a depth param")
    # emission reached the header
    here = os.path.dirname(os.path.abspath(__file__))
    src = open(os.path.join(here, "..", "src", "generated_panel.hpp")).read()
    check("kModLayer" in src, "kModLayer missing from generated_panel.hpp")
    check(src.count("MODK_HOST") >= 1 and "struct ModTarget" in src,
          "ModTarget/ModKind missing from generated_panel.hpp")
    check(len(re.findall(r"\{\s*\w+, MODD_", src)) == 50,
          f"kModLayer row count != 50")


def test_committed_files_match_the_generator():
    """Every assertion above runs g.svg()/g.header() IN MEMORY -- none of
    them would notice gen_panel.py being edited without being re-run, which
    would leave the plugin compiling against a stale header while every
    guard here still passes (review finding IMPORTANT 5). So: compare
    the committed artifacts byte-for-byte against a fresh generator run.
    test_hw_panel.py carries the same check for the hardware draft.
    init_patch.hpp already gets an equivalent (if differently-shaped) check
    in test_init_defaults_are_generated_from_names above, so it is included
    here too for the same reason, not left out."""
    here = os.path.dirname(os.path.abspath(__file__))
    root = os.path.dirname(here)
    for path, produced in (
            (os.path.join(here, "Fireflow.svg"), g.svg()),
            (os.path.join(root, "src", "generated_panel.hpp"), g.header()),
            (os.path.join(root, "src", "init_patch.hpp"), g.init_patch_header()),
            (os.path.join(root, "..", "..", "control", "params.hpp"),
             g.control_params_header())):
        if not os.path.exists(path):
            FAILS.append("%s is missing -- run res/gen_panel.py" % path)
            continue
        with open(path) as f:
            on_disk = f.read()
        check(on_disk == produced,
              "%s differs from the generator's output -- it was hand-edited, "
              "or the generator was changed without re-running it" % path)


def _fnv1a32(data):
    h = 0x811C9DC5
    for b in data:
        h = ((h ^ b) * 0x01000193) & 0xFFFFFFFF
    return h


def test_param_layout_hash_is_emitted_and_sensitive():
    """kParamLayoutHash gates the firmware's saved snapshot: it must exist in
    the committed params.hpp, equal an independent recomputation from the
    kParamRange rows that same file carries, and move when a name, a bound or
    a snap flag moves."""
    here = os.path.dirname(os.path.abspath(__file__))
    path = os.path.join(here, "..", "..", "..", "control", "params.hpp")
    with open(path) as f:
        src = f.read()
    m = re.search(r"kParamLayoutHash\s*=\s*0x([0-9A-Fa-f]{8})u;", src)
    check(m is not None, "control/params.hpp has no kParamLayoutHash")
    if m is None:
        return
    rows = re.findall(r"\{([^,{}]+),\s*([^,{}]+),\s*(true|false)\}, // (\w+)", src)
    check(len(rows) == len(g.PARAMS),
          "parsed %d kParamRange rows, expected %d" % (len(rows), len(g.PARAMS)))

    def digest(entries):
        buf = b""
        for name, lo, hi, snap in entries:
            for field in (name, repr(lo), repr(hi), "1" if snap else "0"):
                buf += field.encode("utf-8") + b"\0"
        return _fnv1a32(buf)

    entries = [(n, lo.strip(), hi.strip(), s == "true") for lo, hi, s, n in rows]
    check(digest(entries) == int(m.group(1), 16),
          "kParamLayoutHash 0x%s != recomputation 0x%08X from the kParamRange rows"
          % (m.group(1), digest(entries)))
    check(g.layout_hash(g.param_layout_entries()) == int(m.group(1), 16),
          "generator's layout_hash() disagrees with the emitted constant")
    base = digest(entries)
    renamed = [("X" + entries[0][0],) + entries[0][1:]] + entries[1:]
    check(digest(renamed) != base, "renaming a param did not change the hash")
    n, lo, hi, s = entries[0]
    check(digest([(n, lo, hi, not s)] + entries[1:]) != base,
          "flipping a snap flag did not change the hash")
    check(digest([(n, lo, "9.f", s)] + entries[1:]) != base,
          "changing a bound did not change the hash")


def main():
    for name, fn in sorted(globals().items()):
        if name.startswith("test_") and callable(fn):
            fn()
    if FAILS:
        print(f"FAIL ({len(FAILS)}):")
        for f in FAILS:
            print("  -", f)
        return 1
    print("PASS -- panel guards ok")
    return 0


if __name__ == "__main__":
    sys.exit(main())
