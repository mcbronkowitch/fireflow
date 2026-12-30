# Gotchas — traps the source does not show

Moved out of session memory on 2026-08-19 so that every agent — including
subagents, which never see the session memory — reads the same trap list.
Each entry carries the date it was measured or diagnosed. Line numbers are
avoided on purpose: the named symbol or quoted expression is the anchor (see
`docs/engine-map.md`, "How to read a citation"). The modulation layer's
measured behaviour maps live in [`docs/engine-map.md`](engine-map.md); this
file is the cross-cutting trap list. Values that *sound* wrong but were tuned
by ear are a different list: [`docs/by-ear-decisions.md`](by-ear-decisions.md).

## Build, bench & test rig

- **Byte-identity comparisons require a matching `CMAKE_BUILD_TYPE`.** A
  Debug-vs-Release mismatch once falsely reported all 8 scenarios as "moved" —
  a false alarm that cost a whole session.
- **Float `_phase` drift (~0.0006/cycle)** makes any test that samples a target
  stream across multiple cycles flaky — it jitters right at the loop's hard ±1
  phase transitions. Use drift-immune comparisons: two identically-seeded
  instances (which drift identically), or a snapshot of a frozen buffer, never
  cycle-to-cycle stream comparison.
- **COLOR-0 byte-identity depends on an RNG short-circuit.**
  `SynthEngine::trigger_chord` bails out at `n <= 1` *before* drawing
  `_stab_rng`. Any change to chord density logic that moves where that check
  happens desyncs the stab RNG stream and silently breaks every COLOR-0
  baseline render.
- **Groove-zone determinism is by design, not a bug.** Zone-1 (melody-only,
  `|VARIATION| < 0.25`) STEP lanes still draw the groove-mutation dice every
  wrap even though it always fails there — so the RNG stream differs from any
  earlier release at the same seed, and renders are not byte-comparable across
  versions of the groove-zone code. Don't chase this as a determinism
  regression.
- **Source-text guards can be disarmed by code that merely LOOKS like other
  code.** `res/test_panel.py`'s mutation tests use `cpp.replace(before, after, 1)`,
  which hits the FIRST occurrence. A new function that duplicated
  `roundedEngineState`'s exact rounding expression silently redirected an
  unrelated mutation to the wrong site. When adding code near a pinned
  expression, make it textually distinct (e.g. `std::lround` vs
  `static_cast<int>(std::round(...))`) or extract the shared helper.
- **A new regression-test guard is not proof until it has been red-proven.**
  Two guards in `res/test_panel.py` were vacuous on arrival — they asserted
  against exact strings the generator never emitted (`width="42.000"` vs
  `42.0`, collar `r+1.0` vs `r+0.85`) and would have passed regardless. Force
  a guard to fail once before trusting it.
- **`engine/util/fast_sin.h`'s header comment is wrong**: it claims ~10–15
  cycles per call, but measured cost at the actual call sites is ~50–65
  cycles. Don't trust that docstring for budget arithmetic.
- **`bench/run.py` names result files by the HEAD commit hash.** Measuring
  before committing silently mislabels the result file — always commit code
  first, then run the bench.
- **The QSPI receipt must be rebound AFTER an explicit build, not before.**
  `run.py --no-build --program-qspi --build-only` binds the bank digest to
  whatever `bench.elf` is lying around; if the measuring run then relinks
  anything, the run aborts with "QSPI verification receipt does not match
  current payload (artifacts)". Working order after any engine change:
  `--profile X --build-only`, then `--profile X --no-build --program-qspi
  --build-only`, then the plain run. The other order looks like a corrupt
  bank and is not one.
- **`shell/Makefile`'s per-object prerequisite edges cover only some of the
  switch headers, and the one that saves you is a different mechanism
  entirely.** `shell_settle_probe.h` was never added to those edges, unlike
  every prior switch. It is inert today, and for a reason that is easy to
  mistake for the edges working: the generator deletes every name in
  `SWITCH_OBJECTS` at parse time when a switch header changes, which is what
  actually forces the rebuild. The edges bite only an object that reads a
  switch macro **without** being listed in `SWITCH_OBJECTS` — add one of those
  and the stale-object trap is back with no warning. The follow-up is to add
  the edges for all five switches in one go, not for whichever switch is being
  worked on. Same family as the memory entry `fireflow-bench-stale-object-trap`
  (make's one-second mtime resolution, and switches that must be resolved at
  parse time) and as the bring-up-probe entry further down: `cmp` the image
  before you flash.
- **Python's `__pycache__` has the same one-second mtime blind spot make
  does, and it fakes a failed mutation test.** During a RED proof on
  `shell/read_tone.py` the sabotage was applied, the guard went red, the
  source was restored byte-for-byte — and the guard *stayed* red, naming the
  check the restored code satisfies. The restored file had landed in the same
  filesystem second as the cached `shell/__pycache__/read_tone.cpython-*.pyc`,
  so the interpreter kept serving the sabotaged bytecode. The visible symptom
  is the worst one available: a test that looks like it is failing honestly,
  against source that is demonstrably correct, which invites "fixing" code
  that was never broken. **`rm -rf shell/__pycache__` between the halves of a
  mutation test**, and treat a red that survives an exact restore as a cache
  before treating it as a finding. Same family as the make entry above and as
  `fireflow-bench-stale-object-trap`.
- **Bench rows can shift ~7 % from icache layout alone** when a new
  translation unit links into the binary (observed on small rows with no
  engine change). Only compare bench rows measured in the same build/run,
  never across commits with unrelated code churn.
- **The `instrument_worst_bbd_dtcm` decision gate crossed 100% of budget from
  adding one bench row, with zero behaviour change.** Measured same-board
  A/B (`--profile system --transport usb`, board `seed`), commit
  `e122e6e` (before Task 10 added a new bench row) vs. `48f8665`
  (after, the commit the run actually measured -- `2cc9267` only recorded
  the capture in docs afterward; the row itself, `inst_edge_synth_bbd`, was
  removed 2026-08-20 along with EDGE): max% went 98.51/98.56 → 101.07/101.11,
  checksum identical (`07fb14fc`) both before and after — confirming pure
  code-layout cost, not an engine regression. This is the icache-layout
  entry above made concrete: the gate itself, not just an arbitrary row, is
  now reading over budget as of `2026-08-20`, and it will read differently
  again the next time anything links into `bench/build/bench.elf` -- never
  linked into the shell firmware. Before capture:
  `docs/bench/2026-08-20-e122e6e-system-axi-o2-usb.md`; after capture:
  `docs/bench/2026-08-20-48f8665-system-axi-o2-usb.md`.

