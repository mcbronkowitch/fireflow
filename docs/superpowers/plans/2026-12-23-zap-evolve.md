# ZAP evolves: implementation plan

> **For agentic workers:** work task by task, in order. A task is finished when
> its tests are green, each of them was seen red once, and its commit exists.
> **NEEDS BASTIAN** stops until he answers.

**Goal:** a ZAP rhythm develops by itself on demand, can be held and called back,
and GLTCH gains the effects Bastian picks.

**Spec:** [`../specs/2026-12-23-zap-evolve-design.md`](../specs/2026-12-23-zap-evolve-design.md)

**Status:** built 2026-12-23 on branch `zap-board`; open is Bastian's listening
(Tasks 6 and 7). The rules of the
[ZAP plan](2026-12-22-zap-rhythm-engine.md) ("Global constraints") apply here too.

## Task 0: the choices — NEEDS BASTIAN

- [x] VARY's new meaning on a ZAP deck, HOLD on REC, back on SHIFT + REC.
- [x] Which of Ghost, Rise, Ping, Half, Tone.

Answered 2026-12-23: the control as proposed, and Ghost, Rise and Ping.

## Task 1: room in the firmware

- [x] Find about 2 KB for code in ITCM or SRAM_EXEC. The two tight images are
  `reva_play_takes_stress` (80 B SRAM_EXEC) and `reva_remote_measure_dispatch`
  (192 B ITCM). Candidates: more once-per-boot code compiled for size, as
  `take_card_boot()` was; a smaller hot set in the dispatch image only.
- [x] All image variants link. No hot function leaves the ITCM in `reva_play`.

## Task 2: the development law

Files: `engine/zap/zap_evolve.h`, constants in `zap_config.h`,
`tests/test_zap_evolve.cpp`. No connection to the deck yet.

- [x] `ZapEvolve::wrap(MelodyPattern&, int pattern, int hits, float vary)`,
  `adopt()`, `hold(bool)`, `back()`, `roll(int step)`.
- [x] Tests:
  - V1 centre: 64 passes, nothing changes.
  - V2 right: the number of hits never changes and step 0 never does.
  - V3 right: over 64 passes there are many different rest/hit patterns (against
    VARY's old law as the red proof).
  - V4 left: every fourth pass equals home exactly.
  - V5 hold: 64 passes, nothing changes; released, it develops on from there.
  - V6 back: the next pass equals the held pattern.
  - V7 never more than three rolls; DENS at both ends is safe (no rest, one hit).
  - V8 STEPS 1 to 32.

## Task 3: into the lane and the deck

Files: `engine/mod/lane.{h,cpp}`, `engine/parts/part.{h,cpp}`,
`engine/instrument.h`.

- [x] `ModLane` takes a `ZapEvolve*`, null by default. `Part` sets it on entering
  ZAP and clears it on leaving.
- [x] A new phrase becomes home. Pattern A and B each have their own.
- [x] Tests: every other engine renders as before (`ctrl_identity` and
  `wave_formant_sweep` do not move); the GATE output follows a moved hit; NEW
  sets a new home.

## Task 4: rolls

Files: `engine/zap/zap_engine.{h,cpp}`, `engine/parts/part.cpp`.

- [x] The step brings its roll count; the engine strikes again at even distances.
- [x] Tests: a roll of n gives n strikes, evenly spaced, the first on the step;
  GLTCH does not count them as hits; a step cut short by a RATE change leaves no
  late strike; CHOKE and an engine change silence it.

## Task 5: HOLD and back

Files: `control/control_law.h`, `shell/controls.cpp`, `shell/panel_scan.cpp`,
`control/led_law.hpp`, `host/vcv/src/Fireflow.cpp`, `res/gen_panel.py`.

- [x] On a ZAP deck REC holds, GLTCH's dice included. SHIFT + REC goes back and
  **does not** clear the sampler's take.
- [x] An engine change releases the REC latch.
- [x] Lamp: lit while held, one flash for a pass with a change.
- [x] Rack: REC visible on ZAP decks as HOLD, menu entry for back, on both
  panels. Panel guards green, `build-local.sh install`.
- [x] Tests: a held ZAP deck turned to SAMPLER does not record; SHIFT + REC on
  ZAP leaves the take alone and on SAMPLER still clears it.

## Task 6: first listening — NEEDS BASTIAN

- [ ] In Rack: is the pace right, is "left comes home every fourth pass" right,
  are there too many or too few rolls. Set the constants, note the verdict in
  `docs/by-ear-decisions.md`.

## Task 7: the effects he picked

Files: `engine/zap/zap_glitch.h`, `zap_config.h`, `tests/test_zap_fx.cpp`.

- [x] One commit per effect, so each can be dropped alone.
- [x] The rolls stay as they are: a test compares Stutter's cells before and
  after.
- [x] The existing glitch tests (never past the write head, whole half units,
  click-free, bounded) cover every new figure. Ping: left plus right carries the
  same level as the mono figure, no click at the jump.
- [ ] Listening again — **NEEDS BASTIAN**.

## Task 8: the board

- [x] Measure with the listener and the measurement image: worst block under
  945 k, engine section below SYNTH's. Add a workload with VARY and GLTCH full
  and rolls on both decks.
- [x] Leave the board on the clean play image.
- [x] Update `docs/hardware/zap-measured.md`, `docs/engine-map.md`, the roadmap
  and the VCV README.

Merge, version and push only on Bastian's word.
