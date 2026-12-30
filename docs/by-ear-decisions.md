# By-ear decisions — tuned by listening, do not "fix"

Moved out of session memory on 2026-08-19 so that every agent — including
subagents, which never see the session memory — reads the same list. Every
value below looks like it could be "corrected" from a spec or from first
principles, but it was set (or confirmed) by Bastian listening, and must not
be reverted or "finished" without a new listening pass. Entries about the
flow/terrain layer struck on 2026-08-14 are omitted; their record is in
`docs/attic/`. The cross-cutting code traps are in
[`docs/gotchas.md`](gotchas.md).

The governing philosophy (Bastian's stated rule for the whole instrument,
from M5a): **a ceiling stays only if it prevents an actual failure, never
merely an unpleasant sound; where opening a path lets a value diverge, add
the bounding nonlinearity the instrument already has rather than re-imposing
a ceiling.**

## Filter, dynamics & master

- **Resonance cap 0.90, moved DOWN from the inherited 0.95.** The 0.95 was
  already unstable under a swept cutoff. 0.90 is a headroom limit, not a
  divergence limit — only 1.0 actually diverges. Do not restore 0.95.
- **Dynamics gain computer** (M4.6 by-ear round): `kEnvCeiling 0.4` (−8 dBFS
  post-comp envelope cap), asymmetric gain smoothing (down 0.5 ms / up 2 ms),
  attack scaling 5→2 ms with amount. `kMakeupComp` stays 0.9 — it is only
  safe *because* of the envelope ceiling; don't raise the makeup without
  re-checking the ceiling.
- **Fast-tanh CPU cut (v2.6.0) cleared by listening**, not by measurement:
  echo bloom at max feedback and master DRIVE at high settings were both
  checked by ear and judged inaudible despite the approximation error.
- **LVL/COMP's zone split and taper were accepted by ear** ("comp ist ok
  jetzt"): split `kLvlCompSplit = 0.6`, taper `kCompShape = 0.6`. The merged
  knob originally mapped the compressor linearly into its top fifth and the
  volume "pulled hard" there (make-up goes as `1 + 9a²`). The fix needs BOTH
  halves; widening alone only moves the cliff. `kCompTop` stays **0.7** —
  lowering it to ~0.55 is a known available lever that was deliberately not
  pulled; pulling it is a new voicing decision needing its own pass. The init
  value IS `kLvlCompSplit` and must move with it. Guarded by
  `test_comp_zone_makeup_rises_evenly_across_its_travel` in
  `host/vcv/res/test_panel.py`.

## Reverb

- **`kWetGain = 0.40f` (−8 dB) wet trim**, ear-tunable range 0.40–0.50, set
  after a 4-pass clipping saga in M4.5 (bloom plateaus near full scale at the
  Oliverb output taps).
- **MIX default 0.25 (M4.8)**, deliberately leaner than the old fixed join.
  MIX multiplies on top of `kWetGain`, so the pre-M4.8 balance actually sits
  at MIX 0.5 — the spec's claim that 0.25 ≈ old balance was an arithmetic
  error, corrected after listening.
- **DIFFUSION AP coefficient `0.90·n`, boot 0.7** (M4.9), A/B'd by ear
  against the old fixed diffusion; boot 0.7 → coeff 0.63 ≈ the old stock
  ~0.625 room.