- **A probe spec's output section drifts from its firmware as a rule, and a
  host reader written from the spec parses lines the board does not print.**
  Confirmed on all three instruments — settle, crosstalk, codec-tone — and it
  is the most expensive recurring defect two rounds of coupon work produced:
  four fix rounds in one task alone, and by the end the crosstalk spec's §8
  had drifted past five whole tags (`_RATE`, `_CASE`, `_STAT`, `_SPAN`,
  `_G5`) while the codec-tone spec was missing `audio_virgin` — the single
  field its G8 gate depends on entirely. It is not three accidents: a task
  that adds a `PrintLine` is looking at the firmware, and the spec is a
  different file nobody's diff contains.

  **Two rules, and they are the whole entry:**

  1. *A task that adds or changes a `PrintLine` updates the spec's output
     section in the SAME commit.* Not afterwards, not when a reviewer finds
     it. The fix travels with the task that creates the line.
  2. *A task that writes a host reader transcribes the format from the
     firmware's format strings, not from the spec — and says in the spec's
     output section that it did, with the date.* Then diff the two field by
     field; where they disagree, the firmware wins and the spec gets fixed in
     that commit.

  **How to check it in one pass, before dispatching a reader task:** list
  every tag the firmware prints and every tag the section documents, and
  compare the sets.

  ```
  grep -o 'SHELL_[A-Z0-9_]*' shell/<probe>_probe.cpp | sort -u
  grep -o 'SHELL_[A-Z0-9_]*' docs/superpowers/specs/<spec>.md | sort -u
  ```

  The `0-9` in the class is not decoration: without it `SHELL_TONE_G5` and
  `SHELL_XTALK_G6` truncate to `..._G` on both sides and compare equal.

  A tag in the first list and not the second is the defect. Then read the
  format strings for the tags that ARE in both, field by field — the tag
  being present is not the same as its field list being current, which is how
  `phase_timeouts`, `audio_virgin`, `below_corner`, `_SPAN` and `_G5` each
  went missing individually. **The print ORDER is a separate claim**: if the
  section says "in print order", check it against a real capture, because a
  block can open with fifteen lines of one tag before the first line of
  another. (2026-09-19, from the coupon probe campaigns.)

## Modulation layer (`engine/mod/`)

- **The lane phase accumulator has a hard slow-rate cliff no rate observer can
  see.** `ModLane::_phase` is a `float` accumulated per sample
  (`_phase += _phase_inc * (1.f + _ev_rate)`), and `LANE_PITCH` runs that path
  every sample while the texture lanes use `tick()` (96 samples at once, 96×
  the headroom). Below roughly **1.4e-3 Hz at 48 kHz** the increment is under
  half an ulp and the lane **freezes** (simulated: 0.00125 Hz stalls at phase
  0.50). Just above it there is a worse band where every add rounds up to a
  full ulp and the lane runs up to 2× *faster* than commanded. `kRateFreeMin`
  is 0.02 Hz, so the margin is only ~14× and DRIFT's `_ev_rate` eats 20 % of
  it. Any feature that divides the lane rate must budget against this.
  Crucially, `rate_hz_for_test()` reports the *commanded* rate and stays
  perfectly correct while the lane is stopped — gate on **wraps per unit
  time**, never on Hz.
- **Never implement "slower" as "smaller step" in a float32 accumulator.**
  Below a certain size the per-update increment falls under one ulp, the
  addition rounds to a no-op, and the value stops moving *completely* rather
  than moving slowly. Measured in SWARM 2026-08-17/18 (engine withdrawn; the
  arithmetic is not): the lowest settings were 100 % frozen, and in exact
  double arithmetic the observed period was invariant across a 3000× sweep of
  the step constant — the step never controlled the rate at all. The fix that
  worked: give the modulation a real time base by **correlating the draws**
  (hold one target and interpolate across H updates). Gate motion by a
  not-frozen statistic (fraction of non-zero per-tick deltas, or excursion in
  cents) alongside any period measurement, and prove the gate reddens when the
  mechanism is deleted outright. Sample the value the engine actually
  produces, not the target.
- **A `fonepole` + snap-to-target idiom needs a tolerance above the float32
  stall floor**, which is `~8.9e-11 · sample_rate` for a 3 ms coefficient.
  FLUX's gate snap shipped at `1e-6`, *below* the floor at every sample rate,
  so the branch that was supposed to switch itself off never did. The same
  tolerance also swallows the first step *away* from the target, creating a
  dead zone at the shallow end of whatever control drives it — the two come
  as a pair and cannot both be tuned away.
- **`ModLane::set_step()` does not regenerate the groove — the next cycle wrap
  does.** Read `pattern_for_test(...).pattern_groove` right after the call and
  you get the *previous* cell (measured 2026-08-15). Two consequences that
  look like bugs and are not: `pattern_groove.len` equals the **STEPS count**
  once settled (not `pg_target_len()`'s constant 8, which sizes the pitch
  motif), and a probe or test that inspects a groove must run the lane to a
  wrap first or it measures a stale table. The settled firing set is exactly
  `{ slot : rank_of_slot[slot % L] < clamp(round(DENSE*L), 1, L) }`, slot 0
  pinned to rank 0 — see `docs/superpowers/specs/2026-08-15-step-accent-design.md` §2.
- **Which lane controls are reachable depends on the deck's mode AND engine.**
  Before calling a lane-level control broken or fixed, check the lane's flag
  state against [`docs/engine-map.md` §1](engine-map.md) — several controls
  have no path at all in some of the six behaviours. (A 2026-08-09 finding
  that SONG/FORM/VARY are inert in FLOW was itself narrowed on 2026-08-13 when
  the flow-melody engine added `!_flow_melody` to the `_wrap_events` gate; §1
  is the current authority, not old session notes.)

## Engines & parts

