# FireFlow — Roadmap & Status

Living status document for the modulation-first instrument. The README carries
the summary table; this file tracks the detail: what each milestone contains, what
is actually built today, and what is still design-only.

- **Project status, 2026-08-04:** the project continues as a **standalone
  project** and is now called **FireFlow** — it was `spotymod` until this date,
  and releases up to and including 2.18.x carry that name. It is no longer part
  of the Synthux residency, and the plan to run
  the modulation-first engine on **Spotykach hardware is cancelled** — that port
  is not a milestone any more. The hardware milestone is now an instrument of
  its own, a **Daisy Patch Submodule prototype** (M6). The original Spotykach
  firmware tree was removed on 2026-09-29 (tag
  `attic/spotykach-firmware-2026-09-29`, see `docs/upstream-firmware.md`); it
  was history, not a target.
  **2026-08-08:** the reducibility rule is retired — the hardware target is
  defined (60 HP, the full control set; envelope spec
  `docs/superpowers/specs/2026-08-08-fireflow-hardware-envelope-design.md`).
  **2026-08-09: one-in-one-out is retired too.** The control-reduction round
  merged seven control pairs, fixed three values as constants and deleted two
  controls, so the panel is no longer full and a new control no longer has to
  name a victim — judge it on whether it earns its place. **No panel count in
  any spec, or in this file above the M6 section, is current:** three panel
  rounds have moved and merged controls since. Run the generator, which prints
  its own — `python host/vcv/res/gen_hw_panel.py` from `host/vcv/`,
  `params=69 inputs=12 outputs=6 lights=19 panel=60HP` (measured 2026-08-16).
- **Design intent:** the master design spec
  (`docs/superpowers/specs/2026-07-10-spotykach-modulation-first-synth-design.md`),
  the scale spec (`docs/superpowers/specs/2026-07-11-spotykach-scales-design.md`),
  the FX spec (`docs/superpowers/specs/2026-07-11-spotykach-fx-design.md`),
  the center-section spec
  (`docs/superpowers/specs/2026-07-12-spotykach-center-section-design.md`) and the
  ambient-reverb v2 spec
  (`docs/superpowers/specs/2026-07-12-spotykach-ambient-reverb-v2-design.md`), and
  the FORM/SONG split spec
  (`docs/superpowers/specs/2026-07-25-spotykach-form-song-split-design.md`).
  (These specs keep their original filenames, written while the project was
  still a Spotykach fork.)
- **Last updated:** 2026-11-07 (**a SAMPLER deck records the other deck again,
  and REC snaps to the bar** — built on `feat/rec-snap`, checked on Rev A by
  ear, not merged; see the M6 entry of that date and
  `docs/hardware/rec-snap-measured.md`. 2026-11-02: **the SD card on Rev A is measured** —
  bring-up and the use-case tests merged and pushed, `9bb67b2b`; the C_SENSE0
  and C_SD2 solder jobs are deferred to the end of bring-up; see the M6
  entry of that date and `docs/hardware/sd-use-cases-measured.md` §18.
  2026-11-01: the play image reflashes without hands (`SHELL_BOOTCMD`).
  2026-10-31: CPU round 2, per-engine kernels, merged. Earlier, 2026-10-30:
  **the CPU hunt on Rev A brought every worst
  case under the click line** — five class-1 savings plus the half-rate reverb
  and `-ffast-math` in the firmware, merged into main `47f3901b`; see the M6
  entry of that date and `docs/hardware/cpu-hunt-measured.md`. Earlier,
  2026-10-28: **Rev A boots as it was switched off** —
  panel-state persistence built, measured and merged, see the M6 entry and
  `docs/hardware/persist-measured.md`. Earlier, 2026-10-13: **the 2 mm correction cut arrived and passed
  the grip test; the panel is frozen and the Rev A boards are ordered at
  JLCPCB, 128.22 € paid** — see the M6 Rev A entry and
  `docs/hardware/grip-test.md`. Earlier, 2026-10-09: **the 9 mm panel pass re-placed every control
  and the Rev A board and firmware table follow it** — the 2026-10-08 M6
  entry; the grip test failed on spacing, the correction cut was ordered
  2026-10-09 in 2 mm clear GS, see `docs/hardware/grip-test.md`.
  Earlier, 2026-09-28: **Rev A is one board, not two**, and the
  second coupon turn is dropped — Bastian's decisions after a research pass;
  see the last M6 entry of that date. Earlier the same day: **part 1 of the
  panel scan is built, measured on the coupon, and played twice** —
  [`docs/hardware/scan-measured.md`](hardware/scan-measured.md): board
  session 1's check image found every coupon channel clean one block after
  its address was written, to within 0.61 counts against a criterion of 8;
  board session 2 played `SHELL_PANEL_SCAN`: all three pots reached both
  stops (RV4's low stop in a later read the same day), all three moved audibly, and
  `FILT_A` did not step audibly at 48 ms per sweep; see the M6 entry of that
  date. Earlier the same
  day: **the scan-budget pass is done** —
  [`docs/hardware/scan-budget.md`](hardware/scan-budget.md): the shell's
  existing free-running ADC pattern fits one mux step per block without the
  long rung; see the M6 entry of that date; earlier the same day: **round
  four, the pot round, is built, measured and written up** —
  [`docs/hardware/pots-measured.md`](hardware/pots-measured.md), step 5b
  closed on real pots; see the M6 entry of that date; earlier, 2026-09-27, evening:
  **round three is measured**:
  [`docs/hardware/wait-measured.md`](hardware/wait-measured.md). The shift
  saturates at about −860 counts on `REF_A` by 10 ms, the 387.5-cycle rung
  removes it at every wait (within ±3 counts), and one discarded conversion
  leaves 30–41 counts behind at 5150 Ω — so between the two cheap fixes the
  evidence favours the rung. Earlier the same day: **round three, the
  wait-sweep probe, was designed and built to a flashable image.** It
  makes the interval between conversions the axis that round two could only
  sample at three tone periods: prime a conversion, idle a commanded `W`,
  convert again, for `W` from back to back to 50 ms, in four arms — the curve,
  one discarded conversion before the read, the 387.5-cycle rung, and a
  codec-running bridge whose 10 ms point must land in [−900, −800] on `REF_A`
  (G9, host-side, a judgement flagged for Bastian). Arms B and L are the two
  fixes the shipping scan could adopt, so the result is useful without a
  mechanism. Spec
  `docs/superpowers/specs/2026-09-27-coupon-wait-sweep-probe-design.md`
  (every *flagged* decision in it was taken without Bastian), plan beside it,
  image `SHELL_COUPON_PROBE=1 SHELL_WAIT_PROBE=1`, reader `shell/read_wait.py`
  with guard `read_wait_guard`. Also committed the same day: the coupon's
  bring-up record of 2026-09-17, the module on four 2×5 sockets rather than
  two 2×10, and the pots — the drawer parts turned out to reach the board only
  on flying leads, and the RV09 vertical replacement is in
  `hardware/coupon/order-bom.md`. **Correction, 2026-09-28:** that commit
  called the pots "the one open order line"; they were bought from Amazon and
  have been **soldered in since the evening of 2026-09-17** (RV3/RV4/RV7 20 k,
  the rest 10 k, lugs clipped, no glue), so rounds one to three all ran with
  the pots fitted. Only a wiring check has read them — clockwise stop, all
  seven at the rail — and mid travel, where a pot's source impedance peaks,
  is unmeasured. Round one's four `RV4` row-6 cases were skipped on a false
  premise and can run with `SHELL_XTALK_RV4=1`; on 2026-09-28 Bastian decided
  to leave them skipped (see the M6 entry of that date). **Also 2026-09-28: the
  capacitor-at-`COM` test is struck** (Bastian's decision) — `C_COM16`/`C_COM8`
  stay empty on every board, no second coupon gets populated for it, and
  `settle-budget.md` §4's "fit none" stays arithmetic. The 2026-09-03 entry below
  still says the pots come from stock; that stopped being true on
  2026-09-16); earlier,
  2026-09-19 (**the coupon has been built, populated and
  measured twice, and both rounds returned a NEGATIVE result on the question
  they were built to ask.** Round one, the crosstalk probe, pits the board's
  own digital edges against a settled mux channel:
  [`docs/hardware/crosstalk-measured.md`](hardware/crosstalk-measured.md),
  spec `docs/superpowers/specs/2026-09-18-coupon-crosstalk-probe-design.md`.
  The only aggressor that breaks the criterion is the LED word; everything
  else sits at the floor. Its §13 is a **2026-09-19 re-measurement that fails
  G6** at 8–12 counts against a bound of 8 on the three higher-impedance
  victims while the two 150 Ω ties do not move at all — recorded, quarantined
  from the published numbers, **no mechanism attached**, and a second board
  or this one under recorded conditions is what would turn it into a finding.
  Round two, the codec-tone probe, pits the submodule's own audio output
  against the same channel: spec
  `docs/superpowers/specs/2026-09-18-coupon-codec-tone-probe-design.md`, whose
  §8 carries the command that reproduces the campaign's numbers from the
  committed fixture and the committed reader. Its answer is the falsification
  criterion coming back negative — no frequency slope, no level slope, and
  the 5150/650 ratio spanning 0.29 to 7.00 with **no ordering by impedance**
  — with the attribution axis alive, both 150 Ω ties reading exactly 0 at
  every gated row. `REF_A` fails the `delta_pp ≤ 8` criterion at all nine
  rows and seven of those nine sit at or below its own 14-count boot-virgin
  floor: **the criterion is reading the floor on that victim.** One row of nine
  looked clearly outside its floor — `REF_C` at 100 Hz running 2 → 6 → 11
  across the level ladder — and it was recorded **unlabelled**; it has since
  been eliminated, see below. The bench half is now written up:
  [`docs/hardware/codec-tone-measured.md`](hardware/codec-tone-measured.md),
  and reading the same blocks for **absolute level** rather than `delta_pp`
  turned up the one thing the campaign's statistic is blind to by
  construction: a 100 Hz tone moves `REF_A` **852 counts** — 53 LSB of 12 bit,
  ordered by source impedance, zero on both 150 Ω ties, and flat under a
  ten-fold amplitude change. **A further measurement on 2026-09-19 settled
  it, and the answer is that those 852 counts are the probe's own measurement
  cadence, not the tone.** A silent-cadence arm — the same phase grid at the
  same phase step with the callback's amplitude at zero, so the waits are
  identical and the output carries nothing — reproduces the whole shift **to
  within one count on all fifteen rows**, at every impedance. The audio trace
  through the analog zone is exonerated on this board and a panel decision may
  lean on round two. The same arm **eliminates the campaign's one remaining
  candidate**: `REF_C`'s 100 Hz level ladder ran 2 → 6 → 11 upward in the
  shipped block and **11 → 9 → 7 downward** in the new one, against a
  no-tone floor of 7 at the same cadence. Two things
  it leaves owing, both in §6 and §10 of the write-up: `delta_pp`'s
  boot-virgin floor does not share the cadence of the rows it judges and
  understates them by up to ten counts at 5150 Ω, so a future round gates
  against the silent row instead; and the shift itself is real, large,
  drifting 60–90 counts between boots and **unexplained** — something in the
  ADC path moves a 5150 Ω channel as a function of how long the converter
  waits, which the shipping firmware's free-running ADC DMA does at a cadence
  nobody has characterised. A wait sweep at a fixed frequency is the next
  instrument, and it asks a bigger question than round two set out to);
  earlier, 2026-09-03 (**the coupon is fully ordered — boards and
  parts**: JLCPCB, five bare 4-layer boards, $22.02 all in, and one Reichelt
  order at 14.19 € plus 5.95 € shipping, both placed. The next move on M6 is a
  soldering iron, not a screen —
  [`hardware/coupon/order-bom.md`](../hardware/coupon/order-bom.md) carries it
  with article numbers. Three things collapsed the sourcing problem rather than
  solving it: the seven pots come out of Bastian's own drawer (right-angle
  instead of vertical, which is electrically irrelevant and mechanically a
  Kapton-and-hot-glue job — the clearances are measured in that file), and the
  3.5 mm jack is simply **not populated**, because it serves none of the eight
  measurement points and the rig is mono anyway. **One desk claim did not
  survive being looked up:** the 2026-08-31 note that B20K is stocked by Tayda,
  Thonk and Exploding Shed is wrong — Exploding Shed lists no B20K at all,
  Thonk none either, and only Tayda seemed to have it behind a page that would
  not load. Moot now, but corrected in place. Two smaller findings worth
  keeping: the LEDs run at ~1.2 mA off a 1 kΩ resistor, so a cheap 12 mcd part
  would be near-invisible and the BOM names a 500 mcd one instead; and
  Reichelt's SO-24 4067 listing does not state its body width, which has to be
  the wide 7.5 mm variant); earlier, 2026-09-02 (**one of the coupon's two order blockers is
  closed — the bus board is metered and standard**: Bastian put the meter on
  it and it reads as Doepfer describes — red stripe on −12 V, GND on 3..8,
  +12 V on 9/10. Polarity was the only failure mode that costs the board, so
  the Eurorack connector stops being an order blocker; pins 7/8 stop
  mattering altogether rather than merely reading as expected, since they are
  open on this board and nothing there can arrive. **One blocker remains, and
  it is the one that cannot be closed before an order at all:** the Patch SM
  land pattern is Electrosmith's numbers until a module seats in a fabricated
  board — an accepted first-batch risk, not a task. The keying question
  turned out not to be a blocker either, only an assembly-time check: a
  wrongly keyed cable cannot be tested against a header that does not exist
  yet, and the answer to one is a different cable, never a cut-off nose.
  Recorded in `review.py` §3 and `hardware/coupon/README.md`); earlier the
  same day (**the bus-board blocker turns out to be half a
  paper question, and the answer was published all along**: the Eurorack
  connector's own datasheet is mechanical only, but the *pinout* is Doepfer's
  A-100 standard, and read out it does settle pins 7/8 — the 16-pin ribbon
  runs in pairs (−12V, GND, GND, GND, +12V, +5V, CV, Gate) and the 10-pin
  connector is its first ten conductors, so 3..8 are all GND and +5 V starts
  no earlier than 11/12. `review.md` §3 said the opposite reason for leaving
  7/8 open — that some bus boards carry +5 V there — and no source was found
  for it; the pins stay open regardless, now as insurance against a
  non-standard board. **The measurement does not go away**, it shrinks to a
  confirmation: every careful source says meter the rails and never trust the
  stripe, and boards that deviate exist. **And a second thing to check came
  out of it**: Doepfer recommends against keyed headers on bus boards, so the
  coupon's shrouded header is a deliberate deviation — it makes the rotated
  plug (±12 V into the Patch SM) impossible at the price that a
  differently-keyed cable will not seat. Docs only, in `review.py` §3 and
  `hardware/coupon/README.md`; no board file moved); earlier the same day
  (**the coupon layout is generated, proven ten
  ways, and Gerbers exist**: `hardware/coupon/` now carries the physical
  board — placement, zones, routing all as data — alongside the schematic,
  with a ten-step proof chain ending in DRC, render and Gerber/drill export,
  all green. The proof chain's own determinism gate turned out to be the
  real work: a five-figure per-run diff (measured, fix-round probe:
  26226 lines between two unseeded builds of the identical committed
  source) traced to `pcbnew` ordering footprints, tracks and the zone
  filler's own bookkeeping by random UUIDs, closed byte-stable by seeding
  `pcbnew.KIID.SeedGenerator()` once before board creation — stronger than
  the weaker fallback that was on the table if it proved unreachable. DRC
  is clean except two accepted, explicitly gated silkscreen-warning
  classes, now shown with their reasons in `review.md` itself. Two known
  layout deviations (three long 0R ties, five address/enable nets crossing
  the moat away from the star point) are measured and written up, not
  fixed. `hardware/coupon/README.md` now exists. The other 32 generated
  files (gerbers, drill, PNGs, DRC reports) still show as modified on every
  run — timestamps only, safe to discard with `git checkout --`. What
  remains before the order is unchanged: the bus board measurement and the
  land-pattern risk, both needing hands, not a screen. Details in the M6
  paragraph dated 2026-09-02);
  before that, 2026-08-31 (**three of the coupon's five order blockers are
  closed at the desk**: the pots are Alpha RD901F-40 — the Alps RK09K footprint
  is gone, disproven pad for pad against KiCad's own library, not swapped on
  taste; linear 20 k in 9 mm vertical is confirmed buyable as Alpha B20K at
  Tayda/Thonk/Exploding Shed [**the three-shop part of that is wrong, corrected
  2026-09-03 in the M6 paragraph**]; and the four bulk caps are "10u 25V" X5R as one
  BOM line. Proof chain re-run, green. What remains before the order: the bus
  board measurement and the land-pattern risk — both need hands, not a
  browser. Details in the M6 paragraph of 2026-08-30, which carries the desk
  round inline);
  before that, 2026-08-30, evening (**the coupon exists as a schematic and
  survived its first review round**: `hardware/coupon/` holds the coupon as
  data — `scripts/design.py` is the channel plan, `scripts/netlist.py` wires it
  by pin name, `scripts/build.py` proves the generated sheet by comparing
  KiCad's own exported netlist node for node against the intent, and
  `scripts/review.py` writes `proof/review.md`, the sheet a human reviews. All
  eight §5 points are wired. The review round changed three things before
  anything gets ordered — the audio jack (a mono symbol on the stereo footprint
  had put `AUDIO_R` on the sleeve pad and ground on no pad at all), a shrouded
  box header for Eurorack power, and the SM's two 2x10 sockets as BOM line
  items. Commit `23beab4`; the order-blocking checklist lives in the M6
  paragraph of the same date);
  earlier the same day (**the settle time is calculated, and it picks
  the pot value**: the last open item on the mux gets its paper half —
  [`docs/hardware/settle-budget.md`](hardware/settle-budget.md) and
  `tools/settle_budget.py`. **Arithmetic, not a measurement**, so Phase-0
  Task 6 step 5b stays open, but it becomes a prediction to confirm instead of
  a bisection search. The capacitor at `COM` goes away entirely rather than
  getting smaller, the pot value is a decision with a ceiling of 10 k or 20 k,
  the binding term is charge redistribution rather than the ADC's charging rule
  — which makes libDaisy's 8.5-cycle default too short in every case (no longer
  true: the ADC clock was measured on 2026-09-17 and is half what this round
  assumed — see the 2026-09-18 update in the M6 section and
  [`docs/hardware/settle-measured.md`](hardware/settle-measured.md)) — and
  timing does not decide 8:1 against 16:1. **And 5b is confirmed on the test
  coupon, not on a breadboard**, because the model is linear in a node
  capacitance a jumper wire makes unknown; the envelope spec's §5 now carries
  the eight-point list the coupon has to satisfy before layout. Docs and tool
  only; no engine, host or firmware code moved. See "M6 — Hardware prototype"
  under "Planned");
  before that, 2026-08-29 (**the MOD depth split is heard, the latch lamp
  learns to insist, and a new patch boots**: the bipolar depth knobs were
  checked by hand in Rack — noon silent, right of noon gliding, left of noon
  stepping — which leaves `kDepthDead` = 0.04 as the round's only open item and
  it is a hardware question, not a Rack one; `MODBTN_L` now double-pulses while
  the latch holds, an even blink having been tried alongside and rejected as
  reading like a loose contact; and `NewInit.vcvm` replaces the 2.21.6 boot
  state, with five MOD depths already off noon out of the box. Released in
  **2.21.10** — see "The MOD latch layer" under M6 and "A new factory patch"
  under "Done"); before that, 2026-08-16 (**the STEP accent lands**: a note deck's
  melodic lane now derives a per-note accent from its groove rank
  (`ModLane::note_accent()`, 0 at the rank-0 anchor, 1 at the rank DENSE last
  reveals) and `Part` pushes it into the active engine every STEP fire. The
  engine spends it twice, both by-ear floors set to 0.3 and both Bastian's to
  retune: velocity scales by `vel · (1 − (1 − kAccentVelFloor) · accent)`
  (`SynthEngineT<V>::kAccentVelFloor`), composing with rather than replacing
  the chord's `1/√n` equal-power term, and decay scales by
  `1 − (1 − kAccentDecFloor) · accent · decay_n` (`kAccentDecFloor`), gated by
  the DEC knob so DEC 0 leaves ring time untouched. Seven gates back it in
  `tests/test_step_accent.cpp` (G1, two G2 cases, G3–G6); the render-hash
  gates `ctrl_identity` and `wave_formant_sweep` did not move, because both
  hashed scenarios run in FLOW, where the accent is always 0. Verification
  red-proofed every gate with one-line mutations, one at a time, reverted
  between: G4, G5 and G6 reddened as designed; G1 survived its mutation as
  predicted (the DENSE-0 anchor's accent is 0 regardless of the
  normalization it names). Two findings surfaced along the way, one real and
  now closed, one not a gap at all: the original DENSE-1 G2 case couldn't
  distinguish the `groove_length`-vs-`_groove_k()` normalization the feature
  is built on (both compute the same denominator at DENSE 1), so a second
  G2 case at an intermediate DENSE was added and red-proved to close it; G3's
  mutation (dropping `note_accent()`'s `_step_mode` guard) never had anything
  to catch, because `set_step()`'s own reset already zeroes `_note_accent` on
  every STEP↔FLOW transition before the guard is consulted, so no reachable
  path can leak a stale accent either way — the guard stays as deliberate
  redundancy against a future second writer, and the design spec's §3 is
  corrected to say so instead of naming the guard as load-bearing. See
  `docs/engine-map.md` §8 for the mechanism of both. Spec
  `docs/superpowers/specs/2026-08-15-step-accent-design.md`, plan
  `docs/superpowers/plans/2026-08-15-step-accent.md`; merged to `main`
  2026-08-16 (`83d29e1`) and released in **2.21.4** — see "The STEP accent"
  under "Done" for the two facts that outlast the round and for what is still
  waiting on a listening session); before
  that, 2026-08-15 (**the 60 HP plate is drawn**: the
  redistribution round's layout reached the generator in 2.21.2, and the plate
  was then redrawn twice — first an organic light plate with wells, then design
  round 2a, "Technical Blueprint": a dark anodised plate in three tinted zones,
  an airflow/ember silhouette printed underneath, and every function group
  inside a framed field with a numbered legend. **No control moved in round
  2a** — it is colour, texture, frames and lettering, and the geometry guards
  are untouched. Three fixes followed the same day: group frames hug their own
  ink with equal air above and below and exactly 3 mm between rows, every
  caption keeps one distance to its own body (3.6 mm, read off the small pots —
  51 of the 69 params) instead of one per size class, and the MOTION/VOICE/
  TIMING band runs on three knob lines instead of the five it had drifted onto.
  Three findings are about **Rack** rather than about the drawing, and each was
  found by rendering the module rather than by reading the file: NanoSVG drops
  `<mask>`, so the silhouette fade is baked as a gradient overlay; with
  `objectBoundingBox` gradients Rack painted one deck's overlay opaque, so every
  gradient is in millimetres now; and Rack's 8.03 mm `PJ301M` body buries
  lettering that a real 6.2 mm jack clears, which is now its own guard. Released
  as **2.21.2** and **2.21.3**; the plate is a design study and still says
  `DRAFT` — see "M6 — Hardware prototype" under "Planned"); before
  that, 2026-08-15 (**SMOOTH becomes interval-relative**: the
  slew law is now `τ = smooth · TOP · interval` instead of absolute
  wall-clock seconds, `kSmoothTopTexture = 0.5` was chosen by ear, the
  factory SMOOTH defaults are converted to preserve the shipped sound, and
  five gates — one of them, G5, restoring NaN-freedom coverage over a
  populated patch set that the flow/Glow removal below took and nothing had
  replaced — back the change. SHAPE stays out, handed to the Marbles round.
  Spec `docs/superpowers/specs/2026-08-13-shape-smooth-rework-design.md`,
  plan `docs/superpowers/plans/2026-08-14-smooth-interval-relative.md`,
  branch `2026-08-14-smooth-interval-relative`, **merged to `main`
  2026-08-15** (`4493d67`) and **released in 2.21.2** — see "SMOOTH becomes
  interval-relative" under "Done"); before
  that, 2026-08-14 (**the flow layer and Glow are struck**:
  `engine/flow/`, the `Glow` VCV module, its faceplate, five render
  scenarios and eighteen tests are deleted — 65 files, −42 754 lines. Both
  existed to serve the Synthux residency, which closed with a final rejection
  on 2026-08-14, so a seeded terrain generator and a six-macro story layer over
  it have no product left to belong to. **Nothing was thrown away:** the specs,
  the plans, the macro audit, the parameter map and the by-ear tuning values
  are in [`docs/attic/`](attic/README.md), which also carries the commands to
  recover the code from git. **Coverage lost, and partly replaced 2026-08-15:**
  `test_flow_audio.cpp`'s whole-instrument NaN-free plus RMS ceiling/floor
  gates over filtered seed populations went with it and needed `generate()`,
  which is gone. After this removal the suite's only whole-instrument
  audio-health checks were the four frozen operating points' `deck_audible`
  `REQUIRE`s (`tests/test_param_impact.cpp`) and the two fixed render-hash
  renders (`ctrl_identity`, `wave_formant_sweep`) — **nothing asserted
  NaN-freedom over any populated patch set any more, until the SMOOTH rework's
  G5 above added five setpoints' worth; the filtered seed populations this
  removal took are still gone.** Spec
  `docs/superpowers/specs/2026-08-14-flow-glow-removal-design.md`, plan
  `docs/superpowers/plans/2026-08-14-flow-glow-removal.md`); before that,
  2026-08-14 (**the melody becomes reachable**: a note deck's melodic lane
  emits its composed phrase in STEP as it already did in FLOW, so FORM and
  SONG are audible at every SHAPE position instead of only above 0.75. One
  guard moves, from `_flow_melody_on()` to `_melodic && _flow_melody`, and
  exactly one of the six reachable lane states changes with it; in rendered
  audio FORM_B moves 9 of 13 STEP terrains against 1 of 13 before.
  **§2.2 of its spec, the pitch RANGE law, was deliberately not built** then;
  it was designed and built on 2026-10-26 instead, as a centred width law —
  spec `docs/superpowers/specs/2026-10-26-pitch-range-law-design.md`, see the
  entry "The pitch RANGE law" under "Planned"); before that,
  2026-08-13 (SHAPE/SMOOTH rework: its spec is written —
  `docs/superpowers/specs/2026-08-13-shape-smooth-rework-design.md` — after two
  merged-axis drafts were rejected by review; the third repairs the four measured
  defects and does not merge the controls. The owner's Marbles requirement is
  explicitly not delivered by it and became a Planned entry of its own, on
  ENTROPY/VARY — see "Marbles round" under "Planned"); before that, 2026-08-13
  (FLOW melody engine: the free mode's melodic lane
  walks an 8-slot phrase instead of a continuous LFO, fixing three of the four
  findings the macro audit reported for it — TEMPO-in-FLOW was never the
  same cause and stays out of scope; two open threads (`P_SONG_A/B`'s
  behaviour, `P_DEPTH_A`'s bypass on the pitch lane) and a panel-unreachable
  `tick()`/`process()` residual are recorded but not explained; the owner's
  listening checks were answered the same day — `flow_melody.wav`,
  `ctrl_identity.wav` and `wave_formant_sweep.wav` all accepted, so
  `kFlowNoteMinS = 0.060` and `kFlowSlewFrac = 0.35` stand as chosen — see
  "FLOW melody engine" under "Done"); before that, 2026-08-13 (macro audit: CHOKE no longer silences
  a deck on most terrains, a per-parameter audio gate is in the suite, and the
  FLOW melody engine plus the SHAPE/SMOOTH rework were queued ahead of a macro
  rework that this removal has since cancelled — see
  `docs/attic/2026-08-13-glow-macro-audit.md`); before that, 2026-08-04: the
  project left the residency and the Spotykach
  hardware target, per "Project status" above; before that, 2026-08-03: VCV
  2.17.1; the BBD deck gained its own PITCH/
  tape-TIME surface and click-free dynamic stage changes, both released, and
  every state-dependent panel caption now comes from one generator table — see
  "BBD PITCH / tape TIME surface", "BBD dynamic-stage declick" and "VCV
  engine-aware captions" below).
- **Every CPU number below was measured on a Daisy Seed, and Seed numbers do
  not travel to the M6 target board.** Measured 2026-08-07 on a Daisy Patch
  Submodule, same profile/layout/optimization/transport: every one of the 24
  workloads is more expensive there, the decision workload
  `instrument_worst_bbd_dtcm` by **+0.53 to +0.80 percentage points** — more
  than either board's repeat band, so this is reproducible and not noise. Both
  boards still fit; the reserve falls from 2.97 to **2.17 points**, and the AXI
  neighbours `instrument_worst_bbd` (99.25 %) and `inst_bbd_engine_worst`
  (99.67 %) sit less than half a point under the block budget. **Do not quote a
  Seed figure for a submodule claim** — not with an asterisk, not as an
  approximation. See
  [Seed vs Patch Submodule](bench/2026-08-07-seed-vs-patch-sm.md); the cause is
  not measured and is deliberately not named there.
- **`engine/` runs on the target board — and it does not sound clean yet.**
  Measured 2026-08-08. `shell/` is the first firmware that compiles `engine/`
  ([its README](../shell/README.md) draws the line against `bench/`). On a
  Patch Submodule with audio on 3.5 mm jacks it makes sound, and
  `SHELL_CPU_PROBE=1` puts the operating point at **62.78 % avg /
  65.30 % max** (`sr=48000`, `block=96`, self-reported) — 35 points of room,
  consistent with the bench row `instrument_init` (66.58 / 77.96 %). **Those two
  numbers are 8 Aug numbers and nothing else:** re-measured on 2026-08-23 at the
  same operating point, the same probe reports **74.33 % avg / 76.70 % max**
  (`docs/bench/2026-08-23-978cbaf-shell-mux-placement.md`) — FEED and everything
  after it landed in between, and the room is 23 points, not 35. But the
  output carries a constant-amplitude artifact **on the audio block rate**,
  28 dB above what the desktop render of the identical operating point has
  there, plus audible tearing. Four explanations are each ruled out by their
  own measurement — hardware, the audio input, `-O2` vs `-O3`, and the
  engine's 96-sample control raster (the artifact *moves* with block size, so
  it belongs to the block boundary). **A fifth, CPU overrun, is ruled out by
  the number above**, and a sixth — the engine's block arithmetic — by
  `tests/test_block_size_invariance.cpp`, which is green.
  **What it is instead: not the samples.** Forcing the callback to write
  nothing but zeros while the engine still runs leaves the artifact at
  *exactly* the same level (−59.5 dBFS both ways); filling the idle gap in
  each block with a `nop` loop drops it 7.5 dB. So it reaches the output
  without using the signal path, and it tracks how compute activity is
  distributed inside the block. **This is a finding about the carrier board,
  not about `engine/`** — nothing here argues for changing the engine, and
  Phase 1's own PCB should design decoupling and analog/digital supply
  separation deliberately rather than hope. Supply ripple, ground coupling
  and radiation are *not* separated; the clean next measurement is the same
  operating point on a Daisy Seed with its own audio output.
- **The engine's worst case does not fit on the target board.** Same capture:
  `instrument_worst` reads **102.27 % avg / 108.62 % max** on the submodule at
  O3, against the 960 000-cycle block. Whether that matters depends on whether
  it is a reachable operating point — the question Phase 0 Task 6 Schritt 8
  was written to answer, and it is still open.
- **CPU status: the selected O3 ITCM-hot benchmark passes; the production-shell
  timing boundary remains pending.** Both O3 DTCM+BBD benchmark repeats are
  below 100 % offline and in the real callback. This is the benchmark stop
  gate, not a claim that the production firmware shell is measured: M6 still
  needs an ITCM loader (or equivalent copy path) before the same placement and
  timing can be established there. The optimization history began with the
  2026-07-29 hardware run, which measured `instrument_worst` at **120.9 %** of
  the 960 000-cycle block
  inside a real audio callback, and `instrument_worst_bbd` at 133.2 %. The
  increase is entirely in the FX chain; voices, modulation plane and reverb are
  unchanged. A follow-up cost-curves round (`cd6dafd`, same day) priced the FX
  chain control-by-control and found `instrument_worst_bbd` at **132.79 %** —
  **32.8 points** over the gate — with only **≈17.2** authorised points
  reachable (wrapper-to-control-rate, the 24 kHz clock ceiling, STAGES) and
  **18.3** more sitting in the BBD model itself. The owner has now decided the
  next round, in order: **(1) move the FLUX wrapper's per-sample work to
  control rate, (2) re-measure, (3) collapse FLUX to mono per deck** — this
  supersedes the design spec's stereo refusal; `kFiltOrder` stays refused.
  Projected, that programme reaches only **≈106 %**, not under 100 %.
  **At that point, an optimization round was ordered before ZAP (M5k), PULL
  (M5l) and M6** — see
  "FLUX → BBD" and "FX cost curves" for the row-by-row evidence.
  **Update, 2026-07-29 (mono collapse measured):** step (1) landed at
  **125.24 %** and step (3), the FLUX-to-mono collapse, is now measured too —
  `instrument_worst_bbd` at **112.88 %** (branch `perf/flux-mono`; its content is
  on `main` — `bd346eb` is an ancestor — but it was fast-forwarded, so there is
  no merge commit to cite; both prior estimates undershot what steps 1 and 3
  actually returned).
  **The instrument is still over budget: 12.88 points remain to 100 %.** See
  "FLUX mono collapse" below for the full reading, including why this round's
  saving does not confirm the earlier instruction-cache hypothesis.
  **Update, 2026-07-29 (instrument ablated; the gap is not where it was
  assumed to be):** the unattributed fifth of the budget has now been measured
  directly rather than inferred by subtraction. It is **not contention between
  the decks, and barely glue** — 64 % of it sits *inside* the two decks, which
  the block rows were supposed to have priced. Part of that is rows set to
  operating points the gate does not use (FLUX, ~4.6 points); the rest is
  `Part`-internal work no row prices at all, and contention *within* a deck is
  still an open candidate for some of it — the round measured contention only
  between decks. There is **no instrument-level cut to be found**; the
  overshoot must come from inside the blocks. The same round also proved that
  code layout alone moves the gate by ~2 points at an unchanged checksum,
  which restates the target: **the overshoot is 10.77 points, not 12.88.**
  Branch `perf/instrument-ablation`, merged as `1e9ec05`. See
  "Instrument-level ablation" below.
  **Update, 2026-07-29 (deck interior split):** the gate reads **110.10** in
  this build, so **the overshoot is 10.10 points**. Of the 7.645 unpriced points
  per deck, **6.85 survives both operating-point corrections this round
  measured** — but it is *not* yet attributable to `Part` structure: ~2.29 of it
  is FLUX's own operating-point error, which the predecessor sized and this
  round did not re-price, and in-deck contention is still unseparated. Re-pricing
  FLUX comes before any further split. The round also reprices the "cut a voice"
  arithmetic: the **marginal** voice costs 3.97 points, not the 4.48 average, so
  one voice per deck is worth ≈7.9 points — 78 % of the gap, not all of it.
  Branch `perf/deck-interior-ablation`, merged as `57201ff`. See "Deck-interior
  ablation" below.
  **Update, 2026-07-30 (the remainder split; it is `Part`-level code):** the
  gate reads **110.51** in this build, so **the overshoot is 10.51 points**, not
  10.10. The predecessor's 6.85-point residue is now split, and the large
  majority of it is **code this project wrote, carrying no sonic cost**:
  `Part`-level code is **2.65–4.00 points per deck** (`pct_avg`–`pct_max`),
  **5.3–8.0 across the instrument** — 76 % of the `pct_max` gap, 82 % of the
  `pct_avg` one. **Contention was not the answer:** contention plus anything
  still unnamed is **0.84 per deck as measured, 1.1–1.3 once a known bias in
  the FX ladder is allowed for**, and that is an *upper bound*. FLUX's real
  operating point costs **+1.30** per deck, not the +2.29 carried forward from
  round 1. Next is a **fix round inside `Part::_control_tick`** — the first
  non-diagnostic round in this sequence — with the voice cut (≈7.9 points) now
  clearly the second option rather than the first. Branch
  `perf/remainder-split`, merged as `a93327e`. See "Remainder split" below.
  **Update, 2026-07-30 (the per-sample call boundary; the first round that changed
  `engine/`):** the gate reads **104.91** `pct_avg` / **108.69** `pct_max`, so
  **the overrun is 4.91 / 8.69**. The round-3 line above reads the same-source
  baseline as 110.51 `pct_max`; this round's own rebuild of that source reads
  **110.76**, a 0.25 `pct_max` shift at an unchanged `.text` and unchanged
  checksums (spec §9.12), so the "down from 6.50 / 10.76" this round quotes is
  measured against its own baseline and not against the line above. Making
  `Part`'s per-sample body inlinable at every call site recovered **about 1.6
  points, ± 0.5** — roughly a quarter to a third of the `Part`-level bucket — and
  it is **bit-exact**: all 23 bench checksums are identical across all four builds
  of the round and to round 3's, and the desktop render gates confirm it
  independently — `main` and the branch render byte-identical WAVs through
  `host/render` on clang/x86-64 without `-ffast-math`. This was the first round in
  the sequence that could have changed the sound, and it did not.
  **The mechanism does not account for the size.** §3.2's ISA argument predicted
  0.40–0.70 for removing the two per-sample prologue/epilogue pairs; the gate
  moved 1.59 and the four `Instrument` rows 1.38–2.71 — **2–4× what the ISA
  allows**, so the round's quantitative prediction is falsified in the favourable
  direction and **the majority of the saving has no identified cause** (spec
  §9.11). A candidate exists — registers held across the block — and it is
  unverified.
  Three findings outlast the points. **Exactly one row failed to move:**
  `deck_shell`, the row built to isolate one `Part`, at +0.20 — inside drift, so
  not a regression, but not a saving either — while `instr_part_1` and
  `instr_part_2`, which drive a `Part` from a bench loop just as `deck_shell`
  does, moved −1.16 and −1.25. **No mechanism separates them**, and an earlier
  reading that only `Instrument::process` rows improved is refuted by those two
  rows. What survives is narrower and still useful: **a row that isolates a
  component need not reproduce *how that component is called*.** Second, the same
  error one level up — **both hosts call `Instrument::process` with `n = 1`**
  (`host/render/main.cpp:102`, `host/vcv/src/Fireflow.cpp:637`), so the
  per-block amortisation the bench measured at `n = 96` does not exist on them;
  the removal of the two `Part` prologue pairs still does, the register-holding
  candidate does not, and **no figure is claimed for what the hosts see**. The
  firmware is not affected: `app.cpp:117` already sets `block_size = 96` and
  `ProcessAudio` passes it through, so M6 gets the full saving with nothing
  buffered — on block size the bench models the firmware faithfully, and it is
  the two development hosts the finding bounds. (That evidence is the *upstream*
  `app.cpp`, which is no longer the M6 target; the conclusion carries over only
  as long as the prototype shell also runs a 96-sample block, which is now this
  project's own choice rather than an inherited fact.) Third,
  **this bench cannot demonstrate a change smaller than about 0.5 points on the
  gate**, because every comparison it can make is cross-build and cross-build
  layout drift moves rows containing no `Part` by up to 0.49. **No further
  bit-exact `Part` round is recommended until that floor is lowered** — a
  recommendation that rests on the floor, not on the model, since the model's
  own prediction did not survive this round; the two
  remaining candidates — the block entry point and the voice cut (≈7.9 points) —
  are both listening decisions rather than checksum ones. Branch
  `perf/part-per-sample`, merged as `bc0ff78` after a two-reviewer pass — unlike
  rounds 1–3 this one changes `engine/`, so it landed after review rather than as
  evidence. See "Per-sample call boundary" below.
  **Update, 2026-07-30 (same-binary DTCM A/B):** placing only the 49,792-byte
  `Instrument` state in CPU-local DTCM, while both variants share the same AXI
  audio buffers and the exact same process callback, saves **0.64 CPU points
  average and 0.72–0.74 maximum**. Both runs return the identical checksum
  `483e8e82`; DTCM passes the pre-registered keep rule. The gate is still
  **104.64 % average / 108.75–108.77 % maximum** offline and
  **104.80 % / 108.74–108.81 %** in the real callback. Four voices per deck
  remain non-negotiable, so the next ordered round is ITCM. Branch
  `codex/perf-tcm-ladder`; evidence
  `docs/bench/2026-07-30-8702bc8-system.{md,csv}`.
  **Update, 2026-07-30 (ITCM audio hotset):** moving 41,984 bytes of the
  measured per-sample audio path into ITCM saves **at least 6.01 CPU points
  average and 6.09 maximum** across every AXI/ITCM pairing. All four gate
  captures return checksum `483e8e82`; four voices per deck and all DSP
  settings are unchanged. The retained gate is **98.65 % average /
  102.64–102.71 % maximum** offline and **98.81–98.82 % /
  102.78–102.79 %** in the real callback. A first probe at ITCM address zero
  produced silence and was rejected; reserving the first 256 bytes restored
  bit-exact output. ITCM passes its pre-registered keep rule, but the maximum
  is still over budget, so the next ordered round is `-O3`/LTO. Evidence
  `docs/bench/2026-07-30-d570e47-system-{axi,itcm-hot}.{md,csv}`.
  **Update, 2026-07-30 (O3/LTO compiler ladder):** select O3 and ship root
  `OPT = -O3`; do not add LTO or activate the dormant `C_USR_FLAGS`. Against
  O2's two 98.65 % / 102.66--102.71 % offline and 98.81 % /
  102.74--102.75 % callback runs, O3 measured 95.44--95.45 % /
  99.46--99.51 % offline and 95.63 % / 99.52--99.54 % in the callback. Its
  strict savings are **3.20 average and 3.15 maximum CPU points**. O2 retains
  gate checksum `483e8e82`; O3 is deterministic at `3ad2d267` and has four
  documented cross-mode checksum changes. The owner explicitly accepts
  changed sound, so deterministic cross-mode differences are no longer an
  automatic rejection; hashes do not prove inaudibility or perceptual
  equivalence. O2 and O3 retain `0xa400` and `0xd8e0` byte ITCM sections,
  respectively, with ITCM `LOAD` segments, all ten representative symbols in
  ITCM, and the `0xc280`-byte instrument store at `0x200005c8` in DTCM.
  O3+LTO is rejected before hardware: its ITCM section is empty, it has no ITCM
  `LOAD`, seven representative symbols are missing, and three are in AXI SRAM
  (its DTCM store remains at `0x20000528`). The O3 production ELF links without
  overflow, but it does not yet load the benchmark's ITCM section; production
  shell timing remains pending at that loader boundary. O3 passes the
  benchmark's offline and callback stop gate, so this benchmark ladder stops
  before half-rate reverb. Evidence:
  [O2 Markdown](bench/2026-07-30-1aa74ee-system-itcm-hot-o2.md),
  [O2 CSV](bench/2026-07-30-1aa74ee-system-itcm-hot-o2.csv),
  [O2 QSPI receipt](bench/2026-07-30-1aa74ee-system-itcm-hot-o2-qspi-verified.json),
  [O3 Markdown](bench/2026-07-30-1aa74ee-system-itcm-hot-o3.md),
  [O3 CSV](bench/2026-07-30-1aa74ee-system-itcm-hot-o3.csv),
  [O3 QSPI receipt](bench/2026-07-30-1aa74ee-system-itcm-hot-o3-qspi-verified.json),
  and the
  [O3+LTO static rejection](bench/2026-07-30-1aa74ee-system-itcm-hot-o3-lto-static-rejection.md).
  **Update, 2026-08-04 (signal-path regression; the gate holds, the ITCM
  placement does not):** the seventeen `engine/` commits since `19f7560` are
  now measured. The gate `instrument_worst_bbd_dtcm` reads **96.43 % `pct_max`
  offline / 96.69 % in the real callback** — it **fits**, with **3.57 points of
  margin offline** — at profile `regress`, execution layout `axi`,
  optimization `-O3`, tree `bd01608` (an ancestor of `main`), against a
  constructed baseline `6134b4f` (`bench/baseline-19f7560`: today's `bench/`
  with `engine/` rolled back to `19f7560`), so the two cycles differ in
  `engine/` and in nothing else. **The head of this block — that the selected
  O3 ITCM-hot benchmark passes — no longer holds for the image M6 needs:** on
  the `regress` profile (`system` + `bbd`, the first `itcm-hot` image ever to
  compile the `bbd` family) the `.itcm_audio_hot` section **overflows the
  64 KiB region by 832 bytes** at `-O3` on `main` and does not link (`-O3`
  alone had already left the baseline **32 bytes** free; the seventeen commits
  add 864 B), while the baseline links at `-O3` and fails the placement
  inspector instead, `spky::BbdLine::Process` having been inlined away
  entirely. At `-O2` both trees link and both still fail placement, because
  that symbol resolves to the bench-harness TU `build/workloads_bbd.o`, which
  `itcm_hot.lds` does not list. **The `system`-only `--itcm-hot` image the head
  claim was measured on (2026-07-30, `0xd8e0` = 55,520-byte hot section) was
  not rebuilt at today's `main`, so whether *it* still links is unmeasured.**
  The `itcm-hot` half of the planned matrix therefore did not run; both
  measured cycles are `axi`, which is also what an M6 firmware would get today.
  **The intended ITCM placement does not currently fit the optimization level
  that ships**, and that is an M6 problem this round does not solve. Three rows
  moved *down* — `inst_worst_deck_bus` (−2.38 against a 0.20 repeat band),
  `fx_grit` (−0.20 against 0.02, in a subsystem the round did not touch) and,
  more weakly, `instrument_worst` (−0.82 against a 0.58 band, the widest in the
  profile) — and **no mechanism was measured for any of them**; they are
  stated, not explained. The gate holds,
  so the attribution round is not forced; it still has no spec. Evidence:
  [signal-path regression](bench/2026-08-04-2101349-signal-path-regression.md),
  from captures
  [baseline](bench/2026-08-04-6134b4f-regress-axi-o3.md) and
  [main](bench/2026-08-04-bd01608-regress-axi-o3.md).

> **Reminder:** the portable engine is exercised by the desktop offline
> renderer and the live VCV Rack host. Selected CPU workloads have real Daisy
> hardware measurements in `docs/bench/`, but the firmware shell that turns the
> engine into a playable device remains milestone M6.
>
> **All hardware measurements in `docs/bench/` were taken on a Daisy Seed.** The
> M6 target, a Daisy Patch Submodule, carries the same STM32H750 at 480 MHz with
> the same SDRAM and QSPI, so the cycle counts and the ITCM/DTCM placement work
> carry over — but nothing has been measured on Submodule hardware, and no
> figure below should be read as if it had.

## Status at a glance

| Milestone | Scope | Status |
|-----------|-------|--------|
| **M1** | Portable engine foundation: SuperModulator, five lanes, `Instrument` API, desktop render host + tests | ✅ **done** |
| **+ Scales** | Pitch quantization (13 scales, SCALE/CHROM/FREE, root) layered onto the PITCH lane | ✅ **done** (engine + host; UI wiring deferred to M6) |
| **M1.6** | FX: per-part FLUX (tape echo) + GRIT (drive/reduce), shared ambient reverb, FX params as modulation targets | ✅ **done** (engine + host; UI wiring deferred to M6) |
| **M2** | Polyphonic synth voice (replaces the M1 test tone) | ✅ **done** (engine + host; UI wiring deferred to M6) |
| **M3** | Capture sequencer (freeze the PITCH lane into a loop) | ⬛ **built, then removed 2026-07-14** (`6e6e2de`) — `engine/mod/capture.h`, `tests/test_capture.cpp` and the demo scenarios are gone, 562 lines. Removed as orthogonal to the melody rework, so that its `_on_boundary`/`process` edits would be clean — not because anything replaced it. See "M3 — Capture sequencer" under "Done" |
| **+ Entropy** | Looping S&H melody buffer; bipolar ENTROPY (erode / loop / grow) replaces EVOLVE | ✅ **done** (engine + host; switch mapping in M6) |
| **M4** | Center section — MORPH / COUPLE / DRIFT / SPOT / SETTLE | ✅ **done** (engine + host; UI wiring deferred to M6) |
| **M4.5** | Ambient reverb v2 — Oliverb port: Doppler SIZE, DECAY > 100 % bloom, TONE, DEPTH; shimmer + DaisySP-LGPL removed | ✅ **done** (engine + host; UI wiring deferred to M6) |
| **M4.6** | Dynamics — one-knob comp per part (glue → dense → pump, auto-makeup) + stereo-linked master limiter with MASTER DRIVE (delivers M6 engine delta 3 early) | ✅ **done** (engine + host; UI wiring deferred to M6) |
| **M4.8** | Reverb dry/wet — equal-power MIX at the master join + clear-on-sleep CPU bypass | ✅ **done** (engine + host; UI wiring deferred to M6) |
| **M4.9** | Reverb DIFFUSION knob (replaces DEPTH) — room density 0–0.9, weak line-mod coupling, full-wash first pass | ✅ **done** (engine + host; UI wiring deferred to M6) |
| **SYNC/COUPLE redesign** | One global SYNC switch (replaces per-part sync toggles), transport phase + rate ladder, zoned COUPLE (texture-only in grid world, grid-gravity zone in free world), VCV panel layout A, CLK/RST wired | ✅ **done** (engine + VCV host; spec `docs/superpowers/specs/2026-07-16-sync-couple-redesign-design.md`) |
| **M4.10** | Chord layer — COLOR knob, diatonic stacks, voice-leading, live FLOW surface | ✅ done (engine + hosts; hardware placement deferred to the reduction round — now the regrouping round, envelope spec 2026-08-08) |
| **+ COLOR-MOTION** | MOTION becomes COLOR's third destination — bipolar additive with a zero-gate, density varies per note | ✅ **done** (engine only; no new surface) |
| **Bench** | Bench firmware — DWT cycle measurement of the engine, nine DaisySP candidates and SRAM-vs-SDRAM buffer access on real hardware | ✅ **done** (`bench/`, results in `docs/bench/`) |
| **M5a** | Sampler — the texture deck: engine + render host (granular cloud, live resampling) | ✅ **done** (engine + desktop host; VCV wiring is M5b) |
| **M5a — generous ranges** | SIZE, PITCH, resonance, MOTION scatter and record-feedback ranges opened from M5a's conservative first pass, each ceiling chosen from measurement rather than habit; listening renders produced for the ranges to be judged by ear | ✅ **done** (engine + render host; spec `docs/superpowers/specs/2026-07-21-sampler-generous-ranges-design.md`; merged) |
| **M5b** | Sampler on the panel — ENG remap, REC pad, WAV load/save, patch persistence, factory sample | ✅ **done** (VCV host; merged) |
| **M5c** | Morphagene-style control surface — DENS (runtime grain overlap), SCAN (running playhead with a real dead zone), NEW/punch, LEN, and contextual SOURCE (`TIMB` Synth, `FRAME` Wave, `ORG` Sampler, `MATL` Body, `DRIVE` BBD); per-part Detune A/B is a constant context-menu spread; SIZE made live downward so turning LEN back shortens what is already sounding | ✅ **done** (engine + VCV host; spec `docs/superpowers/specs/2026-07-21-sampler-morphagene-controls.md`; as of "VCV engine-aware captions" below, MELODY drives Sampler SCAN only — `set_variation` no longer also fires on a Sampler deck) |
| **M5d** | Slice-groove -- recorded/loaded material becomes a live slice map; STEP plays clocked slices, MOTION moves from ordered playback to free traversal, and SIZE sets the slice length | ✅ **done** (engine + render host; released in 2.9.0) |
| **M5e** | Sampler FEEL -- COLOR becomes material-derived accents in STEP, while preserving the synth COLOR/chord path | ✅ **done** (engine + VCV panel; released in 2.9.0) |
| **M5f** | Sampler cloud dispersion -- COLOR in FLOW spreads grain pitch through detune and octave layers, with no new control or RNG draw | ✅ **done** (engine + VCV panel; released in 2.10.0) |
| **M5g** | Sampler playability pass -- FLOW-to-STEP snaps the entering deck to the transport, SCAN is linear below its knee (up to 4x), and MOD reaches the read position quadratically | ✅ **done** (engine; released in 2.10.1) |
| **M5h** | Per-deck ROOM mix -- each deck has its own equal-power dry/send mix into one shared reverb; the central REV_MIX is removed | ✅ **done** (engine + VCV panel; released in 2.11.0) |
| **Sampler bench + grain cap** | The texture deck priced on the Daisy (7 rows + 6 ablations), and the grain-count spike it exposed capped via `kSpawnHeadroom` | ✅ **done** (`bench/workloads_sampler.cpp`, `docs/bench/2026-07-22-*`) |
| **CPU hunt round 3** | Three measured removals: libm `sinf` on the reverb send per sample, a filter computing five outputs to use one (`engine/util/svf_lp.h`), and control-rate libm re-run on unchanged inputs | ✅ **done** (engine; released in 2.8.0) |
| **M5i** | WAVE — four-voice PPG-style wavetable part engine | ✅ **done** (engine/core, renderer, and VCV; 65,024-byte mapped-QSPI bank; `wave_2x4` 308497 / 312180 cycles in hardware run 1, below SYNTH and budget) |
| **+ FORM/SONG** | Persistent A/B phrase snapshots with independent phrase-engine FORM and seven-mode SONG arrangement | ✅ **done** (engine, renderer, and VCV; released in 2.13.1; stable VCV parameter IDs and legacy patch migration) |
| **Mod grid lock** | In STEP the four texture lanes stop owning a clock and follow the deck's integer step count; the lane ratios become cycle lengths (4/6/8/12/16 at STEPS = 8), TIDE stretches slot counts, and DRIFT, EVOLVE, SPOT and float drift can no longer push a lane off the grid | ✅ **done** (engine + VCV; released in 2.13.2; spec `docs/superpowers/specs/2026-07-25-mod-lane-step-grid-lock-design.md`) |
| **M5j** | BODY — one-voice-per-deck resonator part engine, morphing string → metal → bell, with a sympathetic excitation bus | ✅ **done** (engine, renderer and VCV; `body_2x4` 295078 / 295724 cycles, 30.7 % of the block, inside the spec's 29–32 % prediction and below SYNTH; released in 2.14.0) |
| **FLUX → BBD** | FLUX's interpolating tape echo replaced by a bucket-brigade delay model — the clock rate *is* the delay time, so **RATE bends stored pitch only transiently, while it moves, and only with feedback up — held steady, a bucket-brigade line's pitch is unity at any clock rate**, and `FXT_FLUX_TIME` is a genuine chorus/vibrato modulation lane (STAGES has since moved off FLUX entirely — it is the BBD deck's own PITCH-lane base, captioned `BEND` on the panel; see "BBD PITCH / tape TIME surface" below) | ✅ **done** (engine, renderer and VCV; RATE/STAGES/`FXT_FLUX_TIME` confirmed by ear, DRIVE diagnosed and fixed but awaiting re-listening; **over CPU budget** — measured 2026-07-29, `instrument_worst` 120.9 % anchored and `instrument_worst_bbd` 133.2 %, against a 960 000-cycle block; the FX chain is where the increase sits, see below) |
| **BODY playability** | Three fixes from the first extended ear pass: the bow follows the note instead of droning at a fixed 200 Hz, a continuously driven resonator no longer runs decades above its own struck level, and FILTER's left half fades evenly instead of falling off a cliff | ✅ **done** (engine; released in 2.15.0; two measured items left open — see below) |
| **BBD part engine** | `ENGINE_BBD` (ENG state 4) is a fifth, voiceless part engine — no synth voices, just a stereo `BbdEcho` pair fed by audio-in and/or the neighbour (via a new audio-rate cross-deck bus), driven through the five modulation lanes (SOURCE→DRIVE, PITCH→clock, SIZE→division, MOTION→FEEDBACK, LEVEL→dry/wet MIX). The same work reverts FLUX — the echo effect on every engine, including this one — from its BBD model back to a plain tape echo, so the "FLUX → BBD" row above no longer describes FLUX's current mechanism; the bucket-brigade device that survives is this engine, on the BBD deck only | ✅ **done** (engine + VCV; spec `docs/superpowers/specs/2026-07-31-bbd-part-engine-design.md`; released in 2.17.0; measured on real hardware at the engine's own worst case, `inst_bbd_engine_worst` 94.16 avg / 98.39–98.56 max % of the 960 000-cycle block at `-O2` — fits, but no `-O3` measurement of this row exists; see below — **superseded 2026-08-04: the `-O3` measurement now exists.** On the `regress` profile, layout `axi`, `-O3`, this row reads **92.91 % `pct_max`** on the constructed `19f7560` baseline and **96.91 %** on `main` (+4.00 against a 0.19 repeat band). Evidence: [signal-path regression](bench/2026-08-04-2101349-signal-path-regression.md)) |
| **BBD PITCH / tape TIME surface** | `STAGES_A/B` leaves the FX box and takes over the shared VOICE `ATK` slot as the BBD deck's own pitch control, visible only while that deck is BBD (`ATTACK` is hidden there and stays reachable as a `Freeze Attack` context-menu slider); the vacated FX slot gets a new knob driving `FXT_FLUX_TIME` geometrically from ×0.25 through ×1 to ×4, distinct from RATE's tempo-synced division | ✅ **done** (VCV; spec `docs/superpowers/specs/2026-08-02-vcv-bbd-pitch-flux-time-surface-design.md`; released in 2.17.1; the two new captions, `PITCH` and `TIME`, were renamed `BEND` and `MULT` by "VCV engine-aware captions" below) |
| **BBD dynamic-stage declick** | `BbdLine` keeps one continuous full-ring write history behind every stage-count change and crossfades the old and new read taps over a fixed 16-tick smoothstep, removing the index-reset impulse the previous immediate resize produced when COLOR/MOTION modulates a line's stage count | ✅ **done** (engine; spec `docs/superpowers/specs/2026-08-03-bbd-dynamic-stages-declick-design.md`; released in 2.17.1; fixed-stage output stays bit-identical, COLOR = 0 stays bit-identical left/right) |
| **VCV engine-aware captions** | Every state-dependent panel caption now comes from one `DYNAMIC_CAPTIONS` generator table instead of hand-written special cases: BODY gets honest VOICE words (`HIT`/`DAMP`/`CHAR`/`EXCIT`/`BRITE`) and BBD gets its own (`TAIL`/`TILT`/`FEED`/`LOSS`); the FX-box word collisions are resolved by renaming FLUX `RATE`→`DIV`, FLUX `TIME`→`MULT`, per-deck `ROOM`→`SEND`, `MASTER_DRIVE`→`PUSH` and BBD `PITCH`→`BEND` (collision with the orbit's `PITCH` eyebrow); the GRIT mode pad now shows its own state, `SAT`/`CRSH`, instead of the word `GRIT` it collided with; MELODY drives Sampler `SCAN` only, no longer also `set_variation`; the permanently-printed `SCAN`/`LEN` second words are deleted from the static plate | ✅ **done** (VCV host + generator; spec `docs/superpowers/specs/2026-08-03-vcv-engine-aware-captions-design.md`; landed on `main` 2026-08-03 (`0c03e3c`), released in 2.18.0) |
| **PACE** | One global modulation time-stretch, ×1/32 … ×1 … ×4: a new `Instrument::set_pace()` normalized knob, `pace_mult()` curve (`engine/mod/divisions.h`), a `Transport` pace anchor so the grid re-locks on a change instead of jumping phase, `Flux::set_rhythm_pace`, a `PACE` knob on `Fireflow` beside `TEMPO`, and render-host coverage. Fixes the two controls that looked like a speed knob and were not: TEMPO is inert in the free world, and TIDE never reached the melodic lane | ✅ **done** (engine + VCV host + render host; spec `docs/superpowers/specs/2026-08-12-modulation-pace-design.md`, plan `docs/superpowers/plans/2026-08-12-modulation-pace.md`; branch `2026-08-12-modulation-pace`, fast-forwarded onto `main` 2026-08-13 (tip `338e6eb`, so there is no merge commit to cite), released in 2.21.2) |
| **FLOW melody engine** | The free mode's melodic lane walks an 8-slot phrase instead of running a continuous LFO — DENSITY, FORM and SONG all reach it for the first time, bounded by two rate floors and a slew clamp; SAMPLER and BBD keep the old continuous LFO unchanged | ✅ **done** (engine; spec `docs/superpowers/specs/2026-08-13-flow-melody-engine-design.md`, plan `docs/superpowers/plans/2026-08-13-flow-melody-engine.md`; branch `flow-melody-engine`, merged to `main` 2026-08-13 (`ad3bb93`), released in 2.21.2; **owner's listening checks answered 2026-08-13 — all three renders accepted** — see "FLOW melody engine" under "Done") |
| **Melody reachable in STEP** | A note deck's melodic lane emits its composed phrase in STEP exactly as it already did in FLOW: one guard in `ModLane::_compute_raw()` changes from `_flow_melody_on()` to `_melodic && _flow_melody` (an engine-class flag, so SAMPLER and BBD are excluded in both modes). FORM and SONG become audible at every SHAPE position instead of only above 0.75 — measured, FORM_B moves rendered audio on 9 of 13 STEP terrains against 1 of 13 under the old guard. Exactly one of the six reachable lane states changes | ✅ **done** (engine; spec `docs/superpowers/specs/2026-08-14-melody-reachable-design.md` §2.1, plan `docs/superpowers/plans/2026-08-14-melody-reachable.md`; landed on `main` 2026-08-14 (`07d5b9d`), released in 2.21.2. **§2.2, the pitch RANGE law, was not built here** — superseded by `docs/superpowers/specs/2026-10-26-pitch-range-law-design.md`; see "The melody becomes reachable" under "Done" and "The pitch RANGE law" under "Planned") |
| **SMOOTH becomes interval-relative** | The slew law is `τ = smooth · TOP · interval` instead of absolute wall-clock seconds, so SMOOTH means the same thing at every rate; `kSmoothTopTexture = 0.5` chosen by ear, factory defaults converted to preserve the shipped sound, five gates behind it. SHAPE is deliberately not delivered and goes to the Marbles round | ✅ **done** (engine + VCV defaults; spec `docs/superpowers/specs/2026-08-13-shape-smooth-rework-design.md`, plan `docs/superpowers/plans/2026-08-14-smooth-interval-relative.md`; merged to `main` 2026-08-15 (`4493d67`), released in 2.21.2) |
| **60 HP plate** | The hardware panel gets its layout and then its drawing: the redistribution round's placement reaches `gen_hw_panel.py` (2.21.2), and design round 2a, "Technical Blueprint", replaces the organic light plate with a dark anodised one in three tinted zones, a printed airflow/ember silhouette and framed fields with numbered legends — no control moved for it. Three fixes follow: frames hug their own ink with 3 mm between rows, one caption distance (3.6 mm) for every control instead of one per size class, and three knob lines through the MOTION/VOICE/TIMING band instead of five | ✅ **done** as a design study (VCV `FireflowHW` panel + generator; spec `docs/superpowers/specs/2026-08-10-hw-panel-redistribution-design.md`; released in 2.21.2 and 2.21.3; still labelled `DRAFT`, and no hardware is ordered — see "M6 — Hardware prototype" under "Planned") |
| **STEP accent** | A note deck's melodic lane derives a per-note accent from the groove rank it already computes — 0 at the rank-0 anchor, 1 at the rank DENSE last reveals (`ModLane::note_accent()`) — and `Part` pushes it into the active engine on every STEP fire. The engine spends it twice, on velocity and on decay, the decay half gated by the DEC knob so DEC 0 leaves ring time untouched. **No new control**, no new RNG draw, and FLOW is unaffected (the accent is 0 there). SYNTH, WAVE and BODY take it; SAMPLER and BBD take neither half | ✅ **done** (engine; spec `docs/superpowers/specs/2026-08-15-step-accent-design.md`, plan `docs/superpowers/plans/2026-08-15-step-accent.md`; merged to `main` 2026-08-16 (`83d29e1`), released in 2.21.4; **both depth floors are first-try 0.3 and have not been through a listening session** — see "The STEP accent" under "Done") |
| **LED feedback** | What the panel shows while the instrument runs, settled the way spec §1/§10 argue it: the quantity is the modulation **excursion**, never the knob (`target_value()` would let a still knob at 0.9 outshine one swinging full-scale at 0.1). An envelope-tracked excursion light per texture lane (one per lane, at the knob nearest its usual destination — `SOURCE`/`FILT`/`COLOR`/`COMP`), a `SONG` phrase lamp per deck that flashes on an A/B switch (150 ms) then goes dark, a `CEIL` lamp for the limiter's audible onset (not its gain reduction), and two latch-ready modifier lamps at `MODBTN`/`SHIFTBTN`. The display law (`control/led_law.hpp`) is Rack-free and unit-tested; `engine/instrument.h` gains `lane_excursion()` and the limiter exposes its bend as a const observer | ✅ **done** (engine + VCV `FireflowHW`; spec `docs/superpowers/specs/2026-08-16-led-feedback-design.md`, plan `docs/superpowers/plans/2026-08-16-led-feedback.md`; branch `led-feedback`, merged to `main` 2026-08-16 (`354db6f`), released in 2.21.5. **19 lamps drawn on FireflowHW, 21 LightIds (`FLOW_*` undrawn), up from ten** — two dead ones, `CAP_A_L`/`CAP_B_L`, removed along with the capture sequencer they used to indicate (see M3 below). **Five lamps were deliberately dark** at the end of this round: `FLOW_A_L`, `FLOW_B_L`, `SYNC_L`, and the two pad lamps `MODBTN_L`/`SHIFTBTN_L` — the last two needed a latch that did not exist yet (spec §3.4 left it to the round that builds MOD and SHIFT). All five are *written* every tick, not skipped; a gate asserts that. **Three are dark today**: the MOD latch layer lit `MODBTN_L` in 2.21.7 and 2.21.10 made it double-pulse, while `SHIFTBTN_L` still waits on a SHIFT that does nothing. `TEMPO_L` pulses the transport beat (metronome, `kTempoPulse` of `beat_phase()`). The 8:1-versus-16:1 mux width is **still open** (`docs/hardware/io-budget.md` §6), which is why `duty()` takes the step count as a parameter rather than a constant. **Since 2026-10-18 the width is settled in practice:** `kLedSteps` 8 on the block-rate latch, not the mux width (see the 2026-10-18 P6b-2 entry in the M6 section). `kFloor`, `kGamma`, `kEnvFall` and `kEnvOff` are **by-ear candidates awaiting Bastian's eye on real hardware** — `kEnvOff` in particular was set from arithmetic, not by listening; today that flag survives only in a comment in `control/led_law.hpp`) |
| **FEED** | Coupled feedback-FM drone engine — `ENGINE_FEED = 6`, a fixed ring of `feed_cfg::kPairs` two-operator FM pairs per deck, free-running. BOND morphs each modulator's phase-modulation input from its own feedback into its neighbour's output; the motion is a consequence of that coupling rather than an addition to it. Two stabilizers, no oversampling: the Plaits two-sample feedback average and the Braids pitch-dependent attenuation. One `Env` drives amplitude AND index. Seven knobs re-pointed (BOND/RISE/FALL/RATIO/SUB/BRITE/SPREAD), and DEPTH has no knob by decision | ✅ **engine + both hosts built** (spec `docs/superpowers/specs/2026-08-18-feed-coupled-feedback-fm-design.md`, plan `docs/superpowers/plans/2026-08-19-feed-coupled-feedback-fm.md`; branch `feat/feed-coupled-feedback-fm`). **THREE things are open and none is cosmetic:** (1) **P is DECIDED — 6 pairs, 18 655 cycles each** (2026-08-19). Three sweep points on the Patch Submodule at kPairs 2/4/8, confirmed by its own run at 6: `inst_feed_engine_worst` 92.51 % of block budget against the same image's `instrument_worst` at 102.76 %. `kPDecided` is true and **gate `feed G8` is GREEN — the whole desktop suite is green, 6 of 6.** P=6 also sounds 3 of the 4 chord tones COLOR reaches, against 2 at P=4. Derivation: `docs/bench/2026-08-19-3def5d5-feed-axi-o2-patch_sm-usb.md`. (2) **Hardware says FEED fits, and that silence is its worst case** — measured 2026-08-19 on the Patch Submodule at `-O2` (`-O3` still does not link: the `system` family ALREADY overflows SRAM_EXEC by 2844 B before FEED existed). `inst_feed_engine_worst` 75.99 % / 81.41 % of block budget against the same image's `instrument_worst` at 99.30 % / 104.18 %, so Task 11's gate passes. The desktop denormal probe found an idle FEED deck running **1.65× slower than a sounding one** — 92 % of a 20 s tail subnormal, because `FeedBank`'s amplitude glide converged geometrically and never arrived at zero. FIXED (`FeedBankT::kArriveEps` plus `SvfLp::FlushDenormals`, which the deck going exactly silent exposed underneath it): 0 subnormals, and FTZ on/off now makes no difference at all. The new `inst_feed_engine_idle` row prices that state on the board at 75.64 % / 76.77 %, BELOW the sounding row's 77.70 % / 83.32 %. See `docs/engine-map.md` §9. (3) **Seventeen by-ear constants are still first-try**, and two of the open questions now have a hand-testable surface: the VCV context menu carries a **FEED A/B — audition** submenu with DEPTH (the FM index, which has no knob and sat pinned at `kDepthBase`) and the in-loop DAMP cutoff in Hz (`kDampFixedHz` = 3200 was confirmed only against DARKER alternatives, never a brighter one). Both default to the shipped constants, are persisted per patch, and are guarded by `res/test_panel.py` against drifting off those defaults. See "FEED" under "Done") |
| **MOD layer** | Hold MODBTN and every wreathed knob shows and edits its own modulation depth instead of its sound value — one global latch (`WK_LATCH`, like REC) over 50 depth params, six per deck engine-backed and the rest host-computed, with a printed dashed wreath marking exactly the set the live widget swaps. The depth knobs are **bipolar**: right of noon the lane's continuous output, left of noon the same lane **sampled and held** on its own slot boundaries (`ModLane::stepped_output()`), noon a standstill inside a dead zone. A left-hand setting is not an inverted right-hand one — the sign picks which reading of the lane the target follows, the magnitude scales it — and that rule lives twice, identically, in the engine's `_mod_term`/`fx_target_value` and in the host's `mod_layer.hpp` | ✅ **done** (engine + VCV `FireflowHW`; specs `docs/superpowers/specs/2026-08-22-mod-latch-layer-design.md` and `docs/superpowers/specs/2026-08-22-mod-sh-split-design.md`; released in 2.21.7 and 2.21.10. **Both halves were checked by hand in Rack** (2026-08-22 and 2026-08-29), because the widget code cannot be driven from `spky_tests` — Rack does not link there and screenshot mode renders and exits without clicking anything. **One item stays open and it is a hardware question:** `kDepthDead` = 0.04 against `kPullDead`'s 0.03 and `kGritDead`'s 0.06; a mouse hits an exact noon, the zone exists for the 9 mm pot. The first real one (Rev A #1, fault R4, 2026-10-24) read a GRIT pot at noon by eye as +0.044, which is why `kGritDead` went from 0.03 to 0.06. `MODBTN_L` double-pulses while the latch holds (2.21.10); SHIFT stays reserved and inert. Out of scope and not started: STPS reachable in FLOW on the VCV host, CV over depths through MOD1..4, `shell/` wiring) |
| **Silent bug sweep** | Seven fixes for bugs the suite could not hear: BODY velocity applied once, a STEP swap-in starts silent, `Center::init` resets the grid servo, RENEW renews the phrase tail, GRIT Reduce keeps both channels at its old crush rate, two-slot lanes sample a quarter slot past the grid, the firmware ends excite-other-deck off BBD | ✅ **done** (engine + `shell/`; branch `silent-bug-sweep`, 2026-10-27, merged to `main` (`5c52a54a`), released in 2.23.5; board image checked by Bastian 2026-10-27; one open finding, the SAMPLER playhead on a STEP swap — see "Silent bug sweep" under "Done") |
| **AIR** | Noise/formant texture engine (working title) — filtered noise through a resonant bank: wind, breath, vowel colours without sample material | ✖ **withdrawn 2026-12-10 by ear** (queued 2026-08-17; built 2026-12-09 as noise-driven combs with a vowel stage on `feat/air-engine`, never merged; not playable — the noise wears on the ear, and without it the engine is BODY's Karplus string. [`docs/attic/2026-12-10-air-withdrawn.md`](attic/2026-12-10-air-withdrawn.md), tag `attic/air-2026-12-10`) |
| **M5k** | ZAP — clicks-and-blips rhythm engine: mono voice, eight kits, mutation per hit, own glitch and squash stage | ✅ **built**, kept by ear 2026-12-22, merged to `main`, released in 2.24.0, its developing rhythm in 2.24.1; measured on Rev A 2026-12-23, about a third of SYNTH's load (`docs/hardware/zap-measured.md`) |
| **M5l** | PULL — chord gravity between the two decks: one deck's melody drawn onto the other's sounding chord by a bipolar centre knob under CHOKE | ✅ **done** (engine + both VCV panels; spec `docs/superpowers/specs/2026-07-19-pull-chord-gravity-design.md`, plan `docs/superpowers/plans/2026-08-22-pull-chord-gravity.md`; branch `feat/pull-chord-gravity` off `main` `224d2ac`, tip `8f412b9`, released in 2.21.8. **PULL has had no listening pass** — `kPullDead = 0.03` and the linear-after-dead-zone probability curve are both first-try values, see `docs/by-ear-decisions.md`. On the 60 HP plate PULL is the fourth knob of the GLOBAL centre row beside CHOKE, settled 2026-08-23 by re-pitching that row: same 13.0 mm pitch, the three existing knobs each 6.5 mm left so the four re-centre) |
| **PAN** | A per-deck bipolar balance knob, `PAN_A`/`PAN_B`, placing each deck's dry signal in the stereo field — `gL = min(1, 1 − p)`, `gR = min(1, 1 + p)`, unity at centre — while the reverb send deliberately stays centred (folding PAN into `ga`/`gb` would have been the tidy-looking way to do it, and is exactly what the send-stays-still gate exists to catch). PAN fills two slots that were already being held open rather than claiming new ones: `FX_BOT[1]` on the big panel, free since MULT was retired, and `LEVEL_SLOTS[0]` on the hardware plate, kept empty by a guard written specifically for this knob. **No control moved and no row was re-pitched** | ✅ **done** (engine + both VCV panels; spec `docs/superpowers/specs/2026-08-30-pan-design.md`, plan `docs/superpowers/plans/2026-08-30-pan.md`; branch `feat/pan`; released in 2.22.0. **Amended the same day it shipped** (`3b9afd8`): `PAN_B`'s mod ring reads deck **A**'s `LANE_SIZE` through deck A's master, negated, because both decks reading their own lane measured r = +1.0000 at equal RATE — one drift, twice, walking the whole mix to one side instead of opening a stereo image. The price is that `MOD_B` no longer reaches `PAN_B`; deck B's pan is switched off at its own depth ring. The arithmetic is gated in `tests/test_mod_layer.cpp`; the wiring is not, and cannot be — Rack does not link into `spky_tests`. **PAN has had no listening pass at all** — the balance law itself (against equal-power and against mid/side rotation), the 30 ms smoothing time copied from LVL, and `LANE_SIZE` as the mod ring's lane are all first-try values, see `docs/by-ear-decisions.md`. **In Rack, only the drawing was checked**: both panels were rendered headlessly from the built plugin (`Rack.exe -u <throwaway> -t 2`), confirming PAN's placement — `LINK PAN GRIT LVL` on the big panel's FX row, `FB PAN GRIT SEND TONE` across the plate's bottom line — and that both knobs boot at centre. **Nobody has dragged the knob, exercised its MOD ring under the latch, or saved and reloaded a patch**, the three things a screenshot cannot show) |
| **Lane crossover** | A deck's lane output (LEVEL/MOTION/…) becomes a selectable modulation source for a target on the *other* deck — the first direct mod-to-mod bridge between the decks (today only audio and the rhythm view cross over) | ⬜ **planned** (from the 2026-08-22 dual-deck brainstorm, `docs/superpowers/specs/2026-08-22-dual-deck-brainstorm.md`; no spec; not yet ordered into the milestone sequence; spec together with "Mirror lanes" — same mod-glue) |
| **Mirror lanes** | A deck follows a chosen lane of the sibling inverted or phase-shifted — direct per-lane counter-motion, deterministic call-and-response, complementing DRIFT's stochastic anti-correlation | ⬜ **planned** (from the 2026-08-22 dual-deck brainstorm, same doc as above; no spec; not yet ordered into the milestone sequence) |
| **M6** | Hardware prototype — Daisy Patch Submodule bring-up: panel, controls, LEDs, CV/gate I/O, preset persistence | ⬜ planned (**panel layout redone 2026-10-08 after the failed grip test** — regrouping, redistribution and plate round 2a shipped in 2.21.1/2.21.2/2.21.3, then the 9 mm panel pass moved every control onto a raster (73 knob positions, 15 lamps) and the Rev A board and firmware table follow it; the correction cut was ordered 2026-10-09 and the freeze tag waits for the repeated grip test on it; **bring-up is under way on a test coupon** — built 2026-09-17, five measurement rounds through 2026-09-28 (settle, crosstalk, codec tone, wait, pots), each with its own spec, plan and write-up under `docs/hardware/`; Phase-0 step 5b is closed on real pots; the panel scan's part 1 is built and measured on the coupon — `scan-measured.md` — and P6a is built — the Rev A scan, the generated table (70 rows then, 73 since the 9 mm pass), 35 pots sending, four keys — and its coupon session passed 3 of 4 checks on 2026-10-03 (D8/D9 deferred to P7 by decision); P6b-1 (the shared control law: VCV and the firmware run one `control::ControlLaw`) is done as of 2026-10-09, board session done (QSPI execute-in-place confirmed, law cost measured, clean by ear at 11 800 cycles), Rack check done (one pre-existing VCV bug open, see the P6b-1 entry); P6b-2 (knob ownership, MOD, the four keys, the LED law) is done as of 2026-10-18, coupon session passed (the clicks it surfaced predate it and trigger P6b-1's Plan B); the CPU headroom round removed the clicks on the coupon on 2026-10-18 (wavetable bank in D2 SRAM, audio path in ITCM; worst block 958 k → 873 k on the shipping image, Plan B not needed; merged 2026-10-18); the CLOCK and RESET jacks are built in VCV and the firmware as of 2026-10-19 (one shared clock law; Rack check and Rev A check open, see the entry in the M6 section); panel-state persistence (the board boots as it was switched off, MOD depths included) is built and measured on Rev A as of 2026-10-28; next: bring-up (P7); **form factor decided 2026-08-21: one brain, one 60 HP module, desktop as a shell decision** — see below) |

Milestone order follows the design spec's build order (audible first, hardware
last). The scale layer was inserted after M1 because it only touches the PITCH
lane's output stage and needed no new engine. M1.6 sits before M2 so that
M2–M5 build on the final signal chain (part FX + reverb sends) from the start
instead of rewiring it later; the M1 test tone is enough to hear and verify
the effects in the renderer. FORM/SONG is a completed cross-cutting melodic STEP
capability and does not change the M5j → M5k → M5l → M6 order. An ambient
drone-engine round opened 2026-08-17 with three candidate directions and queued
FEED and AIR ahead of M5k; the third, SWARM, was built and then withdrawn by ear
on 2026-08-18 ([`docs/attic/2026-08-18-swarm-withdrawn.md`](attic/2026-08-18-swarm-withdrawn.md)),
which left FEED and AIR exactly where they were queued. FEED was then specced
2026-08-18 and built 2026-08-19 and took the sixth engine id, so `ENGINE_FEED = 6`
and `ENGINE_COUNT == 7`. PULL (M5l) shipped 2026-08-22, out of table order —
before AIR and M5k, both unbuilt at the time — because it needed no new engine id and
no brainstorming round; the spec had been sitting ready since 2026-07-19. The
engine-level milestones still completable without the target hardware were
therefore AIR and M5k. AIR was built 2026-12-09 and withdrawn by ear the next
day ([`docs/attic/2026-12-10-air-withdrawn.md`](attic/2026-12-10-air-withdrawn.md)),
so of the three ambient directions only FEED shipped, and M5k is what is left;
M6 follows it as the hardware bring-up. What changed
with the move
to a standalone prototype is M6's content, not its position: it is still last,
and it is now the milestone that has to define its own device rather than fit an
existing one.

## Done

### FEED — coupled feedback-FM drone engine ✅ built (2026-08-19), P decided and measured on hardware, ⏳ untuned by ear

The sixth part engine, `ENGINE_FEED = 6`. A fixed ring of `feed_cfg::kPairs`
two-operator FM pairs per deck, running continuously; a trigger retunes the ring
and injects energy through one `Env` rather than starting it. BOND blends each
modulator's phase-modulation input from its own feedback into its neighbour's
output, `(1-k)*self + k*neighbour`, evaluated in two passes per sample so every
pair reads its neighbour's PREVIOUS samples regardless of loop order.

Spec `docs/superpowers/specs/2026-08-18-feed-coupled-feedback-fm-design.md`,
plan `docs/superpowers/plans/2026-08-19-feed-coupled-feedback-fm.md`, branch
`feat/feed-coupled-feedback-fm`. Ported recipes are attributed in
`THIRD_PARTY.md`: Plaits' two-sample feedback average and Braids'
pitch-dependent attenuation, both Émilie Gillet, both MIT, both reimplemented
in float on normalized phase rather than vendored.

**What was open when this entry was first written is now measured. The state
today:**

- **P is DECIDED — `feed_cfg::kPairs` = 6, `kPDecided` is true and gate
  `feed G8` is GREEN**, the whole desktop suite with it. Three sweep points on
  the Patch Submodule at 2/4/8 pairs, confirmed by the image's own run at 6:
  `inst_feed_engine_worst` 92.51 % of the block budget against the same image's
  `instrument_worst` at 102.76 %. Six pairs also sound 3 of the 4 chord tones
  COLOR reaches, against 2 at P = 4. Derivation:
  `docs/bench/2026-08-19-3def5d5-feed-axi-o2-patch_sm-usb.md`.
- **Hardware says FEED fits, and it says silence used to be its worst case.**
  Measured 2026-08-19 on the Patch Submodule at `-O2`:
  `inst_feed_engine_worst` 75.99 % / 81.41 % against the same image's
  `instrument_worst` at 99.30 % / 104.18 %. The desktop denormal probe then
  found an **idle** FEED deck running **1.65× slower than a sounding one** —
  92 % of a 20 s tail subnormal, because `FeedBank`'s amplitude glide converged
  geometrically and never arrived. Fixed with `FeedBankT::kArriveEps` plus
  `SvfLp::FlushDenormals`, which going exactly silent exposed underneath it:
  0 subnormals, and FTZ on or off now makes no difference at all. The
  `inst_feed_engine_idle` row prices that state on the board at 75.64 % /
  76.77 %, **below** the sounding row's 77.70 % / 83.32 %. See
  `docs/engine-map.md` §9.
- **The bench does not link at `-O3` on the submodule, and that is not FEED's
  doing.** Measured against a stashed tree: the `system` family ALONE overflows
  SRAM_EXEC by 2844 B at o3/patch_sm before any FEED code exists. FEED adds
  2880 B on top (1368 B for `inst_feed_engine_worst`, 1512 B for the `feed`
  family). At `-O2` the `system feed` selection uses 233796 B of 262880 B
  (88.94 %) and links. Since the only submodule prior art the plan permits
  citing is an o3 run, "measure at o2" is a comparison-validity decision rather
  than a build workaround.
- **Seventeen by-ear constants are still first-try**, and the listening pass
  has not happened. Two of them now have a hand-testable surface: the VCV
  context menu carries a **FEED A/B — audition** submenu with DEPTH (the FM
  index, which has no knob of its own and sat pinned at `kDepthBase`) and the
  in-loop DAMP cutoff in Hz (`kDampFixedHz` = 3200, confirmed only against
  DARKER alternatives, never a brighter one). Both default to the shipped
  constants, persist per patch, and are guarded by `res/test_panel.py` against
  drifting off those defaults.

**What was measured, and is therefore not open** (`docs/engine-map.md` §9
carries the tables and the setups):

- `kFbBaseCycles` came DOWN from a first-try 0.30 to 0.08. At 0.30 cycles
  (1.885 rad) the pitch centre is already gone at BOND 0 — +49.6 ct on ONE pair
  with no coupling and no spread, because a feedback-FM operator stops being
  periodic at its carrier past beta = 1 rad. This is the one by-ear constant
  with a measured ceiling.
- `kBondPitchThreshold` = 0.7 and `kPitchCentreTolCt` = 2.0 ct, both the map's
  rather than the ear's. 0.7 is the last BOND position at which all 80 measured
  rows still had a fundamental and sat inside a cent; at 0.8 the worst row jumps
  to +22.5 ct.
- On the finished engine the pitch centre holds across the WHOLE BOND travel at
  a mid pitch (worst drift 1.204 ct), because the pitch attenuation keeps the
  effective feedback below the bank's cliff. The cliff §2.3 asks BOND to have
  therefore lives at the bottom of the pitch range — a listening question, not
  a gate.
- The coupling is the motion: spectral flatness 0.00044–0.00093 at BOND 0
  against 0.0030–0.0054 at half BOND across five seeds, monotone in BOND.

**Gates:** 8 in `tests/test_feed_pair.cpp` (P1–P8) and 31 in
`tests/test_feed_engine.cpp` (G1–G32 plus G17b), red-proofed by an automated
mutation sweep. Three of the planned gates could not go red and were rewritten:
P7 was vacuous at index 0, G18 was measuring the `tanh` ceiling rather than the
index, and G22 could not click because it retriggered a drone already pinned at
its ceiling. `docs/engine-map.md` §9 records the three measurement traps
(pitch estimator, window length, and the ceiling standing in for the subject)
so the next round does not walk into them again.

### DPTH reaches all six engines ✅ built (2026-08-19); ⏳ owed: the listening pass

DPTH and EDGE shipped 2026-08-19 pointed at FEED only — the panel's first
controls that did nothing on five of six engines, an interim Bastian asked
for so he could feel whether two more VOICE knobs were worth having before
deciding what they should do: *"Können wir in der nächsten Session die Knobs
auf den anderen Engines belegen, ich möchte erstmal testen ob sich 2 weitere
Voice Knobs gut anfühlen."* They were, and this round gave DPTH and EDGE the
same house idiom every other VOICE knob already has — one control, re-pointed
per engine, caption following the ENG switch — closing the "FEED knob
re-pointing" item under Planned below. EDGE was withdrawn 2026-08-20 after
the listening pass it shipped to earn (`docs/by-ear-decisions.md`); this
entry now covers DPTH only.

Spec `docs/superpowers/specs/2026-08-19-voice-knobs-dpth-edge-design.md`,
plan `docs/superpowers/plans/2026-08-19-voice-knobs-dpth-edge.md`.

**DPTH is the MOTION lane's base on all six engines.** The mechanism already
existed — every engine already read `LANE_MOTION` as something (width+drift
on SYNTH/WAVE, drift alone on BODY, scatter on the sampler, the feedback
amount on BBD, the FM index on FEED) — the host simply never wrote the base,
so the FEED-only ternary in `Fireflow.cpp` is gone and
`inst.set_target_base(p, LANE_MOTION, pp(DEPTH_A, p))` runs unconditionally.
Five of the six cells cost no engine code; the sampler is the one exception,
reading the base scaled by `sampler_cfg::kMotionBaseScale = 0.5f` rather than
at face value, so its factory sound is the only one that moves. Full
per-engine table: `docs/engine-map.md` §10.

The words joined `DYNAMIC_CAPTIONS` in `gen_panel.py`:

| | SYNTH | SAMPLER | WAVE | BODY | BBD | FEED |
|---|---|---|---|---|---|---|
| **DPTH** | DPTH | SCAT | DPTH | SWAY | RPTS | DPTH |

**What is still owed:**

- **The listening pass over every first value** this design introduced —
  `docs/by-ear-decisions.md`'s "DPTH, on the other five engines" section is
  the checklist: `sampler_cfg::kMotionBaseScale`, BODY's `kDriftDetuneCt =
  3.f` ceiling, and DPTH's reach above unity on a BBD deck (spec §3.4).

### M1 — Portable engine foundation ✅

The complete modulation core, host-independent (`engine/` has no libDaisy
include), audible via the desktop renderer.

- **SuperModulator per part** (`engine/mod/super_modulator.*`) — one macro
  surface (RATE, SHAPE, PROBABILITY, SMOOTH, RANGE, DEPTH) over **five
  independent lanes**, each at a fixed musical ratio of the master rate.
- **Modulation lanes** (`engine/mod/lane.*`) — two run modes, **FLOW**
  (smooth LFO) and **STEP** (clock-quantized sequences), plus the bipolar
  **ENTROPY** control (erode / loop / grow — see the entropy sequencer
  entry below). Own phase, own RNG stream, own probability dice per
  lane. Continuous waveform morph (sine → triangle → ramp → pulse → S&H) in
  `engine/mod/waveforms.h`; RANGE mapping (off → unipolar → bipolar) in
  `engine/mod/range.h`; deterministic RNG in `engine/mod/rng.h`.
- **Part + engine interface** (`engine/parts/*`) — `Part` routes lane outputs to
  targets and exposes `pitch_cv()` / gate. `engine_iface.h` is the sound-engine
  boundary; `test_tone_engine.h` is the M1 placeholder engine (110–880 Hz over
  the 0..1 pitch contract).
- **Public API** (`engine/instrument.h`) — `init(sample_rate)`, normalized
  `0..1` setters, `process(in, out, size)`. Single boundary for both hosts.
- **Desktop render host** (`host/render/`) — scenario JSON → 16-bit stereo WAV +
  `mods.csv` (every lane, pitch CV, gate). Vendored `nlohmann/json`.
- **Tests** (`tests/`, doctest) — lane STEP quantization, ENTROPY loop/grow/erode
  determinism, per-step dice, RANGE mapping, RNG determinism, SuperModulator,
  Part routing, WAV writer, scenario parsing.

### Scale quantization ✅ (extends M1)

Melodies sit in a musical scale by default, with chromatic and free modes for
drift experiments. Engine + host complete; the hardware gestures are specified
but not yet wired (that is UI work, i.e. M6).

- **Quantizer module** (`engine/pitch/quantizer.h`) — near-stateless
  `SCALE / CHROM / FREE`, 12-bit scale mask, root in semitones, ±15-cent
  hysteresis at raster boundaries, ~30–50 ms change slew (FREE is a bit-exact
  passthrough).
- **13 scales in three groups,** dark → bright inside each: modes (Aeolian,
  **Dorian (default)**, Mixolydian, Lydian), pentatonics (Hirajoshi, Pygmy,
  minor pentatonic, Kumoi, major pentatonic), exotic (Phrygian, Hijaz,
  harmonic minor, whole tone). Boot default: Dorian, both parts SCALE.
- **Placement** — last stage of `Part::target_value(LANE_PITCH)`, so SMOOTH
  glides step through scale notes and ENTROPY grows or erodes the melody. `pitch_cv()` is
  the single quantized source of truth for engine and CV out. (It also named the
  then-future capture sequencer, removed 2026-07-14 — see M3 below.)
- **Host** — `set_scale`, `set_quant_mode`, `set_root` scenario actions; demo
  scenarios `dorian_melody.json`, `pentatonic_melody.json`, `dorian_vs_drift.json`.
- **Tests** (`tests/test_quantizer.cpp` + Part integration) — scale mapping,
  hysteresis, change-slew settle time, FREE passthrough, root shift, and that
  `pitch_cv()` only lands on allowed scale degrees in SCALE mode.

### M1.6 — FX ✅

Per-part FLUX (tape echo *— redesigned as a bucket-brigade delay, see
"FLUX → BBD" below*) + GRIT (drive/reduce) ported from the original
firmware, a shared ambient reverb *(core replaced in M4.5 — Oliverb port,
shimmer removed)*, and 5 curated FX parameters per part as first-class modulation
targets — a second tap on the same five lanes (fixed 1:1 lane → target
mapping, `engine/fx/part_fx.h`).

- **`engine/fx/`** — `fx_util.h` (XFade/SoftSwitch ports), `grit.*`, `flux.*`,
  `reverb.*`, `part_fx.*`. DaisySP is now an `engine/` dependency (portable
  C++; still no libDaisy). Memory is injected (`FxMem`): echo buffers +
  reverb object — static on desktop, SDRAM on Daisy (M6).
- **Signal flow** — per part: engine → GRIT → FLUX → FX MIX (equal-gain
  dry/wet); post-FX send × REVERB SEND (equal-power) into the shared room,
  which joins the master after the part mix. Bypass is bit-exact.
- **Host** — 10 new scenario actions, 5 FX columns per part in `mods.csv`,
  demo scenarios `dub_delay.json` / `ambient_wash.json`.
- **UI (M6)** — FLUX/GRIT pads, hold-layers, ALT gestures per the FX spec.
  Overtaken: this describes the 42-HP fader world. FLUX is now a single
  notched knob and GRIT a bipolar knob, both with dedicated panel controls —
  no ALT gesture or hold-layer (`2026-08-09-hw-control-reduction-design.md`).

### M2 — Polyphonic synth voice ✅

4-voice trigger-driven synth engine (`engine/synth/`) is the boot-default
part engine; `TestToneEngine` stays selectable (`set_engine` — tests, A/B
reference).

- **Voice** — 2× polyblep `MorphOsc` (single phasor, continuous
  sine→tri→saw→pulse, detune in cents) + sub sine → DaisySP `Svf` lowpass →
  exponential AD/ADS envelope (retrigger-from-level) → equal-power pan with
  slow deterministic per-voice drift. Audio-path sine is the shared
  polynomial `fast_sin` (`engine/util/fast_sin.h`) — no libm `sinf` in the
  voice path; drift + envelope coefficients update at control rate
  (96-sample blocks). CPU-budget constraints from the spec.
- **Engine** — round-robin allocation, oldest-steal with retrigger-from-
  level; STEP = plain AD notes; FLOW = sustaining-last-voice drone (sustain
  0.7, pitch continuously follows the quantized PITCH target; entering FLOW
  with no sustaining voice auto-triggers — the drone promise). Targets:
  TIMBRE (morph), FILTER (60 Hz–14 kHz exp), PITCH
  (latched at trigger, 110·8^p), MOTION (pan fan ±1/±0.5 × width + drift),
  LEVEL (smoothed master gain).
- **Tempo-coupled envelopes** — attack/decay are ratios of the master
  modulation cycle (defaults 2 % / 1.5×, attack floor 2 ms, decay clamp
  50 ms–20 s), edited via `set_voice_attack/decay/resonance/sub/detune`
  (VOICE layer; hardware gestures in M6).
- **Part / Instrument** — `set_engine(EngineId)` with a click-free
  SoftSwitch crossfade; `set_cycle`/`set_flow` forwarding (default no-ops on
  `IPartEngine`); `trigger_manual` (PLAY tap); `active_voices` / `voice_env`
  introspection.
- **Host** — 7 new scenario actions; `voices` + `v0..v3` CSV columns; demo
  scenarios `overlapping_voices.json` (the master spec's M2 acceptance demo)
  and `flow_drone.json`. Existing scenarios pinned to `ENGINE_TEST_TONE`.
- **UI (M6)** — VOICE edit layer gestures (PLAY-pad hold), PLAY-tap manual
  trigger wiring, engine-switch gesture.

### M3 — Capture sequencer ✅ built, ⬛ removed 2026-07-14

**This feature no longer exists.** `6e6e2de` deleted `engine/mod/capture.h`,
`tests/test_capture.cpp` (386 lines), the `capture_now`/`set_replay` scenario
actions and the three demo scenarios — 562 lines in total — and removed the
`Instrument` and `ModLane` surface with them. The commit's reason is not that
something replaced it: *"Capture is orthogonal to the melody rework and had to
go first so later `_on_boundary`/`process` edits are clean."* Nothing has taken
over what it did, and no round has been opened to.

The description below is kept as the record of what was built, and is written
in the present tense of the day it shipped. **Nothing in it is true of the code
today** — the section is history, not status. (It survived a month of status
rounds because they looked for what had been added, not for what had gone; the
LED-feedback round found it on 2026-08-16, by asking why a `CAP` indicator had
no control to indicate.)

Per-part freeze of the PITCH lane's last cycle into a replayable loop
(`capture_now` / `set_replay` in scenarios; `ALT + SEQ` on hardware, M6).
Capture swaps the lane's *source*, not the system. Overtaken: this describes
the 42-HP fader world; there is no ALT layer on the reduced panel
(`2026-08-09-hw-control-reduction-design.md`).

- **CaptureLoop** (`engine/mod/capture.h`) — header-only double buffer
  (2 × 192 slots): the lane rolls its pre-smooth target + trigger pattern
  into the ring every generative sample; `capture_now` freezes the last
  full cycle. A dumb buffer — `ModLane` owns all slot timing, so record
  and replay share one phase→slot mapping.
- **ModLane replay** — recorded fired slots become the boundaries; live
  PROBABILITY dice thin the frozen loop (fail = hold), SMOOTH / RANGE /
  TUNE / quantizer stay live, ENTROPY is ignored on the replaying lane.
  Recording never touches the RNG — bit-determinism preserved.
- **SuperModulator / Instrument** — one loop per part, wired to the PITCH
  lane; `capture_now` / `set_replay` / `replaying` / `loop_valid`.
- **Host** — `capture_now`/`set_replay` scenario actions, `a_cap`/`b_cap`
  CSV columns, demos `capture_loop.json` + `capture_pentatonic.json` /
  `capture_duet.json`.
- **UI (M6)** — ALT+SEQ gesture, ring step-pattern display with playhead.
  Overtaken: this describes the 42-HP fader world; there is no ALT layer on
  the reduced panel (`2026-08-09-hw-control-reduction-design.md`).

### Entropy sequencer ✅ (reworks the lane core, post-M3)

Listening to M3 renders showed STEP + S&H melodies were unusable note
salad (one random value per cycle, or pure noise per step). Now every
lane owns a looping 32-slot step buffer (seeded at init — a melody exists
from cycle one), and the LOOP/EVOLVE toggle became one bipolar **ENTROPY**
control:

- **0 — LOOP**: the melody repeats exactly (the LOOP contract, finally
  honored in the S&H zone).
- **> 0 — GROW**: fired steps mutate via a root-gravity random walk (small
  intervals common, leaps rare); the phase/shape/rate walk runs scaled by
  entropy.
- **< 0 — ERODE**: fired steps pull toward the root, note by note, down to
  a single tone; the walk settles back toward neutral.
- Mutation only on fired steps (suppressed steps hold note and slot);
  `shape_value()` returns the S&H operand exactly at SHAPE = 1; scenario
  action renamed `set_evolve` → `set_entropy`; demos
  `demo_step_melody.json` (entropy showcase) + `entropy_duet.json`.
- **UI (M6)** — panel switch 2 becomes ERODE / LOOP / GROW.

### M4 — Center section ✅

One `Center` class owns MORPH / COUPLE / DRIFT / SPOT, computed at control
rate (one 96-sample block) and wired through narrow `ModLane` /
`SuperModulator` / `Part` hooks — no engine-level branching.

- **MORPH** — fader, equal-power A↔B blend of both the dry mix and the
  reverb send (supersedes the M1.6 pre-morph-send rule: a fully
  morphed-away part injects no new reverb, only its already-committed tail
  rings out); boot default 0.5, smoothed.
- **COUPLE** — ALT + fader, a Kuramoto phase-locked loop between the two
  parts' master rates: mutual phase pull (no phase jumps) with a ±5-octave
  ([1/32..32]) rate clamp, locking in 1–2 cycles at couple = 1 and staying
  quiet at low couple. Superseded by the SYNC/COUPLE redesign below: the
  per-part `sync_mode` anchor is gone, replaced by a single global SYNC
  switch and zoned grid gravity / hard lock against the transport.
  Overtaken again: "ALT + fader" is the 42-HP fader world. On the reduced
  panel SYNC folded into COUPLE itself — one knob, labelled `FREE|GRID`, no
  ALT layer (`2026-08-09-hw-control-reduction-design.md`).
- **DRIFT** — SPOT-hold + fader, one shared Ornstein-Uhlenbeck "weather"
  walk (τ ≈ 45 s, bounded) feeding six hardcoded taps (rate ± ½ octave,
  shape ± 0.15, detune ± 25 cents, per lane); `set_drift` is smoothed.
- **SPOT** — per-lane random kick: a permanent ±½-cycle phase jump plus a
  ±0.35 shape jolt that decays back to 0 (τ ≈ 1.5 s); replay-immune (a
  captured loop ignores kicks).
- **SETTLE** — panic glide: DRIFT and the weather walk ease to 0, EVOLVE
  walk states re-center, and any open SPOT kick decays early; COUPLE and
  MORPH are untouched.
- Zero-effect invariant preserved: couple = 0 and drift = 0 reproduce every
  pre-existing lane/CSV column bit-for-bit, modulo the MORPH mix now being
  equal-power instead of the old unity-sum placeholder (a level-only
  change at the boot default).
- **Host** — five scenario actions (`set_morph`, `set_couple`, `set_drift`,
  `spot`, `settle`), five `mods.csv` global columns (`morph`, `couple`,
  `drift`, `weather`, `phase_err`), demos `couple_lock.json` (COUPLE
  convergence/anchor) + `weather_spot.json` (DRIFT weather + SPOT + SETTLE).
- **UI (M6)** — MORPH fader, ALT + fader for COUPLE, SPOT-hold + fader for
  DRIFT, SPOT tap gesture.
  Overtaken: this describes the 42-HP fader world. On the reduced panel
  COUPLE is one zoned knob (no ALT), DRIFT is a plain knob whose left stop
  is the panic/settle state, and SPOT is deleted entirely
  (`2026-08-09-hw-control-reduction-design.md`).

### M4.5 — Ambient reverb v2 (Oliverb port) ✅

The shared room becomes a playable instrument (spec:
`docs/superpowers/specs/2026-07-12-spotykach-ambient-reverb-v2-design.md`): vendored
MIT Oliverb core (Clouds Parasite) under `third_party/oliverb/` — float32,
48 kHz, deterministic. SIZE rescales the delay reads live (Doppler tail
warp), DECAY crosses 100 % at ~0.9 of its travel into a soft-limited bloom
(cap 1.05), TONE is the in-loop damping, DEPTH chorus-modulates the lines.
`set_shimmer` is gone (API + scenario action). Removing `ReverbSc` +
`PitchShifter` drops the DaisySP-LGPL dependency — the build is MIT-clean.
Facade, injection point (`FxMem`), and wet-only routing unchanged; the M6
shell places the ~130 KB object in SDRAM as before.

### M4.6 — Dynamics ✅

One-knob compressor per part (`engine/fx/comp.*`, end of the PartFx chain
BEFORE the reverb send tap — dry and send are compressed and auto-gained
together, so full-wet patches profit fully) plus a stereo-linked master
limiter (`engine/fx/limiter.h`, stmlib gain-riding recipe, exact
bit-transparency below the −1 dBFS knee) at the Instrument mix stage with
MASTER DRIVE (pre-gain 1–4×). The comp knob is a loudness knob first:
threshold/ratio/release/auto-makeup ride one macro (glue ~2:1 at a third,
dense ~5:1 at two thirds, 10:1 + 350 ms pumping at the top). API:
`set_comp(part, n)` / `set_master_drive(n)`, boot defaults 0/0. Delivers
the M6 shell spec's "Engine delta 3" (master soft-clip) early.

The by-ear pass reshaped the gain computer (amendment in the same
spec): a **post-comp envelope ceiling** (−8 dBFS) stops the
auto-makeup from grinding program peaks into the master limiter,
downward gain moves act in ~0.5 ms, and the attack tightens with the
knob (5 ms → 2 ms) — quiet material still gets the full makeup, so the
loudness intent survives. Showcases: `comp_pump.json` (verification arc)
and `m7_bloom.json` (dev-diary render — one strummed Am7 into a long
room, the comp knob resurrects the dying tail). Spec:
`docs/superpowers/specs/2026-07-13-spotykach-dynamics-design.md`, plan:
`docs/superpowers/plans/2026-07-13-spotykach-dynamics.md`. The knob-map
suggestions recorded here (GRIT layer SMOOTH → COMP per side, FLUX-layer TUNE
→ MASTER DRIVE) were written for Spotykach's panel and do not carry over to
the M6 prototype; they stand only as a record of the intent.

### M4.8 — Reverb dry/wet mix ✅

- `set_reverb_mix` (0..1): equal-power dry/wet crossfade at the master join —
  dry = cos(m·π/2), wet = sin(m·π/2) with exact endpoints, 10 ms one-pole
  glide. Default 0.25, chosen by ear: keeps the dry level with a leaner room
  than the old fixed mix (wet −8.3 dB; the old balance sits at MIX 0.5,
  −3 dB overall — MIX multiplies on top of the internal wet trim). The wet
  path keeps its internal −8 dB bloom-headroom trim; the send input is
  untouched by MIX, so the tail character never changes while turning.
- MIX 0 is a true bypass: the wet gain fades out, the room is cleared once
  (`AmbientReverb::clear()` — buffer + loop filter state, params survive) and
  `process()` is skipped. Oliverb CPU drops to zero; a self-oscillating bloom
  is genuinely killed. Any MIX > 0 wakes into a clean, empty room
  (`reverb_asleep()` exposes the gate for the M6 UI).
- Hosts: VCV `REV_MIX` knob (shared center strip, default 0.25), render
  action `set_reverb_mix`.

### M4.9 — Reverb DIFFUSION knob ✅

- `set_reverb_diffusion` (0..1) replaces `set_reverb_depth`: AP coefficient
  `0.90·n` (0 = discrete slap echoes, boot 0.7 → 0.63 ≈ the old stock 0.625
  room, 1.0 = dense wash that melts attacks), line modulation weakly coupled
  (`(0.05 + 0.20·n)·450` samples — motion rides the knob, never dominant).
  DEPTH is gone ersatzlos, like shimmer in M4.5.
- Motivation: at full MIX/DECAY/SIZE the Oliverb feeds the freshly diffused
  input straight to the output taps, so attacks punched through the wash;
  more diffusion smears the first pass (A/B verified by ear, 2026-07-14).
- Hosts: VCV `REV_DIFF` "DIFF" knob (same panel slot/param id as DEPTH),
  render action `set_reverb_diffusion`; `ambient_wash` migrated.

### SYNC/COUPLE redesign ✅

Landed 2026-07-16 (spec: `docs/superpowers/specs/2026-07-16-sync-couple-redesign-design.md`,
plan: `docs/superpowers/plans/2026-07-16-sync-couple-redesign.md`). One
global **SYNC** switch replaces the two near-invisible per-part `Free / Sync /
Triplet` toggles and gives COUPLE a clear split between "grid world" and
"organic world":

- **Transport phase** — new beat/bar phase accumulator in the engine core,
  advanced from tempo BPM at control rate; `Instrument::clock_pulse()` lets a
  host report external CLK edges (re-measures BPM and aligns downbeat phase,
  previously rate-only), and RST is now actually read and reset-aligns the
  phase.
- **Rate ladder** — 17 speed-sorted musical divisions (`engine/mod/divisions.h`)
  replace the old 9-division per-part Sync table; SYNC-on RATE snaps to the
  ladder, SYNC-off RATE stays continuous 0.02–30 Hz.
- **Grid world (SYNC on)** — both parts' PITCH lanes servo-lock to the
  transport (rate + downbeat phase); COUPLE governs only the four non-pitch
  mod lanes (1.0 lockstep, lower = independent Kuramoto breathing); DRIFT's
  rate tap likewise skips the pitch lane, its detune tap stays global.
- **Organic world (SYNC off)** — unchanged pairwise Kuramoto below COUPLE 0.5;
  0.5–1.0 fades in "grid gravity" (the coupled target additionally pulled
  toward the nearest musical division of tempo, rate and phase); COUPLE = 1.0
  converges to the same hard lock as grid-world SYNC, so flipping SYNC at full
  COUPLE is seamless.
- **VCV host** — panel layout A: TIME group (SYNC / TEMPO / COUPL) under
  MORPH, per-part sync toggles removed, CLK phase-align + live RST wired,
  division-aware RATE tooltip. Param relayout breaks saved 2.0.x patches
  (expected — version bump to **2.1.0**).
- Full engine suite green (216 cases, 0 skipped) and both `ambient_wash` /
  `demo_step_melody` renders verified clean post-landing; VCV Rack play test
  and audio listening pass deferred to a human (see dev log).

### M4.10 — Chord layer (COLOR knob) ✅

Spec: `docs/superpowers/specs/2026-07-17-chord-layer-color-design.md`, plan:
`docs/superpowers/plans/2026-07-17-chord-layer-color.md`. One new per-part
knob, **COLOR** (0..1), turns the single-note engine into a chord instrument
without a mode: 0 is today's one note, higher settings add tones (fifth-below,
then root/third, then seventh, then a ninth color tone at full), zones voiced
additively and crossfaded with hysteresis so the knob never flutters on an
edge.

- **Engine** — chord tones are built from the active scale's quantizer mask
  (diatonic stacking: root + every second scale note), so chord quality is
  emergent from the scale, never selected, and always harmonizes with the
  other part's melody. Voice-leading picks the chord lay that minimizes
  total semitone movement from the previous chord (common tones stay put).
  Per-note gain scales ~1/sqrt(n) so density changes color, not level.
- **Live surface** — in FLOW, COLOR acts continuously on the sounding voices
  (bloom in / collapse out, click-free) rather than latching at the next
  trigger; in STEP the chord is built at trigger time. `Instrument::set_color(int,
  float)` is the host entry point.
- **Hosts** — VCV `COLOR_A`/`COLOR_B` big knobs (panel: free corner between
  the macro orbit and the center strip), render action `set_color`
  (`chord_bloom.json` demo scenario). Default 0 keeps the init patch's
  single-note sound bit-identical.
- Full engine suite green, zero pre-existing failures; the three Task 1
  baseline scenario hashes match post-landing (COLOR-0 bit-identity proven);
  `chord_bloom.json` renders deterministically. VCV Rack play test and
  audio listening pass deferred to a human. Hardware panel placement is
  explicitly deferred to the upcoming reduction/macro round (per the
  standing hardware-reducibility constraint; now the regrouping round —
  envelope spec 2026-08-08).
- **2026-12-30, every chord tone is in the scale.** Chords on a low root were
  struck with foreign tones, a held FLOW chord carried its old intervals along,
  and a STEP strike could freeze a pitch from the middle of a change slew (PULL,
  ROOT, SCALE). All fixed; `docs/engine-map.md` (PULL section) has the mechanism,
  `tests/test_in_scale.cpp` reads the voices' real pitch. Released in 2.24.3,
  runs on Rev A; Bastian: "Klingt gut".

### COLOR as a MOTION target ✅ (extends M4.10)

Spec: `docs/superpowers/specs/2026-07-18-color-motion-target-design.md`, plan:
`docs/superpowers/plans/2026-07-18-color-motion-target.md`. COLOR was the one
pitch-layer macro nothing could modulate — a stab in a phrase always carried
the same chord density. MOTION becomes COLOR's third destination, alongside
the pan fan and drift amount it already drives, so density now varies per
note instead of tracking wherever the knob was last left.

- **Engine** — bipolar additive with a zero-gate, not multiplicative: `Part`
  now owns the COLOR knob and adds MOTION's ±1 output, scaled by MOD and a
  `kColorMod` constant (0.2), gated in over the first 1% of knob travel
  (`kColorGate`). In STEP each trigger samples whatever density is current at
  that instant; in FLOW the existing zone-hysteresis path reads a moving
  color as a bloom/collapse. `COLOR = 0` forces the gate to 0 and `MOD = 0`
  zeroes the swing, so both invariants hold structurally rather than by
  tuning: the chord layer's bit-identity guarantee and today's-behaviour
  default survive untouched.
- **No new surface** — no panel control, no scenario action, no parameter id;
  disabling works through MOTION's existing target-active flag.
- The three COLOR-0 chord-layer baselines (`ambient_wash`, `demo_step_melody`,
  `demo_density_sweep`) render byte-identical pre- and post-landing;
  `chord_bloom.json` sweeps COLOR to 0.95 at the boot MOD of 1.0 with MOTION
  active, so its reference render was re-cut to the now-breathing chords.

### Bench ✅

Plan: `docs/superpowers/plans/2026-07-18-bench-firmware.md`. `bench/` is a
standalone Daisy app, never shipped and never linked into the firmware image —
it boots the engine alone on a Daisy Seed and reads DWT cycle counts around
fixed workloads, then prints a Markdown/CSV pair over semihosting. The shipping
firmware is `shell/`; the bench touches none of it.

The headline numbers are no longer estimates — they come from a real Daisy
Seed at 480 MHz, 48 kHz, block 96 (`docs/bench/2026-07-19-6e38090.md`):

- The full instrument at its worst case (8 voices, COLOR 4-note on both
  parts, all FX on, high diffusion, echo at max, GRIT in Drive mode on both
  parts — GRIT Reduce runs ~2.2 points higher and is not the case this number
  covers) costs 92 % (avg) / 98 % (max) of the block budget offline and 93 %
  (avg) / 98 % (max) anchored inside a real audio callback. **The max is under
  budget for the first time, and the max is the gate** — so the bench now
  emits *"the 2×4 architecture fits"* on its own. Four optimization passes
  have taken ~58 points off the anchored max, from 156 %. The margin is
  **2.3 points**, far thinner than the saving the last cut returned from its
  larger call site: one unbudgeted feature can spend all of it — GRIT Reduce
  alone would eat almost the whole of it. The newest pass is the **fast-tanh
  cut** (spec `docs/superpowers/specs/2026-07-19-fast-tanh-design.md`), worth
  **8.1 points** on the anchored max as first measured at `87f3538`
  (103.89 % → 95.77 %; the committed baseline report's reading — the spec's
  own Context section quotes 104.06 % from the same run's second capture
  repeat, reconciled in the spec's Outcome) against a predicted ~11 — **it
  underdelivered, and cleared the gate only because just ~4 points stood in
  the way.** A follow-up correctness fix then gave **1.9 points back**: the
  `|fast_tanh| ≤ 1` bound the design rests on turned out not to hold (the
  clamp constant sat 4.1e-7 above the true root, and the guard test's grid was
  8.6× wider than the violation band), so the bound is now enforced on the
  return value instead of the threshold. That is why the shipped figure is
  97.69 % and not 95.77 %. **The listening pass cleared it and the cut is on
  `main`, shipped as Spotymod 2.6.0** (tag `v2.6.0`). Both named risks were
  checked by ear and neither was audible: the echo bloom at maximum feedback,
  where the new hard clamp caps the limit cycle marginally harder than `tanh`'s
  asymptote did, and master DRIVE at high settings, where the same curve error
  is scaled onto the summed master bus and grows with drive. One human listening
  session, not a measurement — the error arithmetic in the spec is what stands
  as the durable record of its size.
  Before it, the **mod-plane control-rate cut**
  (`docs/superpowers/plans/2026-07-19-mod-plane-control-rate.md`), worth
  **~19 points** against a predicted 17–19: the plane fell 253 254 → 56 667
  cycles (−77.6 %), landing at the top of that predicted range, not past it —
  only the avg (20.8) exceeded it, and the avg is not the gate. Before it, on the
  same branch, the **Part-glue control-rate cut**
  (`docs/superpowers/plans/2026-07-19-part-glue-control-rate.md`) was worth
  ~19.6 points — the glue fell 112 820 → 18 664 cycles per part, 83.5 %,
  against a predicted 70–85 % — alongside four **FX hygiene cuts** whose
  largest more than halved the reverb (`oliverb_solo_sram` 186 673 → 91 420
  cycles). What is left on the ranked list below is no longer needed to clear
  the gate; it should be held as margin rather than spent.
- **The drifted attribution is re-baselined and the flag is cleared — but the
  family predicts rank order better than magnitude.** `part_glue_flow` had
  halved a second time at `94468af` (19.86 % → 9.97 %) even though the
  Part-glue cut had already landed at `c7f6a73`, which looked like instability.
  At `87f3538` it reads 9.98 % — a 0.07 % move across an independent build,
  same checksum. Two consecutive runs agree, so that second halving was a
  one-time re-attribution when the 96-sample raster tick landed, not drift.
  Every row the fast-tanh cut should not have touched held (`grit_drive_solo`
  identical to the cycle, `synth_4_voices` within 1 cycle, the `micro_*`
  controls flat), and the checksum column confirms only FLUX and driven-limiter
  rows changed hash. The family can be trusted again — with one lesson from
  spending it: its two fast-tanh predictions were **both high** (8 → 5.8, 3 →
  1.5), because a ceiling books a whole call site's cost to the one call it
  contains. Treat the ranking as reliable and the absolute figures as upper
  bounds. Two further cautions: an `inst_worst_no*` difference carries a ~10 %
  composition-and-layout error band (in-context reverb moved 11 289 cycles with
  no reverb code change), and a solo-row saving is an upper bound on what the
  composed instrument returns (FLUX gave back 3.56 points in context against
  the 5.80 its solo rows predicted).
- Two caveats on the recent runs. `echo_short_sram` / `echo_short_sdram` are
  **not comparable** to `9be5df9` — the delay-time one-pole moved out of
  `EchoDelay` into `Flux`, so those rows no longer carry the per-sample
  slew (they are comparable `94468af` → `87f3538`, which is where the
  fast-tanh halving above is read). And the earlier figures below (the
  ablation closure, the mod-plane history) are stated against `9be5df9` and
  were not re-derived since.
- **The unaccounted gap is now attributed, and the go/no-go conclusion did
  not move.** Component rows summed to ~120 % of budget while
  `instrument_worst` measured ~159 % (avg) — a ~375k-cycle (39-point) gap
  with no named owner. Fourteen `abl` bench rows
  (`docs/superpowers/plans/2026-07-18-bench-ablation-family.md`) close it on
  paper: **Part glue** — `Part::process`'s per-sample lane-target/quantizer/
  ChordBuilder machinery, isolated for the first time — is the single
  largest owner at ≈112820 cycles/part (≈12 % of budget each, ≈23 % for
  both parts); the **driven master limiter** costs 27698 cycles (≈3 %)
  whenever `MASTER DRIVE` defeats its bit-exact bypass; running the
  **reverb** in-context costs 42076 cycles (≈4 %) more than its isolated
  cost — a real composition/cache-coupling tax that FLUX's own coupling
  term does *not* show (that one came back negative); and **CHOKE**, once
  actually measured instead of assumed, *reduces* worst-case cost by
  ≈94293 cycles (≈10 %) — it is not a worst-case axis. Inside FLUX,
  `std::tanh` in `EchoDelay` is now confirmed the dominant per-sample cost
  (≈60 % of FLUX's isolated per-part delta over the FX-none shell (fx_flux_sdram − fx_none)), ahead of its
  SDRAM memory tax (≈5 %) and its remaining bpf/interpolation/SetDelay
  machinery (≈35 %). Summing every named term (mod plane ×2, Part glue ×2,
  engine ×2, full PartFx ×2, in-context reverb, driven-limiter tax) against
  `instrument_worst` closes to within 7.8 % of budget (5.2 % of
  `instrument_worst`) — under the 10-point threshold, so the residual is not
  treated as a missing owner; it's attributed to the additive-stacking
  approximation used for "full PartFx" (no row yet measures GRIT+FLUX+COMP
  running together in one part) plus compounded row-to-row jitter. The 2×4
  verdict did not move *at the time* — at `9be5df9` `instrument_worst` still
  sat within jitter of every prior measurement — the closure's contribution
  was naming where the cost lives instead of leaving 39 points dark; it is
  the four cuts it enabled that eventually flipped the verdict, four commits
  later. Ranked cut list for the next spec
  (predicted savings, largest first, all as % of the 960k-cycle budget):
  Part glue to control rate — **SPENT 2026-07-19** (`c7f6a73`, spec
  `2026-07-19-part-glue-control-rate-design.md`): measured **19.6 %**, not the
  23 % ceiling, because 18 664 cycles/part are a mandatory per-sample
  remainder. The `SMOOTH=0` risk case largely dissolved — the engine had
  never seen those intermediate values, since it reads at its own 96-sample
  control tick; what remained was fire timing, answered with an event refresh
  rather than a finer raster; reverb composition-coupling investigation (≈4 % already paid,
  mechanism unexplained) plus a half-rate-reverb hypothesis (order ≈10 %) —
  **measured and shipped in the firmware 2026-10-30**: −21 k cycles per block
  (≈2 %) on Rev A, heard blind and accepted, behind `SHELL_REVERB_HALF`
  (`docs/hardware/cpu-hunt-measured.md` §5-§6); fast
  tanh in `EchoDelay` — **SPENT 2026-07-19** (`87f3538`, spec
  `2026-07-19-fast-tanh-design.md`): measured **5.8 %** against a ceiling of
  ≈8 %, the echo kernel itself more than halving (`echo_short_sram` 21 154 →
  8 752 cycles) but returning less once composed into the instrument; fast tanh
  in the master limiter's `shape()` — **SPENT 2026-07-19**, same commit:
  measured **1.5 %** against ≈3 %, half the prediction, because the ceiling had
  booked the whole driven-limiter tax to `tanh` when most of what remains is
  gain-riding arithmetic. Together **8.1 points** on the anchored max, which
  cleared the 100 % gate; and two hygiene
  one-liners already known from source — `PartFx` rev-send `std::sin` →
  `fast_sin` (measured ≈1 %, ceiling ≈2 %) and the double pitch
  quantization in `Part::process` (ceiling ≈2 %, likely much smaller, no
  dedicated bench row yet) — both change engine output and belong with a
  listening pass, not a silent merge. Full arithmetic and the complete
  ranked list:
  `docs/superpowers/plans/2026-07-18-bench-ablation-family.md`, `## Outcome
  (2026-07-19)`.
- The modulation plane was originally measured at about 33 % of the block
  budget against the design spec's 4–6 % estimate — wrong by roughly six
  times, and the single most actionable finding in the table. The cause,
  found by decomposing the plane into per-lane bench rows (plan+spec
  `docs/superpowers/specs/2026-07-18-mod-plane-optimization-design.md`):
  `waveforms.h`'s `wave_sine` called libm `std::sin` once per sample per
  lane, even though the audio path itself had used the cheap `fast_sin`
  polynomial since M2 — the modulation path had simply never been moved
  over. Switching it to `fast_sin` brought the plane down to about **26 %**
  of the block budget; still measured from AXI SRAM rather than the firmware's
  zero-wait DTCMRAM, so the figure stays conservative. The spec's own prediction (a fall to about 17 %)
  **fell short** — the sine really was the single biggest line item, but
  its estimated per-lane cost was too high, so the realized saving came in
  at about 40 % of what the spec predicted. A smaller residual cost
  (`fast_sin` itself running closer to ~50 cycles than the ~10–15 its own
  header claims on this call site) and the ten lanes' own per-sample
  machinery — independent of any waveform call — now account for most of
  what is left; see the spec's Outcome section for the full breakdown —
  DONE 2026-07-19 (texture lanes on the 96er raster, spec
  2026-07-19-mod-plane-control-rate-design.md) — **SPENT, measured at
  `94468af`: the plane fell to 5.90 % (avg) / 6.11 % (max) of the block
  budget, 253 254 → 56 667 cycles, a 77.6 % cut worth ~19 points on the
  anchored worst case (predicted 17–19).** Where the earlier `wave_sine`
  cut undershot its spec, this one overshot: moving the lanes off the
  per-sample path removed not just their waveform evaluation but the
  per-sample lane machinery that the previous Outcome had identified as the
  irreducible remainder. `super_mod_5lanes` fell 13.23 % → 2.86 % on the
  same run.
  The mod plane's output changed deliberately as part of this cut (`fast_sin`
  is not bit-identical to libm `sin`), so `renders/` byte-identity is no
  longer treated as a regression gate for it — re-cut references are the
  accepted price, per the spec's own decision.
- The grain-read proxy — the access pattern M5's granular engine will lean
  on — costs about 5.3× in SDRAM against the same reads in SRAM. That is
  the sampler's exposure, measured before the sampler exists. **Caveat**
  (carried from the texture-deck spec): this is a directional floor-risk
  number measured over a 64 KB window, not a constant to carry forward —
  and it is a lower bound twice over, because the RNG draw and division per
  grain are common to both the SRAM and SDRAM rows and dilute the ratio,
  and a 64 KB SDRAM window is partly cached.

Numbers, method and the full nine-candidate DaisySP table live in
`docs/bench/`; how to run the bench yourself is in `bench/README.md`.

### M5 — Sampler: the texture deck ✅
A granular cloud as a third engine behind `engine_iface` — not a second
melodic instrument, but the room the synth part plays in. Grain scheduler
(16 slots/part, chord-locked, MOTION as an order→chaos scatter macro) over a
ported `Buffer` record core; live IN L/R recording is the primary path, WAV
loading the second, and the cloud plays while recording. The voice row
(ATK DEC FILT RES SUB SOURCE) provides the original common surface. Panel cost:
the existing ENG pad plus one REC button per part.

Shipped in three passes — **M5a** engine + render host, **M5b** the VCV panel
(ENG/REC, WAV load/save, patch persistence, factory sample), **M5c** the
Morphagene-style surface (DENS, SCAN, NEW, LEN). Released in **2.8.0**. In
**2.13.0**, the visible SOURCE control became contextual — `TIMB` on Synth,
`FRAME` on WAVE, and `ORG` on Sampler — and independent per-part Detune A/B
arrived in the context menu.

The deck then received five completed follow-up milestones before hardware work:

- **M5d -- Slice-groove:** live `SliceMap` analysis while recording or loading; STEP triggers slices on the phrase clock, MOTION traverses the pool, and SIZE shapes the slice duration. Released in **2.9.0**.
- **M5e -- FEEL accents:** on sampler decks, COLOR becomes FEEL in STEP and derives accents from the recorded material; synth COLOR remains unchanged. Released in **2.9.0**.
- **M5f -- Cloud dispersion:** on sampler decks in FLOW, COLOR controls the existing per-grain detune/octave spread without adding a random draw or a new surface. Released in **2.10.0**.
- **M5g -- Playability pass:** entering STEP locks only the entering deck to the running transport; SCAN gets a usable linear lower range (maximum 4x), and MOD's source-position influence is quadratic. Released in **2.10.1**.
- **M5h -- Per-deck ROOM:** the former shared master reverb mix is replaced by one ROOM control per deck. Both decks still feed one shared Oliverb room. Released in **2.11.0**.

Spec: `docs/superpowers/specs/2026-07-18-sampler-texture-deck-design.md`
(supersedes the older Deck/Vox adapter spec, whose slice-player trigger model
predates the melody rework, the groove engine, CHOKE and the chord layer),
extended by `2026-07-21-sampler-morphagene-controls.md`.

Two things a later reader should not have to re-derive:

- **Grain count is capped** (`kSpawnHeadroom`, `engine/sampler/sampler_config.h`).
  MOTION jitters the spawn *interval* by ±75 % while grain *length* stays
  fixed, so short intervals stacked grains — the live count wandered 5..11
  where DENS asked for 8, and per-block cost is linear in it. The cap also
  bounds how far tape mode may stretch a grain; those are the same resource,
  and the value is an ear decision with its table at the constant.
- **The deck's worst case still exceeds the block budget** (107 % max against
  the synth's 94 %). The overrun is steady FX-chain load, not the cloud:
  dropping either FLUX or the reverb from that patch clears it. See
  `docs/bench/2026-07-22-8668367.md`.

### M5i — WAVE ✅

WAVE is the completed four-voice PPG-style wavetable part engine behind the
existing part-engine interface. Its `WaveEngine` core shares the SYNTH voice
semantics while its deterministic 16-frame, 7-mip int16 bank supplies the
digital-glassy scan. The renderer accepts `"wave"`; VCV ENG exposes
Synth → Sampler → Wave while retaining saved values 0 and 1.

The committed generated bank is 65,024 bytes (32,512 int16 samples), linked in
`.qspiflash_data` at `0x90040000`. Hardware run 1 measured `synth_2x4`
340347 / 346106 and `wave_2x4` 308497 / 312180 average/maximum cycles; run 2
measured 340342 / 346105 and 308503 / 311962. WAVE is no slower than SYNTH in
either run and its maximum is below the 960,000-cycle block budget. Both
accepted captures contain identical unique 68-row sets and checksums and
report the byte-verified QSPI payload digest `ac234ac7f7540ed5cd0e8b8496b84fca8084a3b2c05cc513aa4dad8ed811fc27`.

Scenario: `host/render/scenarios/wave_formant_sweep.json`
(`wave_formant_sweep.sha256`). Spec:
`docs/superpowers/specs/2026-07-18-wave-engine-design.md`. Hardware evidence:
`docs/bench/2026-07-25-8c5f2e1.md` and `docs/bench/2026-07-25-8c5f2e1.csv`.
Released in **2.13.0**.

### FORM/SONG phrase arranger ✅

Melodic STEP lanes own two persistent full-pattern snapshots. FORM generates A
with one of TWO MOTIFS, ONE + VAR, HIERARCHICAL, CALL / RESPONSE, or OSTINATO;
B is derived as a related turnaround. SONG selects only which stored snapshot
plays and therefore consumes no random draw.

| SONG | Sequence |
|------|----------|
| AAAB | `AAAB · AAAB · …` |
| ABAB | `ABAB · ABAB · …` |
| ABBB | `ABBB · ABBB · …` |
| BUILD | `AAAB · AABB · ABBB · AABB` |
| ROTATE | `AAAB · AABA · ABAA · BAAA` |
| MIRROR | deterministic Thue–Morse A/B selection |
| OFF | A plays and evolves continuously; B remains stored |

FORM, SONG, NEW, and effective STEPS changes apply only at melodic STEP phrase
boundaries. SONG-only changes preserve both snapshots; FORM, NEW, and effective
STEPS rebuild the pair and restart SONG. NEW also punches an active Sampler
immediately. FLOW pauses arrangement position and snapshot evolution.

The VCV PLAY row is `STEP · FORM · SONG · NEW`; TRIG was removed. The stable
PRINCIPLE numeric slots became FORM, stable TRIGGER numeric slots became SONG,
and NEW kept its IDs while moving outward. Old `principle` and beta `lastBasis`
JSON states migrate to FORM; SONG starts at AAAB. Generated notes and live phrase
position are not serialized.

Verification includes `host/render/scenarios/demo_song_aaab.json`,
`host/render/scenarios/demo_song_modes.json`, deterministic helper/lane/host
tests, the VCV panel guard, and the 2.13.1 release.

Approved split spec:
`docs/superpowers/specs/2026-07-25-spotykach-form-song-split-design.md`.

### M5j — BODY ✅

BODY is the completed resonator part engine behind the existing part-engine
interface. One continuous morph along a physical axis — harmonic partials
(Karplus string) → stretched (dispersion) → freely inharmonic (24-mode bank) —
with both structures live, so the mod lanes drive the material. A playable
exciter on RESO, and a sympathetic excitation bus fed by the part's own FLUX
echo, the other deck and the audio input, selected per deck in the VCV context
menu. `SynthEngineT` was lifted from the oscillator to the voice type; the
SYNTH and WAVE reference renders held byte-identical throughout.

**It ships at one voice per deck, not four.** The hardware gate (below) priced
a BODY voice at 1 395 cycles/sample against a four-voice SYNTH deck's 1 764, so
one BODY voice per deck is both what fits and cheaper than the part it
replaces. The spec's chord layer survives in altered form: `trigger_chord`
keeps the root and drops the rest, while COLOR still reads the chord's quality
and bends the mode bank's inharmonicity with it (`chord_character`), so the
chord controls move the material even though one note sounds.

**Measured on the Seed** (`docs/bench/2026-07-27-c3c0cdb-body.md`, profile
`body`, two runs agreeing):

| row | avg cyc | max cyc | % of block |
|---|---:|---:|---:|
| `body_2x4` | 295 078 | 295 724 | 30.7 % |
| `body_2x4_string` (MATL 0) | 295 220 | 296 402 | 30.8 % |
| `inst_body_worst` | 900 266 | 980 090 | 93.8 % / 102.1 % |
| *for comparison* `synth_2x4` | 338 694 | 343 751 | 35.3 % |

The spec predicted 280 000 – 311 000 cycles for `body_2x4`. The estimate held.
`SRAM_EXEC` finished at 187 168 B of 262 880 B (71.2 %); the string delay lines
are in SRAM, not SDRAM, as the cache analysis required.

`body_2x4_string` measures the same as `body_2x4` because both structures run
every sample regardless of MATL — it is not the ablation the plan expected, and
the component rows below are where the string/bank split actually lives.

**One regression the branch introduces, deferred by decision.** The Task 9 tape
tap runs per sample on every deck with FLUX or GRIT engaged, including decks
carrying no BODY. Measured by mutation on hardware it costs 51 607 cycles —
**5.4 % of the block** — and is what moves `instrument_worst` from 96.9 % to
101.9 % on its maximum, flipping that capture's generated verdict from "fits"
to "does not fit".

**Update: FLUX's BBD redesign is now done** (see "FLUX → BBD" below), and the
tap stays, on narrower grounds than "it will be benched fresh." The tap
itself — `PartFx::tape_tap()` / `Part::_fx.tape_tap()`
(`engine/fx/part_fx.cpp`), a single-sample read of `Flux`'s own echo output
into the sympathetic excitation bus — was never the mechanism the BBD
redesign removed; that was the cross-deck tap *bank* (`derive_offsets`,
`spky::TapBank`), deleted because a BBD has no read pointer to offset into.
This tap reads whatever `Flux::process` already leaves behind each sample,
which the BBD rewrite still produces, so it is architecturally unaffected by
the redesign. What is genuinely still open is the number: no hardware
measurement of `instrument_worst_bbd` exists yet (its row was added to the
`system` profile by `bench/workloads_system.cpp` in Task 11, but running it
needs a Daisy Seed and an ST-Link that were not available during this
work), so whether the tap's 51 607-cycle/5.4 % cost
against the *old* tape echo still holds against the BBD engine is unmeasured
either way. Gating the tap at control rate remains open, now pending that
fresh number rather than pending the redesign itself. Full measurement table
in the bench capture.

Supersedes STRING (`2026-07-18-string-engine-design.md`), which ruled out
modal/bell territory on a cost figure that measured `daisysp::Resonator`'s
per-sample coefficient math rather than modal synthesis itself.

Scenarios: `host/render/scenarios/body_strum.json`, `body_bow.json`,
`body_sympathetic.json` (no hash gates yet — the tuning pass is open). Spec:
`docs/superpowers/specs/2026-07-26-body-resonator-engine-design.md`.
Hardware evidence: `docs/bench/2026-07-27-c3c0cdb-body.md` and `.csv`.

<details>
<summary>How the hardware gate got here — the voice-count decision and two superseded runs</summary>

**Hardware gate: passed at `kVoices = 1`**
(`docs/bench/2026-07-26-1ec4429-body.md`, profile `body`, two runs agreeing).

| row | avg cyc / block | per sample |
|---|---:|---:|
| `body/mode_bank_24` (24 modes, coefficients moving) | 86 762 | 904 |
| `body/ks_string_pair` (two `daisysp::String`) | 187 251 | 1 950 |
| `body/ks_string_pair_port` (two `spky::KsString`) | 44 741 | **466** |

Per voice per sample, `(mode_bank_24 + ks_string_pair_port)/96 + 25`:
**1 395 cycles**. Against the ladder that is `kVoices = 1` — and one voice per
deck costs 2 790 cycles/sample, **27.9 % of the block**, inside the ~32 %
envelope every rung of that ladder was drawn around.

The comparison that settles it: a SYNTH deck at four voices (`synth_4_voices`)
costs 1 764 cycles/sample. A BODY deck at one voice costs 1 395. **BODY is
cheaper than the part it replaces**, so the instrument gets no more expensive
by carrying it.

At two voices per deck it does not fit: 5 580 against `synth_2x4`'s 3 535 would
push the worst case past 100 %. One voice per deck is the answer, which is the
trade the design already chose — spec §7 keeps 24 modes and spends polyphony
first.

With the string fixed, **the mode bank is now the expensive half** — 904 of the
1 395, 65 % of a voice. That is where any future voice count would have to come
from, and the mode count is a user decision, not a cost decision.

Open, and a design question rather than a measurement: the spec's control
mapping assumes polyphony it will not have. The chord layer and stab
humanisation need a ruling at one voice per deck before Phase 3 starts.


**First run: blocked** (`docs/bench/2026-07-26-0010b45-body.md`).

| row | avg cyc / block | per sample |
|---|---:|---:|
| `body/mode_bank_24` (24 modes, coefficients moving) | 86 761 | 904 |
| `body/mode_bank_24_static` (same bank, coefficients held) | 81 688 | 851 |
| `body/ks_string_pair` (two `daisysp::String`) | 196 556 | 2 047 |

Per voice per sample, by the plan's formula
`(mode_bank_24 + ks_string_pair)/96 + 25`: **2 976 cycles**. The ladder's
bottom rung is 810, so this is 3.7× past even `kVoices = 1`. One BODY voice
alone costs 30 % of the whole block budget; the two the design needs (one per
deck) cost 60 %, on top of an instrument already anchored at 97 %.

**Where the cost is, and it is not where the design assumed.** The modal bank
is fine: 24 modes cost 904 cycles/sample, and the control-rate coefficient
caching works exactly as intended — holding the parameters still saves only
53 of those, so `_recompute()` is ~6 % of the bank, not the per-sample tax
that made STRING rule modal territory out. The Karplus pair is the problem at
2 047 cycles/sample, **1 024 per string** — one `daisysp::String` costs 1.8×
an entire SYNTH voice (`synth_1_voice`, 558 cycles/sample: two MorphOsc, sub,
SVF and envelope). STRING's spec called Karplus-Strong "structurally cheaper"
than SYNTH. Measured, it is the opposite, and the modal half it rejected is
the affordable one.

**The nonlinearity was measured and acquitted**
(`docs/bench/2026-07-26-f58644f-body.md`). `body/ks_string_pair_nolin` runs the
same pair with `SetNonLinearity(0)` — no allpass stretch line, no dispersion
noise, no curved bridge — and costs 173 956 cycles against 196 794. The entire
nonlinearity is **119 cycles per string per sample, 11.6 %**. Per voice that is
2 741 instead of 2 976: still 3.4× past the ladder.

What remains is 906 cycles/sample for a Karplus-Strong stripped to a delay-line
read, a DC blocker and a one-pole — arithmetic worth tens of cycles. The rest is
`String::ProcessInternal` recomputing its parameter block **every sample, in
both nonlinearity branches**: two `powf`, one `atanf`, one filter
`SetFrequency`. Our own `abl/micro_powf` row prices `powf` at 198 cycles, so the
two `powf` alone account for ~400 of the 906.

This is the same defect as `daisysp::Resonator` — the one whose cost made the
STRING spec rule modal territory out. Both halves of BODY were priced on
libraries that recompute coefficients per sample; the modal half was already
fixed here (`engine/body/mode_bank.h`, control-rate `_recompute()`), and the
Karplus half was not — until `engine/body/ks_string.{h,cpp}`, which is what the
third run measures.

</details>

### FLUX → BBD ✅

FLUX's interpolating tape echo (M1.6) is replaced by a bucket-brigade delay
(BBD) model: the combined BBD-and-filters model of Holters & Parker
(DAFx-18), as ported from `jpcima/bbd-delay-experimental` (BSL-1.0; full
attribution and license text in `THIRD_PARTY.md`, credits in `CREDITS.md`).
The class, its name and its public interface are unchanged — `Flux`,
`SoftSwitch`, `engaged()`, the bit-exact off path, `set_rate`/`set_mix`/
`set_feedback`/`set_bpm`. What changed is what sits behind them. The one
idea the whole redesign turns on: **the clock rate *is* the delay time**,
not an index into a buffer via a read pointer.

Four consequences follow directly, each now checked by ear as well as by
computation:

- **Delay time is a clock rate, not a buffer offset.** There is no read
  pointer any more — see "what was deleted", below.
- **Changing the clock while repeats are ringing bends the pitch already
  stored in the line**, the same way an EHX Deluxe Memory Man's rate knob
  does to a repeat already in flight. **Confirmed by ear** (2026-07-27,
  played live in VCV Rack): pushing RATE mid-repeat audibly bends it.
- **Bandwidth follows the clock.** A fixed charge-transfer loss pole tracks
  the clock as a constant ratio (`f_-3dB ≈ f_clk/4`), so STAGES — which
  moves the clock at a fixed delay time — doubles as a five-octave
  brightness axis. **Confirmed by ear**: STAGES reads as a brightness
  control end to end.
- **Chorus is clock modulation.** `FXT_FLUX_TIME` no longer nudges a
  fractional read index; it multiplies the clock directly, so as a live
  modulation-lane target it produces the vibrato/chorus a real BBD gives
  when its clock wobbles. **Confirmed by ear** as a working live modulation
  lane.

**Two numbers were corrected on the way**, both recorded as errata in the
design spec (`docs/superpowers/specs/2026-07-27-flux-bbd-delay-design.md`):
the clock relation is `f_clk = N / (2 · t_d)`, not `2N / t_d` — the spec's
own recorded correction, catching a classic datasheet-inversion error that
would otherwise run the clock 4× too high; and the cell count a two-phase
BBD line needs is `stages / 2`, not `stages` — this plan's correction, since
even clock ticks write a cell and odd ticks read one, and that alternation
*is* the two-phase clock, so only half the stage count is ever a distinct
stored sample at once.

**Memory** dropped accordingly: `FxMem::echo` (`Flux::kMaxSamples`, the
floats-per-channel the host must inject) went from 262144 floats per channel
— **4.19 MB across all four lines** (2 decks × 2 channels × 262144 floats ×
4 B) — to 8192 floats per channel (`kMaxStages/2` with `kMaxStages` = 16384)
— **128 KB across all four lines** (2 decks × 2 channels × 8192 floats ×
4 B), the same basis on both sides of the comparison. `host/vcv/README.md`'s
memory itemisation reflects the new figure.

**CPU: half measured, and the half that decides is the missing one.** The
bench gate for this redesign is split across two files:
`bench/workloads_bbd.cpp` builds the isolated `bbd` family, while
`bench/workloads_system.cpp` adds the `instrument_worst_bbd` row to the
`system` profile (Task 11).

The isolated family **has** been measured on a Daisy Seed, 2026-07-28, two
runs at `3a6820c` and `6338f63` (`docs/bench/2026-07-28-*-bbd.{md,csv}`):

| workload | max cyc | max % of block |
|---|---:|---:|
| `bbd_ceiling` | 55 259 | 5.75 |
| `bbd_line_only` | 35 944 | 3.74 |
| `bbd_line_tap` | 34 566 | 3.60 |
| `bbd_line_tap_half` | 25 774 | 2.68 |
| `bbd_walk_sdram` | 3 306 | 0.34 |

The system-level row was measured on 2026-07-29 at `1f7671d`
(`docs/bench/2026-07-29-1f7671d-system.{md,csv}`), and **it does not fit.**
Both runs agree, and the anchored figure — measured inside a real audio
callback, which is the one that decides — agrees with the offline one:

| workload | avg % | max % | anchored max % |
|---|---:|---:|---:|
| `instrument_worst` | 117.0 | 120.6 | **120.9** |
| `instrument_worst_bbd` | 128.6 | 133.2 | — |

The bench writes its own verdict: *"the 2x4 architecture does not fit… the
design has to shed voices or FX."*

**Where the cost went, row by row against `518f639` (2026-07-26).** Every
row whose checksum is unchanged is the same computation on both dates, so
these are like-for-like:

| row | 07-26 max % | 07-29 max % | checksum |
|---|---:|---:|---|
| `mod_plane_2x_center` | 7.45 | 7.44 | same |
| `synth_2x4` | 35.86 | 35.77 | same |
| `wave_2x4` | 32.64 | 32.28 | same |
| `fx_none` | 2.55 | 2.56 | same |
| `fx_comp` | 3.26 | 3.29 | same |
| `oliverb_solo_sram` | 9.46 | 9.48 | same |
| `fx_grit` | 4.78 | **7.70** | same |
| `fx_flux_sdram` | 7.08 | **19.76** | changed |
| `instrument_worst` | 97.50 | **120.55** | changed |

The voices, the modulation plane and the reverb did not move. **The whole
increase is in FX.** `fx_flux_sdram` nearly tripled, which is the BBD
replacing the tape echo — a different algorithm, so the changed checksum is
expected, but 12.7 points is what it costs. `instrument_worst`'s own
checksum changed for the same reason: FLUX inside it is now a BBD, so the
97.5 % figure is the same *scenario* measured on a different *instrument*,
not a like-for-like regression.

**`fx_grit` is unexplained and should be treated as a lead.** It rose 61 %
— 45 913 → 73 200 avg cycles — with an **identical checksum**, and
`engine/fx/grit.{cpp,h}` has no commits in that range. FLUX is provably not
leaking into it: `setup_fx` disables it with `immediate = true`, and
`Flux::process` returns at `flux.cpp:280` when the soft switch is idle.
`fx_none`, the same shell with everything off, did not move. So this is
~2.9 points of the block that nothing in the source accounts for.

**Consequence for the build order.** The instrument is over budget *before*
ZAP (M5k) and PULL (M5l) add anything, and before M6's firmware shell adds
its own overhead. The optimization round therefore comes first, and its
target is the FX chain, not the voices.

To reproduce: the bench's `full` profile does not link, for a documented and
pre-existing reason unrelated to this work — an SRAM/SRAM_EXEC region
overflow (`bench/README.md:34`) — so run the narrow profile from `bench/`:

```
python run.py --profile system
```

If the QSPI guard rejects the receipt, the engine has changed since the bank
was last programmed and only the ELF binding is stale; re-run step 3 of the
`bench/README.md` sequence to rebind it.

**What was deleted, and why.** The tap bank (`engine/fx/taps.{h,cpp}`,
`spky::TapBank`, `spky::derive_offsets`) — the mechanism that fed each
deck's FX with two offsets read out of the OTHER deck's rhythm. It cost real
budget (~4.7 points of `instrument_worst`), but that is not why it went:
**a BBD has no read pointer**, so an offset-into-the-line mechanism
contradicts the model it would now sit inside, rather than merely being an
expense the model can no longer afford.

**Ear pass status** (2026-07-27, played live in VCV Rack — the owner's own
listening, not derivable from the render host or from any measurement):
three of the four design claims above are now heard, not merely computed —
RATE bending stored pitch, STAGES as a brightness axis, and
`FXT_FLUX_TIME` as a live modulation lane. DRIVE was reported inaudible at
any setting; that report was investigated and traced end to end,
`Fireflow.cpp` → `Instrument::set_drive` → `PartFx::set_drive` →
`Flux::set_drive`, and the leading evidence was a measured inverted-U in
DRIVE's effect on output delta (peaking near DRIVE ≈ 0.5, collapsing by
DRIVE = 1.0; see the design spec's errata item 5), together with the
makeup gain around the saturator holding small-signal loop gain at unity by
construction at every DRIVE setting. **That makeup-gain law was the bug**:
it shrank the saturator's ceiling by 30 dB across the knob (1.796 → 0.057),
measured as a 14 dB drop in the actual echo return between DRIVE 0 and
DRIVE 1. Fixed in two commits (`ce07532`, `3dea01a`; see the design spec's
errata item 7): the ceiling is now fixed at `kSatCeil`, and DRIVE's range
moved to 0..+12 dB so self-oscillation stays reachable at DRIVE 0. **DRIVE
is diagnosed, fixed and re-heard** — the owner accepted the corrected DRIVE on
2026-07-30. Nothing is owed to it: the 0..+12 dB range stands as chosen, and
`kDriveHiDb` is not to be raised as a "finish" to this work. It remains the
cheap lever if DRIVE is ever judged too tame, but that would be a new voicing
decision, not the completion of this one.

Spec: `docs/superpowers/specs/2026-07-27-flux-bbd-delay-design.md`. Plan:
`docs/superpowers/plans/2026-07-27-flux-bbd-delay.md`.

### FX cost curves ✅

The optimization round the FLUX → BBD entry above called for. Rather than
guessing at fixes, it priced four suspect controls across their travel (FLUX
clock, STAGES, voice count, reverb) and closed two open questions (the FLUX
wrapper's own cost; the unexplained `fx_grit` rise) on real hardware —
`docs/bench/2026-07-29-cd6dafd-sweep.md`, full reading in
`docs/superpowers/specs/2026-07-29-fx-cost-curves-design.md` §9.

**Dispositions.** FLUX's clock ladder: **reshape the range** — drop
`kClockMaxHz` 32 → 24 kHz, worth 1.76 points across both decks, and note it
also turns three indistinguishable top rungs on the rate control into four.
STAGES, voice count and the reverb controls: **leave it** — each costs in
proportion to what it gives (STAGES is flat at a fixed clock, refuting a
cache hypothesis; voices scale linearly, ~1.45 fixed + ~4.2/voice, no knee;
the room controls span 0.64 points across their whole travel).

**The wrapper, measured rather than inferred.** `Flux`'s own per-sample
bookkeeping — slews, snaps, a clamp, a division, and a `std::pow` in
`bbd_drive_gain` (reached every sample via an unconditional, un-dirty-checked
`set_feedback` call whenever GRIT or FLUX is engaged), all driven by controls
that only move at the 96-sample tick — costs **7.71 points per deck, 15.4
both**, 46 % of what FLUX costs above the bare FX shell. The `std::pow` is
the largest single identified component of that figure. It changes the sound
at no setting.

**`fx_grit`'s 2.9-point rise, answered.** Not GRIT itself (measured cheap in
isolation) and not an unresolved shell mystery: the same `std::pow` in
`bbd_drive_gain`, gated only on buffer validity with no dirty-check on
DRIVE — found by reading, and now corroborated by measurement (≈1.60/deck)
alongside 1.17 points of pure code-layout drift. This saving is already
counted inside the wrapper's 15.4 points above; it is not an addition to it.
Fix, for the next round: cache the gain in `set_drive`, multiply in
`apply_feedback`. `engine/` was off limits to this round, so nothing was
changed yet.

**The gate, and what it takes.** `instrument_worst_bbd` measured **132.79 %**,
32.8 points over the 100 % gate. Everything this round was authorised to
spend — the wrapper, the clock ceiling, STAGES, room — sums to **17.16**:
short by 15.64. The remaining 18.3 points is the BBD model itself (the two
`BbdEcho` lines per deck), reachable only through the two levers the design
spec's §3 had refused: stereo FLUX and `kFiltOrder`.

**Owner decision, 2026-07-29 — "Erst den Mantel, messen, dann auf mono."**
Seeing these numbers, the owner took back half of that refusal. Order, fixed:
(1) move the wrapper to control rate; (2) **re-measure**; (3) collapse FLUX
to a single mono `BbdEcho` per deck. `kFiltOrder` stays refused. This
supersedes §3 of the cost-curves spec for the stereo lever only — a later
reader must not treat that refusal as still standing in full.

Stacking the accepted plan (wrapper 15.4 + mono ≈9.2, the latter a half-share
of the measured two-line cost and not yet re-measured + clock ceiling 1.76)
reaches **≈26.4** against the 32.8-point gate — **≈106 %**, not under 100 %,
even if every step lands as estimated. Stated plainly, not softened: the
instrument does not fit yet, and this round did not claim otherwise. The
re-measurement step exists precisely because two estimates were already
compounded once, into the 34-point figure this round was sized against, and
that figure turned out wrong.

Spec: `docs/superpowers/specs/2026-07-29-fx-cost-curves-design.md` §9. Evidence:
`docs/bench/2026-07-29-cd6dafd-sweep.md`. Merged to `main` from
`perf/fx-cost-curves` on 2026-07-29; the branch changes no production code, so
it lands as evidence and documentation only.

### FLUX control-rate wrapper ✅ (step 1 of the accepted plan above)

The first of the three steps the owner fixed above: move `Flux`'s per-sample
wrapper bookkeeping — the `std::pow` in `bbd_drive_gain`, reached every sample
via an unguarded `set_feedback`/`set_time_mod` push — to control rate, via a
cached feedback-coefficient scale and two unchanged-value guards. No control-
tick restructuring, no musical change. Spec:
`docs/superpowers/specs/2026-07-29-flux-control-rate-design.md`. Branch:
`perf/flux-control-rate`. **The work is on `main`** — `9f587bf`, the branch's
last commit, is an ancestor of `main`, verified rather than assumed — but it was
fast-forwarded rather than merged, so there is no merge commit to cite in the
style of rounds 1–3 (`1e9ec05`, `57201ff`, `a93327e`), and the branch no longer
exists locally.

**Measured, not banked in advance.** Against §2's prediction of ~2.5
points/deck, ~5 total: the isolated one-deck row (`fx_flux_sdram`) saved 1.49
— over-predicted. The gate row (`instrument_worst_bbd`) saved **7.55
points**, 132.79% → **125.24%** — under-predicted by 51%. GRIT's own
companion rows (`sweep_grit_bare`, `sweep_grit_no_bbd_mem`) held byte-identical
while `fx_grit` — also byte-identical — dropped 1.37 points: GRIT alone was
paying for gated `Flux` work it never uses, confirming §7's *mechanism*.
§7's *number* was off by about a third, though: the gated-work residual
(`fx_grit − sweep_grit_no_bbd_mem`) was 1.60 before this round and is 0.55
after, not 0.00, so "confirmed exactly" overstates it. Full reading, including
the load-dependence pattern behind the isolated/gate-row gap — **measured**
across three rows, with only its icache/pipeline mechanism still a
hypothesis — in
`docs/superpowers/specs/2026-07-29-flux-control-rate-design.md` §13.

**What remains.** 25.24 points over the gate, down from 32.79. Next in the
owner's order: collapse FLUX to one mono `BbdEcho` per deck, estimated ~9.2
points in isolation — which on isolated arithmetic alone would still leave
the row over 100%, though §13.3 gives a specific reason (this round's own
isolated estimate undershot the gate-row saving by more than 2×) not to treat
that as settled until it is measured directly. `engine/fx/bbd.h`'s `1/sr_`
division in `BbdLine::SetClock`, worth an estimated ~0.6 points, stays
deliberately untouched — model territory, left for the mono round.

### FLUX mono collapse ✅ (step 3 of the accepted plan above)

Step three of the owner's fixed order: collapse FLUX's stereo `BbdEcho` pair
to one line per deck (mono input, 0.5·(l+r), fanned back to both channels).
This round changes the sound on purpose — the dry signal keeps its per-voice
pan, but the echo it feeds is now centred — and where DRIVE bites, since one
saturator/compander/feedback loop now sees the summed signal instead of two
seeing their own channel. No panning, widening, or DRIVE/compander re-tuning
was added; that was deliberately left to the owner — **and the owner decided on
2026-07-30 to keep it mono and to add none of them.** Branch: `perf/flux-mono`.
**The work is on `main`** — `bd346eb` (the collapse) and `1ba3f18` (the bench
comment fixes) are both ancestors of `main`, verified — but it was
fast-forwarded rather than merged, so there is no merge commit to cite and the
branch no longer exists locally.
Spec: `docs/superpowers/specs/2026-07-29-flux-mono-design.md`
§10. Evidence: `docs/bench/2026-07-29-4d1e929-sweep.md` (before) against
`docs/bench/2026-07-29-1ba3f18-sweep.md` (after).

**Measured saving.** The gate, `instrument_worst_bbd`, fell **125.24 % →
112.88 %**, a **12.36-point** cut — more than the naive 9.16-point expectation
(half of `sweep_flux_lines_2ch`'s 9.17, times two decks). Across both rounds
of this programme: **132.79 → 125.24 → 112.88**. **12.88 points remain
to reach 100 %.**

**The load-factor question, answered, and the answer is deflationary — and
where the operating point is held fixed, it is worse than "doesn't
generalise."** The wrapper round (above) found the same kind of change worth
1.49 points/deck in isolation, 2.16 on `instrument_worst`, 3.78 on
`instrument_worst_bbd` — a clean, monotonic climb it attributed to an
instruction-cache hypothesis. This round's equivalent triplet is 4.66 / 3.90 /
6.18 — **not monotonic**, the middle figure dips *below* the isolated row.
That dip is not noise: `fx_flux_sdram` and `instrument_worst` run FLUX at the
identical operating point (bpm 120, rate index 3, STAGES 8192, `FXT_FLUX_TIME`
neutral, DRIVE 0 — an 8192 Hz clock either way), and the per-line saving falls
16 % between them — the opposite sign of the wrapper round's load scaling. The
climb to 6.18 at the gate is explained instead by FLUX's own operating point,
not by load: this round's per-line saving climbs with RATE (0→11: 4.56 →
4.87 → 5.43 → 6.05 → 6.53 points) and STAGES (512→16384: 4.29 → 4.38 →
4.86 → 5.38), independent of anything else running, and `instrument_worst_bbd`
runs FLUX at its hottest reachable point (STAGES 16384, clock at the **32 kHz**
ceiling, `bbd_tuning::kClockMaxHz`) — the same clock as `sweep_flux_rate_11`,
the hottest isolated row at 6.53. An operating-point-only model therefore
predicts the gate should save **at least 6.53** per deck; it returned
**6.18** instead, a small deficit in the same direction as the fixed-point dip
above. **This weakens the wrapper round's icache hypothesis as a general
law**; it stays confined to that round's specific `std::pow` call site rather
than becoming a rule for the next removal. Full reading, including the
checksum evidence that confirms the comparison rows still measure what they
say (`sweep_flux_lines_2ch` returned a byte-identical checksum across both
captures, as Task 4's review predicted in advance), in the spec's §10.

**Two rows got measurably more expensive**, with no FLUX line running at all:
`fx_grit` +0.32 (5.16 → 5.48) and `sweep_grit_no_bbd_mem` +0.30 (4.61 → 4.91)
— about 6 % on a 5-point row. Two clean controls that never reach `Flux`'s
per-sample bookkeeping (`sweep_grit_bare`, `fx_none`) did not move; the two
that did are exactly the two whose `flux.o` code this branch recompiled,
while the code they actually execute (`Flux::process`'s prologue,
`set_feedback`, `set_time_mod`, `engaged()`) is textually unchanged — a
control set that strengthens the candidate explanation without proving it
(full table in the spec's §10.4). `sweep_grit_no_bbd_mem`'s checksum held
byte-identical while its cost moved, which is the signature of layout drift
rather than new work, consistent with this project's own prior note that a
cross-build layout shift once moved a 29K-cycle row by about 7 %. That is
offered as the candidate explanation, not a proven one.

**Listening: the reverb helps, but not enough to make the loss disappear.**
Side/mid ratio, before → after: dry 0.7394 → 0.1675 (22.7 % of before), verb
0.7671 → 0.3063 (39.9 % of before). The reverb roughly doubles what survives,
confirming §6's assumption that it recovers some width from the now-centred
echo — but even in the realistic (reverb-engaged) case, more than half the
width is gone. What remains is carried by the dry path's existing per-voice
pan, not by the echo, which is centred in both renders.

**What remains.** The owner's panning decision is open — whether the lost
width needs recovering, and in what form, decided by ear against the four
render files this round produced, not by this measurement. `engine/fx/bbd.h`'s
`1/sr_` division in `BbdLine::SetClock` is still unaddressed, worth an
estimated ~0.6 points, left deliberately as model territory. And the gate
itself: **12.88 points still separate `instrument_worst_bbd` from the 100 %
line.** `perf/flux-mono`'s content is on `main` (`bd346eb`, `1ba3f18`,
fast-forwarded, no merge commit). The owner accepted the mono collapse on
2026-07-30, and at the time that acceptance was written down as permanent:
"FLUX stays mono… a later round must not treat the collapse as provisional,
and must not 'restore' stereo FLUX as a fix." No panning or widening layer was
to be added on top, and no DRIVE or compander re-tuning was owed to the change.

**Superseded, 2026-07-30 — the collapse was a budget measure, not a
preference.** The owner's own framing on revisiting it: mono came out of
necessity. It was step (3) of a CPU programme (see the decision above it), and
the listening pass that accepted it was accepting a *fait accompli* under
budget pressure, not choosing a centred echo over a wide one. **The
"do not restore" instruction is therefore withdrawn.** What stands from the
paragraph above is the measurement (12.36 points for two lines, ≈6.18 each) and
the observation that the dry path's per-voice pan, not the echo, carries the
image on an FX-layer deck.

Two consequences, both from
`docs/superpowers/specs/2026-07-31-bbd-part-engine-design.md` (drafted as
`2026-07-30-…` before it moved here): a BBD **part engine** is stereo, because it *is* the signal path and has
no dry path to carry an image; and the tape echo that replaces FLUX returns
**stereo, as it was** (`EchoDelay _echo_l; _echo_r;` at `e004a3d^`), with mono
still a legitimate outcome — decided by ear on the finished tape echo rather
than inherited from a decision taken about a bucket-brigade.

### Instrument-level ablation ✅ (where the unmeasured budget actually goes)

Every optimisation round so far searched inside the blocks that have bench
rows, because adding those rows up reached only ~87 % of the gate and the
missing fifth had never been measured — only inferred by subtraction. This
round built the ladder that measures it: three new rows in a new `instr`
family (`bench/workloads_instr.cpp`) plus the existing gate, so the budget
partitions exhaustively **inside a single run**. No `engine/` file was
touched **by this round's own change** — the wider compared interval has one
comment-only edit in `bbd.h` (below), which cannot reach codegen. Branch:
`perf/instrument-ablation`, **merged as `1e9ec05`**. Spec:
`docs/superpowers/specs/2026-07-29-instrument-ablation-design.md` §8.
Evidence: `docs/bench/2026-07-29-930ec17-ablate.md` / `.csv`.

**The three differences** (`pct_max`, run 2; `avg_cyc` agrees in direction on
all three):

| difference | isolates | points |
|---|---|---:|
| `instr_part_2` − 2 × `instr_part_1` | contention *between* decks (± deck A/B asymmetry — see below) | **−0.54** |
| `instr_noverb` − `instr_part_2` | instrument glue | **+4.04** |
| `instrument_worst_bbd` − `instr_noverb` | reverb *in situ* | **+14.79** |

`2 × 46.24 − 0.54 + 4.04 + 14.79 = 110.77`, the gate exactly.

**The answer, and it is a null result the spec committed in advance to writing
plainly.** The gap is mostly neither of the two things the round offered.
**Contention between the decks is at most a few tenths of a point, in either
direction, sign unsupported.** Two decks together cost 0.54 points *less*
than two decks priced separately, but `instr_part_1` measures deck A alone
and there is no deck-B-alone row: the difference also carries `(cost B − cost
A)` between the two differently-seeded decks, which is enough on its own to
flip the sign. Even so, the cache/SDRAM-pressure hypothesis is **refuted for
the deck pair** at that bound. (The ladder does not test contention *inside*
a deck; see below.) Glue is only **4.04 points** in total, covering
`Center::update`, the CHOKE framing, MORPH, the dry taps, the cross-deck
rhythm exchange and the limiter together.
Of the 24.14 unaccounted points in this build, **15.47 (64 %) sit inside the
two decks** — 7.73 per deck; one bare `Part` configured as the gate configures
a deck costs 46.24 points against 38.51 for its own block rows — **5.17 (21 %)
is the reverb costing more in situ than `oliverb_solo_sram` prices it**, and
4.04 (17 %) is the glue. **There is no instrument-level cut to be found.**

**More than one mechanism owns that 15.47, and the next round should not
assume all of it is deletable.** About 30 % of it (~4.6 points) is FLUX being
*priced wrong* — STAGES 8192 / rate 3 in the block row while the gate runs
16384 with the clock on its ceiling — the same class as per-deck modulation
being priced at rate 0.5 and 0.6 (density 0.7 for both) against the gate's
0.8 / 1.0. The rest is `Part`-internal work no row prices *at all*
(`process_in`, the engine fade, voice-to-FX routing are the suspects, none of
them sized this round) — plus, unseparated by anything measured here,
**contention between the blocks inside one deck**: every block row was
measured in isolation, and running those
blocks together in one `Part` shares a D-cache and an SDRAM bus. That part of
the original hypothesis is still open.

**The finer round is not worth running.** Its whole subject — reverb
smoothers, MORPH, `derive_intervals` — divides 4.04 points three ways. Those
sub-point quantities *are* resolvable within a single run (the run-to-run
spread of this round's within-run differences was 0.10–0.32 points); they are
simply too small to repay a hardware round, since deleting the entire glue
bucket would still leave 6.73 of the 10.77 points outstanding, and
`process_in` is not in the glue at all.
The two bare decks are 92.48 points, **83.5 % of the gate**; only FLUX
(~13/deck) and the eight voices (35.80) are large enough to close a 10-point
gap. The one cheap follow-up worth having is a single row, not a ladder: the
reverb alone at the instrument's **SIZE 1.0 and TONE 0.5** (the isolated row
differs from the instrument on both), to split the 5.17 into operating point
versus smoothers-and-mixing.

**A finding beyond this round: code layout moves the gate by ~2 points.**
`instrument_worst_bbd` returned **110.78 / 110.77** here against **112.79 /
112.88** in `docs/bench/2026-07-29-1ba3f18-sweep.csv`, at the **identical
checksum `483e8e82`** — same computation, ~2 `pct_max` points cheaper, with no
change to any instruction-generating engine code (the sole `engine/` edit in
the interval is one comment line in `bbd.h`). The perturbation was a **profile
family swap**, not a one-file addition: the baseline image carried
`bench/workloads_sweep.cpp` (~900 lines, fifteen rows) and this one carries
`bench/workloads_instr.cpp` (three rows) instead. This is the effect the mono
round saw on `fx_grit` and could not prove; the unchanged checksum proves it.
Other rows moved too, at unchanged checksums: `instrument_init` +4.27 %,
`fx_grit` +2.24 %, `oliverb_solo_sram` +1.73 %, several others −1 to −1.8 %
(those are `avg_cyc` changes, not `pct_max` points). **Any cross-build claim
in this project smaller than ~2 points on the gate or ~2 % on a small row, at
a comparable build change, has measured its own layout** — a bound calibrated
across a family swap, so not a proven floor for the smallest possible edit,
but proof that the perturbation is real and unbounded by anything measured.
Differences taken *within* one run are not subject to it. It also restates the
target: the overshoot is **10.77 points, not the 12.88 the mono round
recorded**.

**What remains.** The **10.77-point gap** to 100 %, which must now be found
inside FLUX and the voices. The owner's **panning decision** from the mono
collapse is still open, decided by ear against that round's four renders. And
`engine/fx/bbd.h`'s `1/sr_` division in `BbdLine::SetClock` is still
unaddressed, worth an estimated ~0.6 points, still deliberately left as model
territory.

### Deck-interior ablation ✅ (the 7.73 per deck, split)

Branch `perf/deck-interior-ablation`. Spec
`docs/superpowers/specs/2026-07-29-deck-interior-design.md` §8, evidence
`docs/bench/2026-07-29-c4ae8db-ablate.{md,csv}`. Two rows added to the existing
`instr` family and `ablate` profile; no engine change.

The predecessor left **7.73 unpriced points per deck**. Two rows re-priced the
two block rows whose operating point provably differed from the gate's:
`deck_engine_hot` (one `SynthEngine` driven as `Part::process` drives it —
through a virtual `IPartEngine*`, in FLOW, cycle derived from a real
modulator's `master_hz()`, `process_in()` called) and `deck_mod_hot` (one
`SuperModulator` at RATE 0.8, no `Center`).

**Result: the two operating points this round re-priced were not the problem.**
All figures `pct_max`, run 2, computed entirely within one run. (The headline was
7.73 when the round was planned; 7.645 here is the layout drift below, not a
correction — `instr_part_1` 46.24 → 46.00, block sum 38.505 → 38.355.)

| | points |
|---|---:|
| voices: `deck_engine_hot` − `synth_2x4` / 2 | **+0.70** |
| modulation: `deck_mod_hot` − `mod_plane_2x_center` / 2 | **+0.10** |
| **remainder** | **+6.85** |
| per-deck excess | 7.645 |

89.6 % survives both corrections — but **it is not yet `Part` structure**, and
this round cannot call it that. Roughly **2.29 of those 6.85 points per deck are
FLUX's known operating-point error**, which the predecessor measured and this
round did not re-price: `fx_flux_sdram` runs STAGES 8192 / rate index 3 /
feedback 0.7 while a deck runs 16384 / top rate / 0.9, so the FX increments
subtracted above are too cheap and the remainder is correspondingly too large.
In-deck block contention, which the predecessor also left open, is still in there
too. About **4.5 points** are genuinely unattributed. The `Part`-level work that
*is* inside: the chord builder, the quantizer, `_control_tick`'s pushes, the
`_engine_fade` multiply, and `Part::process`'s own loop — **not**
`_adjust_surface`, which is a `SynthEngineT` member that `deck_engine_hot`
already pays, so the subtraction removes it.

The four differences established by reading (two virtual dispatches per sample,
FLOW vs STEP, a 14×-shorter derived cycle, `process_in` where the old row calls
none) are all inside the +0.70 as a **joint upper bound**; their own per-sample
share is **+0.29**, which is what `pct_avg` moves by. The extra ~0.41 shows up
only in `pct_max` because it is a per-block event this row pays and `synth_2x4`
does not — the ~14 `trigger_chord` fires, landing in whichever block sets
`max_cyc`. Read either way, none of the four was expensive. The remainder is
unaffected: `instr_part_1` fires once per cycle too, so the fire cost cancels.

**`synth_2x4`'s points are not underpriced — but the "cut a voice" arithmetic
needed a different correction than expected.** `synth_2x4` prices eight voices
at 4.479 each (35.83 in this build, 35.80 in the predecessor's) and
`deck_engine_hot` four at 4.65, so the rows were right. Neither average is the
right number for the decision: differencing
`synth_1_voice`/`_2_voices`/`_4_voices` (5.65 / 9.91 / 17.85) shows a
**non-linear** ladder — the second voice costs 4.26, the third and fourth 3.97
each. So the **marginal** voice is about **3.97**, and **1.7–2.0 points** per
engine are fixed overhead a cut does not reclaim. Cutting one voice per deck
saves ≈ **7.9 points** — not the 9.3 `deck_engine_hot`'s average implies, nor
the 8.96 `synth_2x4`'s does — i.e. **78 % of the gap**, cheap and structural,
but not sufficient alone.

**Two candidates closed by reading, not measuring.** The four engines a `Part`
holds cost memory and no CPU (`_engine` is one pointer; the fade multiply is
exactly 1.0 at hold). The two virtual dispatches per sample are structural —
the interface *is* the four-engine design — and, being per-sample costs, sit
inside the **+0.29** `pct_avg` share, net of the other three per-sample
differences. Separately: **DENSITY is inert in FLOW**, in both bench rows and in
the gate itself (`_density` → `_groove_k`, reached only from `_effective_gate()`,
which `_on_boundary()` calls only in STEP — none of the three sets it), and
`set_tempo_bpm` is inert in FREE mode. A knob the gate sets to 1.0 has no cost
implication at the gate's own operating point.

**The layout drift reproduced a third time.** All 18 rows shared with
`930ec17-ablate.csv` returned identical checksums, and all 18 of the
predecessor's rows are present here (this run has 20), so the shared set was not
chosen after the fact. Costs moved anyway: the gate 110.77 → **110.10**,
`fx_grit` 5.61 → 5.43, `oliverb_solo_sram` 9.62 → 9.66. `fx_grit` is the row the
mono round first suspected and could not prove; it has now moved in three
consecutive runs at an unchanged checksum. **The ±2-point bound is loosened, not
confirmed:** its gate half holds (0.67 of ±2), but its small-row half does not —
`fx_grit` moved −**2.84 %** of `avg_cyc` (53474 → 51957), past the ±2 % the
predecessor calibrated across a *family swap*, and across a much smaller build
change. Every other row moved ≤1.29 %. The target is now **10.10 points**.

**Unlike the predecessor, a finer round now has a subject.** The remainder is
6.85 points on deck A and 6.95 on the incremental deck B, ≈**13.8 across the
two** — larger than the gap. Last round's argument against splitting rested on
the glue being 4.04 points, too small to repay a round; that does not apply here.
Three cheap rows, in order: (1) **FLUX at the deck's real operating point** —
first, because the remainder cannot be named until those ~2.29 points per deck
are re-attributed; it is a bench-row change, not an engine change, and
re-attributing them does not by itself save them (whether STAGES 16384 and the
top flux rate are settings the instrument needs is the owner's call). (2) **The
marginal voice at the gate's operating point**, so the 7.9-point estimate stops
being a difference of rows measured at the old one. (3) **A `Part` with its chord
surface held at one note** — the chord/quantizer path; nothing in this round
ranks the remainder's constituents, so it is not "the largest", just one of three
exclusions documented as a consequence rather than measured. The second changes a
decision — if the marginal voice is nearer 4.65 than 3.97, cutting one closes
**92 %** of the gap rather than 78 %, and "four voices or three" becomes the
cheapest route to 100 % this project has.

### Remainder split ✅ (the 6.85 per deck, named)

Branch `perf/remainder-split`. Spec
`docs/superpowers/specs/2026-07-30-remainder-split-design.md` §9, evidence
`docs/bench/2026-07-30-ccd5f12-ablate.{md,csv}`. Three rows added to the existing
`instr` family and `ablate` profile; no engine change.

The predecessor left a **6.85-point residue per deck** it could not name, with
FLUX's ~2.29-point operating-point error and in-deck contention both still
inside it. Three rows separate them: `fx_flux_hot` (FLUX at the deck's own
operating point on all **four** axes, DRIVE included), `tone_solo` (the shell's
engine, reached through a virtual `IPartEngine*` exactly as `Part::process`
reaches it) and `deck_shell` (a whole `Part` at the gate's operating point
running that engine, with every FX block off at `fx_none`'s exact operating
point).

**Result: the residue is `Part`-level code, not contention.** All figures
`pct_max`, run 2, computed entirely within one run. The gate reads **110.51**
here, so the target is **10.51 points**, not the predecessor's 10.10.

| per deck | `pct_max` | `pct_avg` |
|---|---:|---:|
| voices — `deck_engine_hot` | 18.57 | 17.93 |
| modulation — `deck_mod_hot` | 3.76 | 3.50 |
| FX, FLUX now faithful | 18.48 | 18.35 |
| **`Part`-level code** | **4.00** | **2.65** |
| `instr_part_1` | 45.65 | 43.54 |
| **contention + anything still unnamed** | **0.84** | **1.11** |

`Part`-level code is **2.65–4.00 per deck** — 2.65 (`pct_avg`) is the
steady-state figure and 4.00 what a `Part` costs in its worst block, because
`deck_shell` spreads 15.4 % against `tone_solo`'s 3.0 % and a 15 % spread is a
**rare-event** signature rather than a once-per-block cost (`trigger_manual()`
once per 250 blocks, the gate's lane fire once per ~72 blocks). Doubled that is
**5.3–8.0 across the instrument** — and the doubling **assumes deck B's shell
matches deck A's, which this round did not measure** (`instr_part_2 −
instr_part_1` is 46.18 against 45.65, so the second deck is about half a point
dearer). **Compared like with like, the compromise-free bucket is about three
quarters of the overrun:** 8.00 against the `pct_max` gap of 10.51 (**76 %**),
or 5.30 against the `pct_avg` gap of 6.50 (**82 %**, the gate reading 106.50 in
both runs). Quoting the `pct_avg` bucket against the `pct_max` gap mixes metrics
and understates the finding.

**Contention is bounded, small, and now the *smallest* named term.** 0.84 as
measured — **1.1–1.3** once §6.11's known negative bias is allowed for, since
the FX line charges `PartFx`'s shared outer-branch work twice where a real deck
pays it once — and it is an **upper bound**, because `deck_shell` runs the
`Part` almost uncontended (§6.1) so every contention effect lands in this term.
Three rounds have now failed to find contention anywhere: nil between decks, nil
at deck granularity, about a point inside a deck. It is small enough to stop
spending rounds on, but **it is not noise** — the run-to-run spread of the same
quantity is **0.10**, an eighth of it.

**FLUX's operating point costs +1.30 per deck.** `fx_flux_hot` −
`fx_flux_sdram` = **+1.30** (`pct_max`; +1.34 `pct_avg`), four axes moved
together on one build, against round 1's **+2.29** from two axes swept
separately on a different build. So the residue was smaller than round 2
reported — but **which of the two figures is "wrong" is not separable here.**
The added DRIVE axis moves the BBD saturator's threshold in the direction that
takes `fast_tanh`'s cheap early-return path *more* often, so a four-axis figure
landing below a two-axis estimate is what that mechanism predicts with no
round-1 error at all, and no row anywhere prices DRIVE alone. What is settled is
the within-run number to use: **+1.30**. Round 2's own formula re-evaluated in
this build gives **6.14**, and `1.30 + 4.00 + 0.84 = 6.14` exactly — the
predecessor's residue is fully split, and the 6.85 → 6.14 balance is layout
drift, not a correction.

**§4.1's arithmetic was wrong, and the registered sharpest test did not catch
it.** `Part::process` runs `_mod.process()` every sample
(`engine/parts/part.cpp:378`), so `deck_shell` contains the modulation plane;
the registered formula subtracted `deck_mod_hot` only from the residue and so
charged it **twice**. That one defect inflated `Part`-level code to 7.76 and
drove the residue to −2.92, falsifying two of six pre-registered predictions on
its own — while every row *as measured* returned exactly what it was built to
return. §5 nominated the *sign* of `Part`-level code as the test that would
catch a broken ladder; the ladder was broken and the sign test passed
comfortably. What caught it was the residue crossing its −1.0 sanity bound.
**A future round should register the residue's sign, not a component's.**

**The layout drift reproduced a fourth time, and did not shrink.** All **20**
rows shared with `c4ae8db-ablate.csv` returned identical checksums, in both runs
of this build and against the previous one; the two runs differ in cycles on 15
rows and in checksum on none. Costs moved anyway: the gate 110.10 → **110.51**,
`instr_part_1` 46.00 → 45.65, and the largest `pct_max` movement of any shared
row is **`instr_noverb` at +0.86**, twice the gate's. Two rows again exceed ±2 %
of `avg_cyc` at unchanged checksums — `fx_flux_sdram` **+2.65 %**,
`mod_plane_2x_center` −2.56 % — so round 2's loosened ±2 %-on-a-small-row bound
is not tightened here either. Which is why every figure above comes from one run
and none from a subtraction across builds.

**Next is a fix round on `Part`-level code — the first non-diagnostic round in
this sequence.** 5.3–8.0 points across the instrument, no sonic cost, and now
named rather than inferred. It starts inside **`Part::_control_tick`**
(`engine/parts/part.cpp:180-374`): the chord build, the quantizer, the five
`target_raw` evaluations, the target pushes, the FX target-cache fill and the
excitation bus are the once-per-tick `Part`-level work `deck_shell` actually
measured, and the rare-event shape of the spread points additionally at the
chord build, which runs on every note. **`Flux::set_rhythm` is *not* in this
bucket:** it is **instrument-level, not `Part`-level**, called only from
`Instrument::process`'s control tick (`engine/instrument.cpp:96-97`) and never
from `Part::_control_tick`, and `deck_shell` instantiates a bare `Part` with no
`Instrument` — so it contributes exactly **zero** to the 2.65–4.00 measured
here. It remains a real candidate (it runs `update_thin_pattern()` and
`derive_intervals()` unguarded twice per tick, including at LINK 0 where nothing
changed), but any saving there comes out of round 1's separately measured
**4.04-point glue** bucket, not out of this round's `Part` bucket. One further
row would repair the FX ladder — GRIT *and* FLUX both engaged, so `FXtotal` can
be formed with one copy of the shared branch instead of two. **The voice cut
remains the fallback at ≈7.9 points**, and it is now clearly the *second*
option, not the first, because `Part`-level code is of comparable size and costs
nothing to hear.

Not a guaranteed close, and none of these points is free to take: a `Part`'s
per-sample loop and control tick can be tightened, not deleted. But for the
first time in three rounds the largest named quantity is code rather than a
residue.

### Per-sample call boundary ✅ (the first round that changed `engine/`)

Branch `perf/part-per-sample`. Spec
`docs/superpowers/specs/2026-07-30-part-per-sample-design.md` §9, evidence
`docs/bench/2026-07-30-7272b27-ablate.{md,csv}` (a same-session baseline, round
3's source rebuilt) against `-dc17cdc-`, `-86cf817-` and `-cd639ec-`, two runs
each. **The first round in this sequence that touched `engine/`**, and therefore
the first that could have changed the sound.

**The gate fell 106.50 → 104.91 `pct_avg` (110.76 → 108.69 `pct_max`), so the
overrun is 4.91 / 8.69.** That baseline is this round's own same-session rebuild
of round 3's source; round 3's line above reads the same source at 110.51
`pct_max`, and the 0.25 gap between them is itself the drift this round went on
to measure (spec §9.12). Round 3 named `Part`-level code as 2.65–4.00 points per
deck; this round took **about a quarter to a third of it** by making `Part`'s
per-sample body inlinable at every call site, so the nine-register `stmdb`/`ldmia`
pair and the `vpush {d8-d9}` that `Part::process` paid 96 times per block are now
paid once per block. Three smaller items followed in one build. **Item 2** was
predicted below this bench's resolution and duly produced no measurement.
**Item 3** was reverted because its stated premise — "two wasted `vmul`" — turned
out on the disassembly to be a trade rather than a removal, leaving it with no
demonstrable justification either way. **Item 1** — reordering `Part`'s members —
is different in kind: the spec's §5.2 registered **no prediction** for it, saying
it "could be worth nothing or could be worth more than item 4", and this round
measured it in one build together with items 2 and 3, so it has **no measured
value here** either way. It is not a "below resolution" item; it is an unweighed
one.

**Quote the saving as 1.6 ± 0.5, not 1.59.** The three builds that all contain
the change read the gate at 104.40, 105.36 and 104.91.

**But the mechanism does not explain the size, and the round says so.** §3.2's
ISA argument predicted **0.40–0.70** across the instrument for removing the two
per-sample prologue/epilogue pairs. The gate moved **1.59** and the four
`Instrument` rows **1.38–2.71** — **two to four times what the ISA allows**. The
static half of the model held: `Part::process` has no symbol in the final ELF and
the save/restore is verifiably gone. The quantitative half was **falsified**, in
the favourable direction, and **the majority of the saving therefore has no
identified cause** (spec §9.11). One candidate exists — that inlining the body
into the caller's loop lets the compiler keep values in registers across the 96
samples — and it is **unverified**; the attempt to read it out of the disassembly
was abandoned without a clean loop boundary. Nothing here should be read as "the
nine-register pair was worth 1.6 points".

**Bit-exact, and measured as such — twice, on two independent instruments.** All
23 bench rows returned identical checksums in every run of all four builds, and
identical to round 3's `ccd5f12`. Independently, the repo's two byte-identity
render gates were run on `main` (`a93327e`) and on the branch (`0eed246`) for the
first time: **both commits render byte-identical WAVs**, at the default build
type and again at `-O3`, through `host/render` on clang/x86-64 **without
`-ffast-math`** — the one mechanism a reviewer identified as a plausible way the
change could have altered output. `wave_formant_sweep` passes on the branch.
(`ctrl_identity`'s stored constant is optimisation-level dependent: it matches
the documented `cmake -S . -B build` configuration and fails at `-O3` **on `main`
too**. That is a pre-existing gate defect worth its own fix, not a finding about
this branch.)

> **Correction, 2026-08-04 — the sense of that parenthetical is now inverted.**
> On today's `main` the stored constants match a **Release** build and fail under
> Debug, which is what a bare `cmake -S . -B build` gives you. Measured on one
> unchanged tree in two independently configured build directories: Debug →
> `spky_tests` and `ctrl_identity` both report `SYNTH reference moved`; Release →
> all four tests pass. The references were evidently regenerated from an optimised
> build at some point after the round above was written. The build commands in
> `README.md`, this document and `host/vcv/README.md` now pass
> `-DCMAKE_BUILD_TYPE=Release` explicitly. The underlying gate defect is unchanged
> and still unfixed: these are byte-identity checks on floating-point renders, so
> they remain tied to one optimisation level.

**Exactly one row failed to move, and no mechanism explains which one.** The four
`Instrument`-based rows moved −1.38 to −2.71 `pct_avg`; the two bare-`Part` rows
`instr_part_1` and `instr_part_2` moved −1.16 and −1.25; and **`deck_shell`, the
row round 3 built to isolate one `Part`, moved +0.20** — inside the control
group's own drift, so neither a saving nor a regression, but a row that did not
move. An earlier reading of this round grouped the rows by whether they run their
`Part` inside `Instrument::process` and concluded that only those improved; **the
final build refutes that** — `instr_part_1` and `instr_part_2` are direct-call
rows and both cleared a point — and the grouping cannot in any case distinguish
`instr_part_1` (one `Part`, bench loop, −1.16) from `deck_shell` (one `Part`,
bench loop, +0.20). What survives is the narrower lesson, and it is the useful
one: **a row that isolates a component does not necessarily reproduce how that
component is called**, and for a change *at* the call boundary that is the
property that matters. The round's sharpest pre-registered row-level prediction
was placed on the row that could not see the change.

**The same error is one level up, and it bounds what this saving is worth
today.** `Instrument::process` owns the 96-sample loop
(`engine/instrument.cpp:76`), and **both hosts that exist call it with `n = 1`** —
`host/render/main.cpp:102` and `host/vcv/src/Fireflow.cpp:637`. At `n = 1` the
loop runs once per call, so `Instrument::process`'s *own* nine-register prologue
and `vpush {d8-d13}` are paid per sample; only the bench passes 96. What still
holds there is the removal of the two `Part::process` prologue/epilogue pairs per
sample — §3.2's 0.40–0.70. What does not hold is any part of the saving that came
from state staying in registers across the block, which is precisely the
unverified candidate for the unexplained majority above. **So the bench measured
a saving the two current callers would only partly see. No figure is claimed for
how much** — it is not measured.

**The product, however, is already the right shape, and this was checked after
the section above was written.** `app.cpp:117` sets `block_size = 96` — the
bench's block exactly — and `AppImpl::ProcessAudio` (`app.cpp:183-199`) passes
`size` straight to `_core.process`. The Daisy audio callback is block-based at 96
by construction, so when M6 wires it to `Instrument::process` the full saving
applies with nothing buffered and no latency cost. **On block size the bench is a
faithful model of the firmware, not an optimistic one.** The `n = 1` finding
bounds the two *development* hosts: VCV cannot do better in principle, since Rack
calls a module once per sample and a block would cost up to 96 samples of latency
on audio and CV alike; `host/render` could batch but applies scenario events at
exact sample indices, so batching would move event timing and change the render
that `ctrl_identity` hashes. Neither is worth changing for CPU.

**This bench cannot demonstrate a change smaller than about 0.5 points on the
gate.** Run-to-run spread inside one build is ≤ 0.04 on `pct_avg` and the gate
reads identically in both runs of all four builds — but every comparison the round
can make is cross-build, and cross-build layout drift moved `fx_grit`, a row
containing no `Part`, by 0.47–0.49, while a **−368-byte** `.text` change moved the
four `Instrument` rows over a 2.11-point spread. That bounds what any future
bit-exact round can *show*, whatever it actually saves, and it is this round's
most useful output for whoever plans the next one.

**Recommendation: no further bit-exact `Part` round until that floor is lowered.**
The residue is real — roughly 1.9–3.0 points per deck, still 68–75 % of what is
left of the overrun, and still free of sonic cost. The structural lever is spent:
`Part::process` no longer exists as an out-of-line symbol, so it cannot be pulled
again. **But the recommendation rests on the floor, not on the model.** It would
be tempting to say "the one lever whose size the ISA could predict has now been
pulled, so nothing predictable remains" — and this round is not entitled to that,
because the ISA's prediction was falsified by 2–4× and most of what was actually
recovered is unexplained. An unidentified cause of that size is not evidence that
no further lever exists; it is evidence that reading the code did not find the one
that mattered. What is solid is the instrument limit: a round 5 of micro-items
inside `Part` would spend hardware sessions on changes it could not weigh,
whatever they saved. The two candidates large enough for this
bench as it stands are both listening decisions rather than checksum ones: the
spec's Stage 2 block entry point, which is *not* bit-exact because
`Instrument::process` interleaves the decks per sample and CHOKE reads the
priority deck each sample, and the voice cut at ≈7.9 points. Lowering the bench's
floor — a same-build A/B, or any way to hold layout fixed across a change — may be
worth more than either. The `n = 1` finding says what to check first, not what to
change: the bench's call shape and the shipped call shape have to be compared
before the numbers mean anything. Done here, that comparison came out in the
bench's favour — 96 on both sides — but it was checked after the fact rather than
before, which is the habit worth keeping.

**Merge status: merged as `bc0ff78`** (`--no-ff`, matching rounds 1–3). Rounds
1–3 landed as evidence and documentation only; this is the first round in the
sequence that changes `engine/`, so it went through a two-reviewer pass — one on
the `engine/` diff with bit-exactness as its first question, one auditing every
figure against the CSVs — and a fix round before merging. Neither reviewer found
a behavioural defect. The audit found seven prose defects, which is the same
distribution rounds 2 and 3 produced.

### DTCM instrument placement ✅ (same-binary A/B)

Branch `codex/perf-tcm-ladder`. Spec
`docs/superpowers/specs/2026-07-30-dtcm-instrument-ab-design.md`, evidence
`docs/bench/2026-07-30-8702bc8-system.{md,csv}`.

This round removes cross-build layout drift from the comparison. The AXI row
and DTCM row live in one firmware image, call the same `proc_inst`, share the
same AXI-resident counter and output arrays, and differ only in the address of
the live `Instrument`. A fail-closed host check rejects unequal A/B checksums.
The linked DTCM object is 49,792 bytes at `0x200005b0`; total DTCM use is 51,248
of 131,072 bytes (39.10 %).

| run | AXI avg | DTCM avg | saving | AXI max | DTCM max | saving |
|---:|---:|---:|---:|---:|---:|---:|
| 1 | 105.28 | 104.64 | **0.64** | 109.49 | 108.77 | **0.72** |
| 2 | 105.28 | 104.64 | **0.64** | 109.49 | 108.75 | **0.74** |

Both runs return checksum `483e8e82` for both rows. The saving clears the
pre-registered 0.50-point threshold in both metrics and both runs; direction
and spread checks pass. **Keep the DTCM placement for the firmware shell.**
It does not close the budget, so the next round is the ordered ITCM A/B. No
voice count, DSP setting, or audio buffer residency changed.

### ITCM audio hotset ✅ (paired AXI/ITCM builds)

Branch `codex/perf-tcm-ladder`. Spec
`docs/superpowers/specs/2026-07-30-itcm-audio-hotset-design.md`, evidence
`docs/bench/2026-07-30-d570e47-system-{axi,itcm-hot}.{md,csv}`.

The ten-object audio hotset links 41,984 bytes of executable code at
`0x00000100`; the reserved null prefix makes its total ITCM address footprint
42,240 of 65,536 bytes (64.45 %). The `Instrument` state remains in DTCM.
Layout identity is carried on the wire and in evidence, so an AXI image cannot
be accepted as an ITCM run.

| run | AXI avg | ITCM avg | paired saving | AXI max | ITCM max | paired saving |
|---:|---:|---:|---:|---:|---:|---:|
| 1 | 104.66 | 98.65 | **6.01** | 108.80 | 102.64 | **6.16** |
| 2 | 104.67 | 98.65 | **6.02** | 108.85 | 102.71 | **6.14** |

All gate captures return checksum `483e8e82`. Across the stricter comparison
of every ITCM run against both AXI runs, the minimum saving is **6.01 average /
6.09 maximum**, far above the pre-registered 1.00-point threshold. **Retain the
ITCM hotset for later firmware-shell integration.** The current production
shell has no ITCM loader, so it cannot claim this placement yet. The real
benchmark callback agrees: 98.81–98.82 % average and 102.78–102.79 % maximum.

The first hardware probe had placed the first weak function at
`0x00000000`. It kept executing but collapsed the instrument audio sum to
zero; the BBD checksum became `50306fb5`, the fold of the constant eight
active voices. That apparent eight-point saving was rejected. Reserving
`0x00000000..0x000000ff` restored every AXI checksum in two diagnostic runs
and in both accepted ITCM runs. The retained, sound-preserving result is the
six-point figure above. Since the maximum remains above 100 %, the next
ordered round at that point was `-O3`/LTO; half-rate reverb remained behind it.

### BODY playability ✅ (extends M5j)

BODY shipped in 2.14.0 measured and in budget, but the first extended session
with it (2026-07-28, the owner playing FLOW in VCV Rack) found it hard to get a
usable sound out of. Three separate causes, all found from that one report, all
fixed and released in 2.15.0.

**The bow droned at 200 Hz.** In FLOW the click zone re-fires its impulse
continuously, and the re-arm ran on a fixed 5 ms timer — which is exactly
200 Hz at 48 kHz, whatever note was played. An FFT of the owner's recording
showed an exact harmonic series on 200.000 Hz with the played note absent from
it. The re-arm now runs at the fundamental (`engine/body/exciter.h`), which is
also the physically right answer: every impulse then arrives in phase with the
wave already circulating in the string, which is what a bow does. One coupling
is documented at the fix: the filter is not reset between re-arms, so a shorter
period raises per-impulse amplitude as well as rate. Measured flat at 0.230 for
periods down to ~60 samples; the 110–880 Hz pitch contract is 436–55 samples, so
the whole range sits in the flat part and tracking f0 does not tilt excitation
level across the keyboard. Anyone widening that contract upward leaves the flat
region and should re-measure.

**A driven resonator has no natural level.** A struck resonator decays; a
continuously driven one accumulates until dissipation balances input, and that
ratio is the structure's own gain — which for BODY spans three orders of
magnitude across MATL and DECAY. Measured: one FLOW voice peaked at 629, 56 dB
over full scale, against SYNTH which stays inside ±3 dB. This was on `main`,
predated the bow fix, and affected every RESO zone. `VoiceT` does not have the
problem because FLOW there sustains an envelope over an oscillator.

The first attempt was a feed-forward compensation from a closed-form sustain
gain, and it failed: the implementer measured 20–34 dB of error and correctly
refused to widen the tolerance. Root cause — `KsString::process` already
contains `fclamp(s, ±20)`, so the real loop is bounded long before the damping
filter approaches lossless, and no closed form that ignores that clamp can
predict it. The spec records this and three failed measurement designs in its
§8 errata; the plan carries a SUPERSEDED banner.

What shipped instead follows M5a's own rule — *where opening a path lets a value
diverge, add the bounding nonlinearity the instrument already has rather than
re-imposing a ceiling*: a `tanh` ceiling on the FLOW sum in
`BodyVoice::process`, `kFlowSatCeil = 0.4`. Worst-case peak 629 → 0.283. STEP is
untouched — the ceiling sits behind the `_sustaining` branch, so a struck note
takes the same path it always did. A side effect worth knowing: the `cross-deck excitation` test, red since the bow fix, went
green again.

**FILTER died before its fade began.** Below FILT ≈ −0.4 BODY went almost
silent. The cause is that BODY's loudness-versus-brightness curve is a straight
line spanning only 10.8 dB, against SYNTH's 27.9 — so the *shared* left-hand
fade, sized for an engine already ~28 dB down by the time it engages, had to
erase everything in 0.2 of knob travel. Fixed with a 17 dB cubic loudness tilt
in `set_cutoff_hz`, applied after the energy follower so a dark voice is not
stolen early. Left half went from −1.5 / −2.9 / −4.4 / −5.7 dB to
−3.5 / −8.0 / −13.6 / −20.6 dB. Confirmed by ear.

**Two things measured and deliberately left open.**

- **FLOW-to-STEP spread is 34 dB**, not the 8–12 dB the owner asked for. The
  ceiling cannot close it — 0.4 and 0.2 give the same spread — because the
  residual sits at the *low* end, and that end is not yet understood. Worth
  understanding before anything is designed for it.
- **A struck note reaches 1.088**, i.e. over full scale, at some settings. This
  is pre-existing, not introduced here, and it affects STEP. `test_body_engine.cpp`
  records the finding in a comment next to the FLOW peak test.

Spec: `docs/superpowers/specs/2026-07-28-body-sustain-gain-design.md` (§1–§4
abandoned, see its §8). Plan:
`docs/superpowers/plans/2026-07-28-body-sustain-gain.md` (superseded, do not
execute).

2.15.1 is a separate, non-engine release: the owner's `drone.vcvm` panel became
the init patch (`host/vcv/src/init_patch.hpp`).

### BBD part engine ✅

`ENGINE_BBD` (`EngineId` = 5; VCV's `ENG` switch state 4) is a fifth
selectable part engine. Unlike every other engine it carries no synth
voices at all: `BbdEngine::trigger()` is a no-op, and its
`consumes_input()`/`process_in()` route the deck's incoming audio straight
into two independent `BbdEcho` lines, one per channel
(`engine/parts/bbd_engine.{h,cpp}`).

Three coupled movements, one branch each, landed together for **2.17.0**:

1. **An audio-rate cross-deck bus** — `_deck_tap[PART_COUNT][2]` and
   `Instrument::deck_tap(p)`, a fixed one-sample latency in both directions,
   independent of CHOKE. It gives a deck genuine audio-rate access to its
   neighbour's post-FX output, where the existing `_dry_tap` BODY uses is a
   96-sample-decimated control-rate bus. As a side effect the sampler now
   records the neighbouring deck without an external patch cable.
2. **`ENGINE_BBD = 5`** — the engine itself. Its five modulation lanes
   become SOURCE → DRIVE, PITCH → the BBD clock, SIZE → the delay division,
   MOTION → FEEDBACK, LEVEL → dry/wet MIX; the VOICE-row reassignment
   (RESONANCE → TILT, SUB → FEED, FILT → LOSS, DECAY → TAIL, and
   `STAGES_A/B` as the PITCH-lane base captioned `BEND`) is covered by
   "BBD PITCH / tape TIME surface" below and by `host/vcv/README.md`'s BBD
   section, not repeated here. Switching a deck to BBD defaults FLUX off and
   "Route: other deck" on, so an unpatched BBD deck still has the sibling's
   output to feed its line.
3. **FLUX reverts to a tape echo.** `Flux` no longer wraps `BbdEcho`; it now
   holds `TapeEcho<kTapeSamples>` (`engine/fx/tape_echo.h`), an interpolating
   delay line behind an 800 Hz band-pass and feedback saturation — the
   pre-M1.6 mechanism, restored. **The "FLUX → BBD" entry above therefore
   describes an interlude, not FLUX's current mechanism**: the echo effect
   on every engine (including this one) is a tape echo again; the
   bucket-brigade device that survives is this part engine, reachable only
   on the BBD deck. `host/vcv/README.md`'s BBD section opens with exactly
   this warning.

**Two physical facts the design settled by review (rev. 2, after rev. 1 got
the central mechanism wrong — two reviewers caught it independently), both
counter-intuitive and load-bearing:**

- **A bucket-brigade line writes and reads on the same clock, so its
  steady-state pitch is unity at every stage count.** Transposition exists
  only *while the clock is moving*, and only survives with feedback up —
  `LANE_PITCH` is multiplicatively gated by `LANE_MOTION`; at FEEDBACK 0,
  moving PITCH is inaudible.
- **Each repeat is mostly silence** — measured ~75–100 ms of audible content
  per 250 ms repeat, shrinking with every upward pitch step. The gappy,
  duty-cycled character is the engine's most distinctive trait, not an
  artefact.

**CPU: measured directly at the engine's own worst case, not inferred from
a mismatched operating point — and it fits, but only proven at `-O2`.** The
design spec's §2 declined to trust a naive per-line estimate (4.55 points,
corrected in the same section to 5.9–6.3) because it was taken at
`Flux::init`'s boot-default operating point, not the roughly 3.9×-faster
tick rate a deck's clock-ceiling actually runs at. Two real-hardware
sessions since measure `inst_bbd_engine_worst` — both decks on
`ENGINE_BBD`, shortest division, clock-ceiling PITCH, maximum
COLOR/FEEDBACK/MIX, both excitation sources live — directly instead:

| session | freeze | `inst_bbd_engine_worst` avg / max % |
|---|---|---:|
| `docs/bench/2026-07-31-b9afe47-bbd-engine.md` | off (a named harness limitation, not the literal worst case) | 82.88 / 86.19 |
| `docs/bench/2026-08-01-19f7560-flux-tape.md` | on, held across the measured window | 94.16 / 98.39–98.56 |

Both sessions link `-O2`. **No `-O3` measurement of this row exists**, so
whether it clears the gate with the margin O3 showed elsewhere (see the
CPU-status note at the top of this document) is not established here.

**Update, 2026-08-04 (signal-path regression): the sentence above is
superseded — the `-O3` measurement now exists.** Closing this exact gap was a
named scope item of that round. `inst_bbd_engine_worst` was measured at
`-O3`, layout `axi`, profile `regress` (`system` + `bbd` in one image), on the
Daisy Seed, in both trees of a same-session A/B:

| tree | `inst_bbd_engine_worst` avg / **max** % |
|---|---:|
| constructed baseline `6134b4f` (`engine/` at `19f7560`) | 88.89 / **92.91** |
| `bd01608` (ancestor of `main`) | 92.65 / **96.91** |

So the row **fits at `-O3` on `main`** with about 3 points of margin, and the
measured difference between the two trees is **+4.00 points** against that
row's own repeat band of **0.19** — twenty-one times it. The decision gate
`instrument_worst_bbd_dtcm` in the same captures reads **96.43 %** offline /
96.69 % in the real callback. Note the identity difference against the two
`-O2` rows in the table above: different profile, different optimization,
different image — those figures are **not** subtracted from these, which is
why the round constructed a baseline instead of reusing a capture. Evidence:
[signal-path regression](bench/2026-08-04-2101349-signal-path-regression.md),
from captures [baseline](bench/2026-08-04-6134b4f-regress-axi-o3.md) and
[main](bench/2026-08-04-bd01608-regress-axi-o3.md).

Movement 1's cross-deck bus is folded into both rows above (both excitation
sources are on by default) — its own isolated cost, measured separately at
~5.75–6.03 points/block in a two-sampler mutual-routing worst case
(`docs/bench/2026-07-31-20eafed-deck-bus.md`), is itself conditioned on a
200-block settle and not confirmed as the steady-state figure.

Spec: `docs/superpowers/specs/2026-07-31-bbd-part-engine-design.md` (all
three movements). Plans: `docs/superpowers/plans/2026-07-31-bbd-part-engine.md`
(movements 1–2), `docs/superpowers/plans/2026-08-01-flux-tape-echo.md`
(movement 3).

### FLOW melody engine ✅

The free mode's melodic lane no longer runs a continuous LFO: it walks an
8-slot phrase (`kFlowPhraseSlots`), driven by the same song/phrase machinery
STEP already used, and lands a new note only when a slot opens rather than at
every sample. DENSITY selects how many of the eight slots the drone actually
uses; FORM, SONG and VARIATION all reach the lane in FLOW for the first time.
Two rate floors — `kFlowNoteMinS` (60 ms) and a phrase floor derived from it
(`kFlowPhraseSlots * _note_min_samples`) — bound how fast the fastest RATE
setting can retrigger; SMOOTH's slew is clamped against the slot interval so a
glide can no longer outrun its own note. `Part` turns melody mode on for the
note engines (SYNTH, WAVE, BODY, the test-tone engine) and leaves SAMPLER and
BBD on the original continuous LFO, unchanged. `ModLane::tick()` mirrors the
same slot walk — for parity with `process()`, not for any production caller;
`SuperModulator` never drives `LANE_PITCH` through `tick()`.

**Result: three of the four findings that opened this milestone are fixed.**
DENSITY, FORM and SONG all move audio in FLOW now. See
`docs/attic/2026-08-13-glow-macro-audit.md` for what "dead" meant before this
landed — its Result 3 and the per-macro DENSITY verdict are left unedited as
a record of what was true on 2026-08-13, and now carry a pointer to this
entry instead of a rewrite. **The fourth finding, TEMPO-in-FLOW, was never
the same cause and was never in scope**: free lanes take their rate from
`free_hz(_rate_norm) * _pace` and never read `_bpm`
(`engine/mod/super_modulator.cpp`) — that is what "free" means, and nothing
in this milestone touches it.

Spec: `docs/superpowers/specs/2026-08-13-flow-melody-engine-design.md`, plan
`docs/superpowers/plans/2026-08-13-flow-melody-engine.md`. Built on branch
`flow-melody-engine`. **The owner's listening checks (the plan's Task 12 Step 5,
plus the pass Task 8 deferred) were answered on 2026-08-13**: the owner heard
`flow_melody.wav`, `ctrl_identity.wav` and `wave_formant_sweep.wav` and accepted
all three. That covers SHAPE's consequence for a drone terrain, the DENSITY
continuum, the retrigger/FLUX-THIN consequences and the trade of WANDER's
self-motion — and it settles the two constants: `kFlowNoteMinS = 0.060` and
`kFlowSlewFrac = 0.35` were **set by arithmetic and confirmed by ear**, not left
as first guesses. This entry records what shipped, what was measured, and that
it has now been heard.

**Two open threads, measured under this milestone's own re-measurement,
still unexplained.** Full detail is in
`docs/attic/2026-08-13-glow-macro-audit.md`'s
"Open threads" section (the "FORM/SONG re-measured" entry and its review
follow-up) — this is a pointer, not a second copy:
- With DEPTH and `LANE_PITCH`'s `_active` held on, `P_SONG_A` moves audio only
  in **STEP** — the opposite direction from FORM — and `P_SONG_B` measures
  dead in **both** modes. `tests/test_param_impact.cpp` separates
  `expected_proven[]` from `expected_untraced[]` so both are pinned as
  measured facts without being asserted as understood or correct.
- `P_DEPTH_A` is bypassed entirely for the pitch lane
  (`engine/parts/part.cpp:98`: `float d = (slot == LANE_PITCH) ? 1.f :
  _depth;`), so the DEPTH control this milestone's own gates rely on is inert
  on the melody lane in practice.

**A residual `tick()`/`process()` divergence, panel-unreachable.**
`ModLane::tick()`'s FLOW-melody slot walk matches `process()` cleanly across
the panel-reachable rate range and well beyond it — measured clean to a
250 Hz phrase-cycle rate, roughly 15× the ~14–16 Hz ceiling the note-rate
floor allows from the panel. `engine/mod/divisions.h`'s own panel ceiling for
phrase-cycle rate (`kRateFreeMax = 30` Hz × PACE ×4 = 120 Hz) sits
comfortably inside that measured-clean range, a second, independent
confirmation that the panel cannot reach the desync. Past 250 Hz it can
still desync GROW/RENEW's RNG stream at phrase-cycle rates far outside
anything the RATE knob can reach, worst at the exact
`sample_rate / kTickInterval` resonance (500 Hz at 48 kHz) — itself far
**above** the 120 Hz panel ceiling, so the panel can never physically
produce it. `SuperModulator` never drives `LANE_PITCH` through `tick()` in
production, so this has no audible consequence today.

**Sampler/BBD non-regression, narrowed.** A Sampler or BBD deck's own PITCH
lane is untouched by this work — `_mod.set_flow_melody(false)` is pushed for
both, the same value the prior default already had — demonstrated by two
renders of `host/render/scenarios/sampler_single_deck.json` (before/after,
one deck genuinely Sampler-only) reconverging to bit-identical for the whole
final 4 s of a 40 s render. But the two renders are **not** bit-identical
end-to-end: 61,309 of 7,680,044 bytes differ, all inside the first ~36 s.
Cause: `Part::init` boots every deck as `ENGINE_SYNTH` (the pre-existing M2
boot default) before any scenario `set_engine` action runs, and the melody-
mode push now lands immediately after, so during a scenario's click-free
engine-swap fade the deck genuinely *is* a SYNTH deck running the new melody
engine in FLOW for a few milliseconds, firing a voice the old continuous-LFO
SYNTH never fired; the shared master limiter's slow peak follower then
carries that transient for the rest of the divergence window. Neither
hash-gated render (`ctrl_identity`, `wave_formant_sweep`) is affected — both
stay on one engine for their whole run and never call `set_engine`.

### The melody becomes reachable ✅

A note deck in STEP emitted a waveform where it should have emitted its
composed phrase. FORM and SONG therefore only became audible above SHAPE 0.75,
where the S&H zone starts: below it FORM differed on **0 of 4** Principles,
and it now differs on **3 of 4** at every SHAPE and on every seed tried.

**One guard.** `ModLane::_compute_raw()` gated the phrase path on
`_flow_melody_on()`, which is mode-dependent; it now gates on
`_melodic && _flow_melody`. `_flow_melody` is an engine-class flag pushed from
the engine id in **both** modes (`part.cpp`: `!= ENGINE_SAMPLER &&
!= ENGINE_BBD`), so it really reads "this deck has a note engine" and excludes
SAMPLER and BBD everywhere. **Exactly one of the six reachable lane states
changes**, measured: melodic + STEP + note engine goes from p2p 2.000 over 5
values to the phrase (0.246 over 7 at seed 12345); the SAMPLER/BBD row beside
it stays at 2.000 over 5.

**In rendered audio**, over masters 1..59 through `test_param_impact`'s rig:
FORM_B moves audio on **9 of 13** STEP terrains against **1 of 13** under the
old guard, FORM_A on **7 of 13** against **0 of 13**. Several of those sit far
below SHAPE 0.75 — master 11 at SHAPE_B 0.325, 19 at 0.483, 31 at 0.468 — and
read exactly 0.0 before. FLOW is unchanged under both guards, as expected: it
was already on the phrase path.

**One misattribution was caught and corrected in the branch** (`0009a9a`): the
guard does **not** protect `kBbdFlowRangeMax`. That cap is FLOW-only
(`flow.cpp`, `== ENGINE_BBD && !_mode_now`), and STEP is the one mode where the
two candidate guards differ, so the cap never runs where the choice matters —
measured over 400 masters, 0 of 28 BBD decks drawn in FLOW carry RANGE above
the cap and 35 of 35 drawn in STEP do, up to 0.7266 against a cap of 0.0083.
What carries the guard alone is the owner's ruling of 2026-08-07: a BBD deck's
PITCH lane is the delay clock, not a note.

**The spec's §2.2 — the pitch RANGE law — was deliberately not built.** The
plan says so in its own header: §2.2 is unspecified in the spec and needs a
design pass first. It was the one open thread this round left behind; the
design pass happened on 2026-10-26 and replaced §2.2 with a different law —
spec `docs/superpowers/specs/2026-10-26-pitch-range-law-design.md`.

The plan also deviates from the spec on purpose and says why: the spec asked
for `_flow_melody` to be **renamed** `_note_engine` in the same commit, which
enumerates to ~90 sites across `engine/`, `host/` and 14 test files and would
have buried a one-line behaviour change in its own diff. A named predicate at
the point of use went in instead.

Spec `docs/superpowers/specs/2026-08-14-melody-reachable-design.md`, plan
`docs/superpowers/plans/2026-08-14-melody-reachable.md`; landed on `main`
2026-08-14 (`07d5b9d`), released in 2.21.2. Two gates were re-baselined because
the change genuinely reaches them — `tests/test_engine_map.cpp` §1 (the two STEP
rows are no longer sample-identical; the identity now holds between the note
deck's STEP and FLOW streams instead, max deviation 0.0 over ten seeds at 8
steps) and `tests/test_param_impact.cpp` (FORM_A leaves the mode-exclusive
list).

### SMOOTH becomes interval-relative ✅

SMOOTH's law used to be `τ = 0.00002 · 25000^smooth` — absolute wall-clock
seconds against lane cycles spanning four decades, so the knob's reach was
whatever the rate happened to make it: inert on a slow cycle, annihilating on
a fast one. Measured against the setpoints that survive the flow/Glow
removal (the four frozen operating points plus the VCV init patch), the old
knob's largest effect anywhere was **0.11 dB** — indistinguishable from off.
It is now `τ = smooth · TOP · interval`, where `interval` is the lane cycle
in FLOW, one slot in FLOW-melody, and one step in STEP, and `TOP` is
**`kSmoothTopTexture = 0.5`** on the four texture lanes and the existing
`kFlowSlewFrac = 0.35` on the melodic lane. **`kSmoothTopTexture` was chosen
by ear** by the owner on 2026-08-14, from three rendered candidates
(`scratchpad/smooth_axis.json` at the old law, TOP 1.0 and TOP 0.5) — it is
a by-ear constant per `fireflow-by-ear-decisions`, revisable by listening,
not by argument, and not something a later session should "fix" toward 1.0
for symmetry with `interval`. The stored factory SMOOTH defaults
(`SMOOTH_A = 0.836144507`, `SMOOTH_B = 1.0`) were converted rather than left
as-is, so the shipped sound is preserved instead of going nearly static
under the new law — all four mirrors moved together (`init_patch.hpp`,
`gen_panel.py`, its generated output, and the panel guard).

Five gates back the law, four of them new: **G1** (at SMOOTH 0.9, a lane's
attenuation against its own unsmoothed reference is the same across a
0.02–30 Hz sweep — 0.2608/0.2609/0.2609/0.2610, where the old law spanned
0.976 to 0.025 — plus a companion assertion that SMOOTH 0.9 measurably
smooths at all, closing the blind spot where the floor could silently
disable smoothing entirely), **G4′** (at the init patch, every texture
lane's p2p stays within 3 dB of today's — the quiet-direction check a bare
audibility gate can't see), **G4″** (at the four frozen points, every
texture lane still moves, p2p > 0.05 absolute), **G5** (no NaN or
non-finite sample over a full render at all five setpoints), and **G6**
(at the slowest reachable panel position — RATE 0, PACE 0, TIDE 0 — the
SMOOTH knob still resolves; added by the final review, see below). All
five were shown RED once before being made to pass, and each RED is
recorded in the commit that introduced its gate (`56b9e9d`, `30350a7`,
`365b856`), with G4″'s and G5's written into `tests/test_smooth_law.cpp`
beside the gates themselves. **G5
restores NaN-freedom over a populated patch set** — coverage the flow/Glow
removal took on 2026-08-14 (see the "Coverage lost and not replaced" note
above, now corrected) and nothing had replaced until this round. It is
narrower than what was lost: five setpoints, not the filtered seed
populations `test_flow_audio.cpp` used to render.

**Deliberately not delivered, per spec §6:**

- **SHAPE.** Five drafts of a SHAPE repair were measured and none survived
  review; the measurements are solid and are handed to the Marbles/VARY
  round rather than re-derived — see "Marbles round" under "Planned", and
  spec §5 for the findings it inherits (the top-quarter amplitude fade onto
  a fixed offset, the `tick()`-vs-`process()` trap, and `_ev_shape`'s
  unbounded random walk as the real source of "SHAPE is unpredictable").
- **`_fixed_slew`** stays absolute at 0.02 s, by decision — it is an
  absolute-seconds escape hatch for test fixtures, reachable only from the
  render host's `set_fixed_slew` scenario action, and converting it would
  change a control nothing on the panel reaches while adding a second law
  to reason about.
- **The `_flow_melody_on()` guard** on the melody path's slew branch is
  unchanged; `docs/engine-map.md` §7 owns whether removing the guard rather
  than the clamp it used to gate is worth doing.
- **Any re-tuning of `TOP_MELODY`.** `kFlowSlewFrac = 0.35` is ear-confirmed
  from the FLOW melody engine round and is reused here, not re-derived.

`docs/engine-map.md` §1 recorded a 0.2995 STEP/FLOW gap at SMOOTH 1.0, 2 Hz,
produced by a note-interval slew clamp the old law needed and the new one
does not. That clamp is gone — deleted, not left dead, because the new law's
melodic top makes it unreachable — and the gap it produced is gone with it:
re-measured under the same setup (note deck, seed 999, 8 steps, SHAPE 0,
RANGE 1, VARY 0, 20 s), STEP and FLOW are bit-identical at every SMOOTH value
from 0.00 to 1.00, at both 0.5 Hz and 2 Hz. The map's §1 records both figures,
the old one marked superseded.

Spec: `docs/superpowers/specs/2026-08-13-shape-smooth-rework-design.md`, plan
`docs/superpowers/plans/2026-08-14-smooth-interval-relative.md`. Built on
branch `2026-08-14-smooth-interval-relative`, **merged to `main` on 2026-08-15
(`4493d67`, twelve commits) and released in 2.21.2.** One render hash,
`wave_formant_sweep`, moved under the new law
(`set_smooth` 0.65); Bastian heard both renders and accepted the new one on
2026-08-15, and it was re-cut then. `ctrl_identity` is untouched
(`set_smooth` 0.0 is passthrough under both laws) — a check, not a
formality: it is what proves the law's floor did not change SMOOTH 0.

The final whole-branch review found one real defect, fixed in `365b856`:
the tick slew's coefficient `1 − (1−k)^96` was computed in float, and the
new law's τ is proportional to the lane cycle, so at the slow end of the
panel `k` reaches ~1e-8 and `1.f - k` rounds to exactly `1.0f`. The knob
quantised — SOURCE read the same p2p to the last digit at SMOOTH 0.60 and
1.00 — and driving the lane directly it froze outright. Deriving that one
coefficient in double fixes it; the per-sample slew stays float, measured
to be unaffected. `wave_formant_sweep` was re-cut a second time for it, as
rounding rather than sound: RMS identical to 0.01 dB against the render
Bastian accepted, difference signal 59.2 dB below it (the accepted
ALT→NEU change sat 4.1 dB below, for scale).

### The STEP accent ✅

In STEP a note deck used to play every composed note at the same level and the
same length: pitch and placement differed, nothing else did. The accent that
fixes it adds **no control and no RNG draw** — it reads a ranking the groove
generator already fills. `ModLane::_start_note()` stores
`rank_of_slot[slot] / (groove_length − 1)` for the slot that just fired, and
`note_accent()` hands it out in STEP (0 in FLOW): **0 at the rank-0 anchor** —
the slot that sounds first at any DENSE, pinned to rank 0 by
`phrase_gen.h:297`'s `score[0] = 2.0f` — and **1 at the last rank DENSE
reveals**. Normalizing against the cell length rather than against the DENSE
depth `k` is what keeps a thin pattern from being loud: at `k == 1` only the
anchor fires, so the accent is 0 by construction and no depth control has to
enforce it. `Part::_fire_trigger()` (`part.cpp:498`) pushes it into the active
engine on every STEP fire, before `_engine->process()` runs.

The engine spends it twice, both floors **first-try 0.3 and deliberately equal**
so a listening session can say which half wants to differ
(`SynthEngineT<V>::kAccentVelFloor`, `kAccentDecFloor`,
`engine/synth/synth_engine.h:52`, `:55`):

- **velocity**, `vel · (1 − (1 − kAccentVelFloor) · accent)` — it *composes
  with* the chord's `1/√n` equal-power term rather than replacing it, which is
  what G6 pins;
- **decay**, `1 − (1 − kAccentDecFloor) · accent · decay_n`, **gated by the DEC
  knob**, so at DEC 0 ring time is untouched and the coupling only exists where
  the player asked for it.

**Engine scope is exactly the set for which `_flow_melody` is true:** SYNTH,
WAVE and BODY (all `SynthEngineT<V>` instantiations, so both halves land in one
place); **SAMPLER and BBD take neither half** via the no-op default — a grain
window is not a note envelope, and the BBD's DECAY trims a frozen loop. Whether
a sampler cloud wants a density-dependent accent is a separate question and was
left open.

Ten cases in `tests/test_step_accent.cpp` back it — the named gates G1, G2
(two cases), G3, G4 (two: SYNTH and WAVE), G5 and G6, plus two that are not
gates (the `Part`→engine push, and the manual-trigger ruling below). **The
render hashes did not move, as the spec predicted rather than as a baseline to
bump:** both hashed scenarios run in FLOW, where the accent is always 0, so a
moved hash would have been a finding.

Red-proofing (one-line mutations, one at a time, Release, reverted between)
produced two findings and one confirmation. **G4, G5 and G6 reddened as
designed. G1 survived its mutation, as predicted** — the DENSE-0 anchor's
accent is `0 / anything`, so it cannot see the denominator it names. **G2 was a
real gap and is closed:** at DENSE 1 the two candidate normalizations
(`groove_length` vs `_groove_k()`) compute the same denominator, so the
original case was bit-identical under the mutation; a second case at an
intermediate DENSE, where `k < L`, asserts the exact accent set and red-proves.
**G3 was never a gap:** `set_step()`'s own `mode_changed` reset zeroes
`_note_accent` on every STEP↔FLOW transition *before* `note_accent()`'s
`_step_mode` guard is consulted, so no reachable path can leak a stale accent
and no gate can tell a guarded accessor from a guardless one. The guard stays
as deliberate redundancy against a future second writer, uncovered on purpose,
and the spec's §3 was corrected to stop calling it load-bearing.

**Two bugs surfaced on the way, both older than this round.**
`Part::trigger_manual()` (the PLAY tap / TRIG press) called
`trigger_chord()` directly, so a manual strike inherited whatever accent the
last STEP fire had left in the engine — measured, a press landing on
`_accent == 0.857143` rendered ~40 % velocity, differing in 9806 of 24000
samples. A manual strike is an anchor by definition and now pushes accent 0,
the same footing `trigger_manual()` already has against CHOKE (`5efc3a4`).
And `_decay_n` booted to `0.f` while its twin `_decay_ratio` booted to the
spec's `1.5f`, so **the DEC half of the accent was silently inert until a host
called `set_decay()` once** — `_decay_n` is now derived from the ratio offline
(`log(15)/log(80)`), leaving the literal `1.5f` bit-exact so no hash could move
(`0b9fc5b`).

**Two measured facts outlast the round**, both in
[`docs/engine-map.md` §8](engine-map.md):

- **The DEC accent is about twice as strong on BODY as on SYNTH.** One formula,
  two envelope laws: `VoiceT` scales `decay_s` linearly, so the factor *is* the
  ring-time ratio (42929 → 13231 samples, 0.3082), while `BodyVoice::_apply_env()`
  maps `_damping = d_s / (d_s + 1)`, which is not (212802 → 32893, 0.1546). This
  is documentation, not a defect — the damping curve is long-standing by-ear
  design, and no gate asserts a BODY decay ratio.
- **The fire-before-process ordering is what makes FLOW's auto-drone safe.**
  `Part::process` runs `_fire_trigger()` before `_engine->process()` in the same
  sample, so the drone promise is struck with the accent just pushed (0 in FLOW),
  never with the STEP leg's leftover. Measured 2026-08-16: **0 of 360 switch
  points leaked**, max `|d|` 0.000000 — which is why the seam gate measures from
  sample 0 instead of after a settle window.

Spec `docs/superpowers/specs/2026-08-15-step-accent-design.md`, plan
`docs/superpowers/plans/2026-08-15-step-accent.md`; merged to `main` 2026-08-16
(`83d29e1`) and released in **2.21.4**.

**Open, and the only thing this round left open: nobody has listened yet.**
Both floors are 0.3 because they were written that way, not because a session
chose them; they are tuning values and no gate depends on either number
(`fireflow-by-ear-decisions` applies once they are set by ear, not before).

### LED feedback — what the instrument shows ✅ built (2026-08-16), ⏳ four by-ear constants unverified on hardware

Opened by the owner on 2026-08-16 with a starting list — RATE, MOD, TIME and
LVL per deck, plus TIDE and PACE — and specced, built and released (2.21.5) the
same week. The hardware half was never in doubt: `docs/hardware/io-budget.md`
§3 had already priced twenty lamps at a **fourth 74HC595 and not one GPIO**, so
the round was free to be about the instrument.

**The question it opened was *position or movement*, and it answered
movement.** What a lamp shows is the modulation **excursion**, never the knob —
`target_value()` would let a still knob at 0.9 outshine one swinging full-scale
at 0.1 (spec §1/§10). What shipped on `FireflowHW`: one envelope-tracked
excursion light per texture lane, each at the knob nearest that lane's usual
destination (`SOURCE`/`FILT`/`COLOR`/`COMP`); a `SONG` phrase lamp per deck that
flashes 150 ms on an A/B switch and then goes dark; a `CEIL` lamp for the
limiter's audible onset — its bend, not its gain reduction; and two modifier
lamps at `MODBTN`/`SHIFTBTN`. Nineteen lamps drawn against 21 `LightId`s, up
from ten; the two dead ones, `CAP_A_L`/`CAP_B_L`, went with the capture
sequencer they used to indicate. `TEMPO_L` pulses the transport beat.

The display law is `control/led_law.hpp` — Rack-free and unit-tested — and
`engine/instrument.h` gained `lane_excursion()` beside the observers the render
host had been building `mods.csv` from all along.

**What is still open, and none of it is a round:**

- **Four by-ear constants** — `kFloor`, `kGamma`, `kEnvFall`, `kEnvOff` — are
  candidates awaiting Bastian's eye on real hardware. `kEnvOff` in particular
  came from arithmetic rather than from looking, and today that flag survives
  only in a comment in `control/led_law.hpp`. *(Since P6b-2 only `kGamma`
  is live; `kFloor`, `kEnvFall` and `kEnvOff` are unused,
  `reva-bring-up.md` §0.3. The by-eye pass is bring-up §7.)*
- **The 8:1-versus-16:1 mux width** (`docs/hardware/io-budget.md` §6), which is
  why `duty()` takes the step count as a parameter rather than a constant.
- **Three lamps are still deliberately dark**: `FLOW_A_L`, `FLOW_B_L` and
  `SYNC_L`. All are *written* every tick, not skipped, and a gate asserts that.
  Two more were dark when this round closed — the MOD latch layer gave
  `MODBTN_L` its state in 2.21.7 and 2.21.10 made it double-pulse, while
  `SHIFTBTN_L` still waits on a SHIFT that does nothing.

Spec `docs/superpowers/specs/2026-08-16-led-feedback-design.md`, plan
`docs/superpowers/plans/2026-08-16-led-feedback.md`, branch `led-feedback`,
merged to `main` 2026-08-16 (`354db6f`), released in 2.21.5.

### PULL — chord gravity between the two decks ✅ built (2026-08-22), HW placement settled (2026-08-23), ⏳ no listening pass

A bipolar centre knob, CHOKE's own left/right convention, draws one deck's
melody onto the other deck's sounding chord. The leader publishes the pitch
classes of its current chord as a 12-bit absolute mask
(`Part::chord_pc_mask()`, built by `pc_mask12()` in `engine/pitch/chord.h`);
`Instrument` — the one scope that sees both decks, as it already does for
CHOKE, the excitation bus and the FLUX rhythm anchor — reads PULL at the
control raster, picks leader and follower from the sign, and pushes
`(mask, probability)` into the follower. The follower draws bind-or-free once
per PITCH-lane fire and, while bound, its `Quantizer` swaps the root-relative
scale mask for the leader's absolute one in every mode, FREE included —
binding a note to the neighbour's harmony is the whole point, so a
free-running deck is not exempt. A bound note follows the leader's chord
live: when the leader re-triggers with a new chord, the bound note glides
onto the nearest tone of the new mask over the quantizer's existing ~40 ms
change slew, with no new re-trigger machinery. `kPullDead = 0.03` keeps
12 o'clock reliably off; `|PULL|` above it rescales linearly to a 0..1 bind
probability.

**Where the follower can bind, measured 2026-08-22:** the quantizer reaches
the sounding pitch on five of the six engines in both modes, and not on a
SAMPLER deck (either mode) or a BBD deck in FLOW — the same bypass
`Part::_control_tick` already has, no new gate needed. The leader side is a
different, unconditional rule: a SAMPLER or BBD deck never leads, in either
mode (`Part::_note_deck()`), so a leader with nothing to publish simply pulls
nothing; the direction is inert rather than special-cased. Full table and the
live-follow A/B proof (24 000 of 24 000 samples differ under a mask swap
100 ms into a note, max `|d|` 0.544) are in
[`docs/engine-map.md` §7](engine-map.md).

Spec `docs/superpowers/specs/2026-07-19-pull-chord-gravity-design.md`, plan
`docs/superpowers/plans/2026-08-22-pull-chord-gravity.md`; branch
`feat/pull-chord-gravity` off `main` `224d2ac`, tip `8f412b9`; released in
**2.21.8**. Engine: the gravity mask (`3e78ca9`), the chord publication
(`bc26974`, negative-rounding fix `f430ac3`), the follower bind (`c08465f`),
the routing and dead zone (`2a00245`, slew-race hardening `ea69303`),
`P_PULL` and the render-host action (`1a04697`). VCV: the panel knob under
CHOKE (`ee23912`, `NUM_PARAMS` 120 → 121 fix `e28bd0d`); the 60 HP plate
placement (`205c188`, see below). Tests: the spec's remaining two acceptance
checks (`9dd1770`, red-proof fix `8f412b9`).

**Two things the spec did not know, decided on the branch.** SAMPLER and BBD
decks publish no chord — the spec assumed every deck could lead, written
before SAMPLER was flattened to one note and before BBD or FEED existed. And
`P_PULL`, appended last, landed after `MOD_LAYER_PARAMS` had grown to 49 ids
since 2.21.7, so "appended last" now means last in `APPENDED_PANEL_PARAMS`
and shifts every mod-layer id by one — accepted under the dev-alpha rule, no
patch migration.

**One thing open, honestly: PULL has had no listening pass.**
`kPullDead = 0.03` and the linear-after-dead-zone probability curve are both
first-try values (`docs/by-ear-decisions.md`).

**The hardware placement is settled (2026-08-23), and how it got there is worth
recording.** PULL first shipped *loose*, outside every group frame, because a
0.1 mm brute-force scan found no clearing position for a 7th S-class knob
anywhere in the centre column (ROOM best margin −1.201 mm; GLOBAL −0.945 mm;
TIMING's +0.100 mm is fabrication noise, not a slot). That scan asked whether a
slot existed **without moving anything** — the honest answer to a question
narrower than the real one. Re-pitching a row was the way in all along; it was
ruled out as a layout decision an implementer should not take alone, and
Bastian took it a day later.

PULL is now the **fourth knob in the GLOBAL centre row**, beside CHOKE — the
only other bipolar control in the centre, and the one whose sign convention
PULL was designed on. The row keeps its 13.0 mm pitch and its 1.0 mm body gap
unchanged; the three existing knobs each moved 6.5 mm left so the group of four
re-centres on 152.40. Measured: bodies span 126.90–177.90 inside a cell of
123.00–181.80, so 3.90 mm spare on each side.

Two deliberate costs. With an even count no knob sits on the centre line any
more, and GLOBAL no longer flushes with TEMPO/COUPLE/SHUFFLE in the TIMING row
below (ROOM already breaks that flush with its 16.0 mm pitch). Re-centring was
not optional: leaving SCALE at 139.40 and hanging PULL off the right end lands
it at 178.40, whose body overruns the cell edge by 2.60 mm.

The upshot for the plate as a whole: **"60 HP with room to spare" survives, but
only through re-pitching.** There is still no slot that costs nothing — the
next control that wants one will move its neighbours too
(`fireflow-hardware-constraint`).

### A new factory patch ✅ (2026-08-29)

A fresh module no longer boots the 2.21.6 sound. `NewInit.vcvm` — a
`FireflowHW` preset Bastian played and saved — is transcribed into
`gen_panel.py`'s `INIT_DEFAULTS`, which is where every boot value on both
modules comes from. Deck A still runs FEED against WAVE on deck B, deck B still
boots stepped, and tempo, scale and drift are unchanged; what moved is the
voicing, MORPH to centre, the modulation clock to ×1/16, and the two decks off
one shared compressor amount.

**The part worth knowing about: the MOD layer now boots with something
dialled.** Five depths sit off noon out of the box — SUB on deck B, DETUNE on
both decks, MORPH and REV_DIFF in the centre column. Latch MOD on a fresh patch
and they are away from centre; that is the patch, not a fault. All five sit
right of noon — continuous, not sampled-and-held — and they live in their own
`INIT_MOD_KNOBS` table rather than in `MOD_DECK_TARGETS`/`MOD_CENTER_TARGETS`,
for two reasons that are easy to lose: those tables' `init` column answers a
question about the *engine* (what `_tdepth` a face boots with) and carries one
value per face, while two of these five differ per deck; and a preset already
stores knob space, so unlike the engine-backed depths they need no
`_depth_knob()` pre-image. The depth axis is −1..+1 since the split. Patches
from earlier versions are not converted — this is a development alpha and saved
patches may break between releases.

Released in 2.21.10. The boot state is guarded twice by hand: `res/test_panel.py`
carries its own transcription of the same preset, which is the point of the
second copy — see the open item about that guard's missing converse under
"Planned".

### Reserved knobs become parameters ✅ built and merged (2026-10-19), listening pass ok

The 9 mm panel pass (M6, 2026-10-08) put three knobs on the plate and the board
that sent nothing. They are parameters now (spec
`docs/superpowers/specs/2026-10-18-root-and-wobl-knobs-design.md`, plan
`docs/superpowers/plans/2026-10-19-root-and-wobl-knobs.md`, branch
`claude/root-wobl-knobs`):

- `P_ROOT` split into `P_ROOT_A` / `P_ROOT_B` (the latter appended at the end of
  the table, like PAN). 12 zones, C at the left stop, B at the right (since
  2026-12-29 E at the left, D# at the right, `control/root_law.hpp`: E is the
  lowest register, so the knob rises all the way). Turning
  ROOT moves the scale grid under the running melody and re-latches nothing. A
  note deck latches a **song offset** (its root folded to the nearest signed
  distance from C, -5..+6 semitones) at every full phrase rebuild (a SONG knob
  detent via `new_phrase`, a FORM change, a STEPS length change, or the
  conditional STEP entry; a bare engine `set_song` does not rebuild) and at
  `Part::init`, so a song generated after the turn is the C song moved into the
  new key. BBD and SAMPLER decks do not apply it. Where it lives, and the
  measured facts (a root-2 song sits exactly +2 semitones from the root-0 song;
  ROOT is inert on BBD in FLOW and alive in STEP): `docs/engine-map.md` §6.
- WOBL (`REV_MOD`, `P_REV_MOD`) has a knob that boots at 0.15, the old constant,
  so the factory patch does not move. `docs/by-ear-decisions.md` is updated;
  SMEAR's and PUSH's "no knob" rules stand.
- Both VCV modules carry the three knobs (`Fireflow`: ROOT_A / ROOT_B at y = 78
  either side of centre, WOBL below the right one; the ROOT tooltip shows note
  names). `FireflowHW` draws them as ordinary knobs at their frozen plate
  positions, `HW_ONLY` holds only SHIFTBTN, and the firmware map's `RESERVED`
  list is empty: 73 of 73 pot rows send a parameter.

**Listening pass (Bastian, 2026-10-19): "erstmal alles ok"** -- the spec §8.7
pass is accepted. Fine-tuning of the note sequencer and the quantizer follows in
a later round of its own, and carries the two questions this build left open:
with TUNE far from centre an offset of the same sign can pin part of a song at
the span edge (0 or 36 semitones), realistically init deck B (TUNE_B 0.175) with
ROOT_B on G..B; and the offset under PULL gravity is unprobed (the quantizer
ignores the root while gravity is on). Spec §8.8, the real Rev A pots, waits for
the P7 bring-up and is not a gate.

### Silent bug sweep ✅ done (2026-10-27, branch `silent-bug-sweep`, merged `5c52a54a`, released in 2.23.5)

Seven bugs that made no noise in the suite, each fixed with a test proven red
first (plan `docs/superpowers/plans/2026-10-27-silent-bug-sweep.md`, whose
listening list is owed before merge):

- **BODY velocity** scales the strike once, not twice: an accent of 0.3 landed
  at 0.09, and a weak note after a strong one came out louder (`bdfe6b4e`).
- **A STEP deck swapped back in starts silent** instead of resuming the note
  its frozen voices held; FLOW keeps the frozen drone on purpose. A swap that
  lands on the same engine (A → B → A inside the fade) keeps its note
  (`f97d95f2`, `bac153b8`).
- **`Center::init` resets the grid servo**, so a re-init no longer pulls the
  deck at the lock cap (0.650× its rate) from a stale offset (`dc79ba64`).
- **RENEW renews the phrase tail**: STEPS 13/15 kept a frozen last slot; 12/16
  are bit-identical (`045ace7e`).
- **GRIT Reduce keeps both channels**: one shared Decimator dropped L at
  intensity 0.55 and 0.8. Each channel owns its pair, stepped twice per frame so
  the crush keeps its inherited rate — only stereo is new (`54f34e8e`,
  `09b6457e`).
- **A two-slot texture lane samples a quarter slot past the grid**, so SOURCE
  and LEVEL at STEPS 2–4 move at SHAPE sine instead of standing still; every
  pure SHAPE changes on two slots (triangle 2.0 → 1.0 p2p) (`7f215f34`).
- **The firmware ends excite-other-deck when a deck leaves BBD**; nothing
  cleared it before. VCV was already right (`2f78f17a`).

Open finding: SAMPLER playhead may freeze on a STEP engine swap and resume on
swap-back — unprobed, same class as the 2026-10-27 swap fix.

### Note floor: TUNE reaches 55 Hz ✅ done (2026-10-27, `e7e7985e`, released in 2.23.5)

A note deck (SYNTH, WAVE, BODY, FEED) reaches one octave below the pitch
contract's 0, `Quantizer::NOTE_FLOOR_SEMIS` = −12 (55 Hz); TUNE's left half
spans −30 semitones at full instead of −18. SAMPLER and BBD unchanged. The
factory patch's TUNE_B was re-baked 0.1747 → 0.3048 (deck B keeps −11.7 st).
Measured facts in `docs/engine-map.md`; flashed to the Rev A board and checked
by Bastian 2026-10-27.

## Planned

The SHAPE/SMOOTH rework's SMOOTH half has shipped — see "SMOOTH becomes
interval-relative" under "Done". Its SHAPE half was handed to the round below
rather than delivered, per spec §5, so **the Marbles round is the only designed
round left before M5k**, followed by loose threads that have no round of their
own yet (two carried out of the SWARM withdrawal, below it; the pitch RANGE law
was one until 2026-10-26 and is now built, see its entry under "Planned"). **LED feedback** was opened on 2026-08-16 and stood here as the next
round for exactly as long as it took to spec, build and release it — 2.21.5,
the same week — so it no longer sits ahead of anything; what it left behind is
four by-ear constants that need real hardware rather than a round, and they are
listed under "LED feedback" in "Done".

No engine direction sits ahead of M5k any more. **FEED** and **AIR**, the two
candidates left from the 2026-08-17 ambient-engine brainstorming, have both
been built since: FEED shipped in 2.21.6, AIR was withdrawn by ear on
2026-12-10 ([`docs/attic/2026-12-10-air-withdrawn.md`](attic/2026-12-10-air-withdrawn.md)).

### `test_panel.py`'s init snapshot guard does not assert its converse ⬜ (small, own task)

Found while adding PULL to the panel (2026-08-22), **pre-existing and not caused
by that work**. `res/test_panel.py`'s `approved` dict is documented as an
"independent second transcription" of `gen_panel.py`'s `INIT_DEFAULTS` — the
whole point being that a boot value has to be typed twice, by hand, before it
counts. The loop that checks it is:

```python
for name, want in approved.items():
    if name not in gp.INIT_DEFAULTS: continue
    check(...)
```

It validates only the names `approved` already lists, and never asserts that
every `INIT_DEFAULTS` key appears in `approved`. **A new control whose
`approved` entry is simply forgotten leaves the guard GREEN** — the second
transcription is optional in practice, which is exactly what it was built to
prevent. Confirmed independently by three readers during the PULL round; PULL's
own entry was written, so nothing shipped wrong.

Why it is not a one-liner, and why it was left alone rather than patched
mid-feature: `approved` carries 72 entries against `INIT_DEFAULTS`' ~121,
because `gen_panel.py` appends `MODBTN` plus 48 `MODD_*` keys
programmatically. A naive `set(INIT_DEFAULTS) - set(approved)` assertion is red
on the day it is written. Closing this needs an explicit allowlist for the
programmatic block — a real change to a guard, with its own RED to prove, not a
drive-by.

### BODY level parity ⬜ (own session, next of the parity work)

**BODY sits 10 dB below SYNTH as a drone and 29 dB below it struck**, measured
2026-08-19 on the same probe that found FEED's +11.8 dB and fixed it. One
`Part`, identical lanes, identical LEVEL 1, no part FX and no reverb, 6 s from
one trigger:

| engine | FLOW peak | FLOW RMS vs SYNTH | STEP RMS vs SYNTH |
|---|---:|---:|---:|
| SYNTH | 0.333 | ±0 | ±0 |
| WAVE | 0.444 | +2.8 dB | +3.4 dB |
| FEED (after the trim) | 0.369 | +3.1 dB | +8.4 dB |
| **BODY** | **0.053** | **−10.0 dB** | **−29.1 dB** |

Under the parity brief — *"die sollen gleich laut sein damit man auch im
laufenden Betrieb die Engine wechseln kann ohne dass es krasse
Lautstärke-Ausreißer gibt"* — that is the same defect FEED had, mirrored. It
was found during the FEED round and deliberately **not** fixed there.

**Why it is its own session and not a one-line trim.** BODY's level rides MATL
and EXCIT hard, so a single probe setting is a reading, not a verdict: the
29 dB struck figure in particular may be as much about the excitation the probe
happens to use as about the engine's gain. FEED's fix was a single output trim
because its whole deck is one summed bank; BODY has a resonator whose output
depends on what is exciting it, and trimming the wrong end would flatten the
dynamic range the engine exists for. The round needs its own probe sweep across
MATL and EXCIT before anything moves.

Starting points: the per-engine table and the `kDeckGain` reasoning in
[`engine-map.md`](engine-map.md) §9, the parity brief in
[`by-ear-decisions.md`](by-ear-decisions.md), and the scratchpad level probe
FEED used (one `Part`, engine swapped, peak AND RMS — a drone and a struck note
with the same peak are not the same loudness).

### FEED knob re-pointing ✅ done (2026-08-19) — see "DPTH reaches all six engines" under Done

Closed. DPTH and EDGE were the panel's first controls that did nothing on
five of six engines — an interim, not a decision, shipped 2026-08-19 so
Bastian could feel whether two more VOICE knobs were worth having before
deciding what they should do elsewhere. They were, and the re-pointing round
gave both the same house idiom every other VOICE knob already has: one
knob, re-pointed per engine, caption following the ENG switch, through
`DYNAMIC_CAPTIONS` in `gen_panel.py`. EDGE was withdrawn 2026-08-20 after the
listening pass it shipped to earn (`docs/by-ear-decisions.md`); DPTH stayed,
and nothing on this panel that DPTH touches is dead any more.

Full story — the mechanism, the per-engine table, what is still owed (the
listening pass) — is under **"DPTH reaches all six engines"** in the Done
section above, right after "FEED". Spec
[`specs/2026-08-19-voice-knobs-dpth-edge-design.md`](superpowers/specs/2026-08-19-voice-knobs-dpth-edge-design.md),
plan
[`plans/2026-08-19-voice-knobs-dpth-edge.md`](superpowers/plans/2026-08-19-voice-knobs-dpth-edge.md).

**One thing this round did not touch:**

- **The Rack panel's fourth VOICE column still sits off-pitch**, unrelated to
  this round: 37.25 mm against the 10.5 mm rhythm of the first three, because
  `FLUXRATE_A` is at 44.25 and a SMKNOB pair needs 6.0 mm of clearance — a
  column on pitch (40.75) fails by 2.5 mm. The hardware plate has no such
  problem: there the row is a clean 13 mm 4×2, the same pitch as
  ATK/DEC/RES/SUB above it. Nothing in this round moved a column, and nothing
  here fixes it.

### An anti-aliasing defeat, as a character control ⬜ (unscheduled)

Rejected as an axis for EDGE on 2026-08-19, kept because it is a good knob in
its own right: **"how sharp are the edges"** — the polyblep residual's amount
on SYNTH's `MorphOsc` (0 = the raw, buzzing discontinuity; 1 = today's clean
saw and pulse) and the mip-selection bias on WAVE's `WtOsc` (how much aliasing
the table keeps). Both are cheap: one scale factor on the residual, one offset
in `_select_mip`.

It lost the EDGE slot because it made a different promise. EDGE was a tone
control; this is a lo-fi control that deliberately lets aliasing through, and
two of six cells is a bad place for a promise the other four do not make. As
its own control on its own knob it would be honest.

Nothing is designed. Anyone picking this up starts with whether the two decks
want it at all, and with the fact that FireFlow's other four engines have no
equivalent — it would be a SYNTH/WAVE control, or it would need an answer for
the rest.

### Marbles round — VARY as the character axis ⬜ (unscheduled)

Opened 2026-08-13, out of the SHAPE/SMOOTH rework's second review pass.

The owner's requirement, in his own framing: a knob like Mutable Instruments
Marbles — one that changes several modulations at once, non-linear in value but
audibly coherent, so that turning it reorganizes what the instrument plays rather
than only how hard it moves.

**The SHAPE/SMOOTH rework does not deliver this, and says so** (decision 7 of its
spec). Two reviewers concluded independently that SHAPE cannot: it selects a
waveform for the four texture lanes, and after that rework it is inert on the
melodic lane. Turning it changes no value the instrument emits.

The axis that already does what the requirement describes is **ENTROPY/VARY** —
LOOP → GROW → RENEW (`set_variation`, `super_modulator.cpp:83`;
`lane.cpp:648-681`). It reaches all five lanes, it is bipolar around a meaningful
centre, and it changes *what* the lanes emit rather than how they travel. That is
Marbles' DEJA VU, already built and already wired.

What the round has to answer:

- what the axis means at each end, and whether erode / loop / grow is still the
  right reading of it
- whether SHAPE's character role folds into it or stays a separate texture control
- **who owns it — and that question now has one answer.** It used to be a
  three-way choice between the terrain, a macro knob and the panel, under the
  ownership model of the macro audit's decision 7
  (`docs/attic/2026-08-13-glow-macro-audit.md`). Two of the three are deleted,
  so the answer is **the panel**, and what is left for the round to decide is
  which panel control and with what law.

**Ordering is open**, and no longer against anything in particular: the round
this used to be sequenced against — the Glow rework — is cancelled with its
subject. It still has no spec and no measurement of its own, which is the
argument for taking the SHAPE/SMOOTH rework first.

Needs a spec.

### The pitch RANGE law ✅ built (2026-10-26, branch `pitch-range-law`, merged to `main` 2026-10-27 (`3c67b218`), released in 2.23.4), heard on the board 2026-10-27

Spec `docs/superpowers/specs/2026-10-26-pitch-range-law-design.md`. This was
the open thread left by the melody-reachable round (its §2.2). The design pass
found that the old measurements ("ambitus peaks at RANGE 0.5, 54.2 % clamped at
1.0") came from small probe seeds, and that with the instrument's own lane seeds
RANGE 0.5 is the *worst* position: `apply_range` is the centred width law plus
an upward tent (spec §3.1), and a note deck at noon sat on the top of the span.

What landed:

- `apply_range_centred` (`engine/mod/range.h`): on a note lane RANGE is a pure
  width, `v·r`; `ModLane::_ranged` picks it on `_note_lane()`. The SAMPLER's and
  the BBD's PITCH lanes and the texture lanes keep `apply_range`
  (`109f57b7`, `3bc09a58`).
- `reflect_unit` (`engine/util/math.h`): a note deck's pitch sum
  `base + mod + (TUNE − 0.5) + offset` is reflected into [0, 1] instead of
  passing two clamps; `ctrl_identity` re-baselined (`ce20fb00`).
- The control law writes PITCH base 0.5 on every non-BBD tick, so a deck that
  visited BBD comes back centred (`695ff3e4`).
- Seven render scenarios got PITCH base += min(r, 1 − r) to keep their register;
  the gotcha about keeping a PITCH base low is retired (`f51d2cdc`).
- Measured through the tests (`tests/test_pitch_range_law.cpp`): one-note
  phrases at noon 53.0 % → 5.0 %, rail notes 69.9 % → 0.1 %. FORM_A and FORM_B
  left the sample-bound group of `test_param_impact`.

**A9, the listening pass, is done.** On 2026-10-27 Bastian heard the 2.23.4
play image (`7130d13`, `SHELL_PANEL_SCAN=1 SHELL_KEYS_NC=1`) on the Rev A board
and accepted it (*"ja passt ist abgenommen"*), so both of the spec's defaults
stand by ear: **D1, the centre at semitone 18**, and **D2, no floor**;
`docs/by-ear-decisions.md` records them as heard. `bench/` must rebuild on its
next run.

### LED feedback — what the instrument shows ✅ built (2026-08-16), ⏳ four constants owed to real hardware

Opened 2026-08-16 by the owner — the panel should say more about what is
happening — and closed the same week: spec, plan, build, released in 2.21.5.
The detail is under "LED feedback" in "Done"; this entry stays here only as the
pointer, because what it left open is not a round. Four by-ear constants need
Bastian's eye on a real plate, and the 8:1-versus-16:1 mux width is still open
(`docs/hardware/io-budget.md` §6) — which is why `duty()` takes the step count
as a parameter instead of a constant. **Since 2026-10-18 the width is settled in practice:** `kLedSteps` 8 on the block-rate latch, not the mux width (see the 2026-10-18 P6b-2 entry in the M6 section).

### FEED — coupled feedback-FM drone engine ✅ built and measured on hardware, ⏳ untuned by ear

Queued 2026-08-17 from the ambient-engine brainstorming, specced 2026-08-18 and
built 2026-08-19. The detail is under "Done"; this entry stays here only as the
pointer, because one of the three things this section promised is still open —
the listening pass. P is decided at 6 pairs and the engine is measured on the
Patch Submodule; seventeen by-ear constants are still first-try.

What the SWARM round left behind for it held up. The fixed-bank-per-deck shape
was copied. Its "the kernel row alone sizes the bank too generously" lesson is
exactly why `inst_feed_engine_worst` exists beside `feed_pairs` rather than
instead of it. **The denormal question is no longer open**: it was measured on
this engine and it bit — an idle deck cost 1.65× a sounding one until
`kArriveEps` and `SvfLp::FlushDenormals` ended it. Note what that does *not*
close: nothing in this repo sets FTZ/DAZ, so the instrument-wide question below
stands.

The cost question this section said the round had to settle — whether the
chaotic end needs oversampling — was deferred by the plan rather than answered,
and it stays deferred: round 1 ships the two stabilizers (the Plaits two-sample
feedback average and the Braids pitch-dependent attenuation) and no
oversampling. If the by-ear pass reports aliasing, 2x is a rebuild and a
separate round, decided on a measurement instead of a fear.


### AIR — noise/formant texture engine ✖ withdrawn 2026-12-10

**Built 2026-12-09, withdrawn by ear 2026-12-10; a failed engine, not a
parked one.** Bastian played it in Rack and found it not playable: the noise
wears on the ear within moments, with or without a filter, and the variants
that took the noise out sounded like the Karplus string BODY already has. It
never reached `main`. The write-up, with what was measured and what outlives
the engine, is
[`docs/attic/2026-12-10-air-withdrawn.md`](attic/2026-12-10-air-withdrawn.md);
the code is in the tag `attic/air-2026-12-10`. No AIR successor is queued.
What follows is the section as it stood, kept as history.

Queued 2026-08-17 from the same brainstorming, and restored here 2026-08-18 for
the same reason as FEED. The air layer: filtered noise through a resonant bank —
wind, breath, vowel colours — texture without sample material, which today only
the sampler provides and only when fed.

One finding from the SWARM rounds points straight at it: the vowel-shaped
spectral character cost about **2.5× a plain block through denormals alone** —
in an additive partial bank, not in a filter bank, so it is a hint and not a
transferable figure. But an engine whose whole premise is quiet resonator
states settling toward zero meets that question before it meets any other, and
nothing here sets flush-to-zero yet.

Ordered before M5k (ZAP).

**2026-12-09: specced and planned, not built.** The brainstorming round ran
with an audition of two topologies (a resonator bank and noise-driven comb
filters with a formant stage, ten renders); Bastian chose the combs by ear.
AIR is a melodic engine — tuned breath and vowel: K feedback combs on the
chord tones, one knob from wind to tone (FOCUS), one for the vowel (VOWL),
its own noise as the only excitation in round 1.
Spec: [`2026-12-09-air-tuned-breath-design.md`](attic/2026-12-09-air-tuned-breath-design.md).
Plan: [`2026-12-09-air-tuned-breath.md`](attic/2026-12-09-air-tuned-breath.md).

The denormal question above is answered for this topology on the desktop: a
sleep gate (envelope idle and comb sum under 1e-6) leaves 0 subnormal samples
over 60 s without clearing the lines. What is **not** known is whether it fits
Rev A: K is decided by a board measurement in the plan (Task 9), not by the
audition's 8, and the lines (32 KB per deck at K = 8) do not fit the free AXI
RAM, so they are host memory. Still Bastian's to decide: the ENG slot order
(the plan puts AIR at slot 4, BBD and Sampler move up), the captions, and the
by-ear list of spec §10.

### M5k — ZAP ✅ built (2026-12-22, released in 2.24.0), measured on Rev A (2026-12-23)

A clicks-and-blips rhythm engine: one mono voice, twelve sounds per kit, eight
kits, the sound chosen by the beat and swapped by the phrase, a mutation per
hit, and a glitch buffer plus a squash compressor in front of the deck's echo.
Redesigned 2026-12-22, because the July slot law (scale degree picks the sound)
leaves half of the phrases without a kick since the RANGE law of 2026-10-26.
Built on branch `feat/zap-engine` (ENG slot 4) and kept by ear on 2026-12-22, with banks
and SQSH reworked the same day (`docs/by-ear-decisions.md`). A second voice for
the kick is off: the hard cut does not bother him. On Rev A a ZAP deck costs
about a third of a SYNTH deck (`docs/hardware/zap-measured.md`). GLTCH was
reworked into rhythmic figures on 2026-12-23 at his request and kept.

Built the same day, merged 2026-12-23, released in 2.24.1, not heard yet: on a ZAP deck
VARY develops the rhythm, REC is HOLD, SHFT + REC goes back, and GLTCH has three
more figures, Ghost, Rise and Ping
(`docs/superpowers/specs/2026-12-23-zap-evolve-design.md`, plan of the same name).

Built and merged 2026-12-23, flashed on Rev A, released in 2.24.1, not heard yet: ROOT's note names are the notes that sound (C
used to play an A), SHIFT + a turned knob clears that knob's modulation, and
SHIFT + TUNE puts a SYNTH, WAVE, BODY or FEED deck on its root and holds it.
SHIFT + ROOT turns ROOT and sounds each new root. In
Rack the same sits in the knobs' right-click menu
(`docs/superpowers/specs/2026-12-23-shift-turn-and-root-tuning-design.md`).

Spec: `docs/superpowers/specs/2026-12-22-zap-rhythm-engine-design.md`
Plan: `docs/superpowers/plans/2026-12-22-zap-rhythm-engine.md`
Superseded: `docs/superpowers/specs/2026-07-18-zap-percussion-engine-design.md`

### M5l — PULL ✅ built, HW placement settled, ⏳ no listening pass

Chord gravity between the two decks, using the existing scale, root, and chord
layers. Queued as deliberately the last engine milestone before M6, and built
out of table order — 2026-08-22, ahead of AIR and M5k — because it needed no
new engine id and no brainstorming round; the spec had been sitting ready
since 2026-07-19. The detail is under "Done"; this entry stays here only as
the pointer.

Spec: `docs/superpowers/specs/2026-07-19-pull-chord-gravity-design.md`

### Lane crossover & mirror lanes ⬜

Two ideas from the 2026-08-22 dual-deck brainstorm, promoted to the roadmap the
same day. They open the one cross-deck layer that is still unconnected: the
modulation lanes (today only audio and the rhythm view travel between the
decks). **Lane crossover** makes a deck's lane output a selectable modulation
source for a target on the other deck; **mirror lanes** lets a deck follow a
chosen lane of the sibling inverted or phase-shifted — deterministic
call-and-response next to DRIFT's stochastic anti-correlation. Both sit in the
same mod-glue and should be specced together; they are not yet ordered into
the milestone sequence. **No spec — needs a brainstorming/spec round.**

Source: `docs/superpowers/specs/2026-08-22-dual-deck-brainstorm.md` (the full
twelve-idea list, including what was deliberately left off the roadmap).

### M6 — Hardware prototype ⬜ (after M5l; bring-up under way on the test coupon)

An instrument of its own, built on a **Daisy Patch Submodule**: a thin shell
hosting `engine/`, plus the physical surface around it — controls, LEDs, CV +
gate + V/Oct + clock I/O, and preset persistence. **First milestone that runs on
hardware.** *Status 2026-09-28:* the panel exists as a Rack design study (the
`FireflowHW` module, still labelled `DRAFT`); the control electronics are being
measured on a test coupon (`hardware/coupon/`, built 2026-09-17) with the probe
firmware in `shell/`, in five rounds so far — the dated entries below, newest
first. The firmware that scans a whole panel and plays the engine is not
written yet. (Until 2026-09-28 this paragraph said "No firmware of it is
implemented", and the heading said "needs a new spec".)

**2026-08-07 — the submodule is measurable without a debug probe.** The bench
has a second transport (`--transport usb`): `dfu-util` loads it through the
Daisy bootloader and it reports over USB-CDC, so a board with no SWD pins
soldered on can be measured with nothing but the cable that powers it. Proven
on the Seed against its own known number; the submodule run itself still waits
on a board switch in the bench. Two defects surfaced on the way, and both were
in the **shipping** firmware rather than only in the measuring tools: the WAVE
bank sat on the bootloader's app address, and DTCM-resident code had no load
address in SRAM. Neither was visible while a probe was always attached.
USB-CDC costs 0.66 % of the block budget — measured, explained, and it cancels
when like is compared with like. See `bench/README.md` ("Two transports") and
`docs/bench/2026-08-07-transport-semihost-vs-usb.md`.

**The existing shell specification is superseded**
(`docs/superpowers/specs/2026-07-12-spotykach-firmware-shell-design.md`). It was
written for Spotykach's fixed panel and assumes that device's surface throughout
— its pads, its three 3-position switches, its LED ring, its CYCLE control. With
the Spotykach port cancelled, none of that is given any more, and the panel is
now a design question rather than a constraint to fit.

What survives from it is the interaction logic, and it is worth reading for
that: release-based tap/hold gestures, the edit-layer model, preset persistence,
and the deferred scale gestures (ALT-hold inspect, ALT+TUNE scale select,
ALT+PITCH-pad mode cycle) are all independent of which knobs exist. What does
not survive is every mapping onto a specific control.

So M6 now decomposes into two pieces, in order:

1. **Panel design** — decide the prototype's control surface. The reduction
   round is **cancelled**: the envelope spec
   (`docs/superpowers/specs/2026-08-08-fireflow-hardware-envelope-design.md`)
   fixes the hardware at **60 HP with the full control set** (82 runtime
   params on 80 physical positions, BEND sharing ATTACK's knob, as counted on
   2026-08-08). **The built panel now carries fewer**, because the rounds below
   merged controls rather than only moving them — `gen_hw_panel.py` prints
   `params=69 inputs=12 outputs=6 lights=19 panel=60HP` today, and that printed
   line is the number to quote, not the envelope's. What this step called for
   when it was written — a **regrouping** pass, bounded, tested in Rack via the
   hardware-mode panel generator (`host/vcv/res/gen_hw_panel.py`), max. 3
   rounds, static labels enforced from round 1 — **has since happened, three
   times over**: see the three rounds below, and the closing line under them.
   The parked hardware-placement questions from
   earlier milestones (M4.10's COLOR placement, the BBD deck's contextual
   VOICE row, the per-deck SEND) come due in this round — as placement, not
   as cuts.
2. **Bring-up** — the shell itself, against the panel decided in step 1.

**2026-08-10 — the regrouping round.** The regrouping spec
(`docs/superpowers/specs/2026-08-10-hw-panel-regroup-design.md`, plan
`docs/superpowers/plans/2026-08-10-hw-panel-regroup.md`) landed on `main`
2026-08-10 (`4981c96`) and shipped in **2.21.1**: hardware size
classes decoupled from the VCV widget kind (18 big / 46 small), the seven
engine-grounded groups from §2 replace the old orbit cut, eight CV inputs
land under the four big knobs they drive, MOD/SHIFT are reserved pads, the
LED field is fixed at 20, and the SD cutout has its position.
`hw_panel_guard` proves the generated panel and header against the spec's
coordinates and keep-outs.

**Two further panel rounds followed it, and the round cap did not bite.** The
envelope spec's "max. 3 rounds" counts freeze breaks *after* the hardware is
ordered; nothing is ordered, so rearranging still costs nothing (redistribution
spec, preamble to §1).

- **Redistribution** — spec and drawing 2026-08-10 (`90572ed`, nothing
  implemented at the time), generator in **2.21.2**. The regrouping round had
  found the groups but left them where the screen draft put them: the plate was
  **28 % occupied**, with two 19.5 mm holes beside the centre column and a
  bottom fifth at 15 %, because one deck used 96 mm of the 127 mm it owns. This
  round redistributes — a group is a block of two rows with a constant internal
  pitch, so slack collects between groups as a capped gutter instead of tearing
  groups apart; ENGINE becomes a five-zone detented pot at the head of VOICE and
  retires ten LEDs; RATE and VARY join STPS and SONG in the deck's time group;
  knob caps grow a millimetre, which is what finally clears the void gate. Its
  2026-08-15 addendum places PACE beside MORPH, moves CHOKE into the status
  strip and puts SCALE and DRIFT on the CLOCK grid. Spec
  `docs/superpowers/specs/2026-08-10-hw-panel-redistribution-design.md`.
- **Plate design round 2a, "Technical Blueprint"** — **2.21.3**, 2026-08-15.
  Colour, texture, frames and lettering only; **no control moved and the
  geometry guards are untouched**. A dark anodised plate in three tinted zones,
  an airflow/ember silhouette printed underneath, and one fixed raster of
  drawing frames with numbered legends, cut from a list rather than hand-placed
  and sized against the *real* bodies (12 mm and 8.8 mm pots, 6.2 mm jacks).
  Three same-day fixes finish it: frames hug their own ink with equal air above
  and below and 3 mm between rows, one caption distance for every control
  (3.6 mm, read off the small pots — 51 of the 69 params — so the common case
  does not move), and the MOTION/VOICE/TIMING band on three knob lines instead
  of the five it had drifted onto under four guards that could not disagree with
  each other. **Three of the round's findings are about Rack, not about the
  drawing**, and each came from rendering the module rather than reading the
  file: NanoSVG drops `<mask>`, so the silhouette fade is baked as a gradient
  overlay; `objectBoundingBox` gradients made Rack paint deck A's overlay
  opaque while its mirror rendered fine, so every gradient is in millimetres
  now; and Rack's 8.03 mm `PJ301M` body buries lettering that a real 6.2 mm
  jack clears — now a guard of its own, beside the plate body and the layout
  clearance circle. Four new guards in total, each shown red once.

- **Two fixes after the rounds, both 2026-08-23** — **2.21.8** gave PULL a real
  GLOBAL slot by re-pitching that row to four (13.0 mm kept, the three existing
  knobs each 6.5 mm left so the four re-centre); **2.21.9** put FILT back at
  r = 8.5 and rebuilt the row around it. FILT had been shrunk on 2026-08-19 for
  raster and not for room: at r = 8.5 it needs 14.5 mm to a small neighbour and
  the row it shared with TIMB and DPTH runs on 13. Landing it big at the end of
  that row solved the clearance and broke the group instead, so **the row
  changed rather than the knob** — VOICE's lower half is now small-BIG-small
  with FILT centred, the same figure TIDE/MRPH/PACE has had in TIMING since the
  graphics round (body gaps 5.60/5.60, frame air 10.72 either side), chosen by
  eye against three alternatives. VOICE had been the only two-row group running
  on three heights. The same release pulled the FIREFLOW wordmark and the
  "60 HP" legend off the plate while the branding is redrawn, and the guard now
  asserts both words **absent** so a stale SVG cannot put them back.

Step 1 is closed as far as the drawing goes; **step 2 (bring-up) still has no
spec and is next**, and no hardware is ordered. *(As of this entry's date. Both
changed: the coupon was ordered 2026-09-02/03 and built 2026-09-17, and each
measurement round since has its own spec — see the dated entries from
2026-08-30 on.)*

**2026-08-21 — the form-factor question is closed: one brain, one module, two
shells.** A concept round examined splitting FireFlow into two or three
Daisy-based modules (deck A / deck B / master) and rejected it: the cross-deck
coupling — CHOKE, mutual delay ducking, the BBD engine's audio-rate neighbour
bus, shared transport, and PULL (built 2026-08-22, after this note) — is the
product identity and only exists on one chip. M6 stays the 60 HP module; the
desktop feel the split was reaching for becomes a **shell decision** (Mother-32
pattern: stage 1 an
off-the-shelf ~62 HP case whose 1U row carries line-out/phones/MIDI, stage 2
an optional dedicated powered shell, later, as its own project). Two
constraints bind the bring-up spec: the jack set must be usable with no rack
neighbours (MIDI-clock question lands there), and headphone/line-out stay off
the 60 HP panel. Decision note:
`docs/superpowers/specs/2026-08-21-m6-one-brain-two-shells-design.md`.

**2026-08-16 — step 2 has one obligation nobody had costed: the ADC mux scan.**
The panel's 65 pot channels reach the MCU through 16:1 muxes whose address and
enable lines hang on the 595 chain — the topology that costs zero GPIOs and is
the reason the 4-bit SD slot fits at all (envelope spec §2). **libDaisy cannot
drive that.** `AdcChannelConfig::InitMux` takes three address pins
(`MUX_SEL_LAST == 3`, `adc.h:34-40`), clamps the channel count with
`mux_channels_ = mux_channels < 8 ? mux_channels : 8` (`adc.cpp:183`), and
initialises the address lines as GPIO outputs it drives itself
(`adc.cpp:185-191`). Stock, that is 8:1 on real GPIOs: **4 sense pins × 8 = 32
channels against 65 needed**, and the three address GPIOs would have to come
from a pool the SD slot has already emptied. The `AdcHandle` DMA scan stays
usable; the channel switching has to be written for this project, and its CPU
cost is unmeasured. The rest of the I/O budget does fit, with slack in every row
— the full four-resource balance is in
[`docs/hardware/io-budget.md`](hardware/io-budget.md) §3.

**2026-08-23 — that obligation is now planned, and it splits in two.** The
expensive half is the settle time per channel (Phase-0 Task 6 step 5b): it
needs a 74HC4067, a pot and jumper wires on the table, it decides 8:1 against
16:1 and the capacitor at `COM`, and it waits for the parts. The cheap half
needs no panel and no mux at all — a periodic bit-banged burst on the four
production chain pins (B7, B8, D1, D10) of the submodule that has been on the
desk since 8 August. It answers two things the CPU percentage does not: **where
the scan runs** — nobody had asked whether it must sit in the audio callback,
and a foreground scan paced at one step per block never enters the
`CpuLoadMeter` at all — and **whether the burst moves the block-rate tone**,
which is the one outcome no amount of CPU saving fixes. What hangs on it is
whether the co-controller from io-budget §6's fallback path goes into the
control-PCB schematic, and that is decided before the board is ordered or not
at all. Plan:
[`docs/superpowers/plans/2026-08-23-mux-scan-placement-probe.md`](superpowers/plans/2026-08-23-mux-scan-placement-probe.md).

**2026-08-23, later the same day — the CPU half is measured and it is a
non-event.** Six runs on `patch_sm 3859386B3330` at `-O3`, capture
[`docs/bench/2026-08-23-978cbaf-shell-mux-placement.md`](bench/2026-08-23-978cbaf-shell-mux-placement.md).
32 bit-banged chain bits plus four ADC reads **per block** sit below what the
measurement resolves: run-to-run spread inside one image is 0.03 points, and
the callback variant's "surcharge" comes out at −0.10 on `max`, i.e. negative
and therefore not physical. Against the 2.9-point reserve that is a non-issue
by more than an order of magnitude. **And the placement question has an
answer:** the foreground scan hit `steps=2500` against `blocks=2500` in both
runs — not one step opportunity missed — with callback load on the baseline. The
scan does not have to live in the audio callback, and outside it never touches
the audio budget. One correction that came with it: the shell's 8 Aug baseline
of 62.78 % avg is history, not a comparison partner — the same operating point
now runs at 74.33 %, because FEED and everything after it landed in between.
**Still open:** the settle time per channel.

**2026-08-23, the audio half — and it reverses the plan's expectation.** Same
day, submodule `385138563330` with the 3.5 mm jacks, seven captures at a fixed
interface gain, analysed with the new `tools/blockrate_fft.py`; same capture
file, findings 4–5c. **The callback does not move the block-rate tone** — the
500 Hz harmonic series sits at −60.7 dBFS with the scan against −60.6 without,
one number. **The foreground raises it 7.3 dB**, and only it: the rest of the
spectrum is identical across all three images (−56.2 to −56.9, no trend), so
the extra level is the artifact and not the floor. Resolution 0.15 dB.

**The verdict is therefore the opposite of the one the plan was braced for: the
scan goes in the audio callback.** It costs nothing measurable there and it adds
nothing measurable there, while the placement that was supposed to be the safe
fallback is the one that degrades the output. With that, **nothing drives the
co-controller any more** — not the CPU reserve and not the tone — so it stays a
fallback and need not enter the control-PCB schematic. Both halves ran with
floating chain pins, so the callback null is a lower bound and wants repeating
once a real 595 chain hangs on B7/B8/D1/D10.

**A separate finding fell out of it.** With the scan switched off, the 500 Hz
harmonic series sits at −60.8 dBFS, **9.2 dB under the program** over a 30 s
window, and is audible as a standing tone with the synth signal distorting on
top. Its level held inside −60.2 to −61.2 across twelve captures, three images
and both states of the MAX11300 module on the desk — it follows the interface
gain and nothing else, which is the 8 Aug "not in the samples" result from a
third angle. That artifact is undiminished and still unexplained; this capture
only proves the mux question is independent of it. It now has a rig and a
number; it needs its own session.

**2026-08-23, evening — that session ran, and the tone turned out to be three
sources** ([`docs/bench/2026-08-23-978cbaf-artifact-triage.md`](bench/2026-08-23-978cbaf-artifact-triage.md)).
The 500 Hz series is tied to the audio block: stop the audio and it drops 30 dB
to −92.9 dBFS. The loudest component is not it at all but a **6.35 kHz switcher
cluster from the MAX11300 breakout** — 38 dB ablation, and 31 dB louder after the
module was pulled and re-seated, which is how it became audible in the first
place. USB's start-of-frame is measurable at exactly 1 kHz and thirty decibels
under that. Nothing changed pitch; a louder source was uncovered when a quieter
one stopped. **The lead worth following:** two images running the same engine at
the same operating point differ by 15.5 dB in the artifact, and their callbacks
differ by two cycle-counter reads — so the difference is in the binary, not the
code path, and the discriminating build is one image with `CpuLoadMeter` linked
but never called.

**And one hardware fact that cost an hour to establish.** Pulling the MAX11300
module off the desk rig makes the engine inaudible at the jack and re-inserting
it brings the sound back — same image, same md5, nothing else changed. The
firmware meanwhile reports **74.33 % avg / 76.68 % max**, i.e. identical to the
baseline it printed on the *other* submodule, so nothing about the engine is
involved. Whatever that module provides electrically, the control PCB has to
provide on purpose; what it is has not been traced. *(Superseded 2026-09-28:
the MAX11300 is struck from the instrument — it was only ever on this desk
rig — and the test coupon plays the engine audibly without it, so this is a
fact about that rig, not a requirement on any board.)* A by-product worth keeping:
those two figures are a 0.02-point reproduction of the CPU baseline across two
different Patch Submodules.

**2026-08-30 — the settle time is calculated, and it decides the pot value.**
The remaining open item on the mux (Phase-0 Task 6 step 5b) was waiting for a
74HC4067 on the desk. Its paper half is now done —
[`docs/hardware/settle-budget.md`](hardware/settle-budget.md), from
[`tools/settle_budget.py`](../tools/settle_budget.py) with a guard beside it.
**This is arithmetic and not a measurement, so 5b stays open**; what changes is
that 5b is no longer a bisection search but a prediction to confirm: at 10 kΩ,
nothing fitted at `COM`, `SPEED_16CYCLES_5`, a channel change must read clean
1.6 µs after the address is written. Four results outlast the round. **The
capacitor at `COM` goes away entirely** rather than getting smaller — every
fitted value is worse than none, which resolves the envelope spec's "≤ 1 nF or
gone". **The pot value is a real decision, and it lands on 10 k**; at 50 kΩ the 16:1
falls off a cliff, and the only argument against 10 k — that 65 pots stand
~21 mA on the 3V3 rail — did not survive the datasheet: Patch SM Table 1 gives
3V3 Output = 500 mA, so the pots are 4 % of an absolute-maximum figure (the
module's own draw comes out of the same budget and is stated nowhere, so the
claim is "21 mA is not the problem", not "479 mA are free"). Two side findings
came with it: Electrosmith's own potentiometer example names an Alpha 9 mm
Linear **10K**, i.e. the vendor's reference design lands on the same value
independently; and the note *"When using ADC_9 to ADC_12, use +3V3 OUT (A10)
instead of +5V OUT (A6)"* closes the idea of sparing the module's regulator with
a local 3.3 V one — `ADC_9`–`ADC_12` are exactly the four sense pins, the
conversion is ratiometric to the ADC reference, and a second regulator's
difference from it would arrive as gain error and noise in every reading. **It is charge redistribution from the previous channel
that sets the sampling window, never the ADC's charging rule** — which is also
why libDaisy's mux path discards a conversion — and it makes the libDaisy
default of 8.5 cycles too short in every configuration. **Timing does not decide
8:1 against 16:1**; that stays a question of availability, price and 595
outputs. One number in circulation is corrected on the way: the "~15.6 Hz per
channel" of the 2026-08-23 capture is right for the one-step-per-block pacing
that was measured, but a *complete* sweep fits in 0.16 of a block at 10 kΩ (that
fraction predates the ADC-clock correction; `settle-budget.md` §4 finding 6 now
computes 0.14 of a block on the 8:1 and 0.20 on the 16:1 from the measured
6.146 MHz — see the 2026-09-18 update below. The ~500 Hz ceiling this sentence
draws from it is unchanged), so
the design's ceiling is the block rate — ~500 Hz per channel. The capture is
left as written; it is an honest record of its own experiment.

**Update, 2026-09-18 — the paper round has now been answered on the coupon, and
two of its numbers did not survive.** The ADC clock the model derived from PLL3
is wrong by a factor of two: **6.146 MHz measured, not 12.29**, which moved every
sampling window and every sweep duration in
[`docs/hardware/settle-budget.md`](hardware/settle-budget.md). libDaisy's
8.5-cycle default is *exactly enough* at 10 kΩ with nothing at `COM` and too
short everywhere else — not "too short in every case" — and the 16:1's cliff
sits at 100 k rather than 50 k. The 10 k decision is unaffected; it never rested
on the cliff. What the board itself said is a document of its own,
[`docs/hardware/settle-measured.md`](hardware/settle-measured.md): true settle
**1.3–1.5× the model** across three independent pairs, coherently rather than as
scatter, and — worth more than the settle time — that on this board a settled
multiplexer channel **does not hold still**. The criterion is met, every
per-point mean past the knee sitting inside half an LSB of 12 bit of its own
reference; what the board does not deliver is a settled region tighter than
that, and it wanders 8–12 counts peak to peak, still doing so at the end of the
12.8 µs grid the probe looked over. The limit
is repeatability, not settling time. One board, two sessions; §8 of that
document says what would strengthen it.

**And the same day settles where 5b gets confirmed: on the test coupon, not on
a breadboard.** The model is linear in the node capacitance and a jumper-wire
node is an unknown multiple of the 65 pF it assumes, so the prediction has no
defined value there; for crosstalk and for noise beside the audio path a
breadboard pass would not even be conservative. That is where the envelope spec
always put this measurement — what changed is that the paper round removed the
three layout decisions that used to be blocked behind it, so the coupon is no
longer waiting on anything. §5 of the envelope spec now carries the eight-point
list the coupon has to satisfy **before** layout: both chip footprints rather
than the inherited "4067 chain", an unpopulated `COM` cap footprint so the
"fit none" result can be cheaply falsified, a probe point on `COM`, 10 k and
20 k side by side on one mux, the two neighbours hard-wired to the rails that
5b's rig needs, fixed-divider reference channels that separate a noisy scan
from a noisy pot, the real 595 chain on `B7`/`B8`/`D1`/`D10`, and the supply
topology as a switchable 0 Ω link rather than a second board variant. Two rules
come with it: populate copies rather than reworking one board — the fab ships a
handful either way — and jumper the digital side freely but never the `COM`
node or the audio path, where a wire is a component and not a connection. The
breadboard build in Task 6 step 5 keeps its place as the bring-up rig for the
scan firmware, which still has to be written; it is not a measuring rig.

**2026-08-30 — the coupon schematic exists, is proven, and survived its first
review round** (`hardware/coupon/`, commit `23beab4`). The coupon is generated,
not drawn: `scripts/design.py` holds the channel plan, `scripts/netlist.py`
wires it by pin NAME through the symbol libraries, and `scripts/build.py` is
the proof chain — the load-bearing check is KiCad's own exported netlist
compared node for node against the intent, plus zero drawing collisions and an
ERC run that is down to three violations, each explained in
`proof/review.md` §5 (all three are the vendored Patch SM symbol naming pins
after their default peripheral; `hardware/lib/README.md` records the trap).
All eight §5 points of the envelope spec are wired, and the measured channels
sit as 5b's rig demands: CH2 (10 k) and CH6 (20 k) on the 4067 between
neighbours hard-tied to opposite rails — which on this package are also
physically adjacent pins — and the same shape once more on the 4051. The
same-day review round changed three things, one of them a real defect: the
audio jack had the mono `AudioJack2_Ground` symbol on the stereo SJ1-3513N
footprint, which put `AUDIO_R` on the **sleeve** pad and the symbol's ground
pin on **no pad at all** — a symbol-to-footprint defect that no netlist-level
check can see, found only by resolving the symbol's pin numbers against the
footprint's pads; it is now `AudioJack3` with the sleeve on `AGND`. The
Eurorack header became a shrouded IDC box header — the notch, not the pinout,
is what makes a reversed (±12 V swapped) or row-shifted plug impossible — with
pins 7/8 still open and the rationale corrected: the A-100 standard grounds
3–8, +5 V exists only on the 16-pin connector's 11/12, so the open pins are
cheap insurance, not a standard hazard. And the SM's two 2×10 sockets are on
the BOM as purchase-only line items (no footprint of their own — the 40 holes
belong to the `DAISY_PATCH_SM` landing pattern), because without the line item
"removable" meant "soldered in". A second desk round on 2026-08-31 closed
three of the open items. The pot question is settled **for Alpha**: the two
footprints were compared pad for pad out of KiCad's own library — pins 1/2/3
are identical (2.5 mm in-line, 1 mm drill) but the support lugs are not (Alps
slots at x 7 mm, y −1.9/6.9; Alpha lugs at x 7.5 mm, y −2.3/7.3), so an Alpha
pot does not enter the Alps footprint. The coupon now carries
`Potentiometer_Alpha_RD901F-40-00D_Single_Vertical`, which matches the part
the note always named. That also answers the 20 k question: linear 20 k in
9 mm vertical is a real Alpha part (`RD901F-…-B20K-00D`), stocked as B20K by
Tayda, Thonk and Exploding Shed — the shaft variant (round metal vs T18
knurled) is a panel decision the coupon does not have to make.
**[Corrected 2026-09-03: the stock half of that sentence is wrong. Checked at
the shops — Exploding Shed lists no B20K at all and its B10k is sold out;
Thonk has B10K but no B20K. Only Tayda appeared to carry it, and its page
refused to load. The part exists; three named shops stocking it was a desk
claim that did not survive being looked up. Moot in the end, see the
2026-09-03 paragraph below.]** And the four
10 µF bulk caps are now "10u 25V" on the BOM as one line item (e.g. Samsung
CL21A106KAYNNNE, X5R 0805 25 V): the ±12 V pair needs the rating, the 3V3
pair rides along; X5R at 12 V bias keeps roughly half its capacitance, which
is fine for bulk behind the 100n decouplers. The proof chain was re-run and
stayed green. **Still open before the fab/parts order goes out:** measure the
actual bus board (pin 1/stripe against −12 V, 3–8 against GND, and what
really sits on 7/8) — the one connection here from convention rather than a
datasheet; and the Patch SM land-pattern dimensions remain Electrosmith's
numbers, unproven until a module sits in a real board.

**2026-09-02 — the coupon layout is generated, proven ten ways, and Gerbers
exist.** `hardware/coupon/` now carries the physical board alongside the
schematic: `scripts/placement.py`/`routing.py` hold every part's position
and every signal track as data, `scripts/check_layout.py` measures the
layout spec's five analog rules from the saved artifact, and
`scripts/build_pcb.py` is the proof chain -- net comparison, courtyard and
module-shadow placement sanity, plane connectivity, stitch-copper hygiene,
ratsnest, the five analog rules, a final DRC pass, and render + Gerber/drill
export, ten steps, all green from one clean run. **The proof chain's own
determinism gate was the real work of this task, and it closed stronger
than planned.** Even with no source edit at all, two runs re-emitted
`coupon.kicad_pcb` reordered against each other -- a fix-round probe
measured 26226 changed lines between two unseeded builds of the identical
committed source; splitting the file into its 708 top-level items traced
this to `pcbnew` storing footprints, per-net track/via segments and the
zone filler's own bookkeeping in containers ordered by each item's UUID,
and every run mints fresh random UUIDs. `pcbnew.KIID.SeedGenerator()`,
called once before `kipcb.new_board()` creates anything, reseeds that
whole sequence, and two from-scratch builds under the same seed came out
**byte-identical** -- not the weaker same-property fallback the brief
allowed for if byte-stability proved unreachable. (The other 32 generated
files -- gerbers, drill, both PNGs, the DRC reports -- still show as
modified on every run regardless of the seed; that part is timestamps
only, `git checkout --`-safe, not the gate's subject.) DRC is clean except
two accepted classes, both silkscreen warnings from KiCad's own default
reference-designator placement (`silk_overlap` 94, `silk_over_copper` 25)
-- spec Section 7 puts silkscreen artistry beyond references and channel
numbers explicitly out of scope, `scripts/build_pcb.py` gates on exactly
that accepted set so any new class still fails loud, and `review.py`'s
Layout section now shows the same two classes with their reasons, sourced
from that same accepted-class dict rather than restated by hand.
`scripts/review.py` grew a "Layout" section (placement table, the four
numeric analog-rule measurements against their limits) and
`hardware/coupon/README.md` now exists, fixing `design.py`'s long-dangling
"see README" comment with the layer/zone map, the two-interpreter build
chain, and the order rule. **Two measured deviations
carry forward, deliberately ungated and written up in both the review sheet
and the README** rather than fixed here: three of the eight 0R neighbour
ties sit 20.6-22.8 mm from the mux pin they carry instead of "directly at
the pin" (their only F.Cu approach also carries the 8:1 mux's enable route),
and five of the six address/enable-bus nets cross the moat 70-74 mm from the
star point `JP_GND` instead of beside it, because they originate at `U_SR1`
in the far-west digital column rather than near `JP_GND` on the far east.
Both share the same unattempted fix -- re-pitching the 8:1's column and its
west approach. **What still blocks the order is unchanged and needs hands,
not a screen:** the Eurorack bus board (pin 1/stripe against −12 V, 3–8
against GND, what sits on 7/8) and the Patch SM land-pattern dimensions,
neither measurable from a generated file.

**2026-09-02, later — the bus-board blocker is half a paper question, and
that half is now read rather than assumed.** The connector has a datasheet,
but an IDC 2x5 box header's drawing is mechanical: pitch, shroud, pin-1
marker, nothing about rails. The pinout is Doepfer's A-100 standard, and
reading it out **does settle pins 7/8**: the 16-pin ribbon runs in pairs —
−12V, GND, GND, GND, +12V, +5V, CV, Gate — and the 10-pin connector is that
ribbon's first ten conductors, so 3..8 are all GND and +5 V appears no
earlier than 11/12. Doepfer's own page carries the assignment only as an
image; its text confirms just the shape, that both variants carry
−12V/GND/+12V and that +5 V, CV and Gate exist only on the 16-pin version.
`netlist.py`'s comment already had this right; `review.md` §3 did not — it
justified leaving 7/8 open by "some bus boards carry +5 V there," which is
not what the standard says and for which no source was found. **The pins
stay open**, for the weaker and correct reason: insurance against a
non-standard board, at a cost of two ground pins. **The measurement itself
does not go away, it shrinks to a confirmation** — never trust the red
stripe, meter the rails, and boards that deviate are real (Cwejman reversed
the pinout outright, so a standard cable applies reverse power). **A second
check came out of the round:** Doepfer recommends against keyed headers on
bus boards, strongly enough to void warranties, because mis-keyed boards and
cables are common — so this coupon's shrouded header is a deliberate
deviation, buying the impossibility of a rotated plug (±12 V straight into
the Patch SM) at the price that a differently-keyed cable will not seat at
all. Check the cable's key alongside the rails. **Which raised the obvious
follow-up, and it was measured rather than assumed:** a probe over the
committed `coupon.kicad_pcb` reports the notch as a 4.10 mm gap in the
shroud's *west* inner wall, centred on y 27.08 — the pin-5/6 row, the
header's own centre — so it faces into the board, with pin 1 in the column
on the notch side. Nothing is placed west of the header between y 17 and
37, and the four flat parts east of it on x 96.5 pass under a plug that
rests on the shroud, so the ribbon folds either way: 6.3 mm to the east
edge or out over open board. The notch direction was never a free choice
anyway — the footprint fixes it against the pin numbering — but it is now
written down instead of re-measured. Docs only: `review.py`'s
Section 3 rewritten with its sources, `hardware/coupon/README.md`'s order
list carrying both the standard and the measured geometry; no board or
schematic file moved, so the other two order blockers stand as they were.

**2026-09-02, later still — the bus board is metered, and that closes one of
the two order blockers.** Bastian put the meter on the actual bus board and
it reads exactly as Doepfer describes it: the red stripe on −12 V, `GND` on
3..8, `+12 V` on 9/10. That is the half no document could supply, and it
lands on the safe side. **Polarity was the only failure mode that costs the
board** — a reversed pinout would put ±12 V into the Patch SM through a
standard cable — so the Eurorack connector stops being an order blocker
rather than merely being better understood. **Pins 7/8 stop mattering
altogether**, which is a stronger result than "confirmed": they are open on
this board, so whatever the bus carries there cannot arrive, and the earlier
insurance argument is now moot as well as correct. The keying question
resolves the same way but for a different reason — a wrongly keyed cable
cannot be tested against a header that does not exist yet, so it is an
assembly-time check rather than a pre-order one, and its answer is a
different cable, never a cut-off nose. **One blocker remains, and it is the
one that cannot be closed before an order by construction:** the Patch SM
land pattern is Electrosmith's vendored numbers until a module seats in a
fabricated board. That is an accepted first-batch risk, not an open task —
which means nothing further stands between this design and a fab order
except the decision to place it. Recorded in `review.py`'s Section 3 (so
`proof/review.md` carries it for whoever reads the sheet) and in
`hardware/coupon/README.md`'s order list; docs only, no board or schematic
file moved.

**2026-09-28 — round four, the pot round, is built, measured and written up:
[`docs/hardware/pots-measured.md`](hardware/pots-measured.md), and Phase-0
step 5b is closed on real pots.** The long rung holds every pot flat within 3
counts at every wait; at a 2 ms read cadence a 20 k pot at mid travel reads
~650 counts low without it; a 20 k pot settles like its divider, but the 10 k
pots settle 1.7–2.1× slower than the model (4067 ≤ 2.8 µs, 4051 ≤ 2.0 µs,
20 k ≤ 4.8 µs). The pots have been on the coupon since 2026-09-17 and have had one
reading, a wiring check at a stop. `SHELL_POT_ROUND=1` adds RV2, RV4 and RV6
at mid travel to both existing probes — six pairs in the settle probe (P6–P11,
from each pot's high and low neighbour), three victims in the wait probe — with
every divider kept as a same-boot control and G3 still judged on P0–P5 only.
The pots were set by hand on the bring-up scan to what `REF_A`, the exact
10k/10k divider, reads there (about 31734 on that image's scale, whose rail
is 63484) — nominally 50/50; PG1 (reading in
[28180, 37355]) and PG2 (≤ 1024 counts between the two images) refuse a run
whose pot was off-centre or moved. `shell/read_pots.py` joins the two images'
files into the round's tables. Spec
`docs/superpowers/specs/2026-09-28-coupon-pot-round-design.md`, plan beside
it. Measured on the board the same day — three settle blocks (image 618427c)
and three wait blocks (image e20b8fd), both captures committed under
`docs/hardware/captures/`. The settle image's G3 failed in every block, on
the dividers P1–P4 (settled-region spread 9–12 counts against a bound of 8),
which is the 2026-09-18 settle round's own G3 behaviour and not the pots';
`read_pots.py` refuses the run for it, as designed, and the settle times are
quoted anyway on `settle-measured.md` §4's terms — Bastian's decision of the
same day. Not done: re-costing the panel's scan against the audio budget with
these constants (`io-budget.md` §6).

**2026-09-28, later — the scan budget:
[`docs/hardware/scan-budget.md`](hardware/scan-budget.md), arithmetic on the
coupon's measured constants.** The long rung the pot round pointed at is
not needed. The wait effect only happens after an idle, and the pattern the shell
already runs never idles: libDaisy's free-running DMA over twelve channels at
`SPEED_16CYCLES_5` and `OVS_32`, which `settle-measured.md` §7 had measured
reading `REF_A` within 2 counts of the 387.5-cycle rung. Written once per
block and read one block later, a mux step fits with ~300 µs to spare (1562 µs
rotation + 130 µs group against 1995 µs) at no measurable CPU; a full sweep
takes 64 ms on the 16:1, 48 ms on the 8:1. A blocking long-rung read in the
callback would cost 13 points against a 2.9-point reserve. The pass also found
`io-budget.md` §3's 65 mux channels stale since 2026-08-30: the plate has 70
pot positions, which changes no step count. One input is documented rather
than measured, the oversampling order the whole verdict rests on; the panel
scan's first coupon run is to test it. `tools/scan_budget.py`, guard
`scan_budget_guard`; `settle_budget_guard` is now in ctest as well. No
firmware moved.

**2026-09-28, later still — part 1 of the panel scan is built, measured on
the coupon, and played twice.** Spec
`docs/superpowers/specs/2026-09-28-coupon-panel-scan-design.md` (approved in
conversation, section by section, the same day as the scan budget): two
images, `SHELL_SCAN_CHECK`, the check image, and `SHELL_PANEL_SCAN`, the
playing image on which RV2, RV4 and RV6 drive `RATE_A`, `DENSITY_A` and
`FILT_A` (Bastian's choice).

**Board session 1** (image `c04ba77`, `SHELL_COUPON_PROBE=1
SHELL_SCAN_CHECK=1`) answers `scan-budget.md` §7: on all 24 coupon steps, in
five complete run blocks, the value read one block after its address is
written matches the value read with the address parked to within 0.61 counts,
against a criterion of 8 — including the 15 steps whose predecessor sits
14844–62605 counts away, where the same-block control read misses by 14843
counts or more. Written up in
[`docs/hardware/scan-measured.md`](hardware/scan-measured.md); the pots' own
noise sets the value path's hysteresis at H = 16 (`shell/scan_value.h`'s
`kPotHysteresis`).

**Board session 2** (image `cbd6270`, `SHELL_COUPON_PROBE=1
SHELL_PANEL_SCAN=1`, the wavetable bank already on the module from session 1)
played the coupon through the engine. Idle, `SHELL_PLAY` showed `valid=1`,
the span at 0..63482–63484, `rv2`/`rv4`/`rv6` at 0.498 (mid travel left from
the pot round), and sweeps climbing about 21/s — the 48 ms per sweep the
budget predicted. Bastian turned the pots: RV2 (`RATE_A`)
reached 0 and 1.000, RV6 (`FILT_A`) reached 0 and 1.000, RV4 (`DENSITY_A`)
reached 1.000 and came down to 0.260 — 0 was not seen in the two recordings.
*Later the same day*, with all three pots turned fully left, a 4 s read of
`SHELL_PLAY` showed `rv2=0 rv4=0 rv6=0` on every line (`valid=1`, rail
63483–63484): RV4 reaches its low stop too. By ear, all three move; `FILT_A` does not step audibly at 48 ms per sweep
("alles hörbar, Filter stuft nicht").

**Open, unattributed:** at the end of the second recording, RV2's emitted
value moved within 0.434–0.436 over about 10 s — more than 60 raw counts,
beyond the H = 16 hysteresis — while RV4 and RV6 held still. Whether the
knob was being touched was not recorded. No cause claimed.

**Carried into part 2, from the review:** the coupon playing image uses
98.8 % of `SRAM_EXEC` (about 3 KB left). In `shell/build/shell.map` of the
coupon playing image, `apply_control` (with `apply_param` inlined) is 0xba0 =
2976 bytes of the about 13.4 KB the image grew over the bring-up image.
*Attributed later the same day*, from a section-by-section diff of the two
images' linker maps (bring-up 246 408 B, coupon playing 259 788 B, `.text`
+13 376 B): `controls.o` +4882 (`apply_control` 2976, `kParams` 1072, its
parameter-name strings 748), engine objects +8000 B together — the largest
single sections are setters `apply_param` routes to that the fixed operating
point never called (`ModLane::set_step` 1824, `set_smooth` 456,
`BbdEngine::set_resonance` 452 and `set_decay` 428, `SamplerEngine::set_resonance`
296, `SuperModulator::set_tide` 264) — and the scan itself (`panel_scan`,
`scan_value`, `mux_plan`) about +1.1 KB, less `coupon_scan`/`coupon_expect`
−0.8 KB. *Reasoned from that, not measured:* most of the growth is the cost of
routing through `apply_param` at all, paid once, and part 2's 70-pot table
should add mainly its own rows rather than another 13 KB; the 748 bytes of
names in `kParams` are never read by the firmware. And on the panel
profile, `find_control` keys on `(group, ch)` only, so part 2's 70-pot table
must key on the sense pin too.

**Skipped by decision** (Bastian, the same day): round one's four `RV4`
row-6 crosstalk cases (`SHELL_XTALK_RV4=1`) — the scan check already read
every coupon channel clean in the real scan pattern with the engine running,
so they would only fill a gap in round one's table — and a second populated
coupon, which is worth building only once a control-PCB decision hangs on
the LED-word finding (`crosstalk-measured.md` row 7). Both remain runnable;
the coupon has nothing else open.

**Next:** part 2 — the 70-pot table, the four keys on the 165 and the 19
LEDs on the 595 — waits for the control PCB's pin map, which should give one
spare channel to AGND and one to the rail (spec §8).
*(Superseded: part 2 was built on the Rev A pin map, entries 2026-10-02
onward, and the Rev A bring-up has run since 2026-10-24.)*

**2026-12-12 — the MOD jacks are hard-wired: FILT, TIMB, DEC, LVL. Built for VCV and the firmware, not read on a board, not tuned by ear.**
MOD1..MOD4 of each deck add to FILT, TIMB (the SOURCE knob's face), DEC and
LVL, in the shared control law (`control/control_law.h`, `control::CvJack`,
`cvk()`): in knob space on top of the knob and its MOD-layer term, clamped to
the knob's range, 5 V = one whole travel (`kCvVoltsPerTravel`). A jack at 0
sends exactly what the law sent before. VCV hands over the eight inputs
clamped to ±5 V (FireflowHW draws them; the 42 HP panel has none). The
firmware reads the eight CV channels' raw DMA words through `shell/cv_in.h`
(one-pole, a 100 mV zone around 0 V, a 1/512 hand-on step), Rev A play image
only. Open: the board reading of every jack (sign, open-jack offset, noise),
the law's cycles with a moving CV, and whether 5 V per travel is right by ear
(`docs/hardware/reva-bring-up.md` §7.9).

**2026-11-07 — REC on the bar, and a SAMPLER deck records the other deck again ✅ built, checked on Rev A, not merged.**
Spec `docs/superpowers/specs/2026-11-07-sampler-records-other-deck-on-the-bar-design.md`,
plan of the same name; branch `feat/rec-snap`, cut from
`feat/sampler-takes-sd` (not merged either). Board record
`docs/hardware/rec-snap-measured.md`.
- **The route.** Since `2f78f17a` (2026-10-27) a SAMPLER deck on the board
  recorded the audio input only; the shell now turns the deck route on for a
  SAMPLER deck every tick. The monitor plays the audio input alone, so the
  other deck is not heard twice.
- **The snap.** A bar is 4 transport beats. A REC press in the first beat
  after a line records from that line (the writer runs one beat behind the
  input, from a ring per deck); a press in the last beat waits for the next
  line, REC blinking at 8 Hz; anything else acts at the press. Off at a beat
  over 1.5 s. TEMPO lights beat 1 at full, the others at 0.35.
- **Switches.** Firmware `SHELL_REC_SNAP` (default 1; the rings cost 1.15 MB
  of SDRAM); VCV menu "REC snaps to bar" (default off); the render host off.
- **Measured.** `cb_max` 770 062 with the snap against 763 987 without, hands
  off (0.63 % of a block, gate 2 %); 817 816 over about 29 min while
  Bastian played it.
  Everything on the by-hand list passed by ear.
- **Open:** an external source at the audio input through the new record
  path (item 6, L5). The takes image is down to 5 084 B of SRAM_EXEC.

**2026-11-02 — SD card on Rev A: bring-up and use-case tests ✅ measured, merged.**
Specs `docs/superpowers/specs/2026-10-31-sd-bring-up-design.md` and
`…/2026-10-31-sd-use-cases-tests-design.md`, plans of the same names; branch
`claude/sd-firmware-5a16f8`, fast-forwarded into main and pushed
(`9bb67b2b`). Numbers in `docs/hardware/sd-use-cases-measured.md`; §18 is the
verdict per idea. All of it ran without C_SD2.
- **Works:** sampler buffer to and from the card (16.1 MB float: 3.0 s save,
  2.0 s load), patch library (a 540 B patch in ~20 ms), wavetable banks
  (63 KiB in ~12 ms, swapped at a block top). The Daisy bootloader scans the
  card root on every boot and logs only failures to `daisy_boot_log.txt`.
- **Costs:** the pots must be dropped for every block that saw a transfer
  (fault R5; 4.7-10 % of blocks, 16 KB bursts). One grain from the card costs
  16 400 cycles; 7-8 fit on the lighter workloads, and no grain cap held on
  all five of B2's.
- **Fails:** the first write after mount stalls 2-4 s, which alone failed D3
  (duplex); later writes can still stall ~2 s, so a recorder needs a
  1 152 KB ring. Random seeks need FatFs fast seek (1.4 ms against 126 ms).
- **Open:** H1 (C_SD2, deferred with C_SENSE0 to the end of bring-up),
  whether the bootloader flashes a *different* `FW.BIN`, D3 with the first
  write made before playback, and a lower grain budget for B2.
- **Also merged with it:** the play image reflashes without hands
  (`SHELL_BOOTCMD`, see the 2026-10-30 entry below).

**2026-10-31 — CPU round 2 on Rev A: per-engine kernels ✅ measured, merged.**
Spec `docs/superpowers/specs/2026-10-30-cpu-engine-kernels-design.md`, plan
`docs/superpowers/plans/2026-10-30-cpu-engine-kernels.md`; branch
`feat/cpu-engine-kernels`, fast-forwarded into main 2026-10-31. Numbers in
`docs/hardware/cpu-hunt-measured.md` §7-§8. This closes the CPU hunt's §4
row 11 (per-engine kernel work).
- **Why.** Headroom for a future generative granular layer that reads its
  sample from the SD card; one grain's price decides how many fit.
- **Adopted, bit-identical:** V1 MorphOsc invariants, V3 sub and sine without
  the second wrap, G1 `read_linear`'s fold skipped inside (0, 2·fsz), G3
  `read_linear` inlined into the grain loop.
- **Firmware-only, rounding-level, accepted without a listen and on:** G2
  (Hann window without per-sample divisions), V5 (detune ratio from a
  polynomial). **V6** (one-pass voice filter) is accepted but **off**: the
  listener image measured it as +15 k on three workloads.
- **Rejected on measurement:** G4 int16 sampler buffer (clips the overdub),
  V7 WAVE crossfade skip (nothing to skip), V4 SYNTH control code in ITCM
  (I-cache already serves it).
- **Result.** One grain ≈ 17.9 k cycles per block (≈186 per grain-sample).
  The 20 worst listener workloads: worst 938 701, none at 945 000, 8 of 20
  above 880 000 (was 944 258 and 9). Against main: SAMPLER 90 −34 k p50,
  SYNTH 127 −14 k, BODY/BBD/WAVE unchanged.
- **Reserve on the shelf, not taken:** a 192-sample block frees 22-62 k
  cycles per 96 samples on five hard workloads (1-3 grains), at twice the
  latency; the firmware stays at 96 (Bastian, 2026-10-31).
  `cpu-hunt-measured.md` §9, code on the local tag `attic/block-192-2026-10-31`.

**2026-10-30 — CPU hunt on Rev A: every worst case under the click line ✅ measured, merged.**
Plan `docs/superpowers/plans/2026-10-29-cpu-hunt-remote.md`; branch
`feat/cpu-hunt-remote`, fast-forwarded into main 2026-10-30 (`47f3901b`).
Every number is in `docs/hardware/cpu-hunt-measured.md`, measured by Claude
over USB on Rev A #1 (remote measurement and listener images).
- **Why.** Bastian's own patch clicked on Rev A (callback ~900 k, single
  blocks over the 960 000-cycle budget). Of 325 static workloads, half
  overran somewhere; the 20 worst listener runs all crossed ~945 000.
- **Class 1, bit-identical** (proven by tests against the old code, judged on
  section window means): GRIT's discarded Decimator step (−15 k per REDUCE
  deck), FLUX's stereo tape-line bookkeeping (~−8 k), a BBD `set_flow`
  redundancy guard and a FLUX pace guard, PAN gains per control tick and the
  CHOKE duck chain memoised (−14 to −19 k). Rejected on measurement: SDRAM
  write-allocate, `control_tick` at -O3, the Center and COMP memos.
- **Class 2, heard blind and accepted** (`docs/by-ear-decisions.md`): the
  reverb tank at 24 kHz (−21 k) and `-ffast-math -fno-finite-math-only` on
  the engine (−35 to −45 k), firmware-only and each behind a build switch
  (`SHELL_REVERB_HALF`, `SHELL_FAST_MATH`); the image build refuses folded
  NaN guards.
- **Result.** The 20 worst listener workloads: 0 of 20 at or above 945 000
  (was 20 of 20), worst 944 258 (was 1 057 583), median 878 505 (was
  984 707), no guard trips (was 12 runs). What ships: the play image of
  main on Bastian's patch, 10 minutes through the Twin, has no click, with
  `cb_max` 853 706 (`cb_last` p99 835 384).
- **Not reached:** the 880 000 stop criterion; 9 of 20 are still above it,
  the worst three within 7 k of the click line. The remaining lever is
  per-engine kernel work (SYNTH, WAVE, SAMPLER; §4 row 11), its own round.
- **Reflash without hands (2026-11-01, `4f50d99d`).** The play image now
  answers BOOT and PING over USB (`SHELL_BOOTCMD`, default 1, only with
  `SHELL_PANEL_SCAN=1` and without `SHELL_REMOTE`); every other command is
  dropped, and a fault or a failed ITCM load drops into the bootloader. On
  Rev A #1: `tools/remote_run.py boot` reached DFU with no hands, the reflash
  confirmed its build, and the persisted patch came back (`seq=581`,
  `take=1`). `SHELL_BOOTCMD=0` builds the old play image. See
  `shell/README.md`.
- **Stress patches on Rev A (2026-11-02, bring-up 10.2): pass.** W2 and F2
  ran 10 min each with no click: `cb_max` 737 566 and 643 100, against
  894 446 and 810 105 on the coupon before the hunt.
- **Aluminium plate mounted (reported 2026-11-02).** The Schaeffer plate
  ordered 2026-10-13 is on Rev A #1 (bring-up 12.9). Its arrival date was
  not recorded.
- **Solder jobs deferred (2026-11-02).** C_SENSE0 (fault R3) and C_SD2
  (fault R5, SD plan H1) stay unfitted until the end of bring-up. Both
  have measured firmware workarounds; see "Deferred solder jobs" in
  `docs/hardware/reva-bring-up.md`.

**2026-10-28 — panel-state persistence: Rev A wakes up as it was switched off ✅ built, measured on Rev A #1, merged.**
Spec `docs/superpowers/specs/2026-10-28-panel-state-persistence-design.md`,
plan `docs/superpowers/plans/2026-10-28-panel-state-persistence.md`; code on
branch `feat/panel-persist` (`b631fb16`..`050476df`), merged into main
2026-10-28 (`ee9506cf`). Board results in `docs/hardware/persist-measured.md`.
- **What was built.**
  - **Record and slots**: every persisted parameter (MOD depths included,
    REC and MODBTN not) plus the two excite bits, CRC-32 and a generated
    layout hash, written A/B into the top two QSPI sectors (`0x907FE000`,
    `0x907FF000`), which the link and DFU never touch.
  - **Save policy**: a save after 15 s with no change, at most one per
    5 min; a failed save retries once the floor is up.
  - **Boot**: init patch plus the newest valid record, then the boot take
    reads every pot once (ENGINE rows first) and the pots win. The output
    is muted until the take is done and fades in over 20 ms (probe 4: the
    record's sound played for ~30 ms before the take without it).
  - **Excite after the take, "as live"** (Bastian, 2026-10-28): a deck that
    was on BBD keeps the recorded bit, a deck the take turns onto BBD is
    excited as a live turn would, a deck off BBD is never excited.
  - **Per-sense-pin pot band** (`b3350925`, fault R3): 64 counts on
    SENSE_0, 32 on SENSE_1-3; the coupon tables keep 16. Without it the
    board never went 15 s quiet and never saved.
- **Measured on the board.** 136 forced erase+write cycles with no audio
  overrun (64-80 ms each; a normal save 14-18 ms); three power cuts, each
  booted from the last good seq; a reflash keeps the record; BBD boots
  right in both cases. `System::GetNow()` runs about 25 % slow on the board,
  so the real times are ~18 s quiet and ~6.7 min floor (`docs/gotchas.md`).
- **Still owed.** WRSR endurance (datasheet), a torn write on the board
  (the torn-slot path is host tested only), and C_SENSE0, which would let
  SENSE_0's band come down from 64.

**2026-10-19 — CLOCK and RESET jacks: one clock law for VCV and the firmware ✅ built; Rack check (spec §8.7) and Rev A bring-up (§8.8) open.**
Spec `docs/superpowers/specs/2026-10-19-clock-and-reset-jacks-design.md`,
plan `docs/superpowers/plans/2026-10-19-clock-and-reset-jacks.md`; code on
branch `claude/clock-reset-jacks` (`cf4a9966`..`926e079b`), merged into main
2026-10-19 (`4c7b8a8a`).
No sound result is claimed: nothing was run in Rack and nothing on a board.
- **What was built.**
  - **`control/clock_law.hpp`**: one header-only law that takes the CLOCK and
    RESET edges and a sample count and returns the tempo and the pulse/restart
    events. VCV calls it per sample, the firmware per 96-sample block.
  - **Tempo.** It comes from the period across the last 9 edges (8 periods) and
    changes only at a pulse. At 130 BPM and 96-sample stamping the largest
    per-pulse step is 0.0704 BPM (single-period measuring: 130.435 / 129.870).
    A period outside a two-sided band of 1.2x the window mean is held aside, and
    two agreeing ones on the same side are taken as a tempo change. Periods
    outside 20..400 BPM are ignored completely.
  - **Clock loss.** The tempo is held after 2 x the measured period, and the
    TEMPO knob takes it back on its first move. The firmware releases the TEMPO
    pot's ownership at the loss.
  - **Reset.** An armed reset fires on the next pulse. A reset up to 10 ms
    (480 samples at 48 kHz, inclusive) after a pulse counts for that pulse and
    is back-dated by the samples elapsed. With no running clock it restarts at
    once. A reset armed when the clock is lost fires on the first CLOCK edge
    that comes back, or else on FireFlow's own next beat (which carries PACE).
  - **Engine.** `Instrument::restart(age)` does today's `reset_transport()` (bar
    and both decks' lanes to 0) and in addition sends every STEP deck's song to
    phrase 0, pattern A. With no deck in STEP it returns false and changes
    nothing. A FLOW deck keeps its song position. "Resync to bar" in VCV still
    calls plain `reset_transport()`.
  - **VCV.** `Fireflow.cpp` calls the law per sample, with no `isConnected()`
    test on either jack; `onUnBypass` and `reinit()` call its discontinuity and
    init entries and reset both Schmitt triggers. `FireflowHW` shares the path. `res/test_panel.py` guards the
    wiring.
  - **Firmware.** Gate In 1/2 (B10 = CLOCK, B9 = RESET) are latched in the EXTI
    pending bits of lines 13/14 (`shell/gate_latch.cpp`), read and cleared once
    per block, with no ISR and the NVIC line `EXTI15_10_IRQn` disabled
    explicitly (a libDaisy trap, `docs/gotchas.md`). The CLK/RST lamps are filled
    for the first time. The gate read is compiled into the Rev A play image only;
    the coupon images contain no gate symbol. `shell_clock_wiring_guard` pins
    the wiring.
- **Measured** (full numbers and setups: `docs/engine-map.md` §6, "Measured:
  CLOCK and RESET"). VCV's old tempo formula replayed against the transport
  counts 32.0 beats for 16 pulses at PACE x1; the shared law counts 16.0. Rev A
  `SRAM_EXEC`: 205 780 B used, **57 100 B free** (the CPU headroom record had
  60 656 B; this round took 3 556 B). The law's cycle cost is unmeasured; that
  needs a board.
- **Open.**
  - **Spec §8.7, Rack, Bastian:** Pamela's clock and reset into FireFlow at
    PACE x1; the tempo matches and is not double; the 1 lands with Pamela's 1; a
    stop keeps the tempo; turning TEMPO takes over; and start Pamela's at a
    tempo far from FireFlow's (e.g. 170 BPM against the 79.5 BPM init) and see
    whether the 1 lands (the counted start pulse below predicts it does). The VCV
    double-tempo finding is a replay of the host code and is unconfirmed in
    Rack.
  - **Start from stop, fixed 2026-10-19 (spec §10, Bastian chose "count after
    RESET"):** when the clock starts from "not running" with RESET at edge 1,
    the beat up to edge 2 ran at the stale tempo and edge 2 was rounded, so a
    stale tempo under about 0.5x or from about 1.5x of the source's put the bar
    a quarter off (79.5 BPM knob: 170 BPM -> 0, 0, 1, 2; 50 BPM -> 0, 2, 3, 4).
    The law now marks that pulse `counted` and both hosts call
    `clock_pulse_counted()`; all three cases and PACE x1/16 land on 0, 1, 2, 3
    (`tests/test_restart.cpp` "start from stop", red before). Rev A
    `SRAM_EXEC` with the fix: 205 908 B used, 56 972 B free. Remaining, by
    design: a clock started without a RESET still rounds at edge 2.
    `docs/gotchas.md` has the entry.
  - **2026-12-29, CLOCK measured on Rev A and stamped at the edge itself**
    (`docs/hardware/clock-measured.md`): the latch works (500 edges, none
    lost), and the edge time now comes from an HRTIM capture instead of the
    block, so the 0..2 ms lateness and jitter are gone. `ClockLaw::step()` takes
    `clock_age`, `clock_pulse()` snaps at the edge. RESET is still by block.
  - **2026-12-30, every pulse is a whole beat.** Turning PACE, or STEPS while a
    deck was still being pulled in, left every later pulse on the same odd
    fraction of a beat until a RESET. The clock grid now counts from the bar's 0
    and a STEPS turn keeps whole steps only (`docs/gotchas.md`,
    `tests/test_restart.cpp` "clock grid"). Released in 2.24.2, runs on Rev A; Bastian: it sits. That
    also settles CLOCK's edge polarity.
  - **Spec §8.8, P7 on Rev A, not a gate (partly answered above; RESET's edge
    polarity, threshold and a 1 ms trigger still open):** the CLK lamp flashing with a clock
    patched (CPUIMR1 is unmasked with the NVIC line disabled, so the pending bit
    should latch under either reading of the reference manual; no board has
    shown it yet), the edge polarity (falling at the pin should be rising at the
    jack), the input threshold, a 1 ms trigger caught, and the 2 ms edge jitter
    by ear and on the CLK lamp.
- **Known limitation, accepted by Bastian:** a source that resets on every loop
  keeps the song near phrase 0 (spec §2.2).

**2026-10-18 — CPU headroom round: the clicks are gone on the coupon.**
Spec `docs/superpowers/specs/2026-10-18-cpu-headroom-design.md` (approved by
Bastian), plan `docs/superpowers/plans/2026-10-18-cpu-headroom.md`, record
`docs/hardware/cpu-headroom-measured.md`; code on branch
`claude/objective-dhawan-c68b8d` (`a2075feb`), merged into main 2026-10-18
(`dffd3b1d`).
- **What the clicks were.** Dropped audio blocks at three fixed points of the
  init patch's 48.305 s pattern (the phrase wrap, +6.05 s, +24.19 s), all on
  deck B (WAVE), whose blocks rose from ~480 k to up to 561 k there. Found
  with a per-sample callback profile (`SPKY_PROBE_MARKS`, kept, off by
  default) and recordings aligned to its log (spec §2).
- **What fixed them.** The wavetable bank is copied from QSPI into D2 SRAM at
  boot (`shell/wt_bank_d2.cpp`; worst block 1 011 k → 955 k on its own), and
  the per-sample audio path plus the playing path's control-rate work run
  from ITCM (`shell/itcm_hot.ld`, 49 952 B, copied from `shell-qspi.bin` at
  the top of `main()`, a link stamp blinks the LED on a mismatched image
  pair, `shell/itcm_placement.py` refuses any link that could run ITCM code
  before the copy). ITCM alone: cb mean −81 k, worst block −92 k.
- **Measured** (coupon, all images from `a2075feb`): shipping image, init
  patch, 10 min: `cb_max` **873 150**, no click. Probe images: init 866 712,
  W2 (both decks WAVE) 894 446, F2 (both FEED) 810 105, none above 930 k, no
  click. The same tree without ITCM: 958 542 and three clicks.
- **The deadline is ~930–960 k, not 960 000** (`docs/gotchas.md`): a block
  at 932 214 clicked, ones at 934–945 k did not.
- **Memory.** Rev A `SRAM_EXEC` free: **60 656 B** (11 384 B without ITCM).
- **Not needed:** Plan B (the law across two blocks) and WAVE's
  transition-cost change (plan Tasks 7 and 8).
- **By ear (Bastian, 2026-10-18, shipping image):** clean; the P6b-2
  checks pass.
- **Open:** the full-panel Rev A re-measure at P7 (spec §6).
- **Next:** bring-up (P7).

**2026-10-18 — P6b-2: knob ownership, the four keys and the lamps run on the coupon.**
Spec `docs/superpowers/specs/2026-10-18-rev-a-p6b2-mod-keys-leds-design.md`,
plan `docs/superpowers/plans/2026-10-18-rev-a-p6b2-mod-keys-leds.md`; code on
branch `feat/p6b2-mod-keys-leds`, merged into main 2026-10-18 (`8c1a37f1`).
- **What changed.** A pot owns its parameter only after it has been moved
  (`shell/pot_owner.h`): at boot the init patch plays whatever the knobs stand
  at, and a real turn jumps the parameter to the pot and follows from then on.
  The four keys, read since P6a, now act: MOD latches a layer in which the pots
  write the mod depths (a pot with a `kModLayer` row is released on every latch
  or unlatch, so nothing jumps until a pot moves). SHFT has no function;
  ROOT_A, ROOT_B and REV_MOD stay without a parameter. The LED law moved from
  `host/vcv/src` into `control/led_law.hpp`, one raster for both hosts, with
  six const observers in the engine (`e58ff032`; `docs/engine-map.md`,
  "Lamp observers") and the 2026-10-07 lamp meanings on the 15 lamps. The
  lamps change once per block, only through `MuxScan::set_leds()`.
- **Measured on the coupon** (`docs/hardware/p6b2-led-and-touch-measured.md`):
  **`kLedSteps` = 8** (LED_1 at duty 1 of N: no visible flicker at 4, 6 and 8,
  flicker at 16) and **`kPotTouch` = 144** (worst untouched spread 67 counts in
  1201 one-second windows, doubled and rounded up to a multiple of 16).
- **Cycles** (`SHELL_PLAY_LAW`, about ten minutes, coupon, image `7aa0daad`):
  `cyc_max` 14 976 (`cyc_last` about 11 900-12 600), `led_max` 1 580,
  `cb_last` p50 889 912, p99 916 730, largest seen 922 220 of 960 000. `cb_max`
  reached 1 020 977: at least three overruns past the block. Spec §6's own rule
  does not fire (14 976 + 1 580 = 16 556, under the reserve of about 28 000).
- **Rack verdict (Bastian, 2026-10-18):** all lamp checks OK, the 8-step raster
  is acceptable.
- **Board session (Bastian, 2026-10-18, by ear and eye):** checks 1-4 pass
  (boot plays the init patch with pots away from their init positions; a nudge
  below the threshold changes nothing, a real turn jumps and then follows; the
  key latches MOD, LED_1 double-pulses and RV6 changes the filter's modulation
  depth audibly with the base staying put; unlatching does not jump until a pot
  moves). LED_1 outside MOD (the limiter display) stayed dark, consistent with
  the init patch not driving the limiter; the limiter display is unobserved at
  the board. Rig gotcha: with the coupon's 12 V supply off, USB alone powers the
  board but the output distorts on every image.
- **The clicks predate P6b-2.** About one every few minutes on this image. The
  P6b-1 image (main `40c83e92`), same conditions, five minutes: **7 clicks**,
  `cyc_max` 13 905. So P6b-1's Plan B trigger ("clicks, or `cyc_max` above 2.9
  points on the Rev A board") is met. It is a round of its own, the CPU headroom
  round, not part of P6b-2.
- **P7 still checks:** all 73 pots, the four keys and the 15 lamps on the Rev A
  board; the LED step count on Rev A's LEDs (the coupon's LED set 8; the
  flicker threshold rises with brightness, so the darkest step, 1 of 7 blocks,
  about 71 Hz, must be seen on the real lamps, and `kLedSteps` goes down if it
  flickers); `kDepthDead` by hand.
- **Next:** the CPU headroom round (P6b-1's Plan B), then bring-up (P7).

**2026-10-09 — P6b-1: one control law for VCV and the firmware ✅ done: board session done (QSPI execute-in-place confirmed, law cost measured, clean by ear at 11 800 cycles), Rack check done.**
Spec `docs/superpowers/specs/2026-10-09-rev-a-p6b1-shared-control-law-design.md`,
plan `docs/superpowers/plans/2026-10-09-rev-a-p6b1-shared-control-law.md`; code
on branch `feat/p6b1-control-law` (base `042b78b6`).
- **What changed.** The code that turns a knob vector into `Instrument` setter
  calls (VCV's `pushParams`) is extracted into `control/` (`control_law.h`, the
  generated `control/params.hpp`, the three edge-state types moved from
  `host/vcv/src`). VCV's `Fireflow.cpp` is now an adapter around
  `control::ControlLaw`. The firmware runs the same law once per 96-sample
  block: every pot of the Rev A table writes `lo + v·(hi − lo)` of its VCV range
  into a knob vector (70 sending rows, 3 reserved), `control_tick()` pushes the
  whole vector, and the depths boot at the init patch. The tick rate is not a
  state: the law is rate-independent (`docs/engine-map.md`, "Control-law tick
  rate"). Rev A's ATTACK pots write STAGES ("BBD Bend") while their deck is on
  the BBD, as `FireflowHW` shows them (`ControlEntry::alt`).
- **Memory.** Rev A `SRAM_EXEC` free: **1 540 B before, 16 928 B now**, with the
  law linked and built at `-O2`. Boot-only code (the engine and board init
  functions listed in `shell/qspi_cold.ld`) executes in place from
  QSPI, behind the wavetable bank at `0x90110000` (`QSPI_COLD`, 16 088 B at
  `a83b9246`, the last build measured). A post-link gate
  (`shell_qspi_placement_guard`, `shell/qspi_placement.py`) refuses any link
  where a hot or pre-QSPI function can reach a function in QSPI; it reads
  `nm`, `objdump` and the ELF's stored words, and fails closed when it cannot
  trust the call graph (the board has no SWD, a cold function reached from an
  ISR is a dark board). The `-Os` fallback for the law (10 088 B free) was
  needed first and replaced by `-O2` after the cost fixes below.
- **Board session, coupon, 2026-10-09.**
  - **Execute-in-place from QSPI works** (the Task 1 gate). CPU probe, old
    layout against new (`SHELL_CPU` hundredths of a percent of the block, avg /
    max): 7480 / 7796 against 7175 / 7380; a second new run read 7175 / 7378.
    Two runs of the new image differed by 2 hundredths. The new layout is about 3 points
    faster on average, about 4 on max (probably a layout effect; unexplained
    beyond that, but nothing got slower).
  - **The law's tick cost** (`SHELL_PLAY_LAW`, cycles; the block is 960 000):
    **about 90 000** first (cyc_max 90 537, 9.4 points, nine times the spec's
    9 600 budget) → **29 500** (max 31 398) after the unchanged-value early-outs
    in the six lane-retiming setters and `pow(1−k, 96)` by repeated squaring
    (newlib's double `pow` left the image) → **15 800** (max 17 900, `-Os`) with
    the law-side sent-value cache (a setter is called only when its value
    changed) → **11 800** (max 13 900) at `-O2`. Desktop, steady state: 2 170 ns
    → 274 ns per tick, output bit-identical at every step.
  - **By ear (Bastian):** at 90 000 clean at first, then noise and dropouts
    after a few seconds; at 29 500 occasional vinyl-like clicks; at 15 800
    very rare clicks; at 11 800 none.
- **Deviation from spec §6 (Ruling 14, decided by Bastian).** The law ticks once
  per block at about 11 800 cycles: 1.23 points, peak 13 900 (1.45 points),
  above §6's 1-point rule that would put it on every second block. That rule is
  not followed. **Plan B**, not built: split the tick across two blocks (deck A
  and the globals in one, deck B, the depth loop and the tail in the other).
  **Trigger:** clicks, or `cyc_max` above 2.9 points (the shell's CPU reserve)
  on the Rev A board with the full panel. The outcome note is in the spec, §6.
- **Known divergences from VCV** (`shell/README.md`, "Known divergences", spec
  §8): the depths are the init patch's and cannot be edited (P6b-2); after a BBD
  edge the hardware's FLUX stays at its pot value; a Sampler deck is silent;
  no CLOCK, RESET or CV on the hardware (CLOCK and RESET are wired in the
  firmware since 2026-10-19, see the CLOCK and RESET entry; CV is not); turning ENGINE does not copy the
  ATTACK/STAGES pot's position into the newly shown parameter.
- **Fixed the same day: BBD edge on a restore.** Restoring onto the BBD over a
  live non-BBD deck fired the BBD edge a few blocks later (the engine switch
  lands inside `process()`), with or without `on_restore()` — pre-existing VCV
  behaviour, moved verbatim (Ruling 10), confirmed in Rack by check 6 below.
  The law now re-arms the edge detector every tick after `on_restore()` until
  the deck runs the engine its ENG knob asks for (`_bbdRestoring` in
  `control/control_law.h`); two real-Instrument tests in
  `tests/test_controls_map.cpp` pin the restore (no edge) and the player turn
  (exactly one edge), the first proven red before the fix.
- **Not new: `-ffast-math` never reaches the firmware.** The cost probe
  re-found that the Makefiles set `C_USR_FLAGS` while libDaisy reads
  `C_USER_FLAGS`. Known and deliberately kept since the 2026-07-30 `-O3`
  round (above); every `docs/bench/` figure is measured without the two
  flags. The dead lines are now removed from `shell/`, `bench/` and
  `bench/audition/` with a comment saying why, and two comments that claimed
  the firmware builds with `-ffast-math` (`engine/util/fast_tanh.h`,
  `tests/test_svf_lp.cpp`) are corrected. Activating it would be a measured
  round of its own (`-ffinite-math-only` can fold away isfinite/NaN guards).
- **Results.**
  - **Rack result (Task 10, Bastian, 2026-10-09).** Checks 1-5 pass on
    `FireflowHW` and `Fireflow`: init sound, all six engines and the factory
    drone on the Sampler, ENG to BBD drops FLUX and turns on excite-other-deck,
    the SONG detent re-rolls, save/reload without a re-roll or a settle glide.
    Check 6 confirms the pre-existing bug above: loading a patch with a BBD deck
    over a running SYNTH deck drops that deck's FLUX to 0 (Ruling 10) — fixed
    the same day, see above; Rack re-check passed (the load keeps FLUX, a hand
    turn to BBD still drops it and turns on excite-other-deck).
- **Next:** P6b-2, done 2026-10-18, see the entry above.

**2026-10-08 — the grip test failed on spacing, and the 9 mm panel pass re-placed every control; the board and the firmware table follow it.**
The acrylic plate arrived and Bastian ran
[`docs/hardware/grip-test.md`](hardware/grip-test.md) on 2026-10-07: checklist
items 1 and 2 **failed** (the small caps stood 5.3 mm apart edge to edge), item
3, patching, passed. Spec
`docs/superpowers/specs/2026-10-07-panel-nine-mm-raster-design.md`, plan
`docs/superpowers/plans/2026-10-07-panel-nine-mm-raster.md`; code on branch
`feat/panel-nine-mm-raster`, `63e526e0`..`cf41b33b`.
- **Panel.** Every control stands on a raster of 20.2 mm columns (deck) and
  20.125 mm rows; the centre column runs on its own 23.0 mm pitch, which is
  what gives the Patch Submodule a spot (decided by Bastian on 2026-10-08).
  The smallest cap-edge gap is **9.70 mm** (the generator's cap radii, 6.0 /
  3.85 / 3.0), against 5.3 mm before. 73 knob positions (70 before): three are
  reserved, `ROOT_A`, `ROOT_B` and `REV_MOD` (caption WOBL), each a hole, a pot
  and a mux channel but no parameter yet. The lamps are **15** (19 before) and
  show timing, not modulation; the knob lamps sit beside their centred caption
  word, and `SHIFTBTN_L` / `MODBTN_L` stand between their key and jack with two
  jobs each. The jack row rose to y = 112.75. `gen_hw_panel.py` prints
  `params=75 inputs=12 outputs=6 lights=15 panel=60HP`.
- **Correction cut.** `FireflowHW-cut.svg` as of `815dbe3a`, 115 holes on
  304.4 × 128.5 mm. Ordered at Formulor 2026-10-09, 24.77 € incl. shipping,
  in **2 mm** clear GS (3 mm clear was out of stock; 2 mm matches Rev A's
  aluminium).
- **Board.** Rev A follows the plate: 73 pots plus two calibration channels use
  75 of the 80 inputs on ten 8:1 chips, 5 spare. U_SM is pinned at
  (152.40, 56.00) rotation 270, J_PWR sits in the bottom-left corner, the
  shift registers moved west, and the router ran with `HIST_INC` 2.0 and 60
  rounds and learned `route_check`'s 3.0 mm audio rule across a zone edge.
  U_REG's heat copper is a 351.0 mm² 3V3D zone, 381.6 mm² with the 3V3D
  tracks that touch the tab (the θJA lookup counts the latter; both printed
  by `power_budget.py` and `route_check.py`), worst-case Tj 75.8 °C at Ta 50 °C
  ([`power-budget.md`](hardware/power-budget.md)). `fab.py` reports
  `order_ready: yes`; the two audio-zone pairs `IN_L/SHIFTBTN_L` and
  `MODBTN_L/OUT_R` are signed off by Bastian (2026-10-08, spec §5.3) and are
  the only `KNOWN_PANEL` entries left.
- **Rotation re-check and release (2026-10-09).** JLC's placement preview
  (quote upload, Economic PCBA, bottom side, no order) shows every part
  checked with its pin 1 where pcbnew's pad positions put it, including
  the two SOIC rotations new since 2026-10-03: U_SR2/U_SR5 (KiCad −90) and
  U_MUX6/U_MUX7 (KiCad 180). `ROT_FIX` and `BOTTOM_SIGN` carry the new
  date. `fab.py --release` ran green and wrote `hardware/reva/fab/`; its
  gerber zip, CPL and BOM are byte-identical to the files the preview was
  made from.
- **Firmware table.** `shell/generated_panel_map.h` has 73 rows; 35 send a
  parameter, 38 send nothing, `ROOT_A`, `ROOT_B` and `REV_MOD` among them
  (reason `reserved:`).

- **Correction cut passed (2026-10-13).** The 2 mm plate arrived on
  2026-10-13; grip-test items 1, 2 and 4 pass on it (Bastian), so every
  item the acrylic can test has passed. The Thonk set covers the 73 knob
  positions (73 of 77 pots; the green Micro Knobs have no spare left). With
  that Bastian **released the PCB order** (2026-10-13). Record:
  [`docs/hardware/grip-test.md`](hardware/grip-test.md).

- **Panel frozen (2026-10-13).** Tag `panel-freeze-2026-11-06` sits on
  `d9613793`, the last generator commit; its plate files are the ones cut
  (unchanged since `815dbe3a`, regenerated without a diff). `fab.py` under
  KiCad's Python reports `order_ready: yes`, and a fresh export matches the
  released package (gerbers byte-identical, BOM/CPL up to line endings).
- **Print fields straightened (2026-10-13, after the freeze).** Every seam
  between two group fields is now BOX_GAP (3.0 mm; was 3.00 .. 5.92), every
  field fills its row's plate-wide band (CAPTURE as tall as its neighbours),
  and the jack row's MOD A / CLOCK edges line up with the fields above.
  Print layer only: `FireflowHW-print.svg`, the VCV panel and the legend
  baselines changed; holes, cut file and every control position did not.
  Guard: `test_every_seam_is_box_gap`. The print is not ordered yet
  *(it was, 2026-10-13, as the UV print on the Schaeffer plate below)*.

- **Boards ordered (2026-10-13).** JLCPCB, from the released package in
  `hardware/reva/fab/` (uploaded unchanged): 5 boards, 4 layers, 300.8 ×
  110 mm, 1.6 mm, green, HASL with lead (PCB `Y3-13443227A`, 45.40 $), all
  five assembled as Economic PCBA on the bottom side (33.99 $). The two
  "multiple types" BOM rows (100 nF incl. C_SD1, SS14) were re-ticked by
  hand: 95 and 10 parts; JLC flagged no stock shortfall. Shipping DHL
  Express 35.38 $ with the 19 % VAT (21.81 $) collected by JLC at checkout
  — DHL Express (DDP) would have added 38.14 $ instead. **136.58 $ total,
  128.22 € paid via PayPal.** J_SD's footprint was checked against
  Yamaichi's drawing first (`hardware/reva/review.md`); pin 1's side waits
  for a socket in hand.

- **Aluminium plate files (P5, 2026-10-13).** `host/vcv/res/gen_hw_alu.py`
  writes the Front Panel Designer inputs for Schaeffer AG: a hole DXF and the
  UV-print PDF. The print covers the whole plate in the plate colour with
  1 mm bleed (Bastian: the field tints would not read on bare anodise), text
  as Share Tech Mono outlines. Positions are the frozen
  `FireflowHW-holes.json`; only the drilled diameters differ from the acrylic
  (pot 7.2, jack 6.2, LED 3.2, key 6.2 mm, Bastian). The mounting slots fit the
  rails on the correction cut and stay as they are. Guard `hw_alu_guard`.

- **Aluminium plate ordered (P5, 2026-10-13).** Schaeffer AG, one plate,
  built in the web Front Panel Designer (fpd.schaeffer-ag.de, beta) from the
  files as of `9050081b`: 2 mm aluminium, black anodised, 304.40 × 128.50 mm,
  UV print with white underprint. The designer's price was 105.69 € net /
  125.77 € gross (material 15.67, outline 11.83, set-up 10.18, 110 drillings
  34.94, SD cut-out and slots 2.03, print 31.04 €); **about 140 € with DHL**, delivery about ten days
  (around 2026-10-23). Its own hole list matched the generator (RATE_A at
  71.40 / 114.00, slots at x 7.50 / 297.06). The web beta cannot deselect DXF
  layers, so the upload was a copy without `PLATE_OUTLINE`. This is two
  months ahead of the master plan's 18 Dec, so the plate is in hand before
  the Rev A bring-up.

- **Hardware spend so far (2026-10-24): about 700–710 €.** Paid amounts from
  the entries above; dollars at the rate PayPal charged for Rev A
  (136.58 $ = 128.22 €), pounds at 1.15–1.20 € (the order-day rate is not
  recorded).

  | Item | Amount |
  |---|---|
  | Daisy Patch Submodule | ~40 € |
  | Coupon: JLCPCB, five bare boards ($22.02) | ~21 € |
  | Coupon: Reichelt parts incl. shipping | 20.14 € |
  | Coupon: Amazon RV09 pots, 2 × 10 | 13.98 € |
  | Thonk panel parts (£179.01, DDU) | ~205–215 € |
  | Thonk: FedEx customs duty and import VAT | 81.75 € |
  | Formulor acrylic plate, 3 mm | 28.14 € |
  | Formulor correction cut, 2 mm | 24.77 € |
  | JLCPCB Rev A, five boards assembled | 128.22 € |
  | Schaeffer aluminium plate | ~140 € |

  The FedEx bill for the Thonk parcel came on 2026-10-24: 81.75 € customs
  duty and import VAT, against the 40–55 € estimated here, which puts the
  Thonk set at roughly 290 € delivered. Not counted: the Daisy Seed, the ST-Link, tools and the
  measurement rig.

*(Superseded: the boards arrived and the bring-up has run since
2026-10-24; J_SD was fitted 2026-10-31.)*
**Next:** bring-up (P7) when the boards arrive. Its checklist and fault list
are [`docs/hardware/reva-bring-up.md`](hardware/reva-bring-up.md) (compiled
2026-10-19 from every open P7 item; its §0 lists five firmware/tool gaps to
decide before the boards arrive). The hand-soldered parts of
`bom-hand.csv` are on hand (Bastian, 2026-10-09) except `J_SD`, the Yamaichi
microSD socket.
The three reserved pots (`ROOT_A`, `ROOT_B`, WOBL) sent nothing when this
was written; they became parameters on 2026-10-19, see "Reserved knobs become
parameters" under "Done".
- **Firmware image (2026-10-09).** The Rev A playing image
  (`SHELL_PANEL_SCAN=1`) did not compile after the pass: `panel_scan.cpp`
  asserted `kTable.count % 10 == 0` for its ten-a-line `SHELL_PLAY_V`
  report, true at 70 rows, false at 73. The report now prints the remainder on
  a short last line (eight lines). No ctest guard builds `shell/` — it needs
  the ARM toolchain — so the table guard stayed green while the image was
  broken. All three images build: default, Rev A, coupon. The Rev A image uses
  **99.41 % of SRAM_EXEC** (261 340 of 262 880 B, 1540 B free); P6b's control
  layer has to find its code space against that figure.

**2026-10-02 — P6a panel scan over Rev A's pin map: built; coupon session 2026-10-03 passed 3 of 4 checks, D8/D9 deferred to P7.**
Spec `docs/superpowers/specs/2026-10-02-rev-a-p6a-panel-scan-design.md`,
plan `docs/superpowers/plans/2026-10-02-rev-a-p6a-panel-scan.md`.
- `shell/` scans Rev A as P2 and P3 define it: ten 4051s, one per sense pin per step (24 steps), the 40-bit chain, the four keys on the 165, and a span from CAL_GND/CAL_3V3.
- `shell/gen_panel_map.py` generates the table. 35 of the 70 pots send a parameter: those whose VCV law is exactly `apply_param()`'s. The other 35 wait for P6b's shared control layer, which also carries the MOD layer.
- **Finding:** `apply_param()` is not VCV's control law. DEPTH, COMP, FLUX, GRIT and the engine-dependent knobs differ (spec §2.1).
- Code space (`SRAM_EXEC`, from the linker), coupon play and Rev A play images:

  | Image | Before | After |
  |---|---|---|
  | coupon play | 259788 B (98.82 %) | 260524 B (99.10 %) |
  | Rev A play | 259092 B (98.56 %) | 261180 B (99.35 %) |

  Both play images overflowed with the `kParams` name strings dropped (Task 4 Step 9) alone — coupon 263012 B, Rev A 263668 B — so on 2026-10-03 `mux_plan.o` was moved to `-Os` as well (spec §6, amended).
- **Coupon session 2026-10-03** (`docs/hardware/scan-measured.md`, "P6a coupon session"): checks 1–3 pass — pots reach both stops and rest exactly, five presses count five, LED_1 lit while SW1 is held, pots unmoved during the hold (all at the 0 stop). Check 4, D8/D9 as ADC_12/ADC_11, was not run (no jumpers at hand) and is **deferred to P7 bring-up by decision (Bastian, 2026-10-03)**, where P2 §7 lists it anyway. If the libDaisy mapping were wrong, Rev A would show SENSE_2 and SENSE_3 swapped; the fix is two entries of `ADC_OF_PIN` in `shell/gen_panel_map.py`, no board change.

**2026-10-02 — P4-3 fabrication data: the pipeline stands; the package waits for the panel pass.**
`KIPY hardware/reva/fab.py` turns the committed board into the order package
in 7.6 s (measured twice after the final fixes): 11 Gerber layers plus the PTH/NPTH drill files (13 files, edge
300.80 × 110.00 mm, dates normalised so two exports are byte-identical), the
zip, a JLC CPL (78 rows = the 78 BOM designators = the 78 placeable parts), the
BOM, the two renders and two assembly sheets (front 112 parts by panel id, back
101 parts mirrored, DNP dashed, pin 1 marked, J_SD's pins drawn on the back
because it is a front part soldered from the back, plus a detail window around
J_PWR at 15 px/mm). Drill: PTH 1207, NPTH 0. Six gated steps (`gerber_set`,
`drill`, `cpl`, `rot_table`, `bom_lcsc`, `assembly`), each with a sabotage and
a `_missing` one that turn it red (18 sabotages); `cpl` recomputes every CPL
rotation from kicad-cli's raw position file with the run's `ROT_FIX` and
`BOTTOM_SIGN`, and `gerber_set` opens the uploaded zip and compares its
members byte for byte with the Gerber directory (and the Edge.Cuts extent's
absolute position with the outline). Beside it: the netlist
parity check finds 0 items (its positive control finds at least 1), `paths`
reads 213 footprints with 0 wrong, 40 single-pad nets stay `unconnected-(…)`,
and the router is unchanged (187 nets, 580 vias, 11803.5 mm). Silk: 98 back
references placed (plus U_SM's footprint text), 3 hidden (`silk.NO_ROOM` = C2, C3, C5; the back sheet's detail
window is their only name, and `fab.py` prints them as informational lines, not
as open items); silk DRC: silk_over_copper 127 → 17, silk_overlap 56 → 1,
silk_edge_clearance 38 → 36, the remaining entries graphic-only and ungated by
design. `reva_fab_guard` re-runs the export in separate processes and
compares bytes, proves every sabotage red on its own step, proves the date
normaliser red (the first date pattern disabled turns the byte comparison and
three normalise cases red), and proves both `--release` paths in-process: one
open item refuses and writes nothing, no open item writes the package without
`board/`. It took 105 s in ctest at e2588e5b and 114 s run directly after the
two newest sabotages were added; `reva_route_guard` measured 1236 s in ctest
on this branch (1012–1039 s before).
`fab.py --write` copies the renders and sheets to `docs/hardware/fab/`.
**Still open:** `order_ready` says "no, 76 open items" — the known panel items
of P4-1 and P4-2; they wait for the panel pass, and so does the release
(`--release`). **Rotations verified 2026-10-03** in JLC's placement preview
(a quote upload, no order): with the first table all 16 SOIC-16 would have sat
90° across their pads and both SS14 reversed. Now `BOTTOM_SIGN` is −1,
SOIC-16 +90°, D_SMA +180°, and the other four packages 0°, each checked
against its copper and KiCad's pin-1 silk (`fab.py` names which parts were
looked at). JLC assembles the bottom side of the 300.8 × 110 mm board as
Economic PCBA with no large-size surcharge: 78.25 $ for five (board 45.40 $,
assembly 32.85 $), shipping extra. Before ordering, JLC's BOM step flags the
100 nF row (C… with C_SD1) and the SS14 row (D_N12 with D_P12) as "multiple
types" and leaves them unticked; tick both by hand or they are not placed. Spec
`docs/superpowers/specs/2026-10-02-rev-a-p4-3-fabrication-design.md`; renders
and sheets `docs/hardware/fab/`.

**2026-10-01 — P4-2 routing: Rev A is routed.**
`KIPY hardware/reva/route.py` routes all 187 nets of the placed board (GND
and SM_3V3 are planes) on 4 layers with our own router in 222.8 s and 24
rounds (580 router vias plus 101 plane stitching vias, 11803.5 mm of routed
track; numbers of the re-route with U_REG's copper area below): audio
≥ 10 mm from every LED, shift-register and SD line on its layer (worst
10.143 mm, IN_R against an SD_D1 via); routed copper inside the
module/jack exemption zones ≥ 3.0 mm from audio copper outside them (worst 5.56 mm); L/R ≥ 2 mm (worst
2.26 mm), each SENSE net ≤ 1.3 × its spanning tree (worst 1.13), no F.Cu
under a pot body, GND and SM_3V3 each one main island; every other fill
fragment touches a pad of its net. `reva_route_guard` rebuilds it byte for
byte and proves every check red. The committed `reva.kicad_pro` now carries
the board rules. To converge, the placement was spread twice through P4-1's
`OVERRIDES` (the dense field west of the module, then the plane-net pads
clear of the pot bodies); the panel is untouched. Known panel items wait
for the panel pass as in P4-1, now with the jack zones at J1 (IN_L,
SHIFTBTN_L) and J18 (OUT_R, CEIL_L), where placement puts LED-net pads
within 10 mm of an audio jack. Two SM_3V3 pins (RV3.3, RV56.3) stay
unconnected until the panel pass, because the SONG lamp legs overlap them
(known items `unrouted SONG_A` / `unrouted SONG_B`). U_REG's heat (2026-10-01):
238.7 mm² of 3V3D B.Cu copper on its tab (a 227.7 mm² zone, gated ≥ 200 mm² by
`reg_copper`, plus 3V3D tracks) takes the worst case at Ta 50 °C from 104.5 °C to
83.2 °C junction (estimate, limit 125 °C) — `docs/hardware/power-budget.md`. Spec
`docs/superpowers/specs/2026-09-30-rev-a-p4-2-routing-design.md`;
renders `docs/hardware/routing/`.

**2026-09-30 — P4-1 placement: Rev A is placed.**
`KIPY hardware/reva/place.py` places all 213 parts on a 300.8 × 110 mm,
4-layer board from P3's netlist and P1's hole list, and
`reva_place_guard` rebuilds it byte for byte, runs every check and proves
each can go red. Known panel violations wait for the panel pass after the
grip test: the jack row (`JACK_Y` must drop to ≤ 112.77) and the SONG
lamps (2.6 mm lower). GATE_A_L and LVL_B_L also wait: their legs meet
SOURCE_A's and PAN_B's pins in every LED rotation. Spec
`docs/superpowers/specs/2026-09-29-rev-a-p4-1-placement-design.md`;
renders `docs/hardware/placement/`. Hand-off: the committed
`hardware/reva/kicad/reva.kicad_pro` carried no board design rules (closed
in P4-2). The placed footprints carry no schematic `(path …)`
links, so "Update PCB from schematic" and parity checks will not match them
(P4-3).

**2026-09-29 — P4a routing spike done; decided:** P4 routes with our own
router on 4 layers (+$25.60 per five boards), Bastian accepted the
recommendation the same day; report
[`docs/hardware/routing-spike.md`](hardware/routing-spike.md).

**2026-09-29 — P3's schematic is generated: Rev A exists as eleven A3 sheets
(overview + ten), ERC-clean against four waivers.**
`python hardware/reva/build.py` writes the KiCad project under
`hardware/reva/kicad/` (blocks in `hardware/reva/blocks.py`, pin assignment
from `panel-map.json`), 217 parts on 189 nets: the power sheet, the
Patch Submodule, four pot-scan regions (10 × 74HC4051 on `SENSE_0`–`SENSE_3`),
the shift-register chains with the four keys, the 19 LEDs, the 18 jacks and
the SD socket. The four ERC waivers each carry a reason
(`hardware/reva/erc-waivers.txt`): D10 and the two shift-register pins that
the firmware drives as GPIO, and J_SD's footprint, which stays open until P4
picks the socket. JLC assembles 78 parts on 10 lines; two types are Extended
and carry a loading fee (C9386 74HC4051, C5613 74HC165), the rest are Basic.
The SD socket carries a 100 nF decoupling capacitor (C_SD1) plus a DNP 10 µF
option (C_SD2), and the AMS1117 output has a DNP 22 µF low-ESR tantalum
(C_LDO_T) for the bring-up stability check.
Hand-soldered: the Thonk panel parts (70 pots, 18 jacks, 4 keys, 19 LEDs),
the module with its four sockets, the power header and J_SD.
`bom-jlc.csv`, `bom-hand.csv` and the review sheet
[`hardware/reva/review.md`](../hardware/reva/review.md) are generated with the
schematic; `reva_build_guard` compares every generated file byte for byte,
`reva_check_guard` runs the check tool's full level (rules, netlist against the
intent, ERC) and `hw_gen_bom_guard` covers the BOM grouping. The JLC stock
check is still owed at the schematic freeze (13 Nov). Spec
`docs/superpowers/specs/2026-09-29-rev-a-p3-schematic-design.md`.

**2026-09-29 — P1's generator side is in: the acrylic plate can be ordered.**
`host/vcv/res/gen_hw_cut.py` writes the laser cut file, a 1:1 print sheet for
under the clear plate, and `FireflowHW-holes.json`, the hole list the Rev A
board will be placed from; `hw_cut_guard` in ctest checks one hole per
control, 2 mm of material between holes (the four rail slots keep the
Eurorack-standard 1.4 mm to the plate edge), and the files against the
generator.
The guard's first run moved four LEDs: the jack-row satellites left under
1 mm of acrylic to their key or jack. Parts (all Thonk: genuine Alpha 9 mm
T18 B10K, 1900H and Micro Knob caps, Thonkiconn, low-profile buttons, 3 mm
LEDs; no standoffs) and the plate are ordered by 9 Oct; the grip test log is
[`docs/hardware/grip-test.md`](hardware/grip-test.md). Spec
`docs/superpowers/specs/2026-09-29-rev-a-p1-panel-parts-design.md`.

**2026-09-28, last — Rev A is one board, and the second coupon turn is
dropped.** Both Bastian's decisions, after a short research pass.

- **One board, not two.** The August specs split the instrument into a
  Main-PCB (module, power, conditioning, *all jacks*, SD slot) and a
  Control-PCB (pots, keycaps, LEDs, muxes). That split does not build: jacks
  and pots both mount through the front panel, so they must sit on the same
  board directly behind it, and no documented Eurorack design splits them.
  Rev A is now Electrosmith's own pattern (patch.Init()): everything
  panel-mounted on the front of one 60 HP board, the Patch Submodule plugged
  into its back. The two-board saving was never in the PCB — a bare
  305 × 110 mm board is $20 (2 layers) / $46 (4 layers) for five (JLCPCB
  quote, same day) — and the planned desktop case, an Intellijel Palette 62,
  takes only 45.5 mm behind the panel. Both specs carry the correction
  (`2026-08-07-fireflow-hardware-roadmap-design.md` under
  "Architekturentscheidung", `2026-08-08-fireflow-hardware-envelope-design.md`
  §2 and §5). **Wherever an older document says "control PCB" or "main PCB"
  for the instrument, it now means this one board.**
- **No second coupon turn.** The hardware roadmap's October buffer ("buys
  layout safety for Rev A") is dropped: round 1 was evaluated on 2026-09-28,
  ahead of its 9 Oct date, and what it left open — the pot footprint's
  support slots, the LED timing, the keycap on the 165 (no write-up records it
  being read) — goes into
  Rev A or is testable on the existing coupon.
- **The MAX11300 is struck** from the instrument (it was only on the August
  desk rig); `io-budget.md` §6 and the 2026-08-23 entry below say so.

**Next:** a master plan for Rev A — the one board's pin map, schematic,
layout, front panel, BOM and bring-up, in order and against the hardware
roadmap's dates — then each piece as its own spec and plan. *Written the same
day:* [`2026-09-28-rev-a-master-plan-design.md`](superpowers/specs/2026-09-28-rev-a-master-plan-design.md)
— seven sub-projects on two parallel tracks, an acrylic grip-test plate for
H1, JLC SMD assembly, pin map due 16 Oct. First number in:
the socketed module stands **15 mm** above the board at its highest point,
USB socket included (measured on the coupon by Bastian, 2026-09-28, on the
coupon's four 2×5 sockets). Against the Palette's 45.5 mm (37.4 at the outer
HP) that leaves the panel-to-board gap and the power header as the other two
terms; neither is measured yet.

**2026-09-27 — the next coupon instrument is built, and it waits on a board
session.** Round two left one item bigger than it found it: a 5150 Ω channel
reads up to 852 counts low as a function of how long the converter waited
between conversions, with no mechanism attached. The wait-sweep probe
(`SHELL_WAIT_PROBE`, spec
`docs/superpowers/specs/2026-09-27-coupon-wait-sweep-probe-design.md`) sweeps
that wait from back to back to 50 ms and asks, per arm, whether one discarded
conversion or the 387.5-cycle rung pays it off — the two fixes the shipping
scan could adopt. Built and host-tested; nothing it predicts is measured.

**2026-09-03 — the boards are ordered, and the parts list collapses to one
domestic parcel.** The fab order went to JLCPCB on 2026-09-02: five bare
4-layer boards, 100 × 80 mm, HASL, production-file confirmation on, $22.02
delivered including German VAT. No assembly — everything is hand-soldered,
which the design was drawn for (every passive sits on a `_HandSolder`
footprint, and nothing is finer than 0805 or 1.27 mm pitch). The parts to
populate one board are now written down in
[`hardware/coupon/order-bom.md`](../hardware/coupon/order-bom.md) with Reichelt
article numbers: **14.19 € plus 5.95 € shipping**, one order, no customs —
**placed the same day**, after every line was put in a cart and read back
against the BOM, quantity by quantity. That pass also closed the round's last
open question: Reichelt's listing calls the 16-channel multiplexer "SO-24"
without a width, but its article page names `CD74HC4067M`, which is the wide
body `SOIC-24W` needs and exactly what `netlist.py` asks for. **So M6's coupon
is fully ordered — boards and parts — and the next move is a soldering iron,
not a screen.**
**Two of the three awkward positions were removed rather than sourced.** The
seven pots come from Bastian's own stock — right-angle parts instead of the
vertical Alpha the footprint draws, which changes nothing electrically (the
resistance is the device under test, the package is not) but needs Kapton
under the metal bodies and hot glue in place of the support lugs; the
clearances are measured, and `RV4` is the tight one, with `JP_GND` 1.5 mm
north and `R_SP11` 1.3 mm south of it. The 3.5 mm jack is **not populated**:
it serves none of the eight measurement points, the measurement rig is mono,
`TP_AUDIO_L` already brings the channel out, Reichelt carries nothing with that
pad pattern, and a Thonkiconn does not substitute (measured — its three pins
sit in a line at y 0 / 3.1 / 11.4 mm against this footprint's scattered 2.0 mm
holes, and it has no ring contact at all). **One earlier claim was checked and
failed:** 2026-08-31 recorded B20K as stocked by Tayda, Thonk and Exploding
Shed. Exploding Shed lists no B20K and its B10k is sold out; Thonk has B10K but
no B20K; only Tayda appeared to carry it, behind a page that answered 403. The
part exists — three shops stocking it was a desk claim, and it is corrected in
place above. Two findings worth keeping for the build: the LEDs run at about
**1.2 mA** off their 1 kΩ resistors rather than 20 mA, so the BOM names a
500 mcd part instead of a 12 mcd one that would be near-invisible; and
Reichelt's `SMD HC 4067` listing says SO-24 without stating the body width,
which has to be the **wide 7.5 mm** variant or it will not fit `SOIC-24W`.

**2026-08-14 — preset persistence now starts from nothing.** M6's scope names
it, and until this date the repo had two pieces of prior art for it: the
terrain layer's `terrain_code.h`, the **only whole-patch serialiser** anything
here ever had (a short text string that reconstructed a complete two-deck
patch), and `host/vcv/src/flow_patch_bridge.hpp`, the **only patch transfer**
between two different control surfaces. Both were deleted with that layer.
Nothing replaces either, so step 2 designs preset persistence from scratch —
there is no format to extend and no conversion to reuse. The two files and the
reasoning behind them are recoverable from `docs/attic/`.

**2026-08-22 — the MOD latch layer lands on `FireflowHW`.** MODBTN moves from
print-only to a real global latch (`WK_LATCH`, like REC); while it is held,
every wreathed knob shows and edits its own modulation depth instead of its
sound value, over 48 new depth params split across two paths — six per deck
engine-backed (write straight into `Part`'s existing depth slots via
`set_target_depth`/`set_fx_target_depth`) and the rest host-computed (summed
in knob space, pushed through the parameter's existing setter, degenerating
to the old plain push at depth 0). `MODBTN_L` now shows the latch state,
ending the wait `led_law.hpp`'s own comment recorded. `gen_hw_panel.py`
prints a dashed mod wreath around every modulatable knob's body ring in its
zone accent, so the printed plate and the live widget swap target the same
set. SHIFT stays reserved, still inert. Spec
`docs/superpowers/specs/2026-08-22-mod-latch-layer-design.md`, plan
`docs/superpowers/plans/2026-08-22-mod-latch-layer.md`, branch
`feat/mod-latch-layer`. **Checked interactively in Rack 2026-08-22** — Bastian
latched MOD on `FireflowHW` and confirmed the swap, the booted depths and the
excluded knobs all behave; released in 2.21.7. That closes the one gap no gate
here could reach: the widget half (`modLatched()`, `ModSound<W>`,
`ModDepth<W>`) cannot be driven from `spky_tests`, because Rack does not link
there, and screenshot mode renders and exits without clicking anything. The two
by-ear consequences — deck B's restored `LANE_MOTION` base and sampler DENS
reaching grain overlap — were listened to and kept the same day; both are
settled in [`docs/by-ear-decisions.md`](by-ear-decisions.md) under "MOD latch
layer (2026-08-22)", which also keeps the latch checklist as the regression
list for that widget code. Nothing on this round is outstanding.

**2026-08-23 — the depth knobs become bipolar (MOD depth split).** Every one of
those 48 depth knobs now means two things: right of noon the lane's continuous
output exactly as before, left of noon **the same lane sampled and held on its
own slot boundaries**, and noon a standstill. One mechanism serves both paths —
`ModLane` grows a second, held output latched at each slot change
(`stepped_output()`), carried up through `SuperModulator` → `Part` →
`Instrument` beside the continuous one, and the *sign* of a stored depth picks
which of the two a target reads while the *magnitude* scales it. A negative
depth is **not** an inversion. The rule lives twice, identically: in the
engine's `_mod_term`/`fx_target_value` and in the host's `mod_layer.hpp`, which
is also where noon's dead zone lives (`kDepthDead`, the same shape as
`kGritDead`). Because that dead zone rescales the axis, `gen_panel.py` now
stores the booted depths as their **pre-images** (1.0 / 0.712 / 0.568), so init
still reaches the engine as 1.0 / 0.7 / 0.55. FLOW's S&H grid is a fixed
`kShFlowSlots = 8`, deliberately not `_steps` — see the gotcha below. Spec
`docs/superpowers/specs/2026-08-22-mod-sh-split-design.md`, plan
`docs/superpowers/plans/2026-08-23-mod-sh-split.md`, branch
`feat/mod-sh-split`.

**Two things it deliberately did not do** (spec §9): the FLOW S&H grid is not
TEMP-locked — it divides the lane's own cycle, so it drifts with RATE rather
than the transport — and `shell/` is not wired, so the split exists on the VCV
host and in the engine only. Also out of scope and not started: making STPS
reachable in FLOW on the VCV host, CV over depths through the MOD1..4 jacks,
and any change to lane shuffle semantics.

**Checked interactively in Rack 2026-08-29** — Bastian latched MOD, turned a
depth knob on a FLOW deck with SMOOTH up, and confirmed the feature behaves as
designed: noon silent, right of noon gliding as before, left of noon stepping.
That closes the gap no gate here can reach, the same one the latch layer had:
the widget half cannot be driven from `spky_tests` because Rack does not link
there, and screenshot mode renders and exits without clicking anything. The
measured half agrees — end to end through `Instrument`, one depth knob in FLOW
at SMOOTH 0.7 over 4 s: 2000 distinct excursions right of noon, 26 left of it,
exactly 1 at noon and 1 inside the dead zone.

**One item stays open, and it is a hardware question, not a Rack one.**
`kDepthDead` is a first-try 0.04 against the house 0.03 that both `kGritDead`
and `kPullDead` use. A mouse hits an exact noon; the zone exists for a 9 mm pot
on an ADC, which does not exist yet — so the Rack pass could not settle it and
was never going to. It stays an open candidate in
[`docs/by-ear-decisions.md`](by-ear-decisions.md) under "MOD depth split
(2026-08-23)", to be answered on the M6 prototype. Note for whoever reads this
next: in STEP at SMOOTH 0 the two halves are measurably the *same signal*, so a
listening pass that starts there will conclude the knob does nothing.

**2026-08-29 — the latch lamp learns to insist.** `MODBTN_L` no longer sits
steady while MOD is held: it **double-pulses** — two short flashes, a gap, then
a longer dark tail, twice a second. The reasoning is the latch's blast radius:
it re-points every wreathed knob on the plate at once, so forgetting it is
engaged is the expensive mistake, and a steady lamp sits in peripheral vision
as furniture. An even blink was built and compared alongside it and **rejected
by eye — at this rate it reads as a loose contact rather than as a signal**.
Released in 2.21.10. `SHIFTBTN_L` is untouched and still dark; SHIFT does
nothing yet.

### Two threads carried out of the SWARM withdrawal ⬜ (unscheduled)

SWARM was withdrawn 2026-08-18 on a listening decision and `main` was wound
back to `42f9c79`; the account, the specs and the plans are in
[`docs/attic/2026-08-18-swarm-withdrawn.md`](attic/2026-08-18-swarm-withdrawn.md).
Two findings from that work are **not SWARM-specific** and survive it. Neither
has a round, an owner or a date.

**1. The `itcm-relief` bench layout now exists only in a tag.** It was built
for SWARM's `-O3` link pressure on the Patch Submodule, but what it is — a
documented route from "the image does not link" to "it links", with a
placement guard (`itcm_placement.py`) and its own tests — has nothing to do
with SWARM. The `full` bench profile still fails to link, deliberately and
visibly (`bench/README.md`), so this problem returns with the next engine.

Recover with `git diff 42f9c79 attic/swarm-2026-08-18 -- bench/`. Note what it
is not: the layout is **link-verified only**. Three attempts to run it on the
Submodule ended without evidence and the cause was never identified, so
reviving it means finishing that verification, not just re-applying the diff.

**2. Nothing in this repo ever sets flush-to-zero.** Verified 2026-08-18 by
searching `shell/`, `bench/`, `host/render/`, `engine/` and `src/` for FTZ,
DAZ, FPSCR and flush-to-zero: no match. Denormals therefore run at full cost
everywhere.

SWARM's partial bank is where this was noticed — one character cost about
2.5x another purely through denormals, and enabling FTZ+DAZ collapsed it from
10,398 ns to 4,440 ns. That engine is gone, but the absence is
instrument-wide, and any future engine with quiet decaying partials, long
reverb tails or filter states settling toward zero pays the same tax. The open
question is where the flag belongs (`shell/main.cpp` on the target, and
whether the desktop hosts should match so renders and hardware agree) and
whether any existing gate would notice the change.

## Build & verify

```bash
source env.sh            # optional: toolchain on PATH, CC/CXX
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release   # Debug fails the render-hash gates
cmake --build build
ctest --test-dir build --output-on-failure
./build/render.exe host/render/scenarios/dorian_vs_drift.json out.wav mods.csv
```

See the README for the full desktop build instructions, and
`docs/upstream-firmware.md` for where the original Spotykach firmware went.
