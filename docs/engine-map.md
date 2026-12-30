# Engine map

What you cannot learn by reading one file. Everything here was **measured**, not
inferred — each table names the probe that produced it, and a probe against the
real engine costs about half a second (see [Probes](#probes) at the bottom).

This file exists because spec drafts kept asserting runtime behaviour that the
code does not have. Mean review rounds per spec grew 1.44 → 4.33 between 10 July
and 13 August 2026 as `engine/` grew to 86 files / ~20 800 lines (**it is 77
files / 17 791 lines today, measured 2026-08-16** — the drop is the flow layer's
removal on 2026-08-14, not a simplification of what is mapped here), and the
rejections were consistently facts no amount of reading finds: a variable nobody
writes, a knob position nothing reaches, an identity that floating point does not
honour. The fix is not to restructure the engine. It is to write down the parts
that are invisible, and to measure before claiming.

That opening statistic is derived, not remembered — reproduce it with:

```bash
for f in docs/superpowers/specs/*.md; do
  echo "$(basename $f | cut -c1-10) $(git log --oneline -- "$f" | wc -l)"
done | sort
```

**Scope:** the modulation layer, because that is where the tangle is — how a
lane behaves and what actually reaches its axes. Extend it when another area
burns a review round.

This file maps **behaviour inside a lane**. The sibling authority it used to
name — the parameter map from `Fireflow` into the terrain layer's overlay — went
to [`docs/attic/flow-fireflow-param-map.md`](attic/flow-fireflow-param-map.md)
with that layer on 2026-08-14. Nothing in this file depends on it.

## How to read a citation

Files are named without their directory. The key:

| Named | Lives at |
|---|---|
| `lane.cpp`, `lane.h`, `song_form.h`, `super_modulator.cpp/.h`, `waveforms.h` | `engine/mod/` |
| `part.cpp`, `part.h` | `engine/parts/` |
| `center.cpp` | `engine/center/` |
| `quantizer.h`, `chord.h` | `engine/pitch/` |
| `instrument.h`, `instrument.cpp` | `engine/` |
| `Fireflow.cpp`, `init_patch.hpp` | `host/vcv/src/` |

Note the repo also carries a full second tree under `.worktrees/`; a bare grep
will hit both. It is a checkout of `codex/glow-hardware-panel-design`, kept only
because `git worktree remove` refuses a tree containing submodules — it is not a
second copy of anything live.

**Line numbers rot — the quoted expression beside each is what identifies the
site.** This is not theoretical: the param map now in `docs/attic/` was written
on 2026-08-12 and by 2026-08-14 every one of its 39 `Fireflow.cpp` citations had
drifted by exactly 12 lines. All 69 of its citations were
re-derived from their quoted expressions on 2026-08-14. **When a line number here
does not show what the text says it shows, the text is still the claim — find the
expression and fix the number.** Where a fact is load-bearing enough that silent
rot would be expensive, pin it with a test instead (§1, §3 and §4 are pinned by
`tests/test_engine_map.cpp`).

---

## 1. The lane state space

A `ModLane`'s behaviour is a product of three flags, not one mode. Three derived
predicates do the actual gating:

```
_flow_melody_on()   = _melodic && !_step_mode && _flow_melody
_melody_engine_on() = _melodic && (_step_mode || _flow_melody)
_note_lane()        = _melodic && _flow_melody
```

Eight flag combinations collapse to **six behaviours** — count the last column,
not the measurement columns: rows 1 and 3 read alike there, as do rows 2 and 5,
and each pair is still two behaviours (a texture lane and a Sampler/BBD PITCH
lane). It said five until 2026-08-14, when the last row stopped being "identical
to the row above" and the count was left behind. Measured at SMOOTH 0
(passthrough, so the raw target is visible), RANGE 1, VARY 0, rate 0.5 Hz, 20 s,
seed 12345, **`set_melodic()` before `init()`** (see §6 — the order matters).

| `_melodic` | `_step_mode` | `_flow_melody` | p2p @ SHAPE 0 | distinct | behaviour |
|---|---|---|---|---|---|
| false | false | – | 2.000 | 13152 † | texture LFO, continuous |
| false | true | – | 2.000 | 5 | texture, STEP follower — staircase |
| true | false | false | 2.000 | 13152 † | PITCH **as an LFO** (Sampler, BBD) |
| true | false | true | **0.246** | 7 | FLOW melody phrase — *seed-dependent, see below* |
| true | true | false | 2.000 | 5 | STEP melody through the bank (Sampler, BBD) |
| true | true | **true** | **0.246** | 7 | **STEP melody phrase — note deck** |

**† These two cells do not reproduce.** Every other cell above was re-measured on
2026-08-14 under the setup stated above and matched to the digit; the `distinct`
count of the two *continuous* rows came out **17903**, not 13152, on two
independent re-measurements (and unchanged between `-O2` and `-O3`). The old
figure is left standing because nothing establishes *why* it differs — replacing
one unverified count with another buys nothing. Note what the quantity is: the
number of distinct `float` values a continuous LFO visits in 960 000 samples, i.e.
a count of rounding outcomes, which is exactly what §5 says not to trust. **The
p2p of those rows, which is the load-bearing figure, reproduces exactly.** No test
pins either count; the §1 case pins the melodic rows only.

**Seeds (2026-10-26).** Every per-state number in this section, the ten-seed
ambitus distribution below included, was measured with small seeds (12345, 999,
7, 4242 …), whose first xorshift32 draws sit near −1 (§6, "Seeds are part of
the measurement"). They describe the raw lane, before the pitch chain, and were
**not re-measured** with Part-style seeds; read the phrase figures as
small-seed measurements. The figures that go through RANGE and the quantizer
are re-measured, in §7.

**`_flow_melody_on()` is false whenever `_step_mode` is true — but the pitch
output no longer is.** The predicate still reads as written above and still
excludes STEP; what changed on 2026-08-14 (spec `melody-reachable`) is that
`_compute_raw()` gates on `_note_lane()` instead, which has no `_step_mode` term.
So a note deck emits its composed phrase in STEP as in FLOW, and a SAMPLER or BBD
deck keeps running the waveform bank in both modes. The last two rows are two
behaviours, not one measurement: at seed 12345 their streams differ by **1.086**
peak, measured (1.0862, re-measured 2026-08-14). What the §1 case in
`tests/test_engine_map.cpp` pins is that they diverge at all — `max_diff > 0.5f`
— not the 1.086; the figure is a measurement, the gate is a floor. What is still
true is the shape of the flag: `_flow_melody` is an engine-class flag, not a mode,
so a design that treats "FLOW melody" as a mode orthogonal to STEP is describing a
state that does not exist.

At the 8 steps this table is measured at, the STEP note deck's stream is the FLOW
note deck's stream **sample for sample** (max deviation 0.0 over ten seeds) — the
step clock's `8/steps` scaling is 1 there. That is a property of the step count,
not of the lane: at 4 steps the two diverge by 0.298 and at 16 by 0.526, measured
at seed 12345 (re-measured 2026-08-14: 0.0000 / 0.2979 / 0.5264). The identity is
pinned by the §1 case (`d < 1e-7f`); of the two divergences only the 16-step one
is pinned, and as a floor (`d16 > 0.1f`) — the 4-step figure is measured only.

**Superseded 2026-08-15 (spec `2026-08-13-shape-smooth-rework-design.md`,
branch `2026-08-14-smooth-interval-relative`): the note-interval slew clamp this
paragraph used to describe is gone.** Until then, `_update_slew()` carried a
clamp (`lane.cpp:361`, `if (_flow_melody_on())`) that was "the only split that
survives an equal step count" on the melody path, and the SMOOTH axis broke the
STEP/FLOW identity above SMOOTH 0 because of it: measured on a note deck, seed
999, 8 steps, SHAPE 0, RANGE 1, VARY 0, 20 s, max |STEP − FLOW| — bit-identical
at SMOOTH 0.00 / 0.25 / 0.50 at both 0.5 Hz and 2 Hz and at SMOOTH 0.75 at
0.5 Hz, but **0.0787 at SMOOTH 0.75 / 2 Hz, 0.2069 at SMOOTH 1.00 / 0.5 Hz and
0.2995 at SMOOTH 1.00 / 2 Hz**. That old law made SMOOTH an absolute wall-clock
time (`τ = 0.00002 · 25000^smooth`); the clamp existed to stop it over-gliding
a note deck in FLOW, and STEP never had the clamp applied to it, hence the gap.

**The new law makes the clamp unreachable, and it was deleted rather than kept
dead.** SMOOTH is now `τ = smooth · TOP · interval`, where `interval` is one
slot in FLOW-melody and one step in STEP and `TOP` is `kFlowSlewFrac` (0.35) on
the melodic lane — both branches of `_update_slew()` (`lane.cpp:379` STEP,
`:384` FLOW-melody) now compute the *same* interval whenever `_effective_length()`
agrees with `_steps` (`lane.cpp:268` — `kFlowPhraseSlots` in FLOW against the
STEPS count in STEP), which it does at 8 steps — **and additionally only below
≈2.083 Hz**, because the FLOW-melody branch floors its slot at
`_note_min_samples` (2880 samples) and STEP does not. Measured at 8 slots, seed
12345, SMOOTH 0.714: τ is identical at 0.5 / 1.0 / 2.0 / 2.05 / 2.083 Hz and
diverges from 2.1 Hz up (714.00 vs 719.71 samples), where the floor starts
binding and STEP keeps shrinking. Both cells measured below sit under that
threshold, so the identity result stands; the sentence around it would not have,
unqualified. Re-measured under the setup
above, same seed, same rate pair, all five SMOOTH values, both 0.5 Hz and
2 Hz: **max |STEP − FLOW| = 0.00000000, bit-identical, at every cell** —
verified by exact float comparison (`step_buf[i] != flow_buf[i]`), not only by
p2p. The identity now survives the whole SMOOTH axis in this setup, not only
SMOOTH 0.

That does not make it a property of the lane rather than the setup:
`_effective_length()` still splits FLOW from STEP outright whenever the step
count is not 8 (§1's own 4-step/16-step divergence above, 0.298 and 0.526,
comes from that split and is untouched by this branch — it is about phrase
*content*, not slew, and nothing here re-measures it), and `_on_boundary()`'s
FLOW-only note-rate floor (`lane.cpp:609`) still gates `_compute_raw()`
outright, inert at this paragraph's matched 8-step setup for the same reason
it always was. So "a glide is clamped in FLOW and not in STEP" is no longer
true — there is no clamp — but "STEP and FLOW behave identically" is still a
claim about this setup's step count, not about the lane in general. The
`_flow_melody_on()` guard itself is unchanged and still gates the FLOW-only
branch of `_update_slew()`; `docs/engine-map.md` §7 owns whether removing the
guard rather than the clamp is worth doing.

**In STEP the slot count cancels out of τ — the slow lanes are not glided
longer.** This corrects a mechanism that was stated in the spec
(`2026-08-13-shape-smooth-rework-design.md` §2.3, "one knob position is a
different τ per lane") and had propagated into `lane.cpp`'s STEP branch as a
comment. It does not hold: `clock_scale()` is `8/_steps` in STEP, so
`cycle/_steps` is `sr/(8·rate·(1+_ev_rate))` **whatever `_steps` is**. Measured
at master 0.5 Hz, deck steps 8, SMOOTH 0.714, seed 12345 — SOURCE/SIZE/MOTION/
LEVEL carry slot counts 4/16/12/6 and all four land on **τ = 4284.00 samples
exactly**; LANE_PITCH lands on 2998.80 only because its top is `kFlowSlewFrac`
(0.35) rather than `kSmoothTopTexture` (0.5). What differs per lane is
**τ/cycle**, since `cycle = step · slots` does differ — which is what §2.3's
attenuation table actually shows (monotone in slots). The spec's numbers
survive; its explanation of them does not.

**The slow end of the panel quantises SMOOTH, and used to freeze the lane
outright.** τ is proportional to the cycle now, so at RATE 0 (0.02 Hz) × PACE 0
(×1/32) × TIDE ×1/4 (TIDE 0 until 2026-11-04) the per-tick coefficient `k = 1/(τ·sr)` reaches ~1e-8.
The tick twin's coefficient is `1 − (1−k)^96`, and computed in **float** `1.f - k`
rounds to exactly `1.0f` below half an ulp, so the coefficient collapses. Driving
`ModLane` directly at 0.0003125 Hz (what RATE 0 + PACE 0 hand LANE_SIZE): p2p
**0.000000000 over 60 s** at SMOOTH 0.50/0.70/1.00, and one single coefficient
shared by every knob position from 0.15 to 0.40. Through the whole instrument the
outright freeze is **not** reachable — other per-tick motion keeps p2p off zero —
but the quantisation is: deck A's SOURCE at TIDE ×1/4 read 0.00352925 / 0.00240338 /
0.00240338 at SMOOTH 0.20 / 0.60 / 1.00, the last two identical to the digit.
Fixed 2026-08-15 by deriving that coefficient in double (0.00398457 / 0.00293958
/ 0.00272623, strictly decreasing); gated by `tests/test_smooth_law.cpp`'s G6.
The per-sample slew is deliberately still float — `k` itself is representable and
was measured tracking the analytic settling curve at the same τ values.

**One octave further down, SMOOTH stops resolving again (accepted, 2026-11-04).**
TIDE gained an x1/8 end (`kTideRatios`, `tide_free`: hard left is now x1/8; the
free curve's x1/4 sits at TIDE 1/6, the ladder's at 0.1). The figures above
were all taken at the old corner, which is now TIDE free 1/6, and they reproduce
to the digit there. At the new corner — RATE 0 × PACE 0 × TIDE 0, free, the
SOURCE lane cycling in ~6400 s — deck A's SOURCE p2p reads 0.00534749 /
0.00534734 / 0.00534731 at SMOOTH 0.20 / 0.60 / 1.00 over 20 s, and 0.00714761 /
0.00635952 / 0.00635949 over 60 s: monotone only by ~3e-8, i.e. SMOOTH has no
reach there. The mechanism has **not** been probed; the float state of the tick
slew (`OnePole _slew_tick`, `_value += _kof * diff` against a `_kof` near 1e-6)
is the suspect, not a finding. Accepted by Bastian rather than fixed, because a
1.8-hour lane cycle is a near-static offset anyway; G6 stays at the x1/4 corner,
where it is still a gate that can go red.

**`_melodic` is not a choice.** `super_modulator.cpp:14` sets it unconditionally
to `i == LANE_PITCH`. Exactly one lane of five is melodic, on every deck, always.
There is no host call that changes this.

### The consequence that keeps getting missed

Read the p2p column across a *row*, not down it. At SHAPE 0 a melodic STEP lane
on a **SAMPLER or BBD** deck emits **2.000** — the sine sampled at 8 step
boundaries, which is 5 distinct values (`0, ±0.7078`, `±1` — `wave_sine` is
`fast_sin`, error < 1.2e−3), seed-independent, identical on every FORM and every
`SongMode`. It carries no melodic information at all, and on those two engines the
phrase still only appears at the S&H end of the bank.

Until 2026-08-14 that was the measurement for **every** STEP deck, note engines
included, and it is the reason the melody system was unreachable where the
instrument plays: FORM moved nothing below SHAPE 0.75 (measured, 0 of 4
`Principle`s differing from `TwoMotif` at SHAPE 0.00 and 0.50, on seeds
999/12345/7/4242) — a quarter of one knob was the whole of where it lived. A
note deck now emits the phrase at every SHAPE
instead — measured 3 of 4 `Principle`s differing at SHAPE 0.00, 0.50 and 1.00 on
all four seeds, pinned by `tests/test_melody_reachable.cpp`. Its ambitus is
**much smaller than the staircase's, and not a constant**.

**The phrase ambitus is a distribution, not a number.** Ten seeds (999, 12345,
7, 4242, 31337, 1, 2, 3, 77, 888), correct construction order, **default FORM**
(`Principle::Hierarchical`, `song_form.h:52` — FORM now moves this lane at every
SHAPE, so a probe that sets another `Principle` measures another distribution),
rate 0.5 Hz, SHAPE 0, SMOOTH 0, RANGE 1, VARY 0, 20 s:

```
0.155  0.246  0.315  0.318  0.351  0.549  0.594  0.607  0.698  0.822
```

Since 2026-08-14 that is the STEP note deck's distribution as well, not only
FLOW's: at 8 steps the STEP p2p equals the FLOW p2p to the last bit on every
seed in the set, so this is **one** distribution, not two. Re-measured on
2026-08-14 by the map-catches-up task, because it was two: the list this file
carried differed from the measured one in six of its ten entries and reproduced
under no variation tried (10 / 20 / 30 / 60 s, 4 / 8 / 16 steps, SHAPE 0 and 1,
rate 0.2 and 0.5 Hz, with and without a `set_step()` call), while the
`0.155 … 0.822` endpoints quoted beside it for the STEP row reproduced exactly.

So the ratio against the 2.000 sine staircase runs **2.4× to 12.9×** over the seed
set above, and a wider set will widen it. That is a ratio of **lane p2p**; it is
**not** the ratio on the pitch axis, where the clamp of `part.cpp:117` cuts it to
1.8×–10.7× — see §7's closing paragraph before quoting either at the other's
question. Any design that routes phrase values
where a waveform used to be pays a factor in that band — **quote the range, never
a single figure.** An earlier version of this file canonicalised "4.8×" from one
seed measured in the wrong construction order; that is exactly the mistake this
file exists to stop.

### In FLOW the VCV host leaves every lane at one slot

`_steps` is not a property of the engine's FLOW mode — it is whatever the host
last pushed, and the three hosts push different things. On the VCV host the
STPS knob runs 0..16 and `Fireflow.cpp` calls `set_step(p, steps > 0, steps)`:
the position that *selects* FLOW **is** 0, and `set_step` clamps 0 up to 1. So
every lane on a VCV FLOW deck carries `_steps == 1`, and no STPS setting can
raise it without leaving FLOW.

Measured 2026-08-23 (scratchpad `probe_flowsteps.cpp`, spec
[`2026-08-22-mod-sh-split-design.md`](superpowers/specs/2026-08-22-mod-sh-split-design.md)
§7 probe 1). Setup: `SuperModulator`, `init(48000, seed 12345)`, then exactly
the call `Part::set_step` forwards; printed `lane_slots_for_test(i)` (==
`_steps`) and `lane_effective_length_for_test(i)`.

| Call | source | `deck_steps` | lane steps |
|---|---|---|---|
| `set_step(false, 0)` | VCV FLOW | 1 | 1 1 1 1 1 |
| `set_step(true, 8)` | VCV STEP 8 | 8 | 4 16 8 12 6 |
| `set_step(false, 0)` after STEP | VCV, live mode switch | 1 | 1 1 1 1 1 |
| `set_step(false, 8)` | render host (`param_table.h`) | 8 | 8 8 8 8 8 |
| `set_step(false, 16)` | render host | 16 | 16 16 16 16 16 |

Two things follow, and both have already caught a design:

1. **A STEP lane's slot count is its OWN, not the deck's.** At deck STEPS 8 the
   five lanes run 4 / 16 / 8 / 12 / 6 — `lane_slots()` derives each from the
   deck's STEPS through the lane's rate ratio. Anything that needs "the slot
   count" has to say whose.
2. **Any engine feature deriving a grid from `_steps` degenerates to a flat
   line in VCV FLOW.** One latch, then `floor(phase × 1)` never changes again —
   measured p2p **0.0000** over 20 s. This is why the MOD S&H split carries a
   fixed `ModLane::kShFlowSlots = 8` instead of a `_steps` grid, and why
   `tests/test_lane_sh.cpp` has a gate whose only job is to stop that
   "simplification".

A note deck's LANE_PITCH is the exception: `_effective_length()` reads 8
(`kFlowPhraseSlots`) even in VCV FLOW, which is why the melody rows above stand
unchanged.

---

## 2. Axis fan-in — the asymmetry

The played value of a control is not the knob for every control, and **the shape
of the fan-in differs per axis**. This is the single most misleading thing about
the modulation layer: the axes look symmetric on the panel and are not.

| Axis | Sources summed into the played value | Additional multiplicative paths |
|---|---|---|
| **SHAPE** | `_shape` + `_ev_shape` + `_shape_offset` + `_kick_shape`, then clamped (`lane.cpp:559`) | — |
| **SMOOTH** | `_smooth` **only** (`lane.cpp:349` → `:360`) | — |
| **RATE** | — | `_phase_inc * (1 + _ev_rate)`, plus DRIFT via `set_rate_scale` |
| **PHASE** | `_phase + _ev_phase` (`lane.cpp:114, 557`) | — |

**SHAPE has four writers. SMOOTH has exactly one.** `ModLane::_smooth` has a
setter, a reader, and nothing else — grep for it and filter out the unrelated
`_morph_smooth` / `_lvl_smooth` / `_drift_smooth` / `PartFx::_smooth`. That
asymmetry — not the waveform bank — is why one knob feels unpredictable and the
other feels inert.

The three hidden SHAPE contributors and their ranges:

| Source | Set by | Range | Character |
|---|---|---|---|
| `_shape_offset` | DRIFT, per control tick (`center.cpp:143-144`) | `±0.15 · tap · weather · drift`, taps `{+0.8, −1.0}` — the smoothed DRIFT knob is a **fourth factor**, which is what makes the term exactly 0 while DRIFT is 0 | continuous, τ ≈ 45 s |
| `_ev_shape` | EVOLVE random walk (`lane.cpp:698`) | clamped `±0.25` | drifts, decays on settle |
| `_kick_shape` | SPOT (`lane.cpp:403,418`) | `±0.35` per draw, **accumulates** | decays to 0, τ ≈ 1.5 s |

**The fan-in also differs per lane.** `SuperModulator::spot()` skips `LANE_PITCH`
deliberately (`super_modulator.cpp:182` — "the melody is the anchor everything
else stumbles around"), while DRIFT and EVOLVE reach all five. So:

- **PITCH lane:** ±0.40 sustained (DRIFT + EVOLVE).
- **Texture lanes:** ±0.75 peak, of which ±0.35 is a decaying gesture.

Either way, **more than a third of the axis is not under the knob.** A knob at 1.0
can be pulled down to `0.60` on the melodic lane and `0.25` on a texture lane
just after a SPOT; any caller that sets the knob below 1.0 widens the band
further.

⚠️ **Those two bands are computed worst-case envelopes, not measurements** — the
only inferred numbers in this file, flagged as such. Reaching an edge needs
`|weather| = 1` **and** DRIFT at 1 **and** `_ev_shape` pinned at its clamp **and**
a fresh SPOT draw at its extreme, all at once. Nobody has measured the actual
distribution. The safe conclusion is directional and holds regardless: a spec
that says "at SHAPE 1 the behaviour is X" is describing an axis value the player
may never reach — and §3 below shows the one place where reaching it matters most.

---

## 3. The top of the SHAPE knob is a fade-out, not a waveform

Measured on a texture lane, FLOW, 30 s, seed 999. Pinned by
`tests/test_engine_map.cpp` (§3 case: the fade law at 0.90, p2p ≈ 0 at 1.00, the
non-zero park point across seeds, and VARY reviving the corner):

| SHAPE | VARY | p2p | distinct values |
|---|---|---|---|
| 0.70 | 0 | 1.600 | 796 |
| 0.80 | 0 | 1.600 | **2** |
| 0.90 | 0 | 0.800 | 2 |
| 0.95 | 0 | 0.400 | 2 |
| **1.00** | **0** | **0.000** | **1** |
| 1.00 | +0.5 | 0.906 | 5 |
| 1.00 | −0.5 | 0.450 | 4 |

Above SHAPE 0.75 the bank crossfades pulse → S&H (`waveforms.h`), so this is the
**top quarter** of the knob. On a **non-melodic lane in FLOW** `_sh_slot()`
returns 0 permanently — not because `_cur_step` is stale, but because of the
**explicit early return** at `lane.cpp:569`, `if (!_step_mode && !_flow_melody_on()) return 0;`,
taken before `_cur_step` is read at all — its observable face (distinct = 1 over
30 s) is pinned by `tests/test_engine_map.cpp` (§4 case). So "S&H" is a frozen
constant, and the
crossfade toward it is an **amplitude fade to a fixed DC offset**. Depth falls
linearly: p2p = 2·(1 − 4·(sh − 0.75)).

**It does not fade to silence, and this distinction matters.** The lane settles on
the held value, which is nowhere near zero. Measured at SHAPE 1.00, VARY 0, ten
seeds:

```
+0.090  −0.157  −0.227  −0.355  −0.382  −0.390  −0.520  −0.527  −0.527  +0.274
```

So the target parks at base + depth·(up to ±0.53), **permanently and per seed**.
A designer reading "the modulation turns off" expects the base value; what
actually happens is a silent static offset. Different bug, different fix.

VARY is what makes that corner move at all — mutation is the only thing that
changes the held value (VARY +0.5 restores p2p 0.906). This is the mechanism
behind the "SHAPE is unpredictable" report: for a quarter of its travel the knob
does not change the shape, it fades the modulation out onto an arbitrary offset,
and whether it does depends on a *different* knob.

The finding survives attack: unchanged across seeds 999 / 12345 / 7, across rates
0.05 / 0.5 / 2.3 Hz, under SMOOTH 0.5 and 1.0 and `_fixed_slew` (which add slew
ringing, not depth), and it scales proportionally with RANGE. The `distinct = 2`
is not a rounding artefact — the exact-float count is also 2.

---

## 4. Write-side index

Behaviour that depends on a variable is only as knowable as that variable's
**writers**. Reading the reader tells you nothing. The non-obvious ones:

| Variable | Written by | Never written by |
|---|---|---|
| `_cur_step` | STEP path and the FLOW-melody path. `tick()` also writes it in a non-STEP branch (`lane.cpp:1018`), unreachable for the FLOW LFO only because `next_edge` is always 1.0 there | — but for the FLOW LFO this is moot: `_sh_slot()` **early-returns 0** at `lane.cpp:569` before reading `_cur_step` at all. Do not reason about its value on that path |
| `_flow_melody` | `part.cpp:43,441` from the engine id: **off for SAMPLER and BBD** | any host directly — the only way to move it is to change the deck's engine |
| `_melodic` | `super_modulator.cpp:14`, unconditionally, once | anything else, ever |
| `_active[slot]` | boots **all true** (`part.h:639`); the only writer that runs by itself is `Fireflow.cpp:880` (LANE_PITCH, `!samplerPart`), pushed every block | **`engine/` itself — no engine code ever writes it. Away from that one host line it moves only when a caller sets it explicitly (the render host's `set_target_active` scenario action, or a test)** |
| `_shape_offset` | `center.cpp:143-144` every control tick | — (it is re-pushed continuously; it cannot be "left" at a value) |

### Settled: a Sampler deck's PITCH lane is deactivated by the host, not by the engine

`_active` boots **true**, and no engine code ever clears it. The single writer
that runs on its own is the `Fireflow` module, which pushes
`set_target_active(LANE_PITCH, !samplerPart)` every block — so under `Fireflow` a
Sampler deck's PITCH lane is deactivated, and under **any caller that does not
make that call** the same deck keeps `_active[LANE_PITCH] == true` while
`_flow_melody` is false (engine id). Two reviews disagreed on this; the code
settles it. `tests/test_param_impact.cpp:152-159` (`apply_patch`'s FORM/SONG
branch) depends on exactly this — it
forces `_active` on for the FORM/SONG cases precisely because nothing else in
the engine would.

⚠️ **The host-side deactivation is a known defect, not a contract.** It is
recorded here so the question stops being re-argued, not so the behaviour is
preserved — do not build a design that relies on it. `part.h:634-638` already
flags the neighbouring half of the same problem: the `Fireflow` module re-pushes
`set_target_active` every block, so the day an M6 pad can toggle `LANE_PITCH`
that push will silently overwrite it, *"harmless today only because the pad
doesn't exist yet."*

---

## 5. Floating point: what is not an identity

- `lerpf(a, b, t)` is `a + (b − a)·t`. At `t == 1` this is **not** `b`.
  Worst **absolute** error over operands in `[−1, 1]`: **5.96e−08 = 2⁻²⁴**, measured.
- The mismatch *rate* is not a property at all — it depends entirely on how you
  sample. Measured on different sweeps of the same function: 10.4 %, 9.4 %, and
  0 % (uniform random floats, coarse enough to be exact). A rate quoted without
  its sweep is meaningless.
- **The error is not 1 ULP.** Worst measured ULP *distance* on a 4001-point grid:
  **1024**. The absolute error is bounded because the operands are; the relative
  error is not, and it blows up as the held value approaches zero.
  → **Write such a gate as an absolute epsilon of ~6e−08. A ULP-relative or
  exact-equality gate fails near zero and cannot be trusted to go RED for the
  right reason.**
- Consequence: `shape_value(ph, 1.0f, hold)` does **not** return `hold` exactly,
  despite the claim in `2026-08-13-flow-melody-engine-design.md:328-330`, which is
  wrong. `ModLane::_compute_raw()` carried the same claim in a comment until
  2026-08-14, when spec `melody-reachable` rewrote that comment and dropped it —
  do not reintroduce it there.
  `test_waveforms.cpp:14-15` passes only because it already uses `.epsilon(0.01)`.
  Any gate written as bit-identity across this call cannot be relied on.

---

## 6. Probes

The rule this file exists to serve:

> **No runtime claim enters a spec, plan, or review reply until a probe has
> printed it.** A number quoted from a review is a claim, not a measurement.

It costs 0.4 s to compile and 0.1 s to run:

```bash
source env.sh                       # clang on PATH; never in a shell used for shell/ or bench/
clang++ -O2 -Iengine -o probe.exe probe.cpp engine/mod/lane.cpp
./probe.exe
```

Note `-Iengine`, not `-I.` — engine sources include as `mod/lane.h`. Types live in
`namespace spky`. Probes are scratch files; they belong in the scratchpad, not the
repo. Promote one to `tests/` only when it asserts something worth defending.

Skeleton:

### Construction order is part of the measurement

**`set_melodic()` must come BEFORE `init()`.** `init()` reads `_melodic`
(`lane.cpp:70`) and branches: melodic → `_generate_pattern_a()`, non-melodic →
`_fill_walk()`. `SuperModulator::init` therefore orders them that way
(`super_modulator.cpp:14-15`). A probe that calls `init()` first measures a
melodic lane whose RNG stream was consumed by a contour walk the engine never
runs on it — a different object, with different numbers.

This is not hypothetical: the first version of this file shipped a skeleton with
the order reversed, and §1 row 4 carried its wrong figure (0.420 / 10 distinct
instead of 0.246 / 7) into the map until an independent review re-measured it.
**A probe is only as good as its setup, so the setup belongs in the report.**
State seed, rate, duration, and construction order beside every number.

```cpp
#include "mod/lane.h"
#include <cstdio>
int main(){
    spky::ModLane l;
    l.set_melodic(false);              // BEFORE init() -- see above
    l.init(48000.f, 0x1234abcdu + 2u * 2654435761u);   // a Part-style seed, k = 0 -- see "Seeds" below
    l.set_step(false, 8);
    l.set_rate_hz(0.5f); l.set_shape(1.0f); l.set_smooth(0.f);
    l.set_range(1.f); l.set_variation(0.f);
    float mn = 1e9f, mx = -1e9f;
    for (int i = 0; i < 48000 * 20; i++) { float v = l.process(); if (v < mn) mn = v; if (v > mx) mx = v; }
    printf("p2p %.4f\n", mx - mn);
}
```

Set `set_smooth(0.f)` when you want to see the raw target; the slew otherwise
hides everything the target does. Count `distinct` values alongside p2p — that is
what separates "a waveform" from "a two-value square", and p2p alone will not tell
you.

### Seeds are part of the measurement, and small ones lie (2026-10-26)

**Probe with Part-style seeds: `0x1234abcd + (k + 2)·2654435761`** (32-bit
wrap), k = 0..199 for a distribution; k = 0 is the seed deck A's PITCH lane
gets. That is how the instrument seeds its lanes (`SuperModulator::init`:
`seed_base + i·2654435761`), and the skeleton above uses it for that reason.

Do not use a small seed (7, 999, 1, 777, 4242, 12345 …) for anything that goes
through the pitch chain. `spky::Rng` is a bare xorshift32, and a small seed's
first draws sit near −1: **7 of this file's 10 probe seeds draw −0.86 or lower
first**, and their first composed phrases average −0.33 to −0.85. A phrase
sitting low like that stays inside the span at RANGE 0.5, so the old upward
shift of `apply_range` never showed — which is how the RANGE table in §7 came
to say the opposite of what the instrument does. Deck A's real PITCH-lane seed
draws +0.168 first and composes a phrase averaging +0.020; deck B's draws
+0.935 and averages +0.658. Measured in
[`2026-10-26-pitch-range-law-design`](superpowers/specs/2026-10-26-pitch-range-law-design.md)
§3.4. The per-state numbers of §1 are small-seed measurements too (marked there);
they describe the raw lane, before the pitch chain, and were not re-measured.

### Measured: ROOT reaches BBD only in STEP; the song offset never does (2026-10-19)

Setup, since a number without it is a claim: the `test_param_impact.cpp` rig (two
`Instrument`s, static echo/BBD memory, 48 kHz, first 0.5 s skipped, relative RMS
difference), main @ `c7daab04`, offset not yet wired. The four frozen-point numbers
below ran 4 s each. The BBD probe: deck A on BBD, deck B muted, based on STEP point 0,
root 0 against root 5, 6 s.

| Mode | ROOT 0 vs 5 on a BBD deck |
|---|---|
| FLOW | **0.0000** — inert; the quantizer is bypassed on the delay clock |
| STEP | **0.2215** — alive; the delay clock steps on the scale grid, so ROOT's grid reaches BBD |

On the four frozen operating points (`tests/param_impact_points.h`), deck root 0
against 11 moves audio in both modes on both decks: master 1 FLOW A 0.751 / B 1.169,
master 2 FLOW A 0.950 / B 1.068, master 3 STEP A 0.119 / B 0.943, master 8 STEP
A 1.015 / B 1.003. `P_ROOT_A` and `P_ROOT_B` therefore need no entry in
`test_param_impact`'s expected-inert sets.

**The song-offset latch rule.** A note deck carries `Part::_song_offset`, the
deck's root folded to the nearest signed distance from C
(`song_offset_for_root`, `part.h:36`: C..F# -> 0..+6, G..B -> -5..-1; any int is
reduced mod 12 first). It is latched in exactly two places and nowhere else:

- `Part::init`, `part.cpp:109-110` — init regenerates the phrase outside the lane's
  rebuild counter (`lane.cpp:86`), so it latches from the root the quantizer
  holds at that moment; neither `Instrument::init` nor `Quantizer::init` resets
  it. A host that re-inits a running instrument therefore pushes the CURRENT root
  with `set_root` before `init`: the VCV site is `Fireflow::reinit()`
  (`host/vcv/src/Fireflow.cpp:639-641`, guarded by `test_panel.py`'s
  `test_reinit_pushes_the_root_before_init`). Without the push, Rack's Initialize
  (params reset first, then `onReset` → `reinit`) latched the pre-Initialize root,
  and the next tick's `set_root(0)` only moved the grid — measured by the final
  review: from ROOT_A = D / ROOT_B = G, offsets stayed +2/−5 at roots 0/0. With it,
  Initialize latches 0, and an SR change or a patch open latches the patch's own
  root. `shell/` and `host/render/` init once, on a fresh instrument at root 0.
- the top of `Part::_control_tick`, `part.cpp:289-292` — when
  `ModLane::phrase_builds()` (`lane.h:83`) has moved since the last look. That
  counter is bumped only in the `if (rebuild)` branch of `_apply_pending_song_work`
  (`lane.cpp:328`), i.e. a full rebuild of pattern A. The `rebuild` condition
  (`lane.cpp:314-317`) is `form_pending || new_pending || length_pending ||`
  the B pattern's groove length is 0, and what raises those is:
  `ModLane::new_phrase` (`lane.cpp:279`, which the panel's SONG knob issues once
  per rung detent via `inst.new_phrase(p)`, `control_law.h:843`); a FORM change
  (`lane.cpp:144`); a change of the effective phrase length, i.e. STEPS
  (`lane.cpp:262`); and entering STEP, but only when the lane is melodic at init
  and the B pattern's groove length is 0 (`lane.cpp:263-265`), so it is not
  unconditional. A bare engine `set_song` only sets `song_pending`, which is not
  in the `rebuild` condition: it does not rebuild and does not re-latch. Partial
  RENEW renewals do not count.

A ROOT turn alone moves the quantizer's grid and re-latches nothing. The offset
is *applied* by `_offset_norm()` (`part.h:822`), added to the pitch before the
quantizer and before the 0..1 clamp, on note engines only; BBD and SAMPLER read 0
(their PITCH lane is the delay clock or a scan, not a note — owner ruling
2026-08-07, `lane.h:293`). Measured in `tests/test_song_offset.cpp`: a song
rebuilt at root 2 sits **exactly +2 semitones** from the root-0 song, and a ROOT
turn alone does not re-latch. At pitch level, a deck turned to D without a
rebuild sits at most **1 semitone** from the C song (a grid re-snap, boot scale
Dorian) and on **0 of 2000** ticks at +2; with `_offset_norm()` sabotaged to read
the live root it sat at +2 on 2000 of 2000 (`check_turn_is_not_transpose`).

Not measured, open: what the offset does under PULL gravity (the quantizer ignores
the root while gravity is on, `pitch/quantizer.h:138`), and how often an offset of the
same sign pins part of a song at the span edge (0 or 36 semitones) when TUNE is far
from centre.

### Measured: where TUNE puts the root (2026-12-23)

Pitch 0 is 110 Hz, an A, and `Quantizer::root_semis()` counts from there: root 0
is A, root 3 is C. The ROOT knob starts at E and goes through
`control::root_from_knob()` (at C until 2026-12-29); until 2026-12-23 the hosts passed it straight on, so
a knob on C sounded an A.

A note deck's melody moves around semitone 18 + TUNE + song offset. With TUNE at
noon that centre is the key's fourth. It is a root only when TUNE stands at
12j - 18 semitones, in every key: knob positions 0, 0.2, 0.4, 0.6667 and 1. Each
of these zones is 3 to 6 % of the travel wide. `engine/pitch/root_tune.h` holds
the positions; the tuning aid (`Instrument::set_tuning()`) sounds them.

The aid is a state of the part, not a lane: `_tuning_tick()` replaces PULL's half
of `_control_tick()`, `_note_suppressed` silences the sequencer's notes, and the
engine is driven as in FLOW. It works on SYNTH, WAVE, BODY and FEED.

### Measured: the RATE window, in steps per beat (2026-11-04)

Deck B STEP 8, SYNC on, 120 BPM, PACE x1, 16 s, counting `lane_fired(PITCH)`
(scratchpad `probe_rate.cpp`). A ladder name is one lane cycle; a step is an
eighth of it whatever STEPS says. The old window ("8 bars" … "1/32", 17 even
rungs) read 0.28 … **8.03 at noon** … 64.03 steps per beat. The reshaped
window (12 rungs: five at 0.1 left of noon, six at 1/12 right of it) reads
0.06 ("64 bars") … **1.03 at noon** ("2 bars", one step per beat) … 8.03
("1/4", 32nds). An intermediate same-day version with "1/2" at noon (4.03)
was still too fast by ear. The extra 0.03 is the step that fires at t = 0. At PACE x1/16 every figure is
16 times smaller. The slowest synced corner (64 bars, PACE x1/32, 50 BPM,
1.0e-4 Hz) still moves at the commanded rate: 0.020345 of a cycle in 200 s,
against 0.020345 expected (`probe_corner.cpp`) -- the lane phase is double.

### Measured: CLOCK and RESET (2026-10-19)

Spec `2026-10-19-clock-and-reset-jacks-design.md` §3 holds the originals. Setups
first, since a number without one is a claim: desktop probes, `clang++ -O2`, main
at `18d6fe01`, 48 kHz, probes in the session scratchpad (the first four items are
those probes; the block-exact item's single-period values are computed, as spec
§3 marks them; the numbers tagged `test_restart.cpp`, `test_clock_law.cpp` and
`probe_clock.cpp` were printed on the branch `claude/clock-reset-jacks`).
Nothing here was run in Rack or on a board.

- **`reset_transport()` jumps the lanes hard and does not touch the song.**
  `Instrument` in STEP, sync on, 120 BPM, 8 steps, reset at 10.30 s, 10.55 s and
  10.80 s. Each time deck A's pitch lane stands at phase **0.004** two
  milliseconds after the reset (**0.001** wanted); the route is
  `Instrument::reset_transport` -> `SuperModulator::reset_phases`. The song
  position keeps counting (20 -> 39 over the next ~10 s), so the song does not
  restart. `Instrument::restart(age)` (2026-10-19) is the call that does: it
  runs `reset_transport()`'s work and sends every STEP deck's song to phrase 0,
  pattern A (`tests/test_restart.cpp`: deck B song position 3 -> 0, pattern 1 ->
  0, pitch phase **0.004201** one block later). With no deck in STEP it returns
  false and changes nothing.
- **Resetting only one deck's lanes drags the other.** Probe `rv_flow_drag.cpp`:
  transport plus the STEP deck's lanes reset, the FLOW deck's phase kept,
  compared against a run without a reset. The cause is `Center::update`:
  it servos both decks onto the transport in the GRID world with no STEP check
  (`center.cpp:166-181`) and couples them by Kuramoto and grid gravity in the
  FREE world (`center.cpp:185-236`). Factory patch (COUPLE 1.0, deck A FLOW/FEED,
  deck B STEP 8, PACE x1/16): deck A's pitch scale sits at the 0.35 cap and is
  still **0.21** cycles off after 120 s. PACE x1, 120 BPM: up to **0.32** for
  about 4 s. FREE zone: **0.375** at COUPLE 0.45, **0.795** at 0.4999, **0.10**
  at 0.2, **0** at COUPLE 0. So a restart resets both decks' lanes. The gate in
  `test_restart.cpp` ("a FLOW deck is not dragged") reads **0** in GRID and in
  FREE (knob 0.45, engine couple 0.9) against a bound of 1e-3; with only the STEP
  deck's lanes reset it reads **0.395** (GRID) and **0.113** (FREE).
- **Pulses outside 20..400 BPM still phase-snap in the engine.** Probe
  `rv_range.cpp`. `Transport::clock_pulse` rounds to the nearest pace multiple
  whatever the period (`transport.h:36-41`). 480 BPM pulses (80 in 10 s) leave
  the transport at **0.000 beats**, at PACE x1 and x1/16 alike: it stands still.
  15 BPM pulses make it lurch about 0.3 beat backwards on every pulse. The clock
  law therefore drops such a pulse before the engine sees it.
- **VCV's old tempo formula, replayed (not a Rack run).** `Fireflow.cpp` zeroed
  `clkSamples` on every edge and computed `60 * sr / clkSamples` on every
  control push (every 16 samples), which is the time since the last edge, not
  the period. On a 120 BPM clock, 1350 of 4500 law ticks fall outside 20..400
  and fall back to the TEMPO knob; the accepted values run from 120 to 400 BPM.
  `Transport` at 500 Hz, `clock_pulse(1.0)` per edge, knob 140 BPM: **30.6**
  beats for 16 pulses at a 120 BPM clock, **32.3** at 60 BPM, **15.9** at 240
  BPM. Replayed again through the real `Instrument` in `test_restart.cpp`
  ("clock law drives the transport one pace step per pulse"), 120 BPM, edges
  every 24000 samples: the VCV formula counts **32.0000** beats at PACE x1 and
  **2.0000** at x1/16 (16 pulses), the shared law **16.0000** and **1.0000**.
  Whether Rack shows the double tempo is open until Bastian's check.
- **Block-exact test tempos hide quantization** (computed, spec §3). 60, 120 and
  240 BPM are exactly 500, 250 and 125 blocks of 96 samples. 130 BPM is 230.77
  blocks, so a single-period measurement alternates **130.435 / 129.870** BPM
  (60 * 48000 / (230 * 96) and / (231 * 96)). Every `set_tempo_bpm` change moves
  FLUX's delay target (`flux.cpp:41-67`), which slews with 30 ms (`flux.cpp:22`,
  `:205`). The clock law's window of 9 edges (8 periods) brings the largest
  per-pulse step at 130 BPM, 96-sample stamping, to **0.0704** BPM (printed by
  probe `probe_clock.cpp`; `tests/test_clock_law.cpp` asserts only that the step
  stays below the bound 0.0705).
- **The averaging window and the band** (`control/clock_law.hpp`, probe
  `probe_clock.cpp`). Stamp quantization q bounds a k-period mean by
  `bpm * q / (k * P - q)`: at 130 BPM, q = 96, **0.5658 / 0.1410 / 0.0705 /
  0.0352** BPM for k = 1 / 4 / 8 / 16. A tempo step of 120 -> 90 BPM settles by
  the 2nd pulse (outside the 1.2 band); the in-band step 120 -> 105 reaches 105.00
  at the 8th. A 55/45 swing at 120 BPM measures **0.00000** BPM error once the
  window is full. The cost: swing beyond about 59/41 is held at the window value.
- **The reset window.** `double(0.010f) * 48000.f` printed **479.99998927**, so
  the first window test missed a reset exactly 10 ms after the pulse. The law
  now uses the whole-sample threshold 480, compared inclusively.
- **Start from stop rounds a stale beat a whole step off** (spec §10, branch
  `claude/mystifying-fermi-73e377`). `tests/test_restart.cpp` "start from
  stop": real `Instrument` with deck B in STEP + `ClockLaw` in 96-sample blocks,
  knob 79.5 BPM, RESET with edge 1, transport beats right after edges 1..5.
  Rounded (before): 120 BPM **0, 1, 2, 3, 4**; 170 BPM **0, 0, 1, 2, 3**; 50 BPM
  **0, 2, 3, 4, 5**; 50 BPM at PACE x1/16 **0, 0.125, 0.188, 0.250, 0.312**.
  Counted (`ClockOut::counted` -> `clock_pulse_counted()`): all four land on
  **0, 1, 2, 3, 4** pace steps. Without a RESET the probe (`probe_start.cpp`,
  same setup, edge 1 at 1.015 beats) still rounds: 170 BPM goes 1.015 -> 1.000,
  50 BPM 1.015 -> 3.000.

### Measured: the deck route on SAMPLER, and the bar clock (2026-11-07)

Spec `2026-11-07-sampler-records-other-deck-on-the-bar-design.md` §3 holds the
probes in full; the facts a design needs:

- **The route.** With `excite_other_deck` on, a SAMPLER deck records
  `fast_tanh(audio_in + other_deck_tap)`. The tap is the other deck after
  GRIT / FLUX / COMP, before CHOKE, MORPH, the reverb return and the limiter,
  one sample late. Off: take RMS **0.00000**; on: **0.06932** against the
  tap's 0.0697 (A = SAMPLER, B = SYNTH init, 120 BPM). The tanh costs the
  audio input nothing at amplitude 0.1, **−0.5 dB** at 0.5 and **−1.5 dB**
  at 0.9. The monitor plays the raw audio input only (`set_monitor_in`), so
  the other deck is not heard twice: before that, master RMS went 0.0425 ->
  **0.0706** during REC. Two SAMPLER decks recording each other stay bounded
  (taps peak 2.59 with the old monitor, 1.41 without).
- **The board route.** The shell turns the route on for a SAMPLER deck every
  tick (`Events::sampler_part`, `panel_step.cpp`); from 2026-10-27 to
  2026-11-07 only a BBD entry did, so SAMPLER recorded the input alone.
- **A bar is 4 transport beats** -- the REC snap's choice; the engine had no
  bar before. `Instrument::last_bar_frame()` interpolates the line inside its
  96-sample control block and floors it: lines a bar apart at 120 BPM land
  **96 000 ± 1** frames apart, and within 1 frame of a per-sample reference
  at 120 and 130 BPM and at PACE x1/4 and x4 (`tests/test_bar_clock.cpp`).
  RST logs a line at its own frame, RESET (`restart(age)`) at its back-dated
  frame, and a clock edge that snaps the count backwards logs nothing and
  repeats no line (same file).
- **The delayed writer.** With the snap on, the sampler writes from its ring
  one beat (`D` frames) behind the input, `D` fixed while the writer is busy.
  A snap-on press 0.3 beat off a line records the same take, frame for frame,
  buffer, `rec_size()` and markers, as a snap-off press on the line
  (`tests/test_rec_snap_instrument.cpp`). Snap off is `D = 0`, no ring read,
  and every render hash is unchanged.
- **`init()` and the monitor.** `Instrument::init()` does not reset a
  sampler's monitor flag; a probe that reuses one `Instrument` inherits a
  monitor left on by the case before. Use a fresh instrument per case. (The
  REC snap's own held and requested state *is* reset by `init()`.)

---

## 7. Reachability: where the melody lives on the axes

§2 and §3 describe what a knob position *does*. This section is about which
positions the melody is actually *reachable* from — a different question, and
the one that decides whether a feature exists in play.

Until 2026-08-14 this section opened on a population study of the terrain
generator: how often a drawn patch put a deck in §3's fade zone (about 5 %),
and the fact that it never did so on a drone, half of all draws, because the
drone's SHAPE span was capped at `{0, 0.25}`. That generator was deleted with
the terrain layer; the study cannot be reproduced and is not restated here. Its
by-ear content — the drone SHAPE cap and the coupling finding around it — is in
[`docs/attic/taste-by-ear-notes.md`](attic/taste-by-ear-notes.md) §1.3.

**What survives it, and is engine truth rather than population truth:** the
played SHAPE is the knob plus the three in-lane offsets of §2 and nothing else,
and on the melodic lane those offsets total ±0.40. So a SHAPE knob parked below
0.35 cannot reach the 0.75 where the bank starts crossfading toward the phrase,
whatever else is turned. **On a SAMPLER or BBD deck the melodic phrase
therefore lives in the top quarter of the *played* SHAPE and nowhere else**
(knob 0.35 and up, not knob 0.75 and up) — those two
engine classes still route PITCH through the waveform bank in both modes (§1).
A note deck no longer depends on any of this: since `07d5b9d` it emits its
phrase at every SHAPE.

### The melody's second gate: RANGE, through the quantizer

The pitch axis is 36 semitones over `0..1` (`part.cpp:228-229`; the
`_detune_cents * 1/3600` at `:244` corroborates), and `LANE_PITCH` is handed
depth 1.0 unconditionally (`part.cpp:98`), so a lane value lands on that axis
directly.

**Superseded 2026-10-26** by the centred RANGE law
([`2026-10-26-pitch-range-law-design`](superpowers/specs/2026-10-26-pitch-range-law-design.md)).
This section used to say that the ambitus peaks at RANGE 0.5 and that the gate
was **unsolved**. Both were artefacts of the probe seeds (12345 / 777 / 4242 are
small seeds; see §6, "Seeds are part of the measurement"): on a note lane
`apply_range` was the centred law plus an upward tent, and with seeds like the
instrument's the knob's centre was its *worst* position. On a note lane RANGE is
now a pure width, `v·r`, around a fixed centre (semitone 18 plus TUNE plus the
song offset), and a note deck's pitch sum is reflected into the span rather than
clamped. What the phrase moves, after quantizing — spec §5.1, Dorian, STEP, 8
steps, VARY 0, TUNE 0.5, 200 Part-style seeds, today's law → the new one:

| RANGE | one-note phrases | off the span (clamped → reflected) | rail notes | root share | span (semitones) |
|---|---|---|---|---|---|
| 0.10 | 39.0 → 50.5 % | 0 → 0 % | 0 → 0 % | 8.4 → 0.0 % | 1.09 → 1.11 |
| 0.20 | 16.3 → 20.1 % | 0 → 0 % | 0 → 0 % | 30.2 → 2.0 % | 2.78 → 2.66 |
| 0.25 | 14.4 → 15.0 % | 0 → 0 % | 0.4 → 0 % | 17.4 → 3.3 % | 3.26 → 3.30 |
| 0.30 | 14.2 → 12.0 % | 1.5 → 0 % | 2.7 → 0 % | 13.0 → 8.4 % | 4.00 → 4.06 |
| 0.40 | 13.3 → 8.2 % | 15.5 → 0 % | 22.0 → 0 % | 24.0 → 13.8 % | 4.58 → 5.46 |
| **0.50** | **29.4 → 5.6 %** | **45.0 → 0 %** | **58.0 → 0.5 %** | **58.5 → 14.6 %** | **3.89 → 6.78** |
| 0.60 | 13.9 → 5.4 % | 23.2 → 1.1 % | 27.3 → 0.4 % | 34.4 → 13.7 % | 6.21 → 8.01 |
| 0.75 | 6.1 → 4.9 % | 11.0 → 2.7 % | 13.2 → 1.0 % | 24.2 → 14.5 % | 9.08 → 9.76 |
| 0.90 | 5.3 → 3.1 % | 7.7 → 4.8 % | 9.0 → 1.9 % | 19.8 → 14.5 % | 11.25 → 11.27 |
| 1.00 | 4.1 → 2.7 % | 7.9 → 7.9 % | 9.8 → 3.4 % | 19.2 → 13.1 % | 12.30 → 12.17 |

The old law's worst position was RANGE 0.5 (29.4 % one-note phrases, 58.0 % rail
notes); under the new one it is the bottom of the knob, where a phrase
spans about one semitone and is a drone with a little motion (50.5 % one-note
phrases at 0.1). Spec D2 asked whether to put a floor there; the default, "no
floor", is what the build does, and it is not yet confirmed by ear
([`by-ear-decisions.md`](by-ear-decisions.md)). The left of each arrow is the
old law under the same seeds, not the table this section carried before.

The superseded table claimed that at RANGE 0.1 a deck plays the entire phrase
on one scale degree, "every FORM, every SONG, every seed". With Part-style seeds
that is the one-note column above: 39.0 % of phrases under the old law and
50.5 % under the new one, not all of them.

**The note floor (2026-10-27).** A note deck (SYNTH, WAVE, BODY, FEED) reaches
one octave below the contract's 0: `Quantizer::NOTE_FLOOR_SEMIS` = −12, 55 Hz.
The pitch sum folds at −12 and 36 (`reflect_into`), and the quantizer, the chord
builder and every `pitch_to_hz` clamp take the same floor. TUNE's left half
spans −30 semitones at full instead of −18 (`Part::_tune_norm`); noon and the
right half are unchanged. SAMPLER and BBD keep 0..1 and ±18. Measured
(`tests/test_pitch_range_law.cpp`, "note floor"): base 0.5 with the lane at
depth 0 plays semitone −12 at TUNE 0 and 3 at TUNE 0.25; a SYNTH deck at TUNE 0
with SUB off puts its energy at 55 Hz. The pitch sum's bottom corner moved from
−1.639 to −1.972, still inside the fold's [−2, 3]. The factory patch's TUNE_B
was re-baked 0.1747 → 0.3048 to keep deck B at −11.7 semitones.

### And the inversion, which has since inverted

This section used to close on FORM being unreachable rather than inert: at SHAPE
1.0 three of the four other `Principle`s emitted a different value set from
`TwoMotif`, at SHAPE 0.0 none of them did, and a patch had to be parked in the
top quarter of the knob before any of it began to change.
Commit `07d5b9d` (spec `melody-reachable`) took the
SHAPE dependence off the note engines, and the measurement moved with it.
Re-measured 2026-08-14 — STEP, 8 steps, rate 0.5 Hz, SMOOTH 0, RANGE 1, VARY 0,
20 s, `set_melodic()` before `init()`, seeds 999 / 12345 / 7 / 4242, every cell
the same on all four:

| deck | SHAPE 0.00 | SHAPE 0.50 | SHAPE 1.00 |
|---|---|---|---|
| note engine (`_flow_melody` true) | **3 of 4** | **3 of 4** | 3 of 4 |
| SAMPLER / BBD | 0 of 4 | 0 of 4 | 3 of 4 |

"*n* of 4" is how many of the four other `Principle`s emit a value set that
differs from `TwoMotif`'s. On a note deck FORM now reaches the output at every
SHAPE; on the other two engine classes the old picture stands unchanged, and the
top-quarter gate above is what governs them. Pinned by
`tests/test_melody_reachable.cpp`.

**What did not change is the size of the gesture, and that is the real remaining
limitation.** The staircase a SAMPLER/BBD deck emits at SHAPE 0 is still p2p
2.000, which at RANGE 1 saturates the *whole* 36-semitone pitch axis — measured
36.000 semitones after the base-plus-clamp of `part.cpp:117`, on every seed,
because ±1.0 around a 0.5 base clips at both ends. The note deck's phrase is
0.155 … 0.822 p2p over the ten seeds of §1, which through the same chain is
**3.4 to 19.8 semitones**, i.e. **1.8× to 10.7× narrower**.

⚠️ **That is not the 2.4×–12.9× of §1, and substituting one for the other is a
mistake this file has now made once.** §1's factor is the ratio of *p2p*, before
`clampf(0.5f + v, 0.f, 1.f)`; the clamp is exactly what stops it carrying to the
pitch axis, because it truncates the staircase (which reaches the rails on every
seed) far harder than the phrase (which mostly does not). It also **reorders the
seeds**: the widest phrase in p2p is seed 3 at 0.822, but the widest in semitones
is seed 888 at 19.777, whose p2p is only 0.549. Measured per seed, ten seeds,
setup as in §1: p2p ratio 2.43× … 12.89×, **semitone ratio 1.82× … 10.69×**.
Quote the semitone figure whenever the subject is audible pitch — a RANGE design
sized against 2.4×–12.9× is sized against a limitation overstated by about a
fifth.

So the instrument still moves less
pitch with the phrase than it moved with the decoy that carried no melodic
information; what changed is that the phrase is now what it moves. How much of
those semitones survives quantization is the RANGE gate above, which was
**unsolved** when this was written and is closed since 2026-10-26: see
[`2026-10-26-pitch-range-law-design`](superpowers/specs/2026-10-26-pitch-range-law-design.md).
Settled, and no longer a question for a
SHAPE/SMOOTH design: where on the SHAPE axis the melody lives. Everywhere, on a
note deck.

### PULL: where the follower can bind, and proof a bound note follows live

§7's reachability question applies to PULL too, on a different axis from SHAPE
or RANGE: which of the six part engines the quantizer's gravity mask can
actually reach. Measured 2026-08-22 against `main` @ `224d2ac`, desktop, 48 kHz,
`clang++ -std=c++17 -O2` — the plan this stands behind is
`docs/superpowers/plans/2026-08-22-pull-chord-gravity.md`, "What was measured".

**Reach, six engines × two modes.** One `Part` per engine, constructed then
`init()`'d, `LANE_PITCH` base 0.5, depth 0, scale swapped Dorian → whole-tone
(17.0 st → 18.0 st), pitch read from `target_value(LANE_PITCH)` after 20 000
samples each. No RNG draw in this probe, so no seed applies.

| engine | FLOW | STEP |
|---|---|---|
| SYNTH (1) | quantized | quantized |
| SAMPLER (2) | bypass | bypass |
| WAVE (3) | quantized | quantized |
| BODY (4) | quantized | quantized |
| BBD (5) | bypass | quantized |
| FEED (6) | quantized | quantized |

This is also the answer to "where is PULL inert?" — the follower side does
nothing on a SAMPLER deck, or on a BBD deck in FLOW, because those two cells
already bypass the quantizer in `part.cpp`'s `_control_tick`. `Part::set_gravity`
adds no new gate there; it inherits the one that already exists.

**A sounding note follows a mask change; it is not latched at trigger.** A/B
render, identical `Part`s (SYNTH, FLOW, one note struck with `trigger_manual()`)
except that run B swaps the scale mask 100 ms into the note; 24 000 samples
compared: **24 000 of 24 000 differ, max |d| 0.544.** The change rides the
quantizer's existing scale-change slew, itself measured at exactly **40.0 ms**
— 20 calls at `SynthEngine::kCtrlInterval` = 96 samples, 48 kHz — so a bound
note glides onto a new mask over the same 20 control ticks a scale or root
change already takes. PULL opens no new slew path; it reuses this one.

**Superseded for live retargets, 2026-11-10.** A mask change under a note that
stays bound now runs over `glide_calls` (`Quantizer::set_gravity`'s third
argument), which `Part::_control_tick` sizes at 0.25 × the note length, 20
calls (40 ms) to 1.2 s, eased with smoothstep; a PITCH fire calls
`end_long_glide()`. Measured with a per-sample render probe (scenario: A leads
STEP chords at RATE 0.35, RANGE 0.9; B follows at PULL −1, RATE 0.08 then
0.03, notes ~10.7 s apart): 12 mid-note bends, 10–90 % **730 ms** each
(was 32 ms), max slope 5–12 st/s (was ~100). With B at RATE 0.4 (1.33 s notes)
the 10–90 % is ~167–201 ms. Binding, releasing, and scale/root/mode changes
still take the 20-call linear slew.

**A STEP fire ends that slew, since 2026-12-30.** A STEP voice keeps the pitch
of its strike, so a slew armed on the fire's own tick (a bind, a release, a
ROOT or SCALE turn just before) was frozen into the note: 35 % of a follower's
strikes off the semitone grid at PULL 0.5, now 0. FLOW keeps the slew
(`Quantizer::end_slew`, `Part::_control_tick`).

**A chord is spelled on the note its root is heading for, and its upper voices
glide there on the root's own curve** (`Part::_control_tick`,
`Quantizer::slew_step`). `ChordBuilder::apply` respells a held chord whenever
the root reaches another scale note, so that every tone belongs to that note.
It knows no glide: fed with a root on its way, a third or fifth jumps each time
the root passes a scale note (118 of 135 long bends had such a step in the
first version of the fix). In the case "a chord under PULL glides, and lands in
the scale" of `tests/test_in_scale.cpp`, no voice now moves more than 0.03
semitones per control tick during a long glide. The leader publishes the chord
it is heading for, too, not the classes it passes on the way.

---

## 8. The groove cell: length, rank, and when it exists

Measured 2026-08-15 on a note deck (`_melodic` and `_flow_melody` both true),
STEP, rate 0.5 Hz, SHAPE 0, SMOOTH 0, RANGE 1, VARY 0, `set_melodic()` before
`init()`, seeds 999 / 12345 / 7 / 4242, STEPS 4 / 8 / 16, DENSE 0.0 / 0.05 /
0.125 / 0.25 / 0.5 / 0.75 / 1.0.

- **`pattern_groove.len` equals the STEPS count**, not `pg_target_len()`'s
  constant 8 — that function sizes the pitch motif, not the groove cell.
- **`set_step()` does not regenerate the groove. The next cycle wrap does.**
  Read the table immediately after the call and you get the previous cell: at
  4 steps an 8-slot groove whose slots 4..7 the phrase never reaches. The
  first probe written against this measured exactly that and reported a false
  mismatch on two of three STEPS counts.
- **`rank_of_slot[]` is a permutation of `0..L-1` with slot 0 pinned to rank
  0**, in every cell measured, both patterns of the song pair. Enforced, not
  emergent: `phrase_gen.h`'s groove build fixes `score[0] = 2.0` above every
  other slot's jittered score before the stable sort that produces `order[]`
  (`phrase_gen.h:297`), so slot 0 always sorts first regardless of seed.
- **The firing set is exactly `{ slot : rank_of_slot[slot % L] < k }`** with
  `k = clamp(round(DENSE·L), 1, L)` (`lane.cpp:643`, `:655`) — every cell of
  the sweep matched after the settle wrap.

Pinned by `tests/test_step_accent.cpp`, as exactly as the gates carry it: G1
pins the firing-set formula's `k == 1` case — exactly one note fires and its
accent is 0. The DENSE-1 G2 case checks the *accent set* — `uniq.size() ==
steps` (L distinct values) and `*uniq.rbegin() == Approx(1.0)` (the top one
reaches 1) — which is consistent with `rank_of_slot[]` being a permutation
but is not itself what separates `len == STEPS` from a stale or wrong-length
groove: fires per cycle are bounded by STEPS whatever `L` is (a `k > STEPS`
groove would still only ever fire `STEPS` times), so it is specifically the
`*uniq.rbegin() == Approx(1.0)` assertion — reachable only when the last
distinct accent is `(L-1)/(L-1) == 1`, i.e. `L` actually equals the fired
count — that holds `len == STEPS`. Slot 0 being rank 0 specifically is not
pinned by any gate at all; it rests on `phrase_gen.h:297`'s `score[0] = 2.0f`
(cited above), read directly. The intermediate-DENSE G2 case is what holds
the `groove_length`-vs-`_groove_k()` normalization choice.

### Red-proofing found one real gate gap and one false one; the gap is closed, the other is a documented property

Red-proofing `tests/test_step_accent.cpp` on 2026-08-15 (one-line mutations,
one at a time, `-DCMAKE_BUILD_TYPE=Release`) found that G2 and G3, as they
stood, could not catch the mutation each is named for.

**G2 was a real gap, now closed.** The original case ("at DENSE 1 the contour
is the whole rank scale") runs at `set_density(1.f)`, and `_groove_k()`
(`lane.cpp:643-646`) computes `k = clamp(round(density·L), 1, L)`; at
`density == 1` that is `L` exactly, so `_groove_k() - 1 == groove_length - 1`
and a mutation normalizing `_start_note`'s accent by `_groove_k()` instead of
`groove_length` is bit-identical to the original at the one density that case
exercises. G1 (DENSE 0) can't see it either — the sole firing slot is always
rank 0, so its accent is `0 / anything == 0` regardless of the denominator.
**A new case, "accent G2: at an intermediate DENSE, the fired accents are
exactly the k lowest ranks over L-1", closes it**: at DENSE 0.5, `k < L` for
every STEPS in the sweep (e.g. 4/8/16 steps → k 2/4/8), so
`_groove_k() - 1 ≠ groove_length - 1` there and the two normalizations
diverge. The case asserts the exact accent set `{ r/(L-1) : r in 0..k-1 }`,
not just its bound, which also re-pins that the firing slots are precisely
the `k` lowest ranks. Red-proved: under the `_groove_k()` mutation it fails on
every STEPS/seed pair (first: `CHECK( 1 == Approx( 0.333333 ) )`, steps 4,
seed 999); reverted, all three `accent G2*` cases pass (140/140 assertions).

**G3 was never a gap — it is a property of the source, confirmed rather than
patched.** `_note_accent` is written only by `_start_note`, which runs under
`_step_mode` alone (`lane.cpp:671`), and `set_step()` is the only thing that
changes mode; its `mode_changed` branch zeroes `_note_accent`
(`lane.cpp:211`) on every STEP↔FLOW transition, before `note_accent()`'s
`_step_mode` guard (`lane.h:126`) is ever consulted. So no reachable sequence
can leak a stale STEP accent into FLOW, guard or not, and no gate can be
written that tells a guarded accessor apart from a guardless one — which is
why G3 doesn't. The design spec's §3 used to argue the opposite (the guard as
the load-bearing mechanism, the reset as unaudited support); it now states
the reset as what covers every reachable path and the guard as deliberate
redundancy against a future second writer of `_note_accent`. **The guard
stays, uncovered by any gate, on purpose** — removing it or writing a test for
it were both considered and rejected: cheap insurance the day a second writer
appears is worth more than a gate that could only ever pass.

### The DEC accent is about twice as strong on BODY as on SYNTH

`SynthEngineT<V>::_do_trigger()` (`synth_engine.cpp`) applies one formula --
`set_decay_scale(1.f - (1.f - kAccentDecFloor) * _accent * _decay_n)` -- to
every `V` it is instantiated with, and a comment beside that call used to
claim "at DEC 1 the weakest note rings for `kAccentDecFloor` of the set time"
without qualification. That is exact for `VoiceT` (SYNTH/WAVE), where
`set_decay_scale` multiplies `decay_s` linearly, so the scale factor IS the
ring-time ratio. It is not exact for `BodyVoice` (BODY): `_apply_env()` maps
`_damping = d_s / (d_s + 1)`, which is not linear in `d_s`, so the same scale
factor produces a different proportional ring time.

Measured (seed 99, `set_cycle(0.25f)`, one struck note, DEC knob 1.0, note
length = index of the last sample above 5% of the note's own peak,
`tests/test_step_accent.cpp`'s `note_len_samples` helper): at accent 1 vs.
accent 0, SYNTH goes 42929 → 13231 samples, ratio 0.3082 (matches
`kAccentDecFloor` within G5's window); BODY goes 212802 → 32893 samples,
ratio 0.1546 — about twice as strong. At DEC knob 0 both are exactly 1.0
(inert), so the knob-gating half of the coupling is unaffected; only the
DEC-1 proportional strength differs by engine.

This is a documentation fact, not a defect: `BodyVoice::_apply_env()`'s
damping curve is long-standing, by-ear design, and no gate in
`tests/test_step_accent.cpp` asserts a BODY decay ratio at all (G5 is
`SynthEngine`-only) — BODY's compile-enforced obligation is only that
`set_decay_scale` exists and both callers (`set_env_times`, `set_decay_scale`
itself) route through `_apply_env()`, not that its ring time matches SYNTH's
proportionally.

### The fire-before-process ordering is what makes FLOW's auto-drone safe from a stale accent

`Part::process` (`part.h`) runs `_fire_trigger()` before `_engine->process()`
within the same sample, and the lane fires on the first FLOW sample after
`set_step(false)` — so when `SynthEngineT::process()`'s `_auto_pending` drone
promise fires that same sample, it is struck with the accent
`_fire_trigger()` just pushed (0, since FLOW's `note_accent()` is 0 by §3),
never with whatever `_accent` the engine held from the STEP leg an instant
before. Measured 2026-08-16: 0 of 360 switch points leaked a stale STEP
accent into the FLOW auto-drone (STEPS 4/8/16 × 4 seeds × 3 rates × 10 switch
phases), max `|d|` 0.000000. This is the invariant
`tests/test_step_accent.cpp`'s STEP→FLOW seam case measures from sample 0 of
the switch rather than after a settle window — the ordering is why there is
nothing to settle.

## 9. FEED: where the coupling tips

Spec: `docs/superpowers/specs/2026-08-18-feed-coupled-feedback-fm-design.md`.
Measured 2026-08-19 on `FeedBank` alone — `engine/feed/feed_pair.h`, driven
directly, with **no** `FeedEngine` around it: no chord layer, no pitch
attenuation, no envelope, no `tanh` ceiling and no SUB. Everything below is a
statement about the ring, not about a FEED deck. What the finished engine
measures is a separate section, written when there is a finished engine.

**Setup, in full.** 48 kHz. Played pitch 220 Hz. `feed_cfg::kPairs` was **4 and
a PLACEHOLDER** when this ran — `kPDecided` was false and the `feed_pairs`
bench had not happened, so every figure here is "at P = 4" and not "at P".
Pairs snapped (not glided) onto a zero-mean signature spanning ±S cents, equal
amplitude `1/kPairs`, pan = the signature. `set_damp_coef(1)` throughout, i.e.
the DAMP one-pole fully open, which is the worst case — a FEED deck at FILT
centre runs coefficient 0.342 and is quieter than this. 2 s settle before every
measurement.

### The pitch estimator is part of the measurement, and two of them lied

Every "cents off" figure here is YIN (de Cheveigné & Kawahara 2002) — the
cumulative mean normalized difference function, absolute threshold 0.15,
parabolic peak — over a **131072-sample (2.73 s)** window, reporting both a
frequency and an aperiodicity. Three estimators were tried; the first two
returned confident wrong answers, which is the only kind of measurement error
that survives into a document:

| Estimator | Failure | Measured |
|---|---|---|
| `argmax` of raw autocorrelation | locks to a SUB-multiple | −1200.97 ct (the octave below) and −1905.27 ct (~73 Hz), on rows including BOND 0 |
| normalized autocorrelation, shortest lag reaching 0.9·max | locks to a HARMONIC | +1904.44 ct (the third harmonic, 660 Hz) |
| YIN | — | ±0.02 ct on sine, 8-harmonic, missing-fundamental and harmonics-3..9-only test signals; 0.9726 aperiodicity on white noise |

Two consequences that any later gate inherits:

- **Aperiodicity is part of the answer.** A row whose aperiodicity reaches 0.30
  has no fundamental to be right or wrong about, and is counted as *unpitched*
  below rather than folded into a cents average. A ring driven past its
  stability point genuinely has no pitch; an estimator that returns a number
  anyway is how a gate ends up asserting something about noise.
- **The window has to outlast the beat.** A ±S cent cluster beats at
  `220·(2^(S/600) − 1)` Hz — 0.764 Hz at S = 3, i.e. a 1.31 s period. Measured
  at S = 3 with a 16384-sample (0.34 s) window: **+1203 ct at aperiodicity
  0.08**, a confident octave error, at five different BOND positions. The same
  row at 131072 samples reads +0.02 ct. Any gate that estimates FEED's pitch
  needs a window of at least two beat periods at the smallest spread it uses.

### RATIO 3.5 is excluded, and it is arithmetic rather than a defect

A half-integer modulator:carrier ratio doubles the signal's period, so the
fundamental of a 220 Hz carrier at ratio 3.5 really is 110 Hz. Measured
−1200 ct at every BOND including 0. The ratio grid here is therefore
{1, 2, 3, 7}. This is also, independently, the argument for RATIO's integer
magnet (spec §4): the knob's lower half must not stand on a half-integer.

### The feedback amount is the dominant variable, and 0.30 cycles was past the edge

Worst |cents| among *pitched* rows, and how many of the 20 depth × ratio rows
had no fundamental at all, at spread 7 ct:

| `fb` (cycles) | (rad) | BOND 0 | BOND 0.5 | BOND 1.0 |
|---|---|---|---|---|
| 0.04 | 0.251 | −0.40, 0 unpitched | −0.40, 0 | +0.56, 0 |
| 0.06 | 0.377 | −0.40, 0 | +0.47, 0 | +0.75, 0 |
| **0.08** | **0.503** | **−0.40, 0** | **+0.55, 0** | **+0.70, 3** |
| 0.10 | 0.628 | −0.40, 0 | +0.55, 0 | +0.75, 5 |
| 0.12 | 0.754 | +1903, 0 | −0.68, 0 | +0.87, 7 |
| 0.15 | 0.942 | +1907, 0 | −1.25, 1 | −1202, 9 |
| 0.20 | 1.257 | +1903, 0 | −0.97, 5 | +0.47, 12 |
| 0.30 | 1.885 | +23.7, 2 | −1.91, 8 | +0.61, 12 |
| 0.40 | 2.513 | −0.40, 15 | −1.98, 12 | +0.41, 14 |

Isolated further: **one pair, spread 0, BOND 0** — no coupling, no cluster,
nothing but self-feedback — shifts +49.6 ct at `fb` 0.30 and +0.04 ct at
`fb` 0.15, index 0.70. The mechanism is the classical one: a feedback-FM
operator stops being periodic at its carrier somewhere past β = 1 rad
(= 0.159 cycles), and 0.30 cycles is 1.885 rad. The two-sample average
(`0.5·(m[n−1] + m[n−2])`, the Plaits recipe) lifts that limit — the table shows
BOND 0 clean up to 0.10 cycles, not up to 0.159/2 — but it does not remove it.

`feed_cfg::kFbBaseCycles` was **0.30 by ear, first try, and is 0.08 measured**.
It is still a by-ear constant and Task 13 may move it; what this section fixes
is the ceiling it may not be moved above.

### The BOND threshold, and the cliff

At `fb` 0.08, spread ≤ `kSpreadKneeCt`, over 80 rows per BOND position
(4 spreads × 5 depths × 4 ratios), 131072-sample window:

| BOND | worst cents | unpitched |
|---|---|---|
| 0.0 | +0.253 | 0/80 |
| 0.1 | +0.240 | 0/80 |
| 0.2 | +0.294 | 0/80 |
| 0.3 | +0.392 | 0/80 |
| 0.4 | +0.465 | 0/80 |
| 0.5 | +0.508 | 0/80 |
| 0.6 | +0.551 | 0/80 |
| **0.7** | **+0.609** | **0/80** |
| 0.8 | **+22.522** | 1/80 |
| 0.9 | +0.692 | 1/80 |
| 1.0 | +0.718 | 3/80 |

**BOND 0.7 is the last position at which every row is pitched and inside a
cent.** The break at 0.8 is not gradual — the worst row jumps from +0.609 ct to
+22.522 ct and the first row loses its fundamental entirely — which is the
cliff §2.3 asks the knob to have, arriving at 70 % of its travel.

Two numbers follow, and they are the map's rather than the ear's:

- `feed_cfg::kBondPitchThreshold` = **0.7**.
- `feed_cfg::kPitchCentreTolCt` = **2.0 ct**. Sized as 3.3× the worst reading
  below the threshold (0.609 ct) and 11× below the first broken row (+22.5 ct),
  so it discriminates with a wide margin in both directions. Against §2.6's own
  calibration — SWARM's withdrawn +420 ct earned "HARM almost always sounds
  detuned", +4.5 ct was accepted — 2.0 ct is comfortably inside what was
  accepted by ear and two orders of magnitude below what was rejected.

**Do not retune either in a listening session — re-run the probe.**

### SPREAD: the lower half has a fundamental, the upper half stops having one

`fb` 0.08, BOND ∈ {0, 0.35, 0.7}, 27 rows per spread, same window:

| spread (ct) | worst cents | unpitched |
|---|---|---|
| 0 | +0.522 | 0/27 |
| 3 | +0.534 | 0/27 |
| 5 | +0.582 | 0/27 |
| **7** | **+0.609** | **0/27** |
| 10 | +0.590 | 1/27 |
| 15 | +0.939 | 3/27 |
| 20 | +1.221 | 4/27 |
| 30 | +1.708 | 7/27 |
| 45 | +2.433 | 10/27 |
| 60 | +4.509 | 11/27 |

The boundary between "audibly beating" and "audibly a cluster" lands on
**7 cents**, which is `kSpreadKneeCt`'s by-ear first-try value to the cent —
the last spread at which every row still has one fundamental. Above it the
cluster progressively stops having one, reaching 10 of 27 rows at
`kSpreadMaxCt` = 45.

That is **not** a reason to lower `kSpreadMaxCt`, and §3.4 is why: the upper
half of SPREAD is *meant* to reach dense roughness. What it does mean is that
§9.9's pitch-centre claim is a claim about SPREAD's lower half, and a gate that
asserted it across the whole travel would be asserting a pitch that the design
deliberately dissolves. The rows that remain pitched at 45 ct are still within
2.433 ct, so nothing above the knee is *out of tune* — there is simply less and
less of a single "tune" to be out of.

### Spectral flux: the shape of the G10 measurement, on the bank

Normalized magnitude flux between two Hann-windowed 32768-sample spectra taken
9 s apart, `fb` 0.12, ratio 1:

| BOND | spread 7 ct | spread 20 ct |
|---|---|---|
| 0.00 | 0.182 / 0.164 | 0.054 / 0.055 |
| 0.25 | 0.377 / 0.350 | 0.234 / 0.266 |
| 0.50 | 0.412 / 0.332 | 0.291 / 0.286 |
| 0.75 | 0.335 / 0.301 | 0.281 / 0.293 |

(two figures per cell: depth 0.5 / depth 0.8.)

The structure the two-sided inner-life gate needs is here — coupled BOND moves
the spectrum 2–5× as much as BOND 0 does — but **the BOND 0 floor is 0.05–0.18,
not the ~0.02 a gate might assume**, because a bank of detuned pairs beating
against each other is not perfectly stationary over 9 s either. A G10 written
against an absolute "still < 0.02" would fail on a correct engine. The
threshold belongs on the *ratio*, and the absolute floor has to be measured on
`FeedEngine` — with the envelope and the ceiling in the path — rather than
carried over from this table.

### What the finished engine measures

Measured 2026-08-19 on `FeedEngine` at 48 kHz — the whole engine, so the chord
layer, the pitch attenuation, the envelope, the `tanh` ceiling and SUB are all
in the path, unlike the bank-only figures above. `set_seed()` before `init()`
(the `SynthEngineT` order — `init()` consumes the seed to draw the SPREAD
signature and the per-pair feedback offsets), seeds 99 / 999 / 4242 / 7 /
12345. P is `feed_cfg::kPairs` and is **still a placeholder here**: the
`feed_pairs` bench has not run, `kPDecided` is false, and gate `feed G8` is red
until it does. Every figure below is at P = 4.

**BOND 0 is a line spectrum and coupled BOND is not.** Over a 262144-sample
(5.5 s) window, with every lane static and FLOOR 1, the spectral flatness of
the deck's output:

| seed | BOND 0 | BOND 0.5 | BOND 1.0 |
|---|---|---|---|
| 99 | 0.000547 | 0.005369 | 0.125733 |
| 4242 | 0.000826 | 0.004624 | 0.066854 |
| 999 | 0.000436 | 0.003013 | 0.036366 |
| 7 | 0.000933 | 0.004263 | 0.062244 |
| 12345 | 0.000416 | 0.005348 | 0.078832 |

Monotone in BOND at every seed, worst separation 4.6× at half BOND and 39× at
full. A fixed set of frequencies produces a line spectrum however hard its
members beat against each other, so this is the coupling and nothing else.

**Flatness, not window-to-window flux, is what separates them**, and that is a
measurement rather than a preference. The flux measure §2.4 suggests does not
discriminate on this engine: BOND 0 gives 0.031–0.210 against BOND 0.5's
0.124–0.231 — overlapping ranges, because the SPREAD signature is a random draw
and the two closest pairs can land unresolvably close, beating with a period of
tens of seconds. Which seed was drawn decided the answer.

**Flatness at BOND 0 also reads inharmonicity, so the gate runs at an integer
RATIO.** Measured at BOND 0 across the RATIO knob: 0.00064 at 1:1 and 0.024 at
4:1, against 0.084 at 2.5, 0.187 at 6.8 and 0.288 at 11. Only an integer
modulator:carrier ratio puts the sidebands on the carrier's harmonics.

**The pitch centre holds across the whole BOND travel below the threshold.**
At played pitch 0.35 (227.76 Hz), depth 0.7, FLOOR 1, over SPREAD's lower half
and five seeds, with a 131072-sample YIN window: the worst drift from the same
configuration's own BOND 0 reading is **1.204 ct**, and at SPREAD 0 — where
there is no cluster to confound it — the worst absolute offset from the played
pitch is **0.063 ct**. Aperiodicity stayed below 0.004 on every row.

Two consequences the gate is written around:

- The claim is about BOND, so the quantity is drift **with BOND**. An absolute
  bound at fixed SPREAD measures something else: a detuned cluster's perceived
  centre sits a fraction of its own half-spread from the geometric mean of its
  pairs — up to 3.795 ct at `kSpreadKneeCt` on seed 99 — because the pairs are
  at fixed frequencies and their exact positions are a random draw. G13 pins
  the arithmetic centre; G15 pins what the knob does to it.
- **The engine does not break beyond the threshold at this pitch.** Measured at
  BOND 0.8 / 0.9 / 1.0, SPREAD 0, seeds 99 and 4242: −0.07 to −0.12 ct at
  aperiodicity 0.0008. The bank breaks there and the engine does not, because
  the pitch attenuation is doing its job: at pitch 0.35 the effective feedback
  is ~0.059 cycles, below the 0.08 the bank's cliff was measured at. The cliff
  §2.3 asks BOND to have therefore lives at the BOTTOM of the pitch range,
  where the attenuation is weakest — which is a listening question for the
  by-ear pass, not something a gate should assert.

**The feedback attenuation spans 0.135 down to 0.034 cycles** from the bottom of
the pitch axis to the top — a factor of 4.0 — which is why BOND audibly weakens
toward the top of a chord. A decision, not a side effect (G12):

| pitch | Hz | fb range, drive 0.14 | fb range, drive 0.08 |
|---|---|---|---|
| 0.00 | 110.00 | 0.13532 – 0.14591 | 0.07732 – 0.08338 |
| 0.25 | 185.00 | 0.10994 – 0.11855 | 0.06283 – 0.06774 |
| 0.50 | 311.13 | 0.08457 – 0.09119 | 0.04833 – 0.05211 |
| 0.75 | 523.25 | 0.05920 – 0.06384 | 0.03383 – 0.03648 |
| 1.00 | 880.00 | 0.03383 – 0.03648 | 0.01933 – 0.02084 |

(the spread within each row is NEW's per-pair offset, ±`kFbOffsetRange`.)

**RATIO's lower half spends 34.3 % of its travel within 2 % of an integer**
against 4.8 % for a linear map over the same knob positions — **7.2×** — and the
map is monotone throughout (G26). The gate asserts the ratio against the linear
baseline rather than the 34.3 %, because that figure is a statement about
`kRatioMagnetExp`, which is a by-ear constant.

**SPREAD is exact at the centre and two-segment in its travel** (G13, G14). The
geometric mean of the pairs sits within **0.021 cents** of the tone at every
knob position, which is what the per-group zero-meaning buys:

| knob | `_spread_ct` | span across the pairs | geometric mean vs tone |
|---|---|---|---|
| 0.00 | 0.00 ct | 0.00 ct | −0.0155 ct |
| 0.25 | 3.50 ct | 6.29 ct | −0.0188 ct |
| 0.50 | 7.00 ct | 12.59 ct | −0.0185 ct |
| 0.75 | 26.00 ct | 46.77 ct | −0.0206 ct |
| 1.00 | 45.00 ct | 80.95 ct | −0.0185 ct |

**A FEED deck voices at most `kPairs / kPairsPerTone` chord tones**, so every
voiced tone keeps a group SPREAD can reach. At P = 4 that cap is 2, and at
COLOR's four-note chord the deck voices 2 tones (G25).

**FILT is a real low-pass on the output, and was not one until 2026-08-19.**
It drove a one-pole INSIDE the feedback path; Bastian reported the knob as
doing nothing, and the measurement says he was right. Three reasons, each
sufficient on its own: the in-loop pole never touches the carrier, so it
changes how the coupling wanders rather than where the spectrum ends; the
signal it filtered peaks at `kFbBaseCycles`, which is 0.08 cycles at the
bottom of the pitch range and 0.019 at the top; and its coefficient
`1 - exp(-2*pi*fc/sr)` already sat at 0.34 at the centre detent, 0.72 half a
travel up and 0.98 at the top, so the upper third of the knob was
indistinguishable from wide open. The in-loop pole is now FIXED at
`kDampFixedHz` — it is half of this engine's anti-aliasing, the other half
being FeedPair's two-sample average, and a knob that can switch that off is
not a knob. FILT is an `SvfLp` on the deck output, on the instrument's usual
60 Hz–14 kHz rails.

Measured on the finished path, seeds 99/999/4242/7/12345 over
BOND × DEPTH × RATIO × pitch, 1 s per cell (G33):

| `kFiltRes` | damping ratio | worst output | vs `kSatCeil` |
|---|---|---|---|
| 0.15 | 0.38 | 0.8714 | **1.584× (+4.00 dB)** |
| 0 | 0.91 | 0.5353 | 0.973× (−0.24 dB) |

**`SvfLp::SetRes` maps through `r^0.25`, so a value that reads as "a touch of
resonance" is not one.** 0.15 is already 62 % of the way to full resonance, and
`0.707` — where a two-pole stops peaking at all — is passed well below it.
`kFiltRes` is therefore 0, which is a measurement and not a preference: the
filter sits AFTER the tanh (upstream, the saturator would regenerate exactly
the partials the filter removed and the knob would read weak again), so a
resonant peak there breaks the one hard bound the deck offers. Any future
engine reaching for `SvfLp` with a "small" resonance should read this row
first — the trap is in the shared primitive, not in FEED.

**The right half of FILT is scaled by `kFiltRightScale`, and the left half is
the sampler's arithmetic verbatim.** On a sampler deck FILT is a TRIM added to
a lane that already carries the cutoff, so `n_raw = kFiltNeutral + amt`
saturating early costs nothing. FEED has no such lane — `LANE_SIZE` is SPREAD
here — so FILT is the whole control, and unscaled it clamped at `n_raw = 1` by
knob position 0.25: measured bit-identical 14 000.0 Hz from there to +1, i.e.
the top 70 % of the right half dead in the hand. Scaled, the travel is
monotone across its whole length: 60 Hz at −0.6, 3 582 Hz at the detent,
14 000 Hz at +1, with −1.0…−0.8 the fade to silence. High-band share above
4 kHz runs 0.720 wide open against 0.0100 nearly shut — a factor of 72.

### The drive went to 0.14 by ear, and what moved

`kFbBaseCycles` was raised from 0.08 to **0.14** on 2026-08-19 after a
six-render A/B (variants of `kDampFixedHz` × `kFbBaseCycles`, BOND stepped
0 → 1 over 26 s at pitch 0.35). Bastian picked the hard-drive, bright-path
variant: *"ruhig hart, filtern kann ich selbst dahinter"* — the escalation is
the point, and taming its top end is the output FILT's job now that FILT is a
real low-pass. Darkening the in-loop path instead (1200 Hz and 500 Hz were
both rendered) was rejected because it removes the brightness for everyone
rather than leaving it under a knob.

**0.14 knowingly sits above the 0.08 at which the bank alone tips.** That
ceiling is still the measurement §2 recorded; the engine is now driven past
it over the lower part of the pitch range on purpose. Do not "correct" one
number to the other.

**The BOND pitch threshold fell from 0.70 to 0.65** (`kBondPitchThreshold`).
It is a description the gate samples below, not a setting — nothing in the
engine reads it — so it has to be re-run whenever the drive moves. What the
re-run found matters more than the number: at pitch 0.35 the ring **does not
break anywhere on the knob**. Across the whole BOND travel and SPREAD's lower
half the aperiodicity peaks at **0.0171**, against the 0.30 that would mean
"no fundamental". The drift is a smooth monotone creep, and it crosses the
2 ct tolerance rather than falling off anything:

| BOND | drift at SPREAD 0 | at 0.25 | at 0.50 |
|---|---|---|---|
| 0.25 | 0.001 ct | 0.237 ct | 0.295 ct |
| 0.50 | 0.002 ct | 0.825 ct | 1.158 ct |
| 0.65 | 0.005 ct | 1.259 ct | 1.813 ct |
| 0.70 | 0.006 ct | 1.363 ct | **2.003 ct** |
| 1.00 | 0.015 ct | 1.861 ct | 3.007 ct |

So the honest statement is "the 2 ct bound holds to BOND 0.65, and a 3.1 ct
bound holds everywhere". `kPitchCentreTolCt` was deliberately NOT widened to
3.5 to keep the whole travel inside the gate: loosening a bound so a test
passes is how a gate stops being one. The cliff proper still lives at the
bottom of the pitch range, where the attenuation is weakest.

**BOND is not inert and never was.** The complaint that produced this round
was "klingt nicht gut", not "tut nichts", and the two need different fixes.
Spectral flatness across the knob, seed 99, FLOOR 1, DEPTH 1, at the old
drive:

| pitch | BOND 0 | 0.50 | 1.00 | span |
|---|---|---|---|---|
| 0.00 | 0.00002 | 0.00161 | 0.04803 | 2492× |
| 0.35 | 0.00004 | 0.00119 | 0.02040 | 543× |
| 0.70 | 0.00006 | 0.00057 | 0.00190 | 31× |
| 1.00 | 0.00027 | 0.00104 | 0.00205 | 7.6× |

Monotone everywhere, and heavily back-loaded: half the knob travels between
two line spectra. A future "BOND does nothing" report should be checked
against the *distribution* of its effect before its magnitude.

### Level parity, and the ceiling that was a compressor

Reported by ear ("die Engine scheint mir viel lauter zu sein als die anderen"),
then measured. One `Part`, identical lanes, identical LEVEL 1, no part FX and
no reverb, 6 s from one trigger:

| engine | FLOW peak | FLOW RMS | vs SYNTH | STEP RMS | vs SYNTH |
|---|---|---|---|---|---|
| SYNTH | 0.333 | −21.8 dB | ±0 | −32.9 dB | ±0 |
| WAVE | 0.444 | −19.0 dB | +2.8 dB | −29.5 dB | +3.4 dB |
| BODY | 0.053 | −31.8 dB | −10.0 dB | −62.0 dB | −29.1 dB |
| FEED (before) | 0.547 | −10.0 dB | **+11.8 dB** | −14.8 dB | **+18.1 dB** |
| FEED (after) | 0.343 | −18.7 dB | +3.1 dB | −25.3 dB | +7.6 dB |

**The 0.547 peak was `kSatCeil`, not the signal.** Sweeping LEVEL shows the
tanh was not a ceiling at all but a permanent compressor:

| LEVEL | peak | linear expectation | squash |
|---|---|---|---|
| 0.10 | 0.122 | 0.124 | −0.14 dB |
| 0.30 | 0.323 | 0.371 | −1.20 dB |
| 0.50 | 0.444 | 0.618 | −2.87 dB |
| 1.00 | 0.537 | 1.236 | **−7.24 dB** |

So the coupling was being judged through 7 dB of gain reduction before it
reached any compressor downstream — and the master limiter's drive-0 knee
(−1 dBFS, bit-transparent below) sat only 4.2 dB above one FEED deck, against
8.6 dB for SYNTH. Two FEED decks cleared it.

The cause is that `1/sqrt(kPairs)` normalizes for INCOHERENT summation, and FM
carriers on chord tones plus an uncoupled SUB are partially coherent. Fixed
with `kDeckGain` = 0.25 applied to the deck sum immediately before the ceiling;
the tanh now catches peaks (~0.8 dB at LEVEL 1) and the cliff it exists for is
untouched. Two decks now peak at 0.686 against SYNTH's 0.666.

**FEED still reads +7.6 dB RMS in STEP, and that is density rather than gain.**
Its peaks match (0.308 against SYNTH's 0.167 is the struck case; the drone case
is 0.343 against 0.333). A FEED note keeps ringing where a SYNTH note has
decayed — the ring is free-running by design, a trigger only injects into it.
Trimming further to equalise the struck RMS would leave the drone too quiet,
and the drone is the mode the engine exists for.

**BODY is 10 dB below SYNTH as a drone and 29 dB below struck**, on the same
settings. That is unexamined here: BODY's level depends heavily on MATL and
EXCIT, and one probe setting is not a verdict on it. Recorded because the
parity brief covers every engine, not just this one.

### What the hardware measures, and the state nobody was benching

Patch Submodule, 480 MHz, block 96, dcache+icache, `-O2`, AXI, over USB; two
runs, checksums and QSPI digest identical.
[`docs/bench/2026-08-19-ac26589-feed-axi-o2-patch_sm-usb.md`](bench/2026-08-19-ac26589-feed-axi-o2-patch_sm-usb.md).

| workload | avg % | max % |
|---|---:|---:|
| `inst_feed_engine_worst` (both decks FEED) | 75.99 | 81.41 |
| `inst_bbd_engine_worst`, same image | 93.56 | 98.39 |
| `instrument_worst`, same image | 99.30 | 104.18 |
| `feed_pairs` at P = 4 | 8.04 | 8.24 |

Task 11's gate — `inst_feed_engine_worst` must not exceed `instrument_worst`
**inside one image** — passes on both average and maximum, with room. P is
still a placeholder: one point is not a slope, so `kPDecided` stays false and
`feed G8` stays red.

**Two traps this capture set, both worth more than the numbers.**

**1. The FEED worst case was priced on a silent deck.** `inst_feed_engine_worst`
set FILT to −1, which under the old DAMP mapping was "darkest" and under the new
one is exactly where `_filt_gain` fades to zero. The ring, the `tanh` and the
SVF still ran, but Grit, Comp, the centre reverb and the master limiter were all
priced on zeros. Corrected to −0.4, the darkest cutoff that does not fade; the
SVF costs the same at every cutoff, so the value is chosen for the deck emitting.
Silence had understated the row by about 1 percentage point.

**2. A cross-capture subtraction is not a measurement, and here is the size of
it.** Between `3bdcb17` and `ac26589`, rows whose checksum did not change at all
moved from **−0.31 % to +2.54 %** on a relink — `mod_plane_2x_center` alone swung
−4.59 % on an intermediate capture. `inst_feed_engine_worst` grew 6.10 %, of
which the heavy-instrument drift band accounts for 0.43–2.54 %. So the filter and
drive work costs FEED somewhere in **+24 500 to +39 000 cycles** on two decks
(+2.6 to +4.1 points of block budget). That range is the honest answer; splitting
it finer needs an ablation image, not another capture.

### FEED spends 92 % of a silent tail in denormals

Task 11 step 5.1, measured 2026-08-19 on the desktop. `FeedEngine`, FALL 0 so
FLOOR is 0 too, one hit, then 20 s:

| quantity | subnormal | zero | normal |
|---|---:|---:|---:|
| deck output L/R | 1 759 436 | 96 780 | 63 784 |
| per-pair `amp` (every 64th sample) | 57 960 | 8 | 2 032 |

The envelope reaches exactly 0. `p.amp` does not, and **the reason is the fix
for the glide runaway**. `FeedBank::set_target` arms `_slope_left` and the
snap-to-target at the end of `process` only fires when that counter expires —
but `_rebuild_allocation` re-targets every pair every control tick (96 samples,
well inside `kSlopeSamples`), so the counter is re-armed before it ever expires
and the amplitude converges *geometrically* instead of arriving. Geometric
convergence to zero lands in the subnormal range and stays there. The comment at
`engine/feed/feed_pair.h:76` describes this behaviour precisely — as a feature.

Nothing else in the bank decays: `m1`, `m2`, `o1`, `o2` and the DAMP state `lp`
are all `fast_sin` outputs on a path that is never amplitude-scaled. A bare
`FeedBank` retargeted **once** counts **zero** subnormals across all of them and
lands `amp` at exact zero — the contrast is the retargeting, not the ring.

**What it costs, on the desktop, where the penalty is not the board's:**

| state | ns/sample | |
|---|---:|---|
| sounding, FTZ off (the state the bench measures) | 59.98 | |
| sounding, FTZ on | 56.51 | |
| **idle tail, FTZ off** | **99.05** | **1.65× a sounding deck** |
| idle tail, FTZ on | 56.36 | the penalty is entirely denormals |

**So FEED's worst case may be silence, not any knob setting**, and no bench row
measures it: `inst_feed_engine_worst` fires a trigger every ~half second
specifically to keep the voices busy. The 81.41 % above is the cheap state. This
also reaches the P decision — sizing `kPairs` against a sounding deck sizes it
against the wrong case.

### Fixed, and what the board says

The local fix, chosen over `FPSCR.FZ` because it is the smaller claim and
leaves the instrument-wide decision where spec §8 put it. It took two parts,
and the second only became visible once the first worked:

1. **`FeedBankT::kArriveEps`** (`1e-9`). `set_target` snaps a value to its
   target when the remaining travel falls under it, at the control rate, so
   the audio path is untouched. The increments went subnormal along with the
   values, which is why a SOUNDING deck at static pitch was paying a smaller
   version of the same tax.
2. **`SvfLp::FlushDenormals`**. With the glide arriving, the deck goes
   *exactly* silent -- and a two-pole fed exact zeros decays into the same
   place. Opt-in at the caller's control rate, so `Voice` and `SamplerEngine`
   are bit-for-bit unaffected and the `daisysp::Svf` equality still pins the
   algebra.

Desktop, `FeedEngine`, 20 s after one hit at FALL 0:

| | subnormal output samples | idle vs sounding | FTZ off vs on |
|---|---:|---:|---:|
| before | 1 759 436 of 1.92 M | 1.65× | 1.76× |
| after | **0** | **1.00×** | **1.00×** |

**FTZ making no difference at all is the proof**, not the ratio: nothing on
FEED's path reaches the subnormal range any more. The sounding case got 6 %
faster too (59.98 → 56.47 ns/sample).

On hardware, with the new `inst_feed_engine_idle` row
([`500775c`](bench/2026-08-19-500775c-feed-axi-o2-patch_sm-usb.md)):

| workload | avg % | max % |
|---|---:|---:|
| `inst_feed_engine_idle` (both decks SILENT) | 75.64 | **76.77** |
| `inst_feed_engine_worst` (both decks sounding) | 77.70 | 83.32 |
| `instrument_worst`, same image | 98.67 | 103.48 |
| `feed_pairs` at P = 4 | 8.03 | 8.21 |

Silence is now the CHEAPER state, which is what a working engine looks like.
The spread between average and maximum is the other tell: 1.5 % on the idle
row against 7.2 % on the sounding one, i.e. a genuinely steady state rather
than a tail doing intermittent work.

**The ARM factor itself is unmeasured.** 1.65× is a desktop number, and this
image does not contain the broken engine to compare against. Getting it would
cost a commit of a deliberately reverted engine plus a board round; the fix is
justified without it, so it has not been spent.

**What it took to reach silence at all**, because none of it is visible from
reading the workload: `set_step(p, true, 16)` from the worst-case config keeps
the sequencer firing, `DENS 0` still leaves a note on every phrase boundary
(2.58 s), and FEED's FALL at 0 needs **6.67 s** to cross `Env`'s 1e-4 idle
threshold at 120 BPM. The row now sets DENS, RATE and VARY to 0 and *waits*
for both parts to report idle rather than warming for a guessed number of
blocks -- a guess that was short by 333 blocks out of 3000 and halted the
board with no row and no message, twice. An `assert` in a bench setup has no
failure mode that reaches the operator.

### P = 6, and the two things it buys

Decided 2026-08-19 from three sweep points on the Patch Submodule;
[the confirming run carries the full derivation](bench/2026-08-19-3def5d5-feed-axi-o2-patch_sm-usb.md).

**18 655 cycles per pair**, plus ~2 100 fixed. Linear to within 3 % over a 4×
range in P, and the whole-engine row agrees independently at 18 708 per pair
per deck -- the check that caught SWARM's kernel row sizing its bank too
generously found nothing to catch here.

| P | `feed_pairs` avg | two-deck worst max | % budget | tones at COLOR max |
|---:|---:|---:|---:|---|
| 2 | 39 110 | 710 455 | 74.0 | 1 of 4 |
| 4 | 77 176 | 799 939 | 83.3 | 2 of 4 |
| **6** | **118 025** | **888 099** | **92.51** | **3 of 4** |
| 8 | 151 190 | 951 817 | 99.2 | 4 of 4 |

Two traps in reading that table. **The worst-case row runs with FLUX off**, as
the BBD row does, so no percentage in it includes stereo tape -- one switch
away, 10.3 % on its own. And **6 was confirmed rather than interpolated**: the
linear fit predicted 91.04 % and the run measured 92.51 %, so the fit is about
1.6 % optimistic between its points and the surviving reserve is 7.5 %.

P is not only a CPU number. The bank voices `kPairs / kPairsPerTone` tones
capped at `ChordBuilder::kMaxNotes` = 4, so six pairs sound a complete triad
and drop only the fourth note at the top of COLOR. Four pairs would have
sounded half the chord, silently -- which is why the decision did not simply
take the cheapest P that fits.

`kDeckGain` was re-measured at the new P, as its own comment demands, and left
at 0.25: the deck rose 0.6 dB (drone peak 0.343 → 0.369), the RMS distance to
SYNTH is unchanged at +3.05 dB, and two decks reach 0.738 against the limiter's
0.891 knee.

### The one open question that got a knob

Neither DEPTH nor the in-loop DAMP cutoff had a panel home, and both are
recorded above as unanswered. DEPTH spent 2026-08-19 as a context-menu slider
and is a **panel knob** since the same evening — `DPTH`, in VOICE on both
panels, one per deck.

- **DEPTH**, the FM index, 0..1. It was never unreachable in principle — it is
  the `LANE_MOTION` base — but the host pinned it to `feed_cfg::kDepthBase` and
  the only way to move it was to route MOD at it. On an FM engine the index is
  arguably the most musical parameter there is, which makes spec §4's
  "DEPTH at 0.5 must be a good sound" a claim worth being able to disprove.
- **DAMP cutoff** spent the same evening first as an absolute 200 Hz–16 kHz
  LOG control, then — later the same day — as a bipolar trim broadcasting to
  all six engines: `EDGE`, the panel's fourth VOICE knob. It shipped
  2026-08-19 and was **withdrawn 2026-08-20** after the listening pass this
  section used to record as owed — see `docs/by-ear-decisions.md` for the
  measurements and the reasoning. FEED's own DAMP corner is once again a
  fixed `feed_cfg::kDampFixedHz` = 3200 Hz with no panel reach, exactly as
  before EDGE existed; the other five engines' second filters lost their trim
  along with it. The VOICE slot is free space by decision, not re-flowed.

DPTH boots neutral, so a patch that never touches it behaves exactly as
before. As a ParamId Rack persists it for free, so the module holds no state
for it at all — the float array, its JSON key and its reset all left with the
menu.

**The gate on DPTH's default RECOMPUTES it** rather than comparing against a
literal (`test_feed_shipped_defaults_are_the_engine_constants`): it reads
`kDepthBase` out of `feed_config.h` and derives what `INIT_DEFAULTS` must hold,
because that knob IS the `LANE_MOTION` base.

### Three measurement traps this engine sets, and what they cost

Recorded because each one produced a confident wrong number first, and each is
the kind a later gate will walk into again:

1. **A pitch estimator that is not YIN.** Both simpler estimators returned
   octave errors with high confidence — see the table above. Any FEED pitch
   measurement needs YIN and needs to read its aperiodicity.
2. **A window shorter than the beat.** A ±S cent cluster beats at
   `f·(2^(S/600) − 1)`; at S = 3 ct that is a 1.31 s period, and a
   16384-sample window read +1203 ct at aperiodicity 0.08.
3. **The `tanh` ceiling standing in for the thing being measured.** Two gates
   were caught by this. G18 (does the index ride the envelope?) passed with the
   envelope removed from `set_index` entirely, because at LEVEL 1 the attack
   window clips and the tail does not, which moves the spectral centroid by
   itself. G21's DEC-0 inert half read a 7 % note-length gap that was the
   ceiling compressing the louder note's peak. **Any FEED gate whose subject is
   spectral shape or relative level must run below `kSatCeil`.**

---

## 10. DPTH across the engines

Spec `docs/superpowers/specs/2026-08-19-voice-knobs-dpth-edge-design.md`, plan
`docs/superpowers/plans/2026-08-19-voice-knobs-dpth-edge.md`. DPTH writes
`LANE_MOTION`'s base on every engine (`Fireflow.cpp`'s `pushParams`, no more
FEED-only ternary). The spec and plan shipped a second knob alongside it,
EDGE — a bipolar trim on each engine's own "second filter" — the same day;
EDGE was withdrawn 2026-08-20 after a listening pass (`docs/by-ear-decisions.md`),
and this section no longer describes it.

### LANE_MOTION, read seven ways

This is a lane fact, not a DPTH fact — DPTH only gave the base a way to move;
every engine already read this lane before the knob existed.

| Engine | Reads `_targets[LANE_MOTION]` as | Where |
|---|---|---|
| SYNTH | `width` → the four-voice pan fan **and** per-voice drift | `synth_engine.cpp:320,355-356` |
| WAVE | identical arithmetic; `kVoices == 4` keeps it bit-identical to SYNTH | same file |
| BODY | `width` → drift only; the pan fan is pinned to centre because `BodyVoice::kEngineVoices == 1` (the `kVoices > 1` guard, `synth_engine.cpp:355`) | same file |
| SAMPLER | scatter: grain position and spawn-interval jitter, but the base arrives HALVED (`sampler_cfg::kMotionBaseScale = 0.5f`) before `_spawn_one` ever sees it — see below | `part.cpp`, `sampler_engine.cpp` |
| BBD | `_fb_lane`, the feedback amount: `clampf(t[LANE_MOTION], 0.f, 1.f) * 1.2f / bbd_drive_gain(_drive)` | `bbd_engine.cpp:263` |
| FEED | `_depth_n`, the FM index | `feed_engine.cpp:65` |
| ZAP | `_rand`, how far each hit is redrawn around its stored sound; no pan, no drift | `ZapEngine::set_targets` |

Line numbers rot (see "How to read a citation" above) — the spec that first
tabulated this cited `bbd_engine.cpp:213` and `feed_engine.cpp:61`; both had
already moved by the time this section was written.

**The sampler's halving, and why it exists.** `Part::_control_tick` used to
discard the base entirely on a sampler deck — nothing wrote it, and at the
compiled-in rest value (0.5) the position jitter in `SamplerEngine::_spawn_one`
is uniform over an interval exactly `content` wide, so
`(SOURCE*span + _scan_pos + jitter) mod content` is uniform independently of
both summands: ORGANIZE and SCAN had provably zero effect on spawn position
(measured 2026-07-22, means 12036 / 11896 / 11951 at SOURCE 0 / 0.25 / 0.9
over content 24000, `sampler_config.h`). DPTH made that base reachable under a
finger for the first time, so `kMotionBaseScale = 0.5f` keeps the degenerate
window at the TOP of DPTH's travel instead of at rest — a choice, not an
accident: knob 0.5 → base 0.25 (jitter window half a content length,
ORGANIZE/SCAN stay audible), knob 1.0 → base 0.5 (the degenerate "full fog"
state, now reachable deliberately), knob 0.0 → base 0 (today's behaviour
exactly, the return ticket). The open pulse-vs-breathe question this
reintroduces is in `docs/by-ear-decisions.md`, not repeated here.

**BBD at DPTH 1.0 reaches above unity before the loss pole.** The formula
above evaluates to `1.2 / bbd_drive_gain(_drive)` at DPTH 1.0, which is above
1 before `bbd_drive_gain`'s division has a chance to bring it back down — not
new territory (`MOD` could already drive the lane to 1.0), but newly
reachable without modulation, under one finger, for the first time. Spec
§3.4; the by-ear ledger carries the item, not a probed number, because none
has been run yet.

EDGE used to have its own subsection here — the per-engine neutral/span
table, the negative-half measurements, and BODY's zone-2 blind spot. All of
it described code removed 2026-08-20 (`docs/by-ear-decisions.md` carries the
withdrawal and the measurements that motivated it); nothing in `engine/`
answers to `set_edge` any more, so there is nothing left to map.

---

## 11. ZAP: what reaches it (2026-12-22)

Spec `docs/superpowers/specs/2026-12-22-zap-rhythm-engine-design.md` §4-§7.

| Lane or knob | On a ZAP deck |
|---|---|
| PITCH lane, unsmoothed phrase value | with the step: which of the twelve slots plays (`zap_slot`) |
| PITCH lane, quantized | the note, for BLIP only; KICK, SNARE and HAT follow TUNE |
| SOURCE | CLANG, FM and AM depth |
| SIZE | modulates the DJ filter around FILT |
| MOTION | RAND, see §10 |
| LEVEL | level |
| LINK | GLTCH; LINK's echo thinning is off |
| LVL above 0.6 | SQSH; the glue compressor is off |
| DETUNE | the bank. The law hands it over squared, the engine takes the root |

**The slot is read before SMOOTH.** Taken from the lane's output, 44-45 % of the
hits pick the wrong slot at SMOOTH 0.3, 0.6 and 0.97: at the fire the slew has
not arrived. STEP 16, DENS 0.7, 100 phrases, share of the hits:

| RANGE | KICK | SNARE | HAT | BLIP |
|---|---|---|---|---|
| 0 | 18.2 % | 11.3 % | 20.5 % | 50.0 % |
| 0.5 | 18.8 % | 12.9 % | 22.2 % | 46.1 % |
| 1 | 21.5 % | 20.5 % | 23.5 % | 34.5 % |

**Level.** Through the real `Instrument`, STEP 16, DENS 0.7: peaks 0.16-0.19 in
all eight banks without SQSH, SYNTH 0.21. At the top of LVL the 95th percentile
of 10 ms windows is 0.146-0.185, SYNTH 0.172; bank 2 is too short for that
measure.

## Control-law tick rate (2026-10-09)

The question (spec `2026-10-09-rev-a-p6b1-shared-control-law-design.md` §4.3):
VCV calls `control::ControlLaw::tick()` every 16 samples, the firmware once per
96-sample block. Does anything in the law, or in a setter it calls, advance per
CALL rather than per sample?

**No. The law is rate-independent** (init patch, one knob swept). What differs between the two rates is
when a moving value is sampled (a staircase of at most 96 samples, 2 ms), not
state.

**Setup** (scratchpad probe, recipe §6, linked against the render host's
engine source list plus `daisysp_min`, `-O3 -DNDEBUG`): a fresh `Instrument`
with full `FxMem` per run, `init(48000)`, `ControlLaw` + `on_restore()`, knobs
from `ffctl::kInitParamDefaults`, 20 s, `process()` one sample per call in both
runs so that only the tick division differs. Sweep: `RATE_A = 0.5 + 0.4 sin(0.7 t)`,
`DRIFT` 0.6 except 0 for 10.0–10.5 s (one `settle()`), `SONG_A` to rung 9 at
15 s (one `new_phrase()`). A derived instrument type counts the law's calls:
exactly one `settle()` and one `new_phrase()` at both divisions in every row
(60 000 against 10 000 ticks).

| Row | What differs between div 16 and div 96 | Samples differing (of 960 000) | Worst per-second RMS diff |
|---|---|---|---|
| repeat, div 16 twice / div 96 twice | nothing | 0 / 0 | 0.000 dB |
| A: the sweep, init patch | knob sampling + MOD frame | 959 686 | −0.049 dB (8 s) |
| K: sweep, host-computed MOD depths at 0 | knob sampling only | 932 445 | −0.046 dB |
| HM: knobs held on the 96 grid, init depths | MOD frame only | 959 686 | +0.010 dB |
| **H0: knobs held on the 96 grid, host depths 0** | **per-call state, if any** | **0** | **0.000 dB** |
| RED: H0 + a per-call one-pole (0.05) on `RATE_A` in front of `tick()` | deliberate per-call state | 959 904 | −0.992 dB |
| div 96 with `process(1)` against `process(96)` | the Daisy's block shape | 0 | 0.000 dB |

Row A per second, div 96 against div 16, s 0–19 (dB): +0.005 +0.019 −0.030
−0.005 +0.008 +0.015 +0.003 −0.029 −0.049 −0.020 +0.012 −0.013 −0.009 −0.014
+0.008 +0.011 +0.009 −0.001 +0.005 +0.021.

How to read it:

- **The engine is deterministic** (repeats bit-identical), so run-to-run noise is
  zero and the tolerance is the brief's ±0.5 dB. Row A stays inside ±0.05 dB.
- **H0 is the deciding row.** Knobs change only on the 96 grid and no
  host-computed MOD term is live, so div 16 calls `tick()` six times per change
  with identical input. The output is bit-identical for 20 s, settle and rung
  change included. The RED row proves this comparison can fail: a per-call
  smoother differs in 959 904 samples.
- **Per-second RMS is a blunt detector.** That gross per-call smoother moves it
  by at most 0.99 dB, and only 3 of 20 seconds exceed 0.5 dB. Bit identity of
  H0 is the sharp test; the RMS column is a sanity line.
- **K and HM are the two expected effects, both quantisation.** K: a moving
  knob is read every 96 instead of every 16 samples, so it lands up to 2 ms later
  (the end lane state differs by 3.1e-4, a phase offset). HM: the MOD frame
  (`_laneOut`, sampled at the top of each tick, `control_law.h:209-215`) steps
  at 500 Hz instead of 3 kHz for the init patch's five live host-computed depths
  (SUB_B, DETUNE_A/B, MORPH, REV_DIFF). Neither exceeds 0.05 dB in any second.

**Why, from the source.** The three state types in `control/` are edge
detectors and a hysteresis with no time constant: `const bool entered = bbdPart
&& !wasBbd;` (`bbd_edge_state.hpp:42`), `const bool entered = zoneNow &&
!inZone;` (`drift_settle_state.hpp:39`), `const int next =
spky::hyst_step(rung, norm, count);` (`song_rung_state.hpp:51`, and
`hyst_step`, `song_ladder.h:61`, is a pure function). A repeated call with the
same input returns false and leaves the state as it was. The setters store
targets; every glide runs on the engine's own sample counters inside
`process()`: Instrument's `_ctrl_ctr` (`instrument.cpp:239`, 96 samples), Part's
raster (`part.h:386-392`), the reverb-mix one-poles (`instrument.cpp:517-520`),
MORPH's `_morph_smooth` (`engine/center/center.cpp:135`). The one comment that says something
counts calls ("Quantizer::process's slew counts *calls*", `part.h:375`) means
Part's own `_control_tick()`, which that raster drives, not the host. Setters
that do work on a change guard it: `Instrument::set_pace` (`instrument.cpp:220`),
`Flux::set_bpm` (`flux.cpp:42`), `Part::set_engine` (`part.cpp:186`),
`Part::set_step`'s edge (`part.cpp:195`). A script walked the 94 functions
reachable from the law's `inst.` calls for accumulating or counting writes.
Every hit was a change guard, an edge or a hysteresis (`ChordBuilder::set_color`),
a counter that is set rather than advanced (`settle()`'s `_settle_ctr`,
`set_recording`'s `_fade_ctr`), `new_phrase()`'s reseed counter (the law calls
it only on a rung edge), or a scanner match that ran past a short body into
the next function.

**Consequence:** `tick()` needs no `dt`, and the firmware may tick once per
block. Scope: the init patch with one knob swept. The source reading covers the
setters for other states; the probe does not.

**Measured later the same day: the six retiming setters stay out of the law's
sent-value cache.** `set_rate`, `set_smooth`, `set_step`, `set_sync`, `set_tide`
and `set_tempo_bpm` early-out in the engine on an unchanged value, but the
early-out still calls `ModLane::refresh_slew()`, which rebuilds a lane's slew
only if the lane's `_ev_rate` (it drifts under GROW/RENEW wraps and SETTLE,
and no setter writes it) differs bitwise from the value the last rebuild
read. That refresh is observable **only at division 16 (VCV)** and only with
RANGE > 0 (the init patch parks RANGE at 0, which flattens the PITCH lane),
SMOOTH > 0 and `_ev_rate` drifting mid-block (a fast STEP clock under GROW):
the PITCH lane's per-sample `_slew` reads the push that lands mid-block, and
the lane values differed in 1462 comparisons while the audio stayed identical
(task 9a gate: 10 s, `refresh_slew()` stubbed to a no-op, RANGE 1/1, fast
clock from 8.5 s, division 16). **At division 96 `Center::update` rebuilds every
lane through `set_rate_scale` at the top of each block and masks it.** So a law
cache that swallowed those pushes turned the real-Instrument gate red at
division 16 only (task 9b gate, all six retiming setters plus `set_drift`
cached: engine scenario 457 506 sample diffs, DRIFT scenario 20 718 lane
diffs; different runs from the 1462) and stayed green at division 96, which is why the cache exempts
them (`set_drift` too, by reasoning: `Center::settle()` writes
`_drift_target` behind its setter). Everything else the law sends is cached
and measured bit-identical, cache on against off, 7 scenarios x 20 s x both
divisions.

**What the law costs on the board (measured 2026-10-09, coupon, init patch,
`SHELL_PLAY_LAW`, cycles per tick of a 960 000-cycle block):** about 90 000
before any fix (the six retiming setters called `ModLane::_update_slew` 110
times a tick, each a double `pow(1-k, 96)` through newlib), 29 500 with the
unchanged-value early-outs and `pow` by repeated squaring, 15 800 with the
law-side cache at `-Os`, **11 800 at `-O2` (peak 13 900)**. Where the 29 500
went (a scratch board image, cold tick about 30 500, warm second tick about
27 100): deck A 12 100, deck B 10 700, the depth loop 2 300, the tail (centre,
reverb, tempo) 5 000, framing about 500; the setter rows (`set_rate` ..
`set_pan`, libm `powf`/`expf`) were about 60 %.

## Lamp observers (2026-10-18)

The six const observers the P6b-2 lamp law reads (`Instrument::deck_out_level`,
`input_peak`, `flux_engaged`, `flux_repeat_phase`, `engine_epoch`,
`scale_epoch`; commit `e58ff032`) are the engine's side of the lamp law. The two
peak followers (`deck_out_level`, `input_peak`) are written in the mix loop and
read by nothing inside the engine, as that commit states; the render-hash gates
guard that none of the six leaks into audio. Two facts about them are not visible
from the source and were measured by a throwaway probe (48 kHz, plain
`Instrument::init`, the full printout is in the commit message):

- **`deck_out_level` has a clean gap between silent and playing.** Every silent
  state reads exactly 0 (`set_part_level` 0, FILT closed, an empty Sampler),
  a STEP deck's rests read below 1e-5, and the quietest continuously playing
  deck read 0.0022 (FEED at LVL 0.05; a SYNTH deck read 0.0040). The LVL lamp's
  `kLvlFloor` (1e-3, `control/led_law.hpp`) sits in that gap. It is a by-eye
  candidate from this probe, not an invariant.
- **`flux_repeat_phase` is counted on the transport, not in `Flux`** (since
  2026-11-04): `frac(beats() * cpb / pace)`, 0 while FLUX is off. Not
  `_repeat_phase_samples`, which advances only while THIN is thinning (LINK > 0
  with a valid rhythm) and would leave the FTIME lamp dark at the factory
  LINK = 0. The free-running `Flux::period_phase()` it replaced started when
  FLUX was switched on; probed at 120 BPM, FLUX 1/4, PACE x1 it sat a constant
  **−130 ms** off the TEMPO lamp's tick (−24 ms after one FLUX off/on), and with
  PACE ×0.87 (the old continuous knob at 0.48) it slid **74 ms per beat**. With
  the transport count and the power-of-two PACE ladder the probe sees every
  beat wrap and a FLUX wrap in the same 48-sample block; gate
  `observers: the FLUX phase wraps on the TEMPO lamp's beat` in
  `tests/test_led_observers.cpp`.

## Where a board block goes (2026-10-30)

Measured on Rev A #1 during the CPU hunt, `docs/hardware/cpu-hunt-measured.md`
§4-§6 (window means over 325 static workloads, measurement image 117c6ac,
before any saving; budget 960 000 cycles per 96-sample block, clicks from
~945 000). Read it before guessing where a cycle goes:

- **About 600 k of a ~900 k block does not depend on the engine**: FX chain
  ~148 k per deck (FLUX 64-68 k, GRIT 57 k, tap + mix + COMP 24-26 k, send law
  8.6 k), modulation + control ~69 k per deck (lanes 32-33 k), mix 152 k
  (reverb 102 k, limiter 17 k, blend + duck 17 k, observers 12 k). The
  engines themselves: SYNTH ~188 k, WAVE ~179 k (max 291 k), SAMPLER 124 k p50
  (max 385 k) per deck in the hottest block.
- **FLUX's cost is the two tape echoes, not SDRAM.** Of ~47 k per deck, ~21 k
  is band-pass + `fast_tanh` and ~26.5 k the line; moving the line into DTCM
  saves only 9-13 k of it. The rest is per-sample arithmetic in
  `SetDelay`/`Read`/`Write`.
- **What lifts a block over the mean** is the control law (12 k mean, 44 k p50
  in a run's hottest block, 72 k max) and sample 0: 60 % of hot blocks have
  their slowest sample at index 0, the control-rate work.
- **Shipped savings** (main `47f3901b`): GRIT's discarded Decimator step −15 k
  per REDUCE deck, FLUX stereo line bookkeeping ~−8 k, PAN/duck memos −14 to
  −19 k, BBD `set_flow` redundancy guard; then, firmware-only, the half-rate
  reverb tank −21 k and `-ffast-math -fno-finite-math-only` −35 to −45 k
  (`docs/by-ear-decisions.md`). After all of them the 20 worst listener
  workloads sit at 878 k median and 944 k worst, 9 of 20 still above 880 k.
  The open lever is per-engine kernel work (§4 row 11); bench/ and the desktop
  hosts do not build the two firmware-only savings (`docs/gotchas.md`).
- **CPU round 2, per-engine kernels (2026-10-31,
  `cpu-hunt-measured.md` §7-§8).** Adopted, bit-identical: V1 (MorphOsc
  invariants, −10.7 to −17.5 k per SYNTH deck), V3 (sub and sine without the
  second wrap, 1.5-4.9 k per deck), G1 (`read_linear` skips the fold inside
  (0, 2·fsz)) and G3 (`read_linear` inlined into the grain loop), together
  about −25 cycles per grain-sample. Firmware-only, rounding-level, on by
  default: G2 (Hann window without per-sample divisions, about −10 per
  grain-sample) and V5 (detune ratio from a polynomial, ~−1 k ctrl per
  workload). V6 (one-pass voice filter) is accepted but off: it measured −12
  to −14 k in the measurement image and +15 k on 90, 226 and 314 in the
  listener image. The grain price is now about 186 cycles per grain-sample
  (one grain ≈ 17.9 k per block). Against main the listener image gains
  −34 k p50 on SAMPLER 90 and −14 k on SYNTH 127, and holds BODY/BBD/WAVE.
  The 20 worst workloads now sit at 835 k median p50 and 939 k worst, none at
  945 k, 8 of 20 above 880 k.
- **ZAP (2026-12-23, [`hardware/zap-measured.md`](hardware/zap-measured.md)).**
  34-68 k per deck where SYNTH costs 147-174 k, so a ZAP patch is never the
  worst case (848 k at most, all 18 workloads; 864 k with the developing rhythm). GLTCH at full knob costs 5-6 k
  of it, SQSH about 1 k. A strike costs 17-18 k in its one block, booked under
  modulation (`am`), not under the engine. The other engines did not move: all
  326 old workloads render bit-identically before and after the merge.

## 12. VARY hardly moves the rhythm (2026-12-23)

PITCH lane as a note lane, STEP, 16 steps, DENS 0.65, RANGE 0.5, SMOOTH 0, SONG
off, 120 BPM, seeds `0x1234abcd + s·7·2654435761` with s = 0..39, 65 passes. "Rest/hit"
is whether a step fires at all.

| VARY | rest/hit changed per pass | different rest/hit patterns in 65 passes |
|---|---|---|
| -1.0 | 14.7 % | 31.5 |
| -0.6 | 1.6 % | 8.0 |
| -0.3 | 0.0 % | 1.2 |
| +0.3 | 0.0 % | 1.0 |
| +0.6 | 0.1 % | 1.3 |
| +1.0 | 0.4 % | 2.5 |

`sf_pattern_mutate_grow()` swaps ranks r and r+1, which is only heard when the
pair straddles the DENS line. Not a bug for a melody; on a ZAP deck it means the
rhythm stands still (`docs/superpowers/specs/2026-12-23-zap-evolve-design.md`).

**Since the same day a ZAP deck has its own law** (`engine/zap/zap_evolve.h`).
`ModLane::set_evolver()` hands the end of a pass to it; VARY's own laws rest there
and stay as they are on every other engine. Through the real `Instrument`, same
setup, 12 phrases, 64 passes each, SONG off:

| VARY on ZAP | passes with a change | different rhythms in 64 passes | hits | steps that roll, mean |
|---|---|---|---|---|
| -1.0 | 100 % | 31.3 | 10 | 0.97 |
| -0.6 | 100 % | 20.2 | 10 | 0.44 |
| -0.3 | 63 % | 9.7 | 10 | 0.16 |
| +0.15 | 12 % | 2.3 | 10 | 1.17 |
| +0.3 | 38 % | 11.3 | 10 | 1.89 |
| +0.6 | 100 % | 30.2 | 10 | 2.13 |
| +1.0 | 100 % | 50.4 | 10 | 2.13 |

On the left the pass that brings the rhythm home counts as a change too.