- **With the REC snap on, the sampler writes one beat behind the input**
  (spec 2026-11-07-sampler-records-other-deck-on-the-bar §4.2). A stop press
  in mid-bar leaves `sampler_is_recording()` true for one more beat, and a
  start press makes it true only a beat later. Ask
  `sampler_rec_requested()` for "did the player ask for REC" and
  `sampler_rec_held()` for "waiting for the bar line"; the control law
  compares REC against the first, never against `is_recording()`, or it
  would re-press every tick. Snap off is `D = 0`: no ring read, REC acts at
  the press, every render unchanged -- and the default in Rack (menu "REC
  snaps to bar"); the firmware has it on (`SHELL_REC_SNAP`, default 1).
- **`apply_range` is unipolar/affine for range ≤ 0.5**: `r·v+r`, so output
  only rises from the base. That is the law of the texture/FX targets, where a
  DC lift is lost when `range` (the MOD·RANGE product) drops below 0.5 — if a
  part sounds flat, raise the target BASE, don't raise MOD. A note deck's
  PITCH lane no longer uses it: there the PITCH base is the melody's centre at
  every RANGE (spec 2026-10-26 pitch-range-law). The SAMPLER's and the BBD's
  PITCH lanes are still on `apply_range`, as are the four texture targets.
  The FX target `FXT_FX_MIX` (slot 2, driven by the FLUX_A/B MOD row) reads
  the PITCH lane, so on a note deck it follows the centred law (spec §4.4).
  For the SAMPLER's and the BBD's PITCH lanes a high PITCH base still pins
  the top.
- **`Part::set_depth` / `Instrument::set_depth(int,float)` is the lane MOD
  macro** (scales the 4 texture lanes + FX targets) — unrelated to the reverb
  DEPTH knob removed in M4.9. Don't confuse the two in old code or specs.
- **In scenario JSON, PROBABILITY 0 only blocks a lane's own fires — a Part
  still triggers whenever its PITCH lane fires**, regardless of other lanes'
  probability. `probability: 0` silences everything *except* pitch-driven
  triggers (the `m7_bloom` scenario relies on exactly this).
- **`DeLine::Write` decrements**, so a constant read offset behind the write
  head is exactly 1× forward playback at that offset — the mechanism the
  DUST/ROT `TapBank` design relies on, and easy to get backwards when
  reasoning about tape-delay taps.
- **A BBD line has unity steady-state pitch at every stage count.**
  `BbdLine::Process` writes on even ticks and reads on odd ticks through the
  same index at `f_clk`, so content is written and read at the same rate.
  Pitch moves only *while the clock is changing* — charge written at `f₁` and
  read at `f₂` comes out at `f₂/f₁`, for exactly one delay period. Two
  consequences, both got wrong once (a 2026-07-31 spec draft inverted them and
  was reverted): **transposition is only audible with feedback up** (a
  circulating grain tracks `f_now / f_at_entry`; without recirculation you
  hear the first pass, always unity — so the PITCH lane is gated by the
  FEEDBACK lane), and **each repeat is mostly silence** (~75–100 ms of content
  per 250 ms repeat, shrinking with every upward step) — that gappy character
  is the instrument's signature, not an artefact. This is why "RATE bends
  stored pitch, STAGES is a brightness axis" is confirmed by ear.
- **Master DRIVE controls WHEN the master saturates, not how much.** Measured
  2026-08-03 on the master `Limiter` (`engine/fx/limiter.h`): once the gain
  ride engages (`_peak > 1`) it normalises the peak to exactly 1.0, so
  `shape()` always sees the same peak — measured −53 dB of dirt at DRIVE 0,
  −27 dB at 0.3, then only −27 → −24 dB across the remaining 70 % of travel
  while the output gets *quieter*. DRIVE is a **threshold** control. Below the
  ride there is a second regime where distortion climbs with source level —
  heard as "clips, then pulls back and the clipping disappears" (the ride
  engaging). Root cause: `shape()` is one shaper doing two jobs, DRIVE
  character *and* ceiling, exactly linear below the knee. A restructure
  (saturator ahead of the follower) was measured and deliberately **not**
  taken — it is never bit-transparent once DRIVE > 0. Revisit only as a
  voicing decision, not as a bug fix.
- **CHOKE's inhibit is binary in every zone — but CHOKE itself is no longer
  gradient-free.** `instrument.cpp` sets `set_inhibit(window)` and
  `Part::_note_suppressed` then swallows every note; the magnitude is never
  consulted by that path, only which zone `|c|` lands in. In the held window
  `window = gate() || flow()` and `Part::flow()` is `!_step_on`, so on a FLOW
  deck the window never closes at all. **What changed on 2026-08-22** (plan
  `2026-08-22-choke-sidechain-duck`): the knob's inner zone (`0 < |c| <= 0.5`)
  drives a continuous sidechain duck on the yielding deck's share of the mix,
  and the event windows moved out to `|c| > 0.5` (held) and `|c| > 0.75`
  (decay). So a generator or macro now HAS a gradient to sit on — it is in the
  duck, not in the inhibit, and it lives in the lower half of the knob only.
  Do not read the old "no gradient anywhere" conclusion off this entry. (The
  flow-layer side of this — the terrain draw that muted one deck on 45 of 52
  terrains, fixed 2026-08-13 — went to `docs/attic/` with that layer.)
- **BODY goes silent below FILT −0.5 because its FILTER is a timbre parameter,
  not an attenuating filter.** Open as of 2026-07-28: diagnosed and measured,
  no fix written. FILT's left half fades a voice to silence via `_filt_gain`
  (`engine/synth/synth_engine.cpp`), assuming the cutoff sweep has already
  removed most of the loudness — true for `VoiceT` (real SVF lowpass), false
  for `BodyVoice`, whose `set_cutoff_hz` maps Hz to `_brightness`, a timbre
  parameter. Measured at FILTER lane 0.5 relative to FILT 0: BODY −2.8 dB at
  −0.40, −8.8 at −0.50, silence at −0.60 (SYNTH: −20.5 / −26.5 / silence), so
  BODY's whole loudness change is compressed into 0.2 of knob travel. Also:
  the last 40 % of the knob (−0.6 to −1.0) is dead on *every* engine, and
  BODY's sweep is non-monotonic. Three fix directions were put to Bastian
  (couple output level to `_brightness` — recommended; a per-engine fade
  window; no fade to silence at all — breaks the invariant in
  `synth_engine.h` that full-left is silent), **none chosen**. The
  `kBrightTiltDb` tilt shipped later is a separate, closed decision — see
  [`by-ear-decisions.md`](by-ear-decisions.md).
- **When one control grows a second mechanism, the risk is the shared state,
  not the shared mechanism.** LINK's two halves are mutually exclusive by
  construction, and the plan guarded the accumulator they share. What broke
  twice was the *sibling* state written by the older half's code
  (`_drag_phase`, `_gate_target`) — the transition between two mutually
  exclusive modes is itself a state that neither mode owns. Before planning
  work of this shape: list every field both halves touch and name a single
  owner for each.

- **`SvfLp::SetRes` maps through `r^0.25`, so "a touch of resonance" is not a
  small number.** `_res_damp = 2*(1 - powf(res, 0.25f))`, which means `0.15`
  already sits 62 % of the way to full resonance and lands the damping ratio at
  0.38 — well under the 0.707 where a two-pole stops peaking. FEED picked 0.15
  as a deliberately conservative value for a filter on its output and measured
  **1.58× its own saturation ceiling, +4.0 dB**; at `0` the same sweep reads
  0.973×. Nothing in `svf_lp.h` warns about it, because both existing callers
  (Voice, SamplerEngine) hand it a player-facing RESONANCE knob where the warp
  is the point. A new caller that wants "almost none" wants **0**, and should
  measure rather than trust the number's appearance. Full table:
  [`engine-map.md` §9](engine-map.md).
- **A sampler deck reads DPTH's base HALVED, not at face value.** Every other
  engine reads `LANE_MOTION`'s base exactly as the host writes it;
  `Part::_control_tick` scales it by `sampler_cfg::kMotionBaseScale = 0.5f`
  first (`sampler_config.h`), so DPTH 1.0 on a sampler deck is base 0.5 — the
  same degenerate all-uniform jitter state the base sat at unconditionally
  before DPTH existed (see [`by-ear-decisions.md`](by-ear-decisions.md) for
  why that state is degenerate). Comparing a sampler deck's scatter against
  another engine's DPTH reading by knob position alone is off by 2×.
- **A host that forgets `FxMem::zap` gets ZAP without GLTCH, and nothing says
  so.** The glitch ring is host memory (`zap_cfg::kGlitchCells` floats per deck,
  1 MB). Without it the engine plays dry and the knob does nothing; there is
  no assert. A new host sets `fx_mem.zap[p]` and `fx_mem.zap_cells` before
  `init()`.
- **On a ZAP deck LINK and the top of LVL mean something else.** LINK is GLTCH,
  so the echo is no longer thinned by the rhythm. LVL is level up to
  `kLvlCompSplit` (0.6) and SQSH above it, and the deck's glue compressor is off.
  LVL boots in its upper zone, so a deck flipped to ZAP starts with SQSH up.
- **REC means HOLD on a ZAP deck, RECORD on a SAMPLER deck, and it is one
  latch.** The control law reports `Events::rec_release` when ENG moves into or
  out of ZAP, and every host has to open the latch then; a host that ignores it
  starts a take when a held ZAP deck is turned to SAMPLER. SHFT + REC goes back to
  the held rhythm on ZAP and clears the take everywhere else.
- **On a ZAP deck VARY does not walk the pitches.** `ModLane::_mutate_slot()` and
  `_evolve_outgoing_pattern()` rest while `set_evolver()` is set; the end of a pass
  belongs to `ZapEvolve`.
- **Read ZAP's slot before SMOOTH.** The slot comes from the PITCH lane's
  unsmoothed target. Taken from the smoothed output instead, hits land on the
  wrong sound, because at the fire the slew has not arrived yet.


## Host (VCV)

- **The host still never writes the LANE_LEVEL target base — LANE_MOTION was
  fixed 2026-08-19.** `Fireflow.cpp` calls `set_target_base` for
  `LANE_SOURCE` (always), `LANE_PITCH` (BBD parts only), `LANE_SIZE`, and now
  `LANE_MOTION` too (the DPTH knob, on every engine — spec
  `2026-08-19-voice-knobs-dpth-edge-design.md` §3). LANE_LEVEL alone still
  sits on `Part`'s compiled-in default (`0.8`, the `_base` array in
  `part.h`), so an engine control designed against IT is unreachable while
  playing, for exactly the reason this entry used to apply to LANE_MOTION as
  well — SWARM was built against an unwritten base, and render scenarios do
  not reveal the gap because they write lane bases directly. When a design
  puts an engine parameter on a modulation lane, first check whether the host
  writes that lane's base; either wire a knob to it in the same round or
  design against a lane that is actually driven. Do not accept a render as
  evidence that a control is playable.