- **The reverb mod split: three engine controls, one knob.** Since 2026-07-15
  the Oliverb-based `AmbientReverb` exposes three separate controls —
  DIFFUSION (`set_diffusion`, allpass coefficient only, pure room density),
  SMEAR (`set_diffuser_mod_depth`, LFO depth on the 4 input diffusers — what
  melts slap-echoes into a wet wash) and MOD (`set_mod_depth`, LFO depth on
  the tail delays — the audible pitch-wobble). Coupling all mod to DIFFUSION
  had meant taming the wobble also killed the wash. Since the 2026-08-09
  control reduction only **DIFF has a knob**; SMEAR is a host-pushed
  constant (`set_reverb_smear(0.30f)` in the control law and
  `bench/audition/init_patch.cpp`), and so was MOD (`0.15f`) until
  2026-10-19. **Confirmed by ear 2026-08-09** ("smear ist ok") even though
  0.30 nearly halves the old snapshot's 0.484 — the numbers came from
  Bastian's stated practice, not from the patch. Do not restore 0.484/0.237,
  do not propose giving SMEAR a knob back, and do not treat the SMEAR
  constant as provisional. **WOBL is the exception, reversed by Bastian on
  2026-10-07:** MOD has a knob again (`REV_MOD`, caption WOBL, spec
  2026-10-18 root-and-wobl-knobs) that boots at **0.15**, the old constant,
  so the factory patch does not move. 0.15 stays the by-ear value ("wobbel
  fest auf .1 - .2"); the knob only lets him leave it. The split stays fully
  driveable from render scenarios (`reverb_wash.json`).

## Modulation & sequencing

- **Pitch must not be a drastic target of other (center-section)
  modulations.** Rule set after the M4 by-ear pass, where weather/couple
  demos pitched wildly. `SuperModulator::spot` skips `LANE_PITCH` entirely
  (its comment: the melody is the anchor everything else stumbles around);
  the other 4 lanes still lurch. Applies to any future modulation source
  aimed at the pitch lane.
- **CHOKE's snapped-state semantics**, arrived at after three separate
  play-tests. A continuous curve "felt broken"; the final form (rev. 4) is
  five snapped states — off, per-side "choke" (blocked while the priority
  side holds a note), per-side "choke thru decay" (blocked through the
  audible decay, env > 1e-4). Do not go back to a continuous or probabilistic
  curve without re-running the play-test.
- **Entropy sequencer part-A LEVEL target turned off** (by-ear round of
  2026-07-12): STEP + S&H on LEVEL at low SMOOTH clicks audibly by
  construction on sustained tones — not a bug to "fix" by changing SMOOTH.
- **`kFlowNoteMinS = 0.060f` and `kFlowSlewFrac = 0.35f` in `lane.h` stand as
  chosen** (FLOW melody pass, accepted by ear 2026-08-13, "doch sind alle
  ok"). Both were first guesses set by *arithmetic*; the deferred listening
  pass happened and confirmed them. Code comments saying "A FIRST GUESS SET
  BY ARITHMETIC, not by ear" describe their origin, not an open item. The
  round's largest sonic change — a drone getting a stepped sequence where it
  used to get a smooth sine drift — was accepted; do not "restore" the glide.

## FLUX (BBD echo)

From the FLUX BBD rewrite's ear pass (2026-07-27/28) and its close-out:

- **FLUX DRIVE's ceiling is FIXED at `kSatCeil`, never `kSatCeil / g`.** The
  inverse-gain makeup law held small-signal loop gain at unity but shrank the
  saturator's ceiling by the dB range's own width — measured as 14 dB of
  echo-level loss across the knob, which is why DRIVE was first reported
  inaudible. A later reading may see the missing makeup gain as an omission;
  it is not. `kDriveLoDb`/`kDriveHiDb` = 0/+12 were chosen from a measured
  bracket, and **the corrected DRIVE was accepted by ear on 2026-07-30**
  ("drive ist ok") — nothing is owed to this work. Raising `kDriveHiDb` is an
  available lever but a new voicing decision.
- **`Flux::set_feedback` divides `bbd_drive_gain()` out of the coefficient,
  and the division belongs in `Flux`, not `BbdEcho`.** Without it the
  FEEDBACK setting for a 15 s tail slid 0.57 → 0.14 across DRIVE ("DRIVE
  schickt das Delay früh ins blooming feedback"). `BbdEcho` is left honest
  (its loop gain really is `feedback × g`, held by a test), so the division
  looks redundant from inside the model. It is not — removing it restores
  the fight.
- **FEEDBACK above ~0.56 self-oscillating at any DRIVE is NOT a bug.** A
  path-dependence probe found no latched state (hot and cold histories
  converge). DRIVE never held the tail up; only FEEDBACK does.
- **FLUX stays MONO — decided 2026-07-30, closed.** The stereo `BbdEcho` pair
  was collapsed to one line per deck (mono input `0.5·(l+r)`, fanned back to
  both channels): the centred echo is the intended sound and the lost width
  does not need recovering. Do not treat the collapse as provisional, do not
  "restore" stereo FLUX, do not add a widening layer. A listening pair exists
  if ever reopened (`host/render/scenarios/flux_mono_{dry,verb}.json`). The
  mono/stereo angle is essentially mined out: the synth voice, `Comp` and
  `Grit`'s Drive share state across L and R — what differs per channel is
  duplicated *calls*, not duplicated state. (`Grit`'s Reduce owns one
  Decimator and SampleRateReducer per channel since 2026-10-27: the shared
  pair dropped L at some intensities.)

## BODY

- **`kBrightTiltDb = 17`, `kBrightTiltShape = 3` in `body_voice.cpp`** — the
  loudness BodyVoice derives from brightness, because its FILTER is a timbre
  parameter that produces almost no loudness on its own (10.8 dB end to end
  vs SYNTH's 27.9). Confirmed by ear ("funktioniert, ist jetzt schön soft").
  FILT being a much stronger volume control on BODY than on SYNTH (−8.0 dB at
  −0.2 vs −2.6) is the point, not a bug — without it the left-end fade must
  erase the whole signal inside 0.2 of knob travel (the cliff this repaired;
  see [`gotchas.md`](gotchas.md)).
- **The dead zone below FILT −0.6 at a centred FILTER lane was left in place
  deliberately.** It affects every engine, comes from the fade window's
  geometry, and touches the documented invariant
  `kFiltLeftScale >= 1 + kFiltFadeRange` in `synth_engine.h`.
- **`kFlowSatCeil = 0.4f` in `body_voice.cpp`** — the soft ceiling on BODY's
  output while sustaining, confirmed by ear ("ja passt") after the measured
  worst FLOW peak fell from 629 to 0.283. It is gated on `_sustaining` and
  must stay that way: struck notes reach 1.088 at some settings, so an
  ungated ceiling would compress them too and change a character tuned by
  ear.

## Sampler

From the 2026-07-22 fix pass (register IDs in the test suite):

- **SCAN jumping to the MELO knob position on an ENG flip is NOT a bug
  (F-07).** A soft-takeover was built and deliberately reverted:
  `host/vcv/README.md` states under "Known limitations" that knob position
  holds across engines with no separate memory and no soft takeover, on
  purpose, because the hardware has none and both sides should behave alike.
  A future reviewer will re-report this — it is a design decision.
- **Feedback saturation knee `kFbSatKnee = 0.90`** (coefficient, not knob),
  measured not guessed. It leaves a factor-3.2 discontinuity at the
  threshold, accepted: removing it needs unconditional `tanh`, which costs
  the shipped default 57 % of its level. Do not "finish" this by making the
  saturation unconditional.
- **MOTION's scatter on a sampler deck (F-04, variant a).** The hard clamp
  that folds away the lane's negative half — chosen over deleting the
  scatter — is still the accepted form, judged by ear from the
  `sampler_extremes` render, not an oversight. What changed since (voice-
  knobs-dpth-edge, task 1): the base used to be discarded on a sampler deck,
  with MOD as the only control; DPTH now writes that base and the sampler
  reads it halved (`sampler_cfg::kMotionBaseScale`), so DPTH moves the
  scatter too. That also makes the pulse-vs-breathe question DPTH-dependent
  rather than unconditional: at DPTH 0 the clamp still throws the whole
  negative half away and the scatter *pulses*; above DPTH 0 the sum sits off
  the floor and the clamp should bite less, softening toward a *breathe* —
  unmeasured where or how far. See the open-question comment above the
  `ENGINE_SAMPLER` block in `part.cpp` for the two named alternative
  formulas, still unresolved.
- **`kSpawnHeadroom = 2`.** Caps live grains at `ceil(overlap) + 2`, and
  through `len_ceil` it also caps how far tape mode may stretch a grain — one
  constant, two jobs. Bastian chose 2 over 1 to keep tape's smear out to ~4
  semitones down instead of ~2, paying 1.18 instead of 1.14 solo
  peak-to-mean. 1 is **not** the "better default"; it is the other side of
  the trade. Table and attribution sit at the constant in
  `sampler_config.h`.

## FEED

The engine shipped with every constant below the "by ear, first try" line in
`engine/feed/feed_config.h` at its first guess. These are the ones a listening
pass has since settled; the rest are still first guesses and still Bastian's
to confirm.

- **`kFbBaseCycles` 0.14, raised from 0.08** (2026-08-19). Chosen off a
  six-render A/B that crossed `kDampFixedHz` with `kFbBaseCycles` and stepped
  BOND 0 → 1 over 26 s. The brief was *"ruhig hart, filtern kann ich selbst
  dahinter"*: the escalation is what the engine is for, and its top end is the
  output FILT's problem. **It deliberately sits above the 0.08 at which the
  bank alone was measured to tip** — that ceiling is still a real
  measurement, and this value knowingly exceeds it. Do not reconcile the two.
- **The in-loop damp stays BRIGHT at `kDampFixedHz` 3200 Hz.** Darkening it
  (1200 Hz and 500 Hz were both rendered) was explicitly rejected: it removes
  the brightness for every patch instead of leaving it under a knob. If a
  later session wants a darker coupling, the answer is a knob, not this
  constant.
- **`kFiltRes` 0 is NOT a by-ear value** — it is measured, and it is in this
  list only so nobody moves it looking for "some resonance". At 0.15 the deck
  exceeds its own saturation ceiling by 4 dB. See
  [`gotchas.md`](gotchas.md) for the `r^0.25` trap behind that.

Still first-try and still open: `kIndexMaxCycles`, `kFbPitchSlope`,
`kFbAttenMin`, `kFbOffsetRange`, `kSpreadKneeCt`, `kSpreadMaxCt`,
`kRatioMagnetTop`, `kRatioMagnetExp`, `kRatioMax`, `kDampFixedHz` (confirmed
only against darker alternatives, not swept), `kFloorFoldStart`,
`kFlowFloorMin`, `kAccentVelFloor`, `kAccentDecFloor`, `kSatCeil`, `kSubMax`,
`kDepthBase`.

### FEED: DPTH is yours to turn now

`kDepthBase` (0.5) is still **first-try**, and since 2026-08-19 it has a knob
— `DPTH` in VOICE, one per deck, on both panels. It boots on exactly that
constant, so nothing has changed until you move it.

What is worth knowing before the listening pass:

- **DEPTH at 0.5 is a defensive requirement, not a measurement.** Spec §4 asks
  that it be a good sound because the control had no knob; now that it has one,
  that requirement can be tested instead of assumed.

If a listening pass moves `kDepthBase`, move the CONSTANT in `feed_config.h` —
the DPTH knob default is derived from it and a gate recomputes the derivation.

`kDampFixedHz` (3200 Hz) is also still first-try and was briefly reachable
through the EDGE trim; EDGE was withdrawn 2026-08-20 (see "EDGE" below), so
`kDampFixedHz` is once again a fixed constant with no panel reach.

### FEED level parity

- **`kDeckGain` 0.25** (2026-08-19). Not a taste setting — a parity target.
  Bastian's brief: *"die sollen gleich laut sein damit man auch im laufenden
  Betrieb die Engine wechseln kann ohne dass es krasse Lautstärke-Ausreißer
  gibt."* Do not raise it to make FEED "present"; the deck is meant to sit
  where SYNTH sits. Re-measure if `kPairs` changes. Full table in
  [`engine-map.md`](engine-map.md).
- **Open, not decided: BODY sits 10 dB (drone) to 29 dB (struck) below SYNTH**
  on the same probe settings. Under the same parity brief that is a defect,
  but BODY's level rides MATL and EXCIT hard and one setting is not a verdict.
  Needs its own pass before anything moves.

## EDGE (withdrawn 2026-08-20)

EDGE was removed on 2026-08-20 after a listening pass — at neutral 20 Hz
±3 octaves the knob's negative half was inaudible (≤0.08 dB at 55 Hz) and its
positive extreme took only ~5 dB off a 110 Hz fundamental. Both figures are
the one-pole high-pass (`OnePoleHp`) at that neutral, as SYNTH, WAVE, SAMPLER
and BBD ran it — measured with `OnePoleHp`'s own math in a scratchpad probe
(48 kHz, 4 s per point, RMS ratio). Do not reintroduce it as a wider-span
high-pass without a new design pass; the open question was whether EDGE
should have been a tilt at the deck output, not whether its span was too
small.

## DPTH, on the other five engines

FEED's own DPTH item is above, under "FEED: DPTH is yours to turn now" — that
section already covers `kDepthBase`. This one covers the first values
`docs/superpowers/specs/2026-08-19-voice-knobs-dpth-edge-design.md` introduced
on the other five engines, none of them confirmed by ear yet (spec §9).

- **`sampler_cfg::kMotionBaseScale = 0.5f`.** DPTH's base reaches a sampler
  deck halved, not at face value: knob 0.5 → base 0.25 (jitter window half a
  content length, ORGANIZE/SCAN stay audible), knob 1.0 → base 0.5 (the
  degenerate all-uniform state described under "MOTION's scatter on a
  sampler deck" above), knob 0.0 → base 0 (today's behaviour, the return
  ticket). Whether 0.25 — DPTH's shipped default of 0.5, halved — is the
  right factory point is unconfirmed (spec §9 item 2).

- **BODY's DPTH may be a whisper.** `body_voice.cpp`'s `kDriftDetuneCt = 3.f`
  caps the drift at ±3 cents, and `kDriftPanAmt = 0.25f` moves a pan fan that
  is pinned to centre on BODY's one voice (`BodyVoice::kEngineVoices == 1`)
  — so a full DPTH sweep on a BODY deck buys ±3 cents of pitch wander and
  nothing in the stereo field. If the listening pass finds `SWAY` too small
  to be worth a quarter of the VOICE row, `kDriftDetuneCt` is the ceiling to
  move, not the knob (spec §9 item 6).

- **DPTH at the top of its travel on a BBD deck reaches above unity before
  the loss pole.** `_fb_lane = clampf(t[LANE_MOTION], 0.f, 1.f) * 1.2f /
  bbd_drive_gain(_drive)` (`bbd_engine.cpp`), so DPTH 1.0 lands at
  `1.2 / bbd_drive_gain(DRIVE)` — above 1 before the loss pole eats into it.
  Not new territory (`MOD` could already drive the lane to 1.0 today), but
  newly reachable without modulation, under one finger, for the first time.
  A listening item, not a bug (spec §3.4); no probe has run yet.

## Panel & factory patch

- **The reduced panel's two contested legends stand** (confirmed 2026-08-09):
  the TIMING box heading (renamed from TIME so the delay knob could take that
  word) and COUPLE's `FREE|GRID`, at nine characters the longest label on the
  instrument. Do not "shorten for the hardware" — the footprint was measured
  and `res/test_hw_panel.py` guards it.
- **The factory patch is NewInit.vcvm (2026-08-29).** The first snapshot that
  *revises* its predecessor instead of replacing it: FM-INIT.vcvm (2026-08-21,
  itself the third wholesale replacement after drone.vcvm → FF_hw_Init.vcvm)
  played and saved on from a 2.22.0 module, 12 of the 72 panel values moved
  plus 5 MOD depths. FM-INIT's decisions therefore still stand and are not to
  be "fixed" back: deck A boots **FEED** against **WAVE** on deck B (no SYNTH,
  BODY or SAMPLER deck at boot), **deck B boots in step mode**
  (`STEPS_B == 8`), **TEMPO is off its floor** (79.47 BPM), **DRIFT is parked
  at 0**, and SCALE is Minor pentatonic, outside the modes group. What
  NewInit adds, also by ear:
  - **the MOD layer boots dialled** — five HOST depths off noon (SUB on deck B,
    DETUNE on both, MORPH, REV_DIFF), the first factory patch to use the layer
    for anything past its three engine-backed faces. `gen_panel.py`'s
    `INIT_MOD_KNOBS` is where they live and why they are not in the tables.
  - **the decks no longer share one compressor amount** — deck B stays at the
    top of LVL/COMP (0.7, the taper's maximum), deck A came off it to 0.576.
  - **PACE moved further down**, from 0.168 to exactly ×1/16 (0.1).
  - **MORPH boots at centre**, where FM-INIT leaned to deck A.
  Comments and specs describing the FM-INIT, FF_hw_Init.vcvm or drone.vcvm
  boot sound describe closed lineages.
- **DPTH no longer boots neutral.** The knob shipped (2026-08-19) with a rule
  that both decks start at `feed_cfg::kDepthBase` so an existing patch could
  not change; this patch dials deck A to 0.365. `res/test_panel.py` keeps the
  deck-B-on-the-constant half of that guard and pins deck A's departure.
- **DETUNE has per-deck init values matching each deck's booted engine** —
  SYNTH and BODY read the same knob through different scales that only agree
  at full deflection, so there is no single correct number (see the
  control-merge init trap in [`gotchas.md`](gotchas.md)).
- **The aluminium print's field tints run at ×3 the screen's** (by eye,
  2026-10-13). `gen_hw_alu.py`'s `PRINT_TINT` triples both field washes for
  the UV print only; the VCV panel keeps ×1. Chosen from rendered previews at
  ×1/2/3/4/6, before any print was seen — a real plate may move it, but
  nothing else should. Same day, also by eye: the print covers the whole
  plate (with bleed), not just the fields on bare anodise.

## MOD latch layer (2026-08-22) — CONFIRMED BY EAR

The branch that gave every wreathed knob its own modulation depth
(`docs/superpowers/specs/2026-08-22-mod-latch-layer-design.md`) surfaced two
real behaviour changes on the way. **Both were listened to and confirmed on
2026-08-22, together with the functional and visual checks.** They are settled
decisions now: do not revert either one, and do not "correct" the code that
produces them, without a new listening pass. Both look like bugs from the
source — a base that moved and a knob that grew a second modulated meaning —
which is exactly why they are recorded here.

- **The functional and visual checks are RUN and passed, 2026-08-22.** Bastian
  latched MOD on `FireflowHW` in interactive Rack: the swap, the booted depth
  positions, the excluded knobs, the audible anchor and the ring spacing all
  behave. Keep the list below — it is the regression checklist for the next
  time this widget code is touched, and it is the only coverage that exists
  for it.
  Task 6 (`host/vcv/src/Fireflow.cpp`: `modLatched()`,
  `ModSound<W>`, `ModDepth<W>`, and the rewritten
  `WK_BIGKNOB`/`WK_KNOBC`/`WK_SMKNOB`/`WK_KNOBI` case) can be reached by
  nothing else: Rack does not link into `spky_tests`, so that code has no
  automated coverage at all, and screenshot mode renders the unlatched
  browser-preview state (`module == nullptr`) and exits without clicking a
  control, opening a context menu or producing audio. Preserved here because the report that
  first wrote it down lived in gitignored `.superpowers/sdd/` scratch and was
  cleared once the branch merged. (This checklist also once named a
  `ModDepthRing` widget that drew a *second*, dynamic accent ring in Rack
  while latched; the owner deleted it 2026-08-22 after reviewing the
  rendered panel — the printed accent ring on the plate already marks
  modulatability and does not change with the latch, so the checklist below
  no longer expects a ring to appear or disappear.) Still to check by hand
  on `FireflowHW`:
  - Latch MOD (click the MOD button): every wreathed knob swaps to its depth
    twin. The knob's own printed body ring stays in its zone accent colour
    (teal/orange/blue-grey) exactly as it prints when unlatched — nothing
    extra appears or changes on the plate when the layer engages.
  - The three engine-backed depth defaults land at their booted positions:
    TIMB depth ≈ 1.0, DPTH depth ≈ 0.7, FILT depth ≈ 0.55. Every other depth
    twin booted at noon when this list was written; since NewInit.vcvm
    (2026-08-29) five more are dialled on purpose — SUB on deck B, DETUNE on
    both decks, MORPH and REV_DIFF in the centre. Seeing those off noon is
    the factory patch, not a fault.
  - The excluded knobs stay live and unchanged while latched: MOD, GRIT,
    TIME/FLUXRATE, DRFT, SYNC/COUPLE, CHOK, and the whole clock/structure
    row (STPS, SONG, RATE, VARY, TEMP, SYNC, SHFL).
  - Unlatch MOD: sound knobs return, values kept, nothing reset.
  - Audible anchor: with MOD latched and deck A's master MOD knob turned up,
    raising deck A's FILT depth knob should audibly deepen SIZE-axis
    modulation; turning deck A's master MOD down to 0 should stop the
    texture modulation while the pitch phrase keeps playing.
  - General visual check in a live patch: nothing overlaps oddly at the
    edges of big vs. small knob sizes (printed body ring radius 6.0 mm big,
    4.4 mm small), and no ring visually collides with a neighbouring
    control on a tightly-packed row.
- **Deck B's `LANE_MOTION` base now actually moves, 0.0 → 0.5 (0.25 on a
  sampler deck, which halves the base) — heard and kept, 2026-08-22.**
  `inst.set_target_base(p, spky::LANE_MOTION, pp(DEPTH_A, p))` was reading
  `params[DEPTH_A + 1*PART_STRIDE]` — index 89. `DEPTH_A`/`DEPTH_B` are
  appended, non-strided ids, so deck B's DPTH knob never reached the engine:
  before this branch that index sat past the end of a 71-element params
  vector, and this branch's 49 appended params turned it into a silent
  in-bounds alias of `MODD_DENSITY_B` instead (see the `pp()` trap in
  [`gotchas.md`](gotchas.md)). Fixed in `0d9f959` to the explicit
  `params[p ? DEPTH_B : DEPTH_A].getValue()`. Deck A was always correct and
  is unaffected. **Heard and kept, 2026-08-22:** deck B's scatter/jitter
  response to DPTH is what it should be at the restored base. Do not "restore"
  the old sound by reintroducing the aliased read — the old sound was the
  symptom of a knob that never arrived.
- **Sampler DENS now also modulates grain overlap, not only the groove gate
  — heard and kept, 2026-08-22.** `inst.sampler_overlap(p, ...)` was left reading the raw knob
  in `ea419ba` and changed to `mvp(DENSITY_A, p)` in `9f79141`, so both
  meanings of the DENS face now follow the same modulated read. Inert at
  init — DENS is one of the depths that still boots at noon, and NewInit.vcvm
  did not dial it — so it only bites once DENS depth is raised above 0. The "Sampler" section above justifies sharing
  DENS across gate and overlap with "both point the same direction
  (sparser)"; under modulation that stops being automatically true — the
  gate would breathe while overlap sat still if the two diverged under a
  swinging depth — which is the reason the change was made. With a DENS depth
  turned up it was listened to and kept: the two meanings track each other and
  the face still reads as one control. Do not split them back apart.
- **The MODBTN lamp double-pulses; it is not a steady light — by eye, owner's
  call, 2026-08-29.** The 2026-08-22 spec §5 specified the lamp as the latch
  state, and `led_law.hpp` implemented that as a steady `steps - 1`. Bastian
  asked for the opposite of discreet: the latch re-points every wreathed knob
  at once, so a lamp that sits still is furniture in peripheral vision and
  forgetting the layer is engaged is the expensive mistake. Two flashes of
  `kModPulseOn` 0.08 s separated by a `kModPulseGap` 0.08 s dark, then a long
  tail, `kModPulsePeriod` 0.5 s — a pair, chosen over the even blink that was
  offered alongside it, because an even blink of the same rate reads as a
  loose contact rather than as a signal. All three constants are by-eye
  candidates; the *shape* is not. Do not simplify it back to a steady lamp,
  and do not flatten the pair into a single blink, without asking. Guarded by
  `led law: MODBTN lamp double-pulses while the latch holds` in
  `tests/test_led_law.cpp`, which measures the dark-run lengths precisely
  because counting edges cannot tell a pair from an even blink.

## PULL (2026-08-22) — NOT YET HEARD, except the glide (2026-11-10)

PULL — chord gravity between the two decks — shipped on branch
`feat/pull-chord-gravity`, spec
`docs/superpowers/specs/2026-07-19-pull-chord-gravity-design.md`. Unlike every
other section above, nothing here has been through a listening pass at all;
both values are arithmetic first guesses, recorded so a later session does not
mistake "compiles and passes its gates" for "tuned."

- **`kPullDead = 0.03f`** (`engine/instrument.h`, beside `set_pull`) — the
  bipolar knob's dead zone at 12 o'clock. Chosen by analogy to the family's
  other cross-deck bipolar controls, not by ear on PULL itself. `|PULL|` is
  rescaled off it so full deflection is exactly a bind probability of 1.
  Unconfirmed: whether 0.03 reads as reliably off at noon on a real pot once
  the feature is audible, or whether it wants to be wider or narrower.
- **The bind probability is linear in `|PULL|` after the dead-zone rescale**
  — `(amt - kPullDead) / (1.f - kPullDead)` in `Instrument`'s control-rate
  block (`engine/instrument.cpp`). A first-try shape, not a curve chosen by
  ear. Whether the pull should feel more on/off (most of the travel already
  binding near-certain) or spread evenly across the whole span is an open
  listening question — do not curve it, and do not declare the straight line
  "correct," without a pass.
- **HEARD 2026-11-10: the live-retarget glide follows the note length.**
  Bastian reported that a bound note on a slow deck jerked when the leader
  changed chord mid-note: the old path was the fixed 40 ms linear change
  slew (measured 32 ms 10–90 % for a 2–3 st bend). A/B render, B accepted:
  the glide takes `kPullGlideFrac = 0.25f` of the longer of the previous note
  and the current one so far, floored at the 40 ms change slew and capped at
  `kPullGlideMaxS = 1.2f` (both in `Part::_control_tick`,
  `engine/parts/part.cpp`), on a smoothstep curve; a fire of the follower's
  own cuts a running long glide back to 40 ms. Measured on the A/B scenario
  (follower notes ~10.7 s, so the cap applies): 10–90 % in ~730 ms, max slope
  5–12 st/s instead of ~100 st/s. Side effect, accepted with it: a medium
  deck (1.33 s notes) now bends over ~0.33 s, not 40 ms; only notes under
  ~160 ms keep 40 ms. Scale/root/mode changes and bind/release keep the plain
  40 ms slew. Confirmed the same day on Rev A hardware (play image build
  `3447249`): "viel besser". Do not shorten the cap or straighten the curve
  without a pass.
- **HEARD 2026-12-30: chords stay in the scale.** Bastian reported
  chord progressions out of tune with VARY up. Four things changed, and none is
  a tuned value: a chord on a low root is struck with its own tones, a STEP
  strike lands on its note instead of inside the 40 ms slew, a held FLOW chord
  takes the third, fifth and seventh of the note its root moves to instead of
  carrying the old intervals along, and the upper voices of a chord bend to
  those tones on the root's own curve. The root's glide above is unchanged. A
  follower at COLOR 0 can still get other notes than before, because a leader
  with COLOR up now publishes the right chord. Confirmed the same day on Rev A
  hardware, asked whether the chords sound right: "Klingt gut". Not asked about
  on its own: a chord under a long PULL glide no longer moves in parallel, since
  each voice has its own way to go.

## MOD depth split (2026-08-23) — HEARD, one item still open

The bipolar depth knobs shipped with spec
`docs/superpowers/specs/2026-08-22-mod-sh-split-design.md`: right of noon the
lane's continuous output as before, left of noon the same lane sampled and
held on its own slot boundaries, noon a standstill. **Confirmed in Rack
2026-08-29** — Bastian latched MOD on a FLOW deck with SMOOTH up and kept all
three positions as they stand. Unlike the PULL section above, the *behaviour*
is no longer a guess. The dead-zone width below still is, and it is the kind of
question Rack cannot answer.

- **`kDepthDead = 0.04f`** (`control/mod_layer.hpp`) — the standstill
  zone around noon, there for the same reason `kGritDead` is: a 9 mm pot on an
  ADC cannot hit an exact zero, so without a zone "off" would be unreachable
  on hardware. `|depth|` is rescaled off it so both stops still reach a full
  ±1. **The alternative is 0.03**, which is what `kPullDead`
  (`engine/instrument.h`) uses and `kGritDead` (`control/control_law.h`)
  used until 2026-10-24 — fault R4 raised it to 0.06, because a GRIT pot set
  to noon by eye on Rev A #1 read +0.044, past 0.03. That is the first
  measured noon on a real pot, and it says ±0.04 is not safe either. This layer
  took 0.04 only because the spec asked for it (§5, "~±0.04"), and nobody has
  turned the two against each other. **The Rack pass could not settle this and
  never could have:** a mouse lands on an exact noon, so the zone is invisible
  there — it exists for the pot, and the pot does not exist yet. Open until M6:
  whether noon reads as reliably off on a real 9 mm pot at 0.04, and whether it
  should simply join the house 0.03.
  **The cost of changing it is not zero:** the stored init knob positions are
  pre-images under this constant, so 0.03 moves them from 0.712 / 0.568 to
  0.709 / 0.5635 — that means re-running `res/gen_panel.py`, and re-probing
  the round-trip figures asserted in `tests/test_mod_layer.cpp` and
  `res/test_panel.py` (scratchpad `probe_dead.cpp`). It is the owner's call,
  not an implementer's tidy-up.
- **Where the feature is audible at all is measured, not a matter of taste.**
  In STEP at SMOOTH 0 the two halves of the knob are the *same signal*
  (measured max|difference| == 0.000000 over 20 s), because the follower is
  already a staircase. The split is loudest in FLOW with SMOOTH up. A
  listening pass that starts anywhere else will conclude the knob does
  nothing.

## PAN (2026-08-30) — NOT YET HEARD

Three values shipped first-try and none has been heard against an alternative:

- **The balance law itself** (`gL = min(1, 1 − p)`, unity at centre), chosen
  over equal-power and over mid/side rotation. The measurement that supported
  it is real (spec `2026-08-30-pan-design.md` §2: a deck's own side energy is
  at most ~0.32 of its mid, on SYNTH and BODY, and exactly 0 on FEED); the
  preference between the three laws is not.
- **The 30 ms smoothing time**, copied from LVL rather than chosen for PAN.
  Measured behaviour: one control tick moves 0.0667 of the way, a full-scale
  step arrives after 111 ticks = 222 ms.
- **`LANE_SIZE` (×1/2) as the mod ring's lane**, chosen on paper for being the
  slowest of the five.
- **Deck B's ring mirroring deck A** (2026-08-30, after the first release).
  The *problem* was measured, not guessed — at equal RATE the two decks' own
  `LANE_SIZE` outputs correlate at r = +1.0000, so both rings panned the mix
  to one side (spec §6 amendment carries the table). What was **not** heard is
  the cure: whether a hard mirror is the right width, or whether the shared
  master is worth losing `MOD_B`'s reach over `PAN_B`.

Do not "finish" any of these without a listening pass.

## LED lamp meanings (2026-10-18) — NOT YET SEEN

The 2026-10-07 lamp meanings are built (`control/led_law.hpp`, spec
`2026-10-18-rev-a-p6b2-mod-keys-leds-design.md` §4.2). The meanings are
Bastian's; the constants below are by-eye candidates that no one has watched on
a lamp yet, in Rack or on the board:

- **`kLvlFloor = 1e-3`** — the LVL lamp is lit while `deck_out_level(p)` is
  above it. The probe in commit e58ff032's message found a clean gap (every silent state reads 0, the
  quietest continuously playing deck 0.0022), but it also means the init
  patch's deck B (WAVE, STEP) at decay 0.3 sits above the floor about 99.8 % of
  the time: its LVL lamp is lit almost steadily and does not blink with the
  notes the way a short-decay deck does. Raise the floor if you want it to
  blink more.
- **`kFtimeFlash = 0.05 s`** — one FLUX period elapsed.
- **`kSwitchPulse = 0.25 s`** — the SHIFT lamp's single long flash when an
  engine or the scale took effect. It must read differently from the input
  level under it and from MOD's double pulse next door.
- **`kJackFlash = 0.04 s`** — a CLOCK or RESET pulse.
- **`kInputFloor = 1e-3`** (a fifth, added during the build) — the SHIFT lamp's
  level display is dark below this input peak; without it `duty()`'s lift
  holds the lamp at step 1 for seconds after the input stops.

Do not "finish" any of these without watching them.

## Pitch RANGE law (2026-10-26) — heard and accepted 2026-10-27

The centred RANGE law shipped in 2.23.4, spec
`docs/superpowers/specs/2026-10-26-pitch-range-law-design.md`. Its two decisions
for Bastian (§6) were first accepted together with the spec on 2026-10-26, as
the spec's defaults. **A9 (§11), the listening pass, followed on 2026-10-27**:
Bastian played the 2.23.4 play image (`7130d13`) on the Rev A board and accepted
it (*"ja passt ist abgenommen"*). Both defaults therefore stand by ear, D1 at 18
and D2 without a floor; 24 was not picked.

- **D1: the melody's centre is semitone 18** (plus TUNE plus the song offset),
  unchanged from today. Chosen because it leaves the factory patch alone: the
  init drones stay on semitones 19 and 7 (G, G), and test A5 pins that. 12 was
  ruled out on the numbers (it puts deck B's drone on the bottom edge of the
  span and reflects about half of deck B's notes at every RANGE from 0.1 up).
  **24 against 18 was taste, and 18 was kept by ear**: 24 makes both decks circle the root but
  moves both drones from G to C, the same kind of change Bastian rejected in
  the ROOT spec ("centre on the tonic" moved the init patch's centre from F# to
  C). If a listening pass picks 24, A5 pins the new drones instead and this
  entry says why. The renders for that pass are
  `renders/pitch-range-law/1-today.wav` … `4-new-centre-24.wav` (gitignored).
- **D2: no floor at the bottom of the knob.** At RANGE 0.1 a phrase spans about
  one semitone and is a drone with a little motion (50.5 % one-note phrases,
  against 8.8 % with a floor of 0.3); the first touch above 0 stays a small
  step. A floor f would map RANGE r > 0 to the width f + (1 − f)·r and make the
  first touch jump to ±10.8 semitones. The default answers a drone band that
  the deleted terrain generator drew (`melody-reachable` §1.3, now retired), and
  assumes a player who wants a wider melody turns the knob. Listening:
  `5-range-0.1-no-floor.wav` against `6-range-0.1-floor-0.3.wav`.

What A9 asked, on the init patch: RANGE swept from 0 to full. Noon should play a
melody, and no deck should sit on one note above RANGE 0.3. Passed on the board
on 2026-10-27; do not move D1 or D2 without a new listening pass.

## Board reverb at half rate and `-ffast-math` (2026-10-30) — heard blind and accepted

The CPU hunt's two class-2 savings, `docs/hardware/cpu-hunt-measured.md` §5-§6.
Bastian heard eight blind pairs from Rev A #1 through the Twin (listener images,
swapped by reflash; four patches; odd pairs reverb, even pairs fast-math) and
answered: *"hm, ich würde sagen kein unterschied. aber kannst du die änderungen
am reverb als schalter einbauen falls ich später merke das doch was komisch
ist?"* Both are therefore on by default in the firmware, each behind its own
build switch:

- **`SHELL_REVERB_HALF=1`**: the reverb tank runs at 24 kHz between two 47-tap
  halfband converters. Measured against full rate on the desktop: RT60 ratio
  0.976-1.036, wet −0.8 to −1 dB, the 4-8 kHz band 6-14 dB lower relative to
  100-1000 Hz, 12-14 kHz folding into 10-12 kHz at −6 to −19 dB, about 1 ms more
  wet latency. `SHELL_REVERB_HALF=0` restores the full-rate code instruction for
  instruction.
- **`SHELL_FAST_MATH=1`**: `-ffast-math -fno-finite-math-only` on the engine's
  objects. `=0` restores the plain flags; `=2` (full `-ffast-math`) folds the
  engine's NaN guards and every image build refuses it (`shell/math_guards.py`).

**The board's reverb is now darker than VCV's.** Both switches are
firmware-only; VCV and the desktop render keep the full-rate reverb and plain
math. A tail that sounds brighter in Rack than on the board is this decision,
not a bug. The command to turn either back is in `shell/README.md` ("Turning a
CPU saving back"). Do not drop the switches, and do not carry the half-rate
tank into VCV, without a new listening pass.

## REC on the bar: the lamps and the one-beat lag (2026-11-07) — seen and heard, accepted

The REC snap (spec `2026-11-07-sampler-records-other-deck-on-the-bar-design.md`,
board record `docs/hardware/rec-snap-measured.md` §4). Bastian asked for beat 1
"heller" before the build and checked the result on Rev A #1 with the snap
image (build `68510c2`): *"alles ok"*.

- **`kTempoOffBeatLight = 0.35`** (`control/led_law.hpp`): with the snap acting,
  the TEMPO pulse lights beat 1 at full light and beats 2-4 at 0.35, through
  `duty_from_light`. Snap off, or a beat over 1.5 s, every pulse is full.
- **`kRecHeldHz = 8`**: a REC press held for the next bar line blinks the REC
  lamp evenly at 8 Hz, full light and dark, winning over the recording pulse.
- **The take plays one beat after the stop press.** The delayed writer runs
  `D` = one beat behind the input; at slow tempos that is up to 1.5 s.
  Accepted by ear (listening item L6); not a latency to optimise away.
- **The snap stands down at a beat over 1.5 s** (Bastian's call before the
  build: at tempos that slow the sampler cannot record long enough for
  quantising to make sense).

Not yet heard: an external source at the audio input through the new
`fast_tanh(in + other deck)` record path (L5, measured at −0.5 dB at 0.5 and
−1.5 dB at 0.9 on the desktop).

## ZAP, first session in Rack (2026-12-22) — kept

The stop gate of the ZAP plan (Task 5). Bastian played the build of commit
`3b5f089b`: *"ist sehr cool geworden. gefällt mir total gut"*, *"Ansonsten
mega"*. ZAP stays. That covers the voice, the slot law and **bank 1**, which the
later banks are levelled to; do not retune bank 1 without a new pass.

Three things he asked for, built the same day (commit `7d301506`) and accepted
as they are. Asked which bank falls off or annoys, whether SQSH is enough now and
whether the hard cut of the kick bothers him, he answered *"ne passt alles"*.
**What that rests on:** a render of the eight banks, dry and without SQSH. Rack had
not been started with the new build yet, so the stronger SQSH is approved but
not heard; a later remark about it is a first listening, not a reversal.

- **Banks with more variety** (*"die scheinen mir recht ähnlich"*). Banks 2–8 were
  random steps around bank 1; now each has one idea (spec section 5). Do not
  go back to drawn banks.
- **A stronger SQSH** (*"das squashing müsste noch etwas kräftiger"*): `kSquashDb`
  36, `kSquashDrive` 3, `kSquashRelS1` 30 ms, `kSquashGain` 1.3.
- **SQSH printed on LVL** on a ZAP deck. With LVL printed there he did not find
  the compressor.

**The kick keeps its hard cut.** No second voice; Task 10 of the plan is off.

Not asked one by one: the balance of kick and hats, GLTCH's place on LINK, and
the single constants tagged "BY EAR, first try" in `engine/zap/zap_config.h`. He
heard them as part of the whole and asked for no change.

**GLTCH reworked 2026-12-23 — kept.** He asked for more rhythm in it, *"so wie
beim microcosm"*, and called the fast rolls good. Rolls (Stutter) are unchanged,
down to their lengths. His verdict on the figures the same day: *"Das mit dem
glitch ist cool"*. It was given on the whole; single figures, `kGlitchFresh`
(0.3) and `kGlitchAt` were not asked about.

**Not heard yet: the developing rhythm and the figures Ghost, Rise and Ping**
(built 2026-12-23). He agreed to the control and the choice of effects from a
prototype. The numbers `kEvo*`, `kRoll*`, `kGhostGain` and `kPing*` are a first try.

## ROOT starts at E (2026-12-29) — heard and accepted

Bastian plays with a guitarist and asked for E at the left stop of ROOT, in the
low register. The knob runs E to D# (`control/root_law.hpp`, `kRootLeft`). On
Rev A, build `ab5d04c+`, they confirmed that the held E at the left stop matches
the guitar. Do not put it back to C.