- **`PanelCtl::id` is a DIFFERENT enum in each generated table** — a `ParamId`
  in `kParamCtls`, an `InputId` in `kInputCtls`, an `OutputId` in
  `kOutputCtls`, a `LightId` in `kLightCtls`, all starting at 0. Any lookup
  keyed on a bare `int` must be told which table it walks. Shipped a bug
  2026-08-03: a caption lookup applied to all tables collided
  `ParamId[5] = MELODY_A` with `OutputId[5] = GATE_B`, and deck B's gate jack
  drew `VARY`. Live collisions: `REC_A_L`/`REC_B_L` (LightId 2/3) sit on
  `DENSITY_A`/`SMOOTH_A` (ParamId 2/3). `Fireflow.cpp` carries a `dynamic`
  flag on the caption helper and a separate `SamplerOnly<W>` mixin keyed on
  the ENGINE *param* id for exactly this reason — do not "simplify" either
  away.
- **Rack's `Param::setValue` does NOT clamp, and `paramsFromJson` writes
  straight through it.** `Rack-SDK/include/engine/Param.hpp` is a bare
  `this->value = value;` — a `configSwitch`'s declared range constrains the
  *widget*, not the stored value, so a hand-edited patch can put any float on
  a snapped switch. Guard at the reader, never assume a param is in range
  because you configured it that way. (Found via an out-of-enum value on a
  snapped switch that made a lookup match nothing and silently return its
  default forever after.)
- **Merging or remapping controls silently changes the factory sound unless
  the stored init value is CONVERTED.** The init snapshot (`INIT_DEFAULTS`,
  from NewInit.vcvm via `gen_panel.py`) is a list of bare numbers keyed by
  name; nothing ties a number to the semantics of the control that reads it.
  This bit **four times** in the 2026-08-09 control-reduction branch alone:
  SONG swallowed FORM (init 0 now meant a different rung), STEPS swallowed the
  STEP pad (the factory patch silently booted *in* step mode — found two tasks
  later; since FM-INIT.vcvm, 2026-08-21, deck B boots stepped **on purpose**,
  `STEPS_B == 8`, and NewInit.vcvm kept it — do not "repair" that back to 0),
  FLUXRATE became a raw 12-detent index (a stale normalised float
  would have rounded to index 0), and for COUPLE the *plan text itself*
  prescribed the wrong value. Before deleting or remapping any control:
  `git show <pre-branch-sha>:host/vcv/src/init_patch.hpp | grep -i <NAME>`,
  work out what the old value *produced*, then solve for the new value that
  produces the same thing — state the arithmetic and have it checked. Two
  cases have no formula and need a decision: DETUNE (per-deck scales that only
  agree at full deflection) and LVL/COMP (the old compressor make-up gain WAS
  the factory loudness).
- **`pp(baseA, part)` only covers the first 20 param ids — read an appended id
  through it and, since the mod-latch layer, you get a silent wrong answer
  instead of a crash.** `pp(baseA, part)` is `params[baseA + part *
  PART_STRIDE]` (`Fireflow.cpp`), and `PART_STRIDE` is 20, which spans only
  `RATE_A … SONG_A`. Everything appended after that — `FILT`, `COLOR`, `LINK`,
  `FLUXFB`, `REV_MIX`, `DEPTH`, `STAGES`, `REC`, and now the whole 49-entry
  mod-layer block — has no strided B twin and must be read explicitly,
  `params[p ? X_B : X_A]`. Before the mod latch layer, a `pp()` read of an
  appended id ran off the end of the params vector; now that the vector is
  long enough, it silently **aliases a mod-layer param** instead, which is
  strictly harder to notice than a crash. The real casualty: deck B's DPTH
  knob silently stopped reaching `LANE_MOTION`'s base the moment the
  2026-08-19 change made DPTH write that base on every engine, and stayed
  broken — reading `MODD_DENSITY_B` instead — until fixed in `0d9f959` (see
  [`by-ear-decisions.md`](by-ear-decisions.md) for the two open listening
  items this same fix raised). What protects readers now: a `static_assert`
  pair in `Fireflow.cpp` states the rule in prose, and `res/test_panel.py`
  enforces it mechanically — it derives the legal strided-base set from the
  generator and scans for both the `pp(`/`ppb(`/`mvp(` call shapes and inline
  `* PART_STRIDE` arithmetic in either token order — `p * PART_STRIDE` and
  `PART_STRIDE * p` both trip it, so `params[COLOR_A + PART_STRIDE * p]` is
  caught the same as `params[COLOR_A + p * PART_STRIDE]`.

- **STPS 0 *is* FLOW on the VCV host, so `_steps` is 1 there.**
  `Fireflow.cpp` pushes `set_step(p, steps > 0, steps)` from a 0..16 knob —
  the position that selects FLOW is 0, and `set_step` clamps 0 to 1. Any
  engine feature that derives a grid from `_steps` therefore degenerates to a
  single slot per cycle in FLOW on this host, while the render host
  (`param_table.h`, `P_STEPS_A` 2..16 with a separate mode param) and
  `shell/` reach real counts. Measured 2026-08-23; it is what put the fixed
  `ModLane::kShFlowSlots` into the S&H split instead of a `_steps` grid.
  The full call/`deck_steps`/lane-steps table is in
  [`engine-map.md`](engine-map.md) §1. Do not raise the FLOW count to "fix"
  this without reading
  `docs/superpowers/specs/2026-08-22-mod-sh-split-design.md` §9: `_deck_steps`
  also feeds `pitch_step_samples()` into the sampler unguarded by mode
  (`part.cpp:390`), so the clock would move with it.

- **A negative depth in a render scenario means S&H, not inversion.**
  `host/render/scenario.cpp:135`/`:143` pass a scenario's `set_target_depth`
  and `set_fx_target_depth` values straight through, and the engine-side clamp
  widened to `-1..1` on 2026-08-23. So a negative value in a `.json` scenario
  is now legal and selects the lane's held reading scaled by `|depth|` — it
  does **not** mirror the modulation. No existing scenario uses one; this is
  written down so the next author of one does not read the sign as a phase
  flip. The render host has no dead zone and needs none: it is not a pot.

- **The law's sent-value cache goes stale behind any host path that re-inits
  the instrument.** `control::ControlLaw` calls a setter only when its value
  changed since the last send (`control/control_law.h`, `Out`). So any host
  path that calls `Instrument::init()`, or writes an `Instrument` field the
  law caches, behind the law's back must call `law.on_instrument_init()`
  afterwards; otherwise the next tick skips every value as unchanged against
  a defaulted instrument and the stale state holds until the knob moves.
  VCV's `Fireflow::reinit()` does (a sample-rate change re-inits the
  instrument without a restore). The firmware has only `control_boot` →
  `on_restore()` → `on_reset()`, which forgets as well; its `inst.init()` runs
  before the law's first tick. Not cached, deliberately: the six lane-retiming
  setters and `set_drift` (see `docs/engine-map.md`, "Control-law tick rate"),
  and the events. (2026-10-09, P6b-1.)

- **A clock's starting pulse is rounded unless the law marks it `counted`.**
  Starting from "not running", the beat up to edge 2 runs at the stale tempo
  (held or knob), and `Transport::clock_pulse()` rounds edge 2 to the nearest
  pace multiple: a stale tempo under about 0.5x or from about 1.5x of the
  source's snaps a whole beat off (79.5 BPM knob, 170 BPM clock: edges on 0, 0,
  1, 2; 50 BPM: 0, 2, 3, 4). With a RESET at edge 1 that put the bar a quarter
  off, so the law now sets `ClockOut::counted` on that pulse when a restart's 1
  lay within 10 ms of edge 1, and both hosts call `clock_pulse_counted()`
  (spec `2026-10-19-clock-and-reset-jacks-design.md` §10). Two traps: a host
  that calls plain `clock_pulse()` on every pulse brings the quarter back
  (both source guards pin the line), and `clock_pulse_counted()` counts only if
  the transport was reset since its last pulse, because with no STEP deck
  `restart()` leaves the transport alone and there is no 1 to count from. A clock
  started without a RESET still rounds at edge 2 and can repeat or skip one
  beat there, by design. (2026-10-19.)

- **The clock grid counts from the bar's 0, and that needs PACE to stay a
  ladder of powers of two.** `Transport::clock_pulse()` rounds to a multiple of
  pace, so at PACE x1 and above every pulse is a whole beat. Until 2026-12-30
  the grid was anchored where the beat stood when PACE last turned, and
  `Center::_rebase_grid()` took over the servo's leftover error on a STEPS turn:
  after either, tempo and spacing were right but every pulse sat on the same
  odd fraction (probe: 0.325 beats, 0.42 steps) until a RESET. A continuous
  PACE would need the anchor back (spec `2026-08-12-modulation-pace-design.md`
  section 3.2); a new grid offset must be whole steps
  (`tests/test_restart.cpp`, "clock grid"). COUPLE in its free zone still
  follows no beat, by design. (2026-12-30.)

## Hardware generators (`pcbnew`, `hardware/coupon/scripts/`)

Measured 2026-09-02 while generating the test coupon's PCB. All three are
invisible from reading the scripts, and each cost real time.

- **`pcbnew` orders its containers by each item's RANDOM UUID.** Footprints,
  per-net track/via segments and the zone filler's own bookkeeping all
  reorder together on every run, so a generated `.kicad_pcb` diffs by tens of
  thousands of lines between two builds of *identical* source (a sample from
  the coupon: 26226 lines, and the count itself varies per run). Excluding
  `uuid` lines from the diff does **not** help — the UUIDs are not the
  payload, they are the **sort key**. Fix is one call,
  `pcbnew.KIID.SeedGenerator()`, in the board constructor before any item
  exists; the board then goes byte-stable. It is process-global, so call it
  once per process — a second board built in the same interpreter reseeds to
  the same start state and replicates the first board's UUID sequence. Do
  this on day one of any generated board: without it every task has to
  hand-restore the artifact to keep the churn out of history.

- **`board.Remove()` leaves a dangling wrapper that corrupts the next
  save/reload.** `Delete()` is the safe one. Bites any script that mutates a
  board it also saves — including a checker's own sabotage/perturbation
  modes.

- **Copper landing exactly on a filled zone, or on an item of a different
  net, is SILENTLY REASSIGNED to that net across a save/reload.** So a
  deliberate perturbation can quietly become a no-op, and a check written
  against it passes for the wrong reason. Perturbation copper must land
  either on same-net copper or a few mm clear of everything.

- **Timestamps are the residue no seed removes.** Even with the board
  byte-stable, `kicad-cli`'s exports carry an embedded `CreationDate`, so
  every gerber, the drill file, the DRC reports and the rendered PNGs still
  diff on every run while being content-identical. Expect ~32 modified files
  after any build of the coupon and discard them with `git checkout --`; do
  not sweep `proof/review.md` into that, which is real content.

## Daisy Patch Submodule (the board itself, not the generators)

- **libDaisy's logger blocks for good once a PC has read two lines.**
  `StartLog(false)` only means it does not wait for the first one. Close the port
  after that and the next `PrintLine()` never returns: the foreground loop stands
  still, audio plays on, and nothing looks wrong. It cost the panel-state save on
  every board that had been listened to once (found 2026-12-23,
  `docs/hardware/persist-measured.md`). `shell/` puts `log_gate.cpp` in front of
  the USB transmit (`-Wl,--wrap=CDC_Transmit_FS`); `bench/` does not.

- **`bench/` prices a reverb and a math the board no longer ships.** Since
  2026-10-30 `shell/` builds the reverb tank at half rate and the engine with
  `-ffast-math -fno-finite-math-only` (`SHELL_REVERB_HALF=1`,
  `SHELL_FAST_MATH=1`, both default on; `docs/by-ear-decisions.md`). `bench/`
  and every desktop host build neither, so a bench row overstates the shipping
  block by roughly 60-75 k cycles (`proc`, measured on three workloads,
  `docs/hardware/cpu-hunt-measured.md` §5). Compare board numbers only against
  board numbers from the same switch set. `SHELL_FAST_MATH=2` folds the engine's
  NaN guards and the image build refuses it on purpose. Since 2026-10-31 the
  firmware also builds two lean switches on by default (`SHELL_LEAN_GRAIN_WIN`,
  `SHELL_LEAN_EXP2`; `SHELL_LEAN_SVF1` exists but is off), which `bench/` and
  the desktop hosts never see either (`shell/README.md`).

- **A measurement-image saving can vanish, or turn into a cost, in the
  shipping image.** The measurement image compiles both paths of a candidate
  and picks one by toggle bit, so a candidate that changes a class's layout
  (new members, a new branch in a shared setter) carries that layout into BOTH
  arms. V6, the one-pass voice filter, measured −12 to −14 k there and +15 k
  on three workloads in the listener image, including a sampler deck that
  never runs the new path (2026-10-31, `cpu-hunt-measured.md` §7). Confirm a
  layout-changing candidate with a listener-image reflash A/B (main's image
  flashed between arms when they share a git hash) before calling it a saving.

- **One 60 s `frame_max` is not a verdict.** The worst block of the same
  workload on the same image moved by ±135 k between runs (measured
  2026-10-30, `cpu-hunt-measured.md` §5). Judge a code change by its section
  window means on interleaved runs of one image; read `frame_max` only across a
  20-workload batch. And `SHELL_SEC` is the per-run split of the *worst block*,
  not a mean: one candidate was first called dearer from it and turned out to
  be neutral.

- **`System::GetNow()` runs about 25 % slow while audio plays.** It is HAL's
  SysTick count; why it loses time is not measured (ticks swallowed while the
  audio callback holds the core is the likely reading, not a proven one).
  Measured 2026-10-28 on Rev A (`docs/hardware/persist-measured.md`): the
  persistence policy's 300 000 ms floor elapsed in 404 s of wall time, its
  15 000 ms quiet in about 18 s. Time anything that must match the wall clock
  with DWT cycles (`shell/cycles.h`, wraps at ~8.9 s) or with audio blocks.
  `System::GetUs()` is a different trap: it wraps every ~21.5 s.

- **`memset` on the board is a byte loop, ~3 cycles per byte into SDRAM.**
  The shell links newlib-nano's size-optimised `memset` (one `strb` per byte).
  Measured 2026-10-24 on Rev A (fault R2): 64 KB of BBD line cost 198 k
  cycles, 2 x 1 MB of FLUX tape 6.31 M — a whole callback is 945 k. Never
  clear a delay line inside the audio callback; `BbdLine` and
  `InjectedDelayLine` keep a written-cell count instead and read stale cells
  as zero. A desktop run will not show the cost.

- **`hw.adc.Get()` reads about 3.1 % low — and it is libDaisy's ADC
  configuration, not the converter.** Measured 2026-09-17 during the test
  coupon's bring-up, on ADC_9 and ADC_10 (module pins A2/A3) with libDaisy's
  default configuration. Channels tied to the analog rail through 0 ohms came
  back as 63485 of 65535 — 96.87 % of full scale — on both multiplexers and
  both sense pins, repeatable to within 2 counts.

  The board is not the cause. A multimeter puts that rail at exactly 3.30 V
  against AGND, and at 0 V against the submodule's own +3V3 output, so the
  coupon's rail *is* pin A10 with nothing dropped in between.

  **The converter is not the cause either, and an earlier version of this entry
  said it was.** That evening the settle probe — which takes ADC1 away from
  libDaisy and drives it single-shot at `OVS_NONE` with its own sampling time —
  read the *same physical rail tie* on the *same board* as 65529..65533, i.e.
  full scale. Same node, same session, two configurations, 2050 counts apart.
  So the deficit lives in how libDaisy sets the ADC up (free-running DMA across
  twelve channels, `OVS_32`, its default sampling time), not in the silicon or
  its reference. **The mechanism within that configuration is unmeasured.** Do
  not replace one attribution with another; the measurement above is what is
  known.

  **One candidate is ruled out, though: it is not charge redistribution from
  the sample-and-hold.** That mechanism was measured on this board on
  2026-09-18 and it is real and large —
  [`settle-measured.md`](hardware/settle-measured.md) §7 has it at ±800 counts
  on a 5150 Ω channel — but it scales with source impedance, and the same probe
  found a 650 Ω channel already immune at under 10 counts. The channel reading
  63485 is tied to the rail through **0 Ω**. It cannot be this.

  **And it is not the sampling time either, measured the same day.** libDaisy's
  own ADC was re-initialised at 8.5, 16.5, 32.5, 64.5 and 387.5 cycles, all
  twelve channels kept so the DMA rotation stayed the shipping one, and that
  rail tie read **63485 at every one of them**, flat to within a single count
  across a 45× range of window. Lengthening the window does not touch the
  deficit. Two candidates down; do not spend the next session on a third
  without a probe that prints one.

  The same sweep did find something worth having, on a channel that is *not*
  0 Ω: see the §7 table in
  [`settle-measured.md`](hardware/settle-measured.md). A 5150 Ω divider reads
  19 counts low at libDaisy's default 8.5-cycle window and stops moving after
  `SPEED_16CYCLES_5` — so the panel's own pots are worth one rung up, and
  nothing beyond it.

  Within libDaisy's configuration the deficit behaves as a gain error rather
  than a zero offset, and the coupon's dividers prove which: three 50/50
  dividers off the same rail read 31716, 31737 and 31758. A gain error predicts
  `65535 * 1.65 / 3.4066 = 31742`; a 2050-count offset predicts about 30717, a
  thousand counts from anything measured. That part of the original entry
  stands — it is the attribution to the converter that was wrong.

  **The consequence is in the shipping firmware, not on the coupon.** A panel
  pot at its mechanical stop lands on 0.969, never on 1.0. Anything that waits
  for a normalized control to *reach* full scale — a mode that latches at the
  top of a range, a filter that is only "fully open" at 1.0, any `>= 1.0f`
  comparison fed from a pot — will never fire from the panel. Design ranges so
  the last few percent are not load-bearing, or normalize against a measured
  endpoint.

  Do not silently scale raw conversions to "fix" this. One submodule was
  measured; the number is not known to be a family constant, and a correction
  factor baked in from a single board is a worse trap than the error.

  The pattern that worked instead is in `shell/coupon_expect.h`: the board
  carries 0-ohm ties to both rails, the scan measures them every round, and
  every other channel is judged against that measured span rather than against
  65535. Judged against full scale the coupon reported four failures and looked
  broken; judged against its own span it is 24 of 24. Full scale grades the
  reference, the span grades the board. Note that self-calibration needs
  guards or it hides the faults it is meant to find — see the `Span` validity
  conditions and the red-proof in `tests/test_coupon_expect.cpp`.

- **The clock the ADC counts its own cycles in is 6.146 MHz, not the 12.29 MHz
  `settle-budget.md` §1 assumed — exactly half.** That is the *conversion*
  clock, and naming it precisely matters: the measurement below is taken
  downstream of both PLL3R and the prescaler, so it cannot say which of the two
  carries the factor of two. Whether PLL3R delivers 12.29 MHz instead of the
  24.58 MHz its dividers predict, or the prescaler divides by more than 2, is
  unmeasured — do not "correct" either one to make the arithmetic come out.
  (An earlier version of this entry called the measured figure the ADC *kernel*
  clock, which claims more than was measured.)

  Measured 2026-09-17 by the settle probe, and the measurement is cheap enough
  that nobody should ever assume it again: run the
  same conversion at two sampling times and the difference in elapsed core
  cycles is *purely* ADC cycles, because every fixed overhead cancels. At
  `ADC_SAMPLETIME_16CYCLES_5` and `ADC_SAMPLETIME_387CYCLES_5` the DWT spans
  were 2311 and 31286 core cycles over 371 ADC cycles, giving 78.10 core cycles
  per ADC cycle and 480 MHz / 78.10 = 6.146 MHz.

  **The long span reads a few core cycles differently from boot to boot, and
  that is measurement noise, not a discrepancy to chase.** `settle_plan.cpp`
  bakes `kClkSpanLongCyc = 31286` (it needs a fixed figure to pick a sampling
  rung on a host with no board); the captures have read 31286, 31287 and 31284
  on three separate boots of the same image family. Within one boot every block
  prints the same value, because the clock pass runs once at startup — so the
  spread is boot-to-boot, about 0.01 % on the derived clock, and it moves no
  rung boundary and no offset. Do not "fix" the baked constant to match a
  capture.

  Everything derived from the assumed clock is wrong by 2×: one ADC cycle is
  162.7 ns, not 81.4, and a 16.5 + 8.5 = 25-cycle conversion takes 4068 ns, not
  2034. `docs/hardware/settle-budget.md` §1 carried the wrong figure and every
  number downstream of it inherited the error; both were corrected on
  2026-09-18, and what the coupon went on to measure with the corrected
  instrument is `docs/hardware/settle-measured.md`.

  This cost most of an evening in a shape worth recognising: the probe
  subtracted the assumed conversion time from its measured span and reported
  the remainder as "start-to-aperture latency". The 2034 ns shortfall showed up
  as a mysterious 2752 ns of overhead that no amount of register-level
  tightening could remove — because it was not overhead at all. **A constant
  that the instrument could have measured, sitting next to the instrument as a
  literal, is where the error hid.** Derive it at startup instead.

  Two consequences that outlive the number. The sampling window is part of the
  measurement instant, not just a model term: the S&H holds at the *end* of it,
  so at 16.5 cycles the effective sample lands 2685 ns after the conversion
  starts, and anything settling faster than that is invisible. And the timing
  jitter floor is one ADC clock period — measured 138 ns against a 162.7 ns
  period — because the DWT counts core cycles while the conversion starts on
  the ADC's own edge. That is clock-domain-crossing quantisation, not software
  residue; no delay grid on this part can be finer than one ADC clock period
  without a faster ADC clock.

- **`sample_now()`'s timeout path leaves `ADSTART` set and never drains `DR`,
  and `measure_point()` folds the timed-out sample into the point as a 0.**
  `shell/settle_probe.cpp`: on `kPollTimeoutCycles` the function returns 0
  without stopping the conversion (no `ADSTP`) and without reading `DR`, so a
  conversion that later completes leaves `EOC` set and its value in `DR` — the
  *next* call can then return that stale value as its own. The caller makes it
  worse: `measure_point()` has no timeout branch, so the 0 goes into the sum
  and into the min, dragging that grid point's mean down and pinning its `min`
  to 0, which is a settling curve with a hole in it that looks like data.

  **Unreachable so far.** Every hardware capture to date prints `timeouts=0` on
  every `SHELL_SETTLE_CAL` line, which is why this was recorded rather than
  fixed at the end of the branch — changing measurement behaviour to close a
  path nothing has ever taken is the worse trade. **Raise it the moment a
  nonzero `timeouts` is ever seen**, and the fix is `ADSTP` plus a `DR` drain
  on the timeout path before anything else runs.

- **A bring-up probe that scans once and then reprints its buffer is
  indistinguishable from a working one.** Same shape as the stale-object trap,
  one layer up: the values are per-channel correct, the report is well formed,
  and it describes only the instant the board booted. Two coupon readings taken
  with the pots at opposite mechanical stops came back bit-identical, and the
  board was suspected before the firmware was. What gave it away was the
  absence of noise — 13 consecutive blocks without a single LSB of movement on
  any of 24 channels, which a live 16-bit converter does not do. Rescan inside
  the loop, and treat a perfectly still reading as a symptom rather than a
  clean one.

- **Anything printed before the firmware's forever loop never reaches a host
  over USB-CDC.** `StartLog(false)` does not wait for a terminal, so a
  boot-time `PrintLine` goes out within milliseconds of reset — long before
  Windows finishes enumerating the CDC device. `SHELL_SETTLE_WARMUP` did not
  appear **once** in a 2730-line capture, and the status flags on it were the
  whole point of the line. Resetting the board to catch it does not help: the
  reset re-enumerates the device and kills the open handle. This has now cost
  three separate rounds on one branch (`SHELL_SETTLE_CLK`'s spans, then its
  derived arithmetic, then the HAL statuses), each time in the same shape —
  data nobody could observe, mistaken for data. **Anything a reader has to see
  is printed inside the loop.** A boot line is still worth keeping for SWD or a
  logic analyser; it may never be the only place a fact appears.

- **`hw.GetAdcValue(i)` is not a reading, it is a filter's output that only
  moves when someone runs the filter.** On the Patch Submodule it returns
  libDaisy's `AnalogControl::Value()`, which updates only when
  `ProcessAnalogControls()` runs — and nothing in `shell/` called it. So
  `MuxScan::step()` stored 0 for five weeks behind a green CPU run, which
  priced the reads and never looked at their values. Found by reading the
  source on 2026-09-28, not measured (spec
  [`2026-09-28-coupon-panel-scan-design.md`](superpowers/specs/2026-09-28-coupon-panel-scan-design.md)
  §2); the scan-check capture
  ([`scan-measured.md`](hardware/scan-measured.md)) shows the raw path reading
  real values. Use the raw DMA word, `hw.adc.Get(i)`. And never put
  `AnalogControl`'s slew filter behind a mux: it would average across channel
  changes.

- **The audio deadline in `SHELL_PLAY_LAW`'s `cb` window is ~930–960 k
  cycles, not 960 000, and not a fixed number.** Measured 2026-10-18 by
  aligning coupon recordings to the probe log
  ([`cpu-headroom-measured.md`](hardware/cpu-headroom-measured.md) §3): a
  block at 932 214 clicked, blocks at 934–945 k did not, 945 388 clicked
  once. 12–30 k of every block run outside the window (interrupt entry,
  libDaisy's sample conversion, the other priority-0 interrupts, USB), and
  how much varies. Quote callback targets against ~930 k, never against the
  block length.

- **A global store inside the per-sample loop costs far more than its
  instructions.** Two callback-profile designs on 2026-10-18 booked time to
  segments through global counters written inside `Instrument::process`'s
  sample loop (a call per mark, `20c46513`; inline marks, `37830e2d`): both
  pushed every block over budget and starved the USB log, although the
  added instruction count was a few percent. **The mechanism is not
  measured** (a likely one: the compiler must assume the store aliases engine
  state and reloads it). What is measured: stamps into a stack array whose
  address does not escape until the loop is over (`engine/util/probe_mark.h`)
  cost almost nothing. Instrument the hot loop that way or not at all.

- **libDaisy's EXTI layer cannot serve both transport jacks, and enabling
  `EXTI15_10_IRQn` in the NVIC turns the latch into an interrupt storm.**
  Read from the source on 2026-10-19 (spec
  [`2026-10-19-clock-and-reset-jacks-design.md`](superpowers/specs/2026-10-19-clock-and-reset-jacks-design.md)
  §3), not seen on a board. CLOCK is on B10 = PG13 and RESET on B9 = PG14
  (`daisy_patch_sm.h`), and both lines share `EXTI15_10`.
  `GPIOInterruptHandler` (`lib/libDaisy/src/per/gpio.cpp`) keeps **one pin per
  EXTI channel**, so a second `RegisterPin` on the same channel overwrites the
  first; its `HandleInterrupt` clears only the stored pin, the IRQ runs at
  priority 0,0, and libDaisy defines `EXTI15_10_IRQHandler` itself, so a handler
  of your own collides at link time. `GateIn::Init` configures a plain input
  and does not touch the EXTI, which is why polling `GateIn::Trig()` is the
  only supported path and can miss a trigger shorter than the polling interval.

  `shell/gate_latch.cpp` therefore sets up edge detection on lines 13/14
  itself and leaves the NVIC alone: `SYSCFG->EXTICR[3]` to port G, falling edge
  (`GateIn` inverts), `EXTI->IMR1` unmasked so the pending bit latches, and
  `NVIC_DisableIRQ(EXTI15_10_IRQn)` written **first and explicitly**, so the
  "no interrupt" does not depend on a reset default. Each block reads
  `EXTI->PR1` and clears only the bits it read. **The trap:** if later code
  enables `EXTI15_10_IRQn` (for example a libDaisy `GPIO` in
  `Mode::INTERRUPT_*` on any pin 10..15, whose `GPIO::Init()` calls
  `HAL_NVIC_EnableIRQ`), libDaisy's handler runs, clears only its own
  registered pin, and lines 13/14 re-fire at priority 0 forever. A guard in
  `shell/test_clock_wiring.py` (`shell_clock_wiring_guard`) fails on an
  `EXTI15_10_IRQHandler` in `shell/` or any enable of that NVIC line. Whether
  `PR1` latches an edge while the line is masked in `IMR1` was not settled from
  the reference manual; the unmask sidesteps the question, and it does latch
  that way: 500 clock edges on Rev A, none lost (2026-12-29,
  `docs/hardware/clock-measured.md`).
