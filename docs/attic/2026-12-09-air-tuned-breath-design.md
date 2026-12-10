# AIR — tuned breath and vowel engine

> **Withdrawn 2026-12-10 by ear.** This spec is kept for its reasoning and
> its measurements, not as direction. Why it failed and how to recover the
> code: [`2026-12-10-air-withdrawn.md`](2026-12-10-air-withdrawn.md). The
> file was moved here from `docs/superpowers/specs/`; its relative links are
> as written at the time.

**Date:** 2026-12-09
**Status (as of the withdrawal):** built on the desktop and in VCV on 2026-12-09 (branch
`feat/air-engine`, plan Tasks 1–8); K and the click line wait for Rev A, the
by-ear constants for a listening session. **§14 lists what the build changed
against the text below, §15 what Bastian's first listening changed on
2026-12-10** (FILT is a DJ filter, FOCUS carries the vowel, a STEP note
ends) — where they disagree with the text, §15, then §14, and the code are
right. §3.9 in particular is history.
Plan: [`../plans/2026-12-09-air-tuned-breath.md`](../plans/2026-12-09-air-tuned-breath.md)
**Working title:** AIR (captions finalized in the VCV round)

## 1. Motivation and gap

AIR is the third of the three directions the 2026-08-17 ambient-engine
brainstorming produced. SWARM was built and withdrawn by ear
([`docs/attic/2026-08-18-swarm-withdrawn.md`](../../attic/2026-08-18-swarm-withdrawn.md)),
FEED was built and shipped
([spec](2026-08-18-feed-coupled-feedback-fm-design.md)). AIR had two roadmap
paragraphs and no design until this document.

The gap: every sound in this instrument that is not a recording starts from an
oscillator or a struck resonator. Nothing produces **breath** — wind, air
through a pipe, a sung vowel — and the only texture source without a pitch of
its own is the sampler, which needs to be fed. AIR is noise that is in tune.

It also answers the complaint that ended SWARM ("it always sounds the same,
modulation does not make it breathe") from a third side. SWARM added drift to
partials, FEED made motion a consequence of coupling. AIR's source is random by
nature: a narrow resonance driven by noise has an amplitude that wanders on
the time scale of its own ring time, with no drift constant and no state that
can freeze (§3.7).

## 2. Core decisions

Settled with Bastian on 2026-12-09, in a question round and one audition:

1. **Tuned breath plus vowel, a melodic engine.** Noise through a resonator
   structure tuned to the chord tones. AIR registers as a melodic engine, so
   PITCH, the scale layer, the chord layer, FORM/SONG and DENSE all reach it,
   and the deck stays in tune with the other deck.
2. **The excitation is the engine's own noise, nothing else.** No audio input,
   no neighbouring deck through the resonators. That is a possible round 2
   (§12) and it would turn AIR into an input-consuming engine like the BBD.
3. **Comb filters plus a formant stage, chosen by ear.** Two topologies were
   rendered for the same five scenes — A, one noise through 32 band-passes on
   the harmonics of the chord tones; B, eight noise-driven feedback combs on
   the chord tones followed by a four-band formant filter. Bastian chose B.
   The renders are in `.superpowers/sdd/air-audition/` (gitignored working
   state, not a reference recording).
4. **One knob is the axis from wind to tone.** FOCUS sets how long the combs
   ring: 15 ms is coloured wind, several seconds is a whistling tone. It is
   the character axis and sits on the lane with the largest excursion.
5. **A second control colours the breath as a vowel**, on the path
   u‑o‑a‑e‑i (§3.5).
6. **The bank runs free; the envelope gates the breath, not the output.** A
   trigger retunes the combs and lets air in. What rings afterwards rings by
   FOCUS, as a pipe does. Consequences in §5.
7. **AIR blends.** The fundamental of every comb stays within a fraction of a
   cent of the played pitch over the whole range (measured, §3.3). FEED's
   §2.6 rule applies unchanged: variety comes from motion, never from parking
   the deck out of tune.

## 3. The comb bank

A fixed bank of **K combs** per deck (auditioned at K = 8; the real K is a
**measured decision**, §8). All coefficient work happens at control rate, the
`Part::kCtrlInterval` = 96 raster. Every figure in this section marked
*measured* was printed by a desktop probe on 2026-12-09 (clang `-O2`, 48 kHz);
the probe sources were scratch files and are not in the repo.

### 3.1 One comb

For comb *k*, with `e` the breath (§3.7), `x_k` its own white noise stream
(`Rng::next_bipolar`, one generator per comb so the combs are uncorrelated):

```
rd    = hermite(line_k, delay_k)            // 4-point read, fractional delay
lp_k += a * (rd - lp_k)                     // loop damping, one pole
y_k   = x_k * e * in_k + fb_k * lp_k
line_k.write(y_k)
```

`in_k = sqrt(1 - fb_k^2)` keeps the comb's output power independent of its
feedback for a white input. The deck sum is the pan-weighted sum of the `y_k`,
scaled by `1/sqrt(K)`.

**Independent noise per comb, deliberately.** One shared noise would make the
combs of a chord coherent: their sum would be one filtered noise with a fixed
spectral shape. Independent streams make every comb an instrument of its own,
and the two combs of one tone become a stereo pair that never correlates.

### 3.2 FOCUS: two laws on one knob

```
t60(focus) = 0.015 s * 500^focus            // 15 ms .. 7.5 s
cut(focus) = 9000 Hz * 0.35^focus           // 9 kHz .. 3.15 kHz
fb_k       = exp(-6.9078 / (hz_k * t60)),  capped at 0.9995
a          = 1 - exp(-2*pi*cut / sr)
```

The loop gets darker as it gets longer, so the tone end is a flute and not a
plucked wire. Both endpoints and both bases are by-ear candidates (§10); they
are the values Bastian heard.

**`t60` is the ring time of the loop gain alone, and only low notes reach
it.** The loop low-pass also loses a little at the fundamental, once per
round trip, and a high note makes more round trips per second. *Measured*,
one comb, the fundamental's amplitude after the breath stops (single-bin
DFT per block, regression between −6 and −46 dB):

| FOCUS | law | 55 Hz | 110 Hz | 220 Hz | 440 Hz | 880 Hz |
|---:|---:|---:|---:|---:|---:|---:|
| 0.50 | 0.335 s | 0.335 | 0.335 | 0.333 | 0.314 | 0.216 |
| 0.75 | 1.586 s | 1.584 | 1.572 | 1.481 | 1.013 | 0.291 |
| 1.00 | 7.500 s | 7.433 | 6.998 | 4.768 | 1.351 | 0.206 |

Every cell equals `-60 / (hz * 20*log10(fb * |LP(w)|))` to three digits, so
this is the structure and not a bug. At the tone end the bass sings for
seconds and the top octave stays a breathy flute. That is what the audition
played (its chords sat between 147 and 262 Hz), so it ships as the centre
position. Evening it out means opening the loop filter, which makes the note
brighter — and that trade is the player's since §3.9: the FILT knob moves
`cut` around this law, and at its right stop 880 Hz rings 1.46 s.

**The DC mode.** A positive-feedback comb resonates at 0 Hz as well as at
its pitch, and the loop low-pass does not damp that mode at all. *Measured*
on the comb sum, steady breath: 12.8 % of the power sits below 20 Hz at
220 Hz and FOCUS 1.0, and 77 % at 880 Hz. It is inaudible and it eats the
ceiling, so two one-pole high-passes (12 Hz) on the comb **sum** remove it:
0.1 % and 2.5 % remain. In the loop they would cost K times as much and
detune the low notes. The mode still lives in the lines and decays at the
law's `t60`, which is why a deck at FOCUS 1.0 stays awake for about ten
seconds after its last note (§3.8). An earlier draft of this section
measured the ring time by broadband level and read 7.50 s at 880 Hz; that
was this mode, not the note.

### 3.3 Tuning

The loop's one-pole adds delay, so the line must be shorter than one period:

```
delay_k = sr / hz_k - lpd(a, w),   w = 2*pi*hz_k / sr
r       = (1 - a) / a
lpd     = r * (1 - w^2 * (1/6 + r/2 + r^2/3))
```

`lpd` is the second-order series of the one-pole's phase delay. It needs no
libm call.

*Measured*, fundamental of the impulse response against the played pitch,
55–880 Hz × FOCUS 0.5–1.0:

| compensation | worst error | where |
|---|---:|---|
| DC group delay only (`lpd = r`) | +1.80 ct | 880 Hz, FOCUS 1.0 |
| exact phase delay (`atan2`) | −0.12 ct | 880 Hz, FOCUS 1.0 |
| **the series above** | **−0.21 ct** | 880 Hz, FOCUS 1.0 |

Up to 440 Hz the series is within 0.014 ct. SWARM's withdrawal calibrates the
scale: +4.5 ct was accepted there. The series is the design; the DC form is
not, because its error grows exactly where a flute-like tone is most exposed.

The instrument's pitch contract is `110 * 8^p` with a note floor of 55 Hz
(`Quantizer::NOTE_FLOOR_NORM`). *Measured*: 55 Hz at −25 ct needs 885.4
samples at 48 kHz, so a **1024-cell line** covers the range on the board. The
line length is a host-provided number (§6), because a desktop host at 192 kHz
needs 4096.

**Retunes are glides.** A new target frequency is approached by a one-pole at
control rate (about 60 ms, by-ear) and the delay moves along a per-sample
slope between ticks, so a retune bends what is ringing instead of stepping
the read position.

### 3.4 Allocation, detune and pan

The chord tones are sorted ascending and comb *k* sounds tone `k % n`
(strided, FEED's rule: a chord that grows leaves comb 0 on the root). Unlike
FEED there is **no cap on the voiced tones**: a comb needs no partner to
sound right, so every chord tone sounds as long as `K >= n`.

Within a tone's group of *c* combs the detune signature is evenly spaced over
[−1, +1] and therefore zero-mean; a group of one gets exactly 0. The offset in
cents is `signature * DTUN`, symmetric in the log-frequency domain, so the
tone's centre does not move with the knob. The same signature places the
group in the stereo field (`pan = signature * 0.75 * width`): the lower comb
left, the upper right, a single comb in the centre.

`NEW` reseeds the noise streams and the gust walk — the deck's weather. The
detune signature is deterministic and is not redrawn; there is no per-comb
individuality to draw, because the noise already is one.

### 3.5 The formant stage

The comb sum of each channel runs through four parallel band-passes
(`SvfBp`'s recurrence, Q 5 / 8 / 9 / 9, amplitudes 1.0 / 0.55 / 0.28 / 0.12
divided by Q), plus a share of the unfiltered sum.

| vowel | F1 | F2 | F3 | F4 |
|---|---:|---:|---:|---:|
| u | 325 | 700 | 2700 | 3500 |
| o | 450 | 800 | 2830 | 3500 |
| a | 800 | 1150 | 2900 | 3500 |
| e | 400 | 1700 | 2600 | 3500 |
| i | 280 | 2250 | 2900 | 3500 |

Positions between two vowels interpolate each formant **linearly in Hz**, so
a moving vowel costs no libm call (§7). The audition interpolated in the
log-frequency domain; the two differ only between the table's points, and by
at most 6 % (F1 halfway between "a" and "e": 600 Hz against 566 Hz).

**The path is u‑o‑a‑e‑i, not a‑e‑i‑o‑u.** F2 rises monotonically along it
(700 → 2250 Hz), so the control is a brightness axis: left is dark and
closed, the centre is the open "a", right is bright. That is what lets it
take the FILT slot without lying about the slot's class (§4). The audition's
scene 2 swept a‑e‑i‑o‑u; the vowels are the same, their order on the knob is
new and is a by-ear candidate.

It is three regions rather than a ramp, and no single number rises along
it. *Measured*, Dm7, FOCUS 0.75, u‑o‑a‑e‑i: the power centroid reads 647,
733, 1082, 957, 810 Hz — it follows F1, which carries the power, and peaks
at the open "a". The share of the power above 1.5 kHz reads 5.9, 5.1, 8.0,
23.5, 18.9 % — the right-hand vowels carry three times the left-hand ones.

**The first two formants never sit below the lowest sounding tone.** A
vowel's F1 below the fundamental leaves the fundamental between two
resonances, and the note goes quiet. Singers solve this by raising F1 with
the pitch; AIR does the same: `F1 = max(F1, f_low)`, `F2 = max(F2, f_low)`.

*Measured*, level over the five vowels, single tone, FOCUS 0.75, K = 8:

| tone | spread without tracking | with tracking |
|---|---:|---:|
| 55 Hz | 3.10 dB | 3.10 dB |
| 110 Hz | 3.95 dB | 3.95 dB |
| 220 Hz | 5.51 dB | 5.51 dB |
| 440 Hz | 10.13 dB | 5.08 dB |
| 880 Hz | 11.77 dB | 3.47 dB |
| Dm7 chord | 2.01 dB | 2.01 dB |

The price is the singer's price: at 880 Hz "u" and "o" become the same
vowel. Raising the unfiltered share instead was measured and is the weaker
fix (0.35 instead of 0.10: 8.57 and 8.09 dB at 440 and 880 Hz).

### 3.6 Level laws and the ceiling

**FOCUS must not be a volume knob.** *Measured* without correction, Dm7,
vowel a: the deck falls from −16.10 dB at FOCUS 0 to −26.37 dB at FOCUS 1 —
10.3 dB, because the damped loop and the formant stage both pass less of a
line spectrum than of a noise. The drop follows `focus^3` closely, so the
make-up is

```
makeup_dB = 10.3 * focus^3
```

*Measured* with it: the Dm7 chord stays within 0.16 dB over the whole FOCUS
travel; a single 110 Hz tone ends 2.3 dB high and a single 440 Hz tone
3.6 dB low at the tone end. The coefficient is a measured first value and a
by-ear candidate: equal RMS is not equal loudness between a noise and a
tone.

Further *measured* at FOCUS 0.75, vowel a: the level moves 1.1 dB between a
one-note and a four-note chord, and 0.4 dB between K = 4, 6 and 8. Nothing
needs correcting there.

**The ceiling.** A `fast_tanh` on the deck sum, the `BodyVoice::kFlowSatCeil`
pattern. FEED's lesson applies literally: the deck trim comes first, so the
ceiling is reached by peaks and not by the whole signal
(`docs/engine-map.md` §9, "Level parity, and the ceiling that was a
compressor"). The trim constant is set by a level-parity probe against SYNTH
in the plan, not by ear and not here.

### 3.7 The breath: one envelope and GUST

```
e = env * gust * hit_gain
```

- **`env`** is one `Env` (`engine/synth/env.h`), unmodified, exactly as FEED
  uses it: RISE, FALL, and the sustain as FLOOR.
- **`gust`** is a slow random amplitude: white noise through two cascaded
  one-poles at the control rate (corner 0.45 Hz, by-ear), scaled and clamped
  to ±1, mapped to `1 + GUST * 0.85 * g` with a floor of 0.08, and moved
  per sample along a slope.
- **`hit_gain`** is the STEP accent's hit half.

LEVEL is **not** in `e`. It scales the output after the formant stage, so a
LEVEL move is immediate and does not arrive a ring time late.

**The motion has two sources and neither is a drift step.** The gust is one;
the other is free. *Measured*, 40 s, level in 0.25 s blocks, max − min:

| GUST | spread | unclamped ticks that left the gust unchanged |
|---:|---:|---:|
| 0.00 | 3.33 dB | (gust off) |
| 0.02 | 3.57 dB | 5 of 11 542 |
| 0.10 | 4.47 dB | 0 of 11 542 |
| 0.40 | 8.54 dB | 0 of 11 542 |
| 1.00 | 24.18 dB | 0 of 11 542 |

The 3.3 dB at GUST 0 is the noise's own fluctuation. The right column is the
SWARM question — that engine's drift froze in float32 at low settings
(93.9 % of ticks unchanged at MOTION 0.15). Here the walk runs at full size
and only its *use* is scaled, so nothing freezes at low GUST.

**The walk rests on its clamp 42 % of the time** (8 458 of 20 000 ticks, at
every GUST setting — the walk does not depend on the knob). With the
auditioned scale the gusts are plateaus at full and at low breath with
slopes between them, not a smooth wander. That is what was heard; a smaller
scale gives a rounder walk and is a by-ear candidate (§10).

### 3.8 Sleep

A quiet resonator is exactly the shape that pays the denormal tax, and
nothing in this repo sets flush-to-zero. *Measured* on the desktop, one hit,
FALL 0.3 s, FLOOR 0, FOCUS 0.6, 20 s after the first 4 s (960 000 samples):

| state | subnormal output samples | ns/sample |
|---|---:|---:|
| sounding | — | 46.05 |
| silent tail, no gate | 801 255 | 53.29 (1.16×) |
| silent tail, with the sleep gate | 0 | 4.96 |

**The gate:** at a control tick, if the envelope is idle and the comb sum's
peak over the last tick is under 1e-6, the deck stops processing and returns
silence until something wakes it (a trigger, FLOW's auto-retrigger). The
peak is read on the comb sum, before LEVEL — a deck turned down by its LEVEL
lane must not fall asleep with a loud line in it.

**The lines are not cleared on the way in.** *Measured*: 60 s, a second hit
at 30 s, the gate without any clearing — 0 subnormal output samples, 0
subnormal filter states, 0 subnormal line cells, and the second hit sounds
(peak 0.203). The gate stops the decay at 1e-6, thirty orders of magnitude
above the subnormal range, and what stays in the lines is inaudible under
the next breath. Clearing 32 KB per deck at the moment of falling asleep
would be a block spike for nothing. Only `silence()` clears (§5).

The ARM factor of the denormal penalty is unmeasured, as it was for FEED.
The gate is justified without it: a sleeping deck is also the cheapest state.

### 3.9 FILT is colour: three jobs on one knob

Taken by Bastian on 2026-12-09 from an A/B audition
(`.superpowers/sdd/air-audition/filt/`, five pairs, same knob positions, the
earlier draft against this). Walking the panel against §4 had found two weak
spots: the knob did nothing at VOCAL 0, where the formant stage is bypassed,
and nothing reached the loop's darkness except FOCUS, so a long bright tone
and a short dark wind were both out of reach. The FILT knob now does three
things, all dark to bright, all exactly neutral at the centre:

1. **The vowel**, as before: `vowel = clamp(LANE_SIZE + 0.5 * filt)`.
2. **The loop cutoff**: `cut = clamp(cut(focus) * 2^(1.5 * filt), 2 kHz,
   16 kHz)`. Only the knob does this, not the SIZE lane: a modulated vowel
   must not retune the loop on every tick.
3. **A tilt on the unfiltered path**: left of centre a high-shelf cut
   (`x - d * (x - lp500(x))`, `d = -filt`), right of centre a low-shelf cut
   (`x - b * lp1500(x)`, `b = filt`). Two fixed one-poles per channel, two
   gains on slopes, no libm.

*Measured* (the plan's code, K = 8, Dm7 unless a pitch is named):

- **The top octave gets its ring.** Fundamental's ring time at FOCUS 1.0,
  FILT −1 / 0 / +1: 110 Hz 6.36 / 7.00 / 7.44 s, 220 Hz 3.09 / 4.77 /
  7.04 s, 440 Hz 0.61 / 1.35 / 4.93 s, 880 Hz 0.09 / 0.21 / 1.46 s.
- **The loop cutoff alone is not a brightness control**, and this is why
  job 3 exists. At VOCAL 0 and FOCUS 0.25 it moved the share of the power
  above 1.5 kHz from 91.5 to 92.9 % over the whole travel; at FOCUS 0.75 the
  share was not even monotone (63.6, 60.9, 57.1, 60.3, 69.1 %). The comb's
  noise enters the loop unfiltered, so a darker loop lowers the peaks and
  leaves the hiss. With the tilt the share reads 17, 84, 92, 96, 98 % at
  FOCUS 0.25 and 3, 39, 57, 78, 91 % at FOCUS 0.75.
- **With the vowel the knob is now a ramp.** At VOCAL 1 and FOCUS 0.75 the
  power centroid reads 502, 665, 1082, 1125, 1332 Hz over the travel (the
  vowel alone: 647, 733, 1082, 957, 810, §3.5).
- **Level over the travel.** VOCAL 0: the left stop is 14.1 dB (FOCUS 0.25)
  and 8.9 dB (FOCUS 0.75) under the centre, the right stop within 0.8 dB.
  VOCAL 1: a spread of 4.0 and 5.1 dB. The left side fades, as FILT does on
  the other engines, though not to silence. How far is by-ear (§10).
- **Tuning** over the loop cutoff, one comb: within 0.05 ct from 55 to
  440 Hz anywhere between 2 and 16 kHz; −1.35 ct at 880 Hz and 2 kHz, where
  the note rings under 0.1 s. At 1.2 kHz it read −11.85 ct at 880 Hz: the
  series of §3.3 runs out, and that is what sets the clamp's lower end.
- At the centre every number of §3.2–§3.6 is unchanged, to the digit.

## 4. Lanes and voice row

Rule as everywhere: no knob goes dead, and every slot keeps its function
class. AIR needs no new control and no host re-point of a lane base.

| Lane (class) | AIR meaning | Base comes from |
|---|---|---|
| SOURCE (position/timbre, ×2) | **FOCUS** — wind to tone | the SOURCE knob, as on every engine |
| SIZE (size/filter, ×1/2) | **VOWEL** — u‑o‑a‑e‑i | pinned to 0.5 by the control law, as on SYNTH; the FILT knob trims it |
| PITCH (master, ×1) | root and melody, the chord layer reaches the allocation | the modulation plane |
| MOTION (shape/motion, ×3/4) | **GUST** — how much the breath moves on its own | the DPTH knob, as on every engine since 2026-08-19 |
| LEVEL (×3/2) | level, after the formant stage | `Part`'s default |

| Knob | AIR caption | Meaning | Mechanism |
|---|---|---|---|
| SOURCE | **FOCUS** | wind → tone | `LANE_SOURCE` base |
| FILT (bipolar) | **VOWL** | left dark (o, u), centre a, right bright (e, i); the loop and the unfiltered path darken and brighten with it | `set_voice_filt`, three jobs (§3.9): `vowel = clamp(LANE_SIZE + 0.5 * filt)`, SYNTH's "lane plus trim"; the loop cutoff ±1.5 octaves; a tilt on the unfiltered path |
| DPTH | **GUST** | gust depth | `LANE_MOTION` base |
| ATTACK | **RISE** | how fast the air comes in | `set_voice_attack`, the SynthEngineT cycle-ratio law |
| DECAY | **FALL**, top quarter **FLOOR** | how fast it stops; above the fold the breath stands | `set_voice_decay`, FEED's fold verbatim |
| RES | **VOCAL** | 0 = the plain combs, 1 = the full vowel | `set_voice_resonance`: crossfade from the unfiltered comb sum to the formant stage |
| SUB | **HISS** | unpitched breath beside the tone | `set_voice_sub`: a noise that bypasses the combs and enters the formant stage |
| DETUNE | **DTUN** | detune width inside a tone's comb group | `set_voice_detune`, the squared-knob value the law already passes |

Notes on the choices:

- **VOWL on FILT** is honest because the knob is a brightness control at
  every VOCAL setting (§3.9): the vowel path, the loop and the unfiltered
  path all run dark to bright with it. It fades toward the left stop but,
  unlike SYNTH's FILT, not to silence; the left stop is a dark "u". The
  caption is a working title — FILT would be legal here too.
- **VOCAL on RES** keeps the slot's class literally — it is the resonance of
  the filter. Its top is the auditioned sound (unfiltered share 0.10). The
  law across the travel must hold the level; that is a probe in the plan, the
  FOCUS make-up's twin.
- **FALL carries FLOOR in its top quarter** because that is how the other
  drone-capable engine already reads this knob. One rule for FEED and AIR.
- **HISS** is what a flute has and a string does not: at the tone end it puts
  the breath back beside the pitch. *Measured*, FOCUS 0.9, 220 Hz: HISS 1.0
  raises the deck by 7.9 dB at the audition's gain; its range is by-ear.

**Captions are working titles.** Five of the eight words are new on the panel
(FOCUS, VOWL, GUST, VOCAL, HISS). RISE and FALL repeat FEED's words and DTUN
the other engines' word, each at the same base, which the "no word twice"
guard permits because it is the same meaning said again.

## 5. Chord, FORM/SONG, STEP/FLOW, CHOKE

- **Chord.** `set_chord` arrives once per control tick; AIR re-allocates the
  K combs over the sorted tones live, so a COLOR move re-voices the bank as a
  glide without a new breath. `trigger_chord` is overridden and fires **one**
  envelope hit, whatever the chord holds (the interface default would fire
  n).
- **STEP.** Each fire: accent push → retune → one hit. `set_gate` is ignored;
  RISE and FALL define the breath. The accent spends itself on the hit height
  and, with DEC up, on FALL — the SYNTH/WAVE/BODY/FEED rule.
- **The note length is not FALL alone.** FALL ends the breath; the combs then
  ring by FOCUS. At the wind end a note is as short as FALL makes it; at the
  tone end a low note sustains for seconds (§3.2's table: 7 s at 110 Hz,
  0.2 s at 880 Hz) and the next note bends the ringing bank to its pitch. That is the engine's character (decision §2.6) and scene 4 of
  the audition is what it sounds like — but it means FOCUS is also a sustain
  control, and a review that files "DEC does not shorten the note at high
  FOCUS" as a defect should be pointed here.
- **FLOW.** The melodic lane walks its phrase; retunes are glides; hits come
  from the auto-retrigger at accent 0; FLOOR carries the wind between them. A
  minimum floor is enforced in FLOW so the drone promise holds at FLOOR 0
  (SWARM's rule, kept by FEED).
- **CHOKE.** `set_hold(true)` sets the sustain to 0, stops the
  auto-retrigger **and collapses both the ring time and the breath's fall**
  to a short fixed value (150 ms, by-ear). *Measured* at FOCUS 1.0, FALL at
  its top, time to −40 dB: 0.20 s. With the ring collapsed but the fall left
  alone it was 6.9 s, because the breath kept feeding the bank for FALL's
  eight seconds. Release re-arms in FLOW.
- **`silence()`** kills the envelope and clears the lines and filter states.
  `Part` calls it on a STEP swap-in; this is the one place the lines are
  cleared, and an engine swap is a rare gesture under the engine fade.
- **FORM/SONG.** Nothing AIR-specific.

## 6. Integration

- **`ENGINE_AIR = 7`**, appended before the `ENGINE_COUNT` sentinel in
  `engine/parts/engine_iface.h`. Ids are never renumbered. `Part`'s melodic
  flag is "not SAMPLER and not BBD", so AIR is melodic without an entry.
- **Own `IPartEngine` implementation in `engine/air/`** — `air_config.h`
  (every constant), `air_bank.h` (header-only hot loop), `air_engine.h/.cpp`
  (control rate). Not `SynthEngineT<Voice>`: no per-note voices.
- **Overrides:** `trigger_chord`, `set_chord`, `set_hold`, `set_flow`,
  `set_cycle`, `set_accent`, `set_width`, `silence`. `consumes_input` stays
  false.
- **The lines are host memory.** K × 1024 floats is 32 KB per deck at K = 8.
  `Instrument` lives in the shell's AXI SRAM `.bss`, which had **36 212 B
  free** in `shell/build/shell.map` of 2026-11-10 (build flags not
  determined; the plan re-measures on the play image). So the lines cannot
  be members. `FxMem` gains one block per deck plus the cell count per comb,
  the BBD idiom: `nullptr` → the deck is silent. Every host that fills
  `FxMem` allocates it (render, sweep, VCV, `bench/mem.cpp`,
  `bench/audition/memory.cpp`, `shell/sdram_mem.cpp`, the tests).
- **The seventh ENG slot.** The control law maps the ENG knob to an engine
  (`control/control_law.h`): 0 Synth, 1 Wave, 2 Body, 3 Feed, 4 BBD,
  5 Sampler. AIR is a note engine, and the 2026-10-28 order is "note engines
  first", so AIR takes **slot 4** and BBD and Sampler move to 5 and 6. Two
  things follow that have nothing to do with sound:
  - every literal that means "the BBD slot" or "the Sampler slot" moves
    (`shell/controls.h` `kEngineSlotBbd`, `Fireflow.cpp`'s slot tests, the
    caption table's column order);
  - **the hardware ENG pot goes from six zones to seven**, which re-maps
    every stored pot position, whatever the order: the two ENGINE rows of all
    326 workloads in `shell/workloads.json`, the boot patches, and the
    persisted panel record (where the pot wins at boot anyway). The plan
    carries a mechanical re-map and a guard, not a hand edit.
- **Metering.** The deck reports the envelope on voice slot 0 and
  `active_voices() == 1` while the breath is active (the FEED ruling).
- **Hosts.** The render host gets a listening scenario; no hash gate. VCV
  gets the seventh ENG state and a fifth column in `DYNAMIC_CAPTIONS`. The
  sweep host learns the name, so AIR pairings can enter the board workloads.
- **Firmware placement.** `process` and the control tick join
  `shell/itcm_hot.ld`, the rest stays cold, as for FEED. In the 2026-11-10
  map `ITCM_HOT` had 13 024 B free and `SRAM_EXEC` 39 200 B; FEED's two hot
  functions are 1 670 and 1 292 B.

## 7. Reuse and CPU strategy

**Reused as-is:** `Env` (one per deck), `Rng` (K + 2 streams), `fast_tanh`,
`fast_exp2` for the detune ratio (its ±120 ct polynomial range covers DTUN),
the `SvfBp` recurrence for the formants, and all of `Part`'s plumbing.

**CPU levers, largest first:**

1. **K is compile-time**, so a failing gate costs a rebuild at a smaller K.
2. **A sleeping deck costs a branch** (§3.8).
3. **No `pow`, no `tan`, no `atan2` in a steady control tick.** The control
   tick was the trap of the 2026-10 CPU hunt (a per-block setter loop cost
   90 k cycles before the fixes). The laws above are built for it: the
   tuning series needs no libm, the detune ratio is `fast_exp2`, the formant
   coefficients use a polynomial `tan` (the argument is 0.229 rad for F4 at
   48 kHz, and no formant is higher),
   the vowel table is interpolated linearly in Hz, FILT's tilt is two
   fixed one-poles with two gains (§3.9), a FILT move costs two `exp` for
   the loop coefficient and none per comb, and the two
   FOCUS laws and the make-up are one `exp` each. What remains is one `exp`
   per comb for `fb_k`, and only on ticks where FOCUS or the pitch moved.
   The audition prototype did none of this and its tick cost shows it
   (measured on the desktop: 4.96 ns/sample for the tick alone at K = 8).
4. **Slopes, not smoothers, in the hot loop.** Delay, pan gains and LEVEL
   move along per-sample slopes computed at the tick.
5. **Stereo through pan gains**, one comb per voice, two formant banks.

**What does not vectorize.** Each comb is a serial recursion through its own
delay line; the K combs are independent of each other but each needs its own
fractional read position. The loop is scalar by construction.

**Memory.** 32 KB per deck at K = 8 and 48 kHz, host-provided (§6). On the
board that is SDRAM by default. The CPU round 2 measured what SDRAM costs an
interpolated read: a grain read from a DTCM array instead of SDRAM was 37
cycles per grain-sample cheaper
([`docs/hardware/cpu-hunt-measured.md`](../../hardware/cpu-hunt-measured.md)
§7, bit 16). AIR does K such reads per sample, so **where the lines live is a
measured placement decision** in the plan — the DTCM had room for both decks'
lines in the 2026-11-10 map.

## 8. CPU and the board

Per the probe rule, no runtime number here is a promise.

**What exists.** Desktop only, clang `-O2`, FTZ off, the unoptimised
audition prototype: 46.05 ns/sample sounding at K = 8, 39.48 at K = 6, 32.56
at K = 4; a `ModeBank(24)` in the same binary 11.15. The CPU hunt found that
the desktop does not rank the board (Spearman 0.37 over 323 workloads), so
these say only that the round is worth opening.

**The frame it has to fit**, all from
[`cpu-hunt-measured.md`](../../hardware/cpu-hunt-measured.md): the block
budget is 960 000 cycles, the click line 945 000. About 600 k of a block is
independent of the engine. A deck's engine section measured 164–187 k
(SYNTH), 172–177 k (WAVE) and 170 k (SAMPLER with a cloud) per block. After
round 2 the worst of the 20 hardest listener workloads stands at 938 701.

**Two gates, both on Rev A, both by the CPU-hunt method** (measurement and
listener images, `tools/remote_run.py`, flashed as a pair):

1. **K is decided by the engine section.** Measurement images at K = 8, 6
   and 4, both decks AIR, at the worst case the plan defines (tone end, every
   comb retargeted every tick, VOCAL up, HISS up). The largest K whose
   per-deck engine section does not exceed the SYNTH deck's section **in the
   same image** is the decision. Three points, because one point cannot tell
   a linear loop from one with a fixed overhead. If K = 4 does not fit, the
   round stops and reports.
2. **AIR must not make a new worst case.** AIR pairings join the sweep and
   the board workloads; on the listener image none may reach 945 000, and
   the worst is reported against 938 701.

A third row measures the **sleeping** deck: it must be the cheapest state.

No bench kernel row is planned. FEED needed one because nothing else could
price a bank before the engine existed; today the measurement image prices
the whole engine in the shipping build flags (`SHELL_FAST_MATH`,
`SHELL_REVERB_HALF`) and reflashes without hands.

**Remote flashing needs Bastian's go for this round.** The standing approval
of 2026-10-29 was given for the CPU hunt.

## 9. Tests

Doctest, each with its RED proven once, none of the four vacuous shapes. No
test asserts a by-ear literal; expectations are derived from the named
constants in `air_config.h`. No test assumes K.

1. **Census and neutrality.** `ENGINE_AIR == 7`, every hand-written "all
   engines" list knows it, and the existing engines' renders are unchanged.
2. **In tune (two-sided).** Over the pitch range and at FOCUS 0.5, 0.86 and
   1.0, the fundamental of one comb's impulse response is within 0.5 ct of
   the played pitch. RED: the series replaced by the DC term fails it at the
   top note (+1.80 ct measured).
3. **FOCUS is wind to tone.** Spectral flatness falls monotonically over
   five FOCUS positions; the fundamental's ring time after the breath stops
   rises monotonically with FOCUS, reaches the law at 110 Hz, and equals the
   loop's own prediction at every pitch (§3.2's table). Measured on the
   fundamental, never by broadband level: that reads the DC mode.
4. **FOCUS is not a volume knob.** Level over the FOCUS travel on a chord
   stays within a tolerance derived from §3.6's measurement. RED: the make-up
   removed (10.3 dB).
5. **VOWEL moves the spectrum and not much else.** F2 never falls along
   u‑o‑a‑e‑i; over the FILT knob's travel the power centroid rises
   monotonically (it does not for the vowel alone — that is the RED, and
   the reason for §3.9); with only the vowel moving, through the SIZE lane,
   the level spread at 440 and 880 Hz
   stays under a bound. RED: the tracking removed (10.13 and 11.77 dB).
6. **The inner life, two-sided.** Level spread in 0.25 s blocks at GUST 1 is
   far above the spread at GUST 0, and at GUST 0 it stays under a bound.
7. **The gust does not freeze.** At GUST 0.02 almost no control tick whose
   walk is off its clamp leaves the gust unchanged.
8. **`trigger_chord` fires one hit**, not n.
9. **Allocation.** Every chord tone sounds for n ≤ K; comb 0 stays on the
   root when the chord grows; a group's detune offsets sum to zero in cents.
10. **A retune is a glide.** After a chord change no control tick moves a
    comb by more than the glide law allows, every delay moves along a
    per-sample slope and lands exactly, and the comb arrives. (A derivative
    threshold on the output cannot gate this: the signal is noise, and its
    steady-state sample differences are as large as its peak.)
16. **No DC.** With a steady breath at FOCUS 1.0 the output carries almost
    no power below 20 Hz. RED: the high-pass removed (77 % at 880 Hz).
17. **FILT is brightness without the vowel.** At VOCAL 0 the share of the
    power above 1.5 kHz rises monotonically over the FILT travel, at the
    wind end and at the tone end. RED: the tilt removed (not monotone at
    FOCUS 0.75).
18. **FILT moves the loop and the pitch stays.** The ring time at 880 Hz and
    FOCUS 1.0 rises over the FILT travel; the cutoff never leaves its clamp;
    the tuning holds at both clamp ends. RED: the clamp lowered to 1.2 kHz
    (−11.85 ct at 880 Hz).
11. **FLOW minimum floor; CHOKE arrives in time; the accent lands on both
    halves.** CHOKE's gate measures the level a fixed time after
    `set_hold(true)` at FOCUS 1.0 and FALL at its top. RED, twice: the ring
    collapse removed, and the fall clamp removed.
12. **Sleep.** After a hit and a silent tail the deck reports asleep, its
    output is exactly 0, and no output sample, filter state or line cell is
    subnormal; a second hit wakes it. A deck with LEVEL 0 and a ringing bank
    does **not** sleep.
13. **Bounded.** A sweep over FOCUS × VOWEL × VOCAL × HISS × pitch never
    yields NaN, inf, or a sample above the ceiling.
14. **Determinism.** Same seed and knob state → same output; `NEW` changes
    it.
15. **Memory.** `nullptr` lines → silence, no crash; a line shorter than the
    lowest note needs raises the pitch floor instead of reading out of
    bounds.

No render hash gates.

## 10. By-ear candidates

First-try values ship flagged; Bastian confirms them in the listening
session at the end of the plan.

- FOCUS: both ends of the ring time (15 ms, 7.5 s) and of the loop cutoff
  (9 kHz, 3.15 kHz),
- the FOCUS make-up coefficient (10.3 dB is the equal-RMS value),
- the vowel path's order on the knob, the formant Qs and amplitudes,
- VOCAL's law and the unfiltered share at its top,
- GUST's corner (0.45 Hz), depth (0.85) and the walk's scale (it rests on
  its clamp 42 % of the time, §3.7),
- FILT's reach on the loop cutoff (1.5 octaves), the tilt's two corners
  (500 Hz, 1.5 kHz) and how far the left side fades (§3.9: 9–14 dB without
  the vowel),
- HISS's range,
- DTUN's ceiling (first try 25 ct at the knob's top; the audition ran ±4 ct),
- the retune glide (60 ms),
- CHOKE's collapsed ring time (150 ms),
- the minimum floor in FLOW,
- whether a single note should spread its combs over octaves instead of a
  unison cluster.

Not by-ear: the tuning tolerance, the deck trim (level parity against
SYNTH), K, and where the lines live.

## 11. Prior art

Nothing is vendored and nothing is ported. A noise-driven feedback comb with
a damped loop is the Karplus–Strong structure with the excitation left on;
this repo already runs it once, in BODY's `KsString`, on DaisySP's delay
line. AIR's comb is written out instead of reusing `KsString` for three
reasons: host-provided memory, a per-sample delay slope, and the tuning
series of §3.3. The four-point read is the standard Hermite interpolator.
The vowel table is textbook formant data rounded to the values in §3.5.

## 12. Out of scope for round 1

- audio input or the neighbouring deck as the excitation (round 2; makes AIR
  input-consuming, with the `process_in`/`consumes_input` pairing),
- per-comb vowels or a moving formant per comb,
- oversampling,
- a consonant or onset articulation beyond RISE and HISS,
- FTZ as an instrument-wide flag — AIR does not need it (§3.8), and the
  decision stays where FEED's spec left it.

## 13. Open points

- **K** — unknown until the Rev A measurement (§8); 8 is what was heard.
- **The ENG slot order** — slot 4 per the "note engines first" rule; if
  Bastian prefers AIR appended as slot 6, it is one table and the same
  re-map.
- **How seven zones feel on the ENG pot** — a grip question for the board,
  not a design question.
- **Captions** — finalized in the VCV round.
- **A FLOW swap-in** — `Part` calls `silence()` on a STEP swap-in only. In
  FLOW a bank frozen at swap-out resumes its old ring when the deck returns.
  The plan probes it and decides whether AIR clears on every swap-in.
- **K below 8 costs two controls.** DTUN and the stereo spread need two
  combs on a tone. At K = 8 a four-note chord has them; at K = 4 every tone
  has one comb, its signature is 0, and both controls are dead on four-note
  chords. This follows from §3.4's rule (it is not measured) and weighs on
  the K decision (§8), which is otherwise made by CPU alone. A candidate —
  pan a single comb by its place in the whole bank, detune the tones
  alternately by a small amount — is unbuilt and unheard; it is needed only
  if the board says K < 8. (The other two weak spots found the same day,
  VOWL dead at VOCAL 0 and FOCUS's coupling of ring and darkness, are closed
  by §3.9.)
- **VOCAL's law** — a level probe in the plan. *Closed, §14.*
- **Line placement on the board** — SDRAM or DTCM, measured. *Still open: the
  lines sit in SDRAM until Rev A says otherwise.*

## 14. What the build changed (2026-12-09)

Plan Tasks 1–8 ran the day the spec was written. Every number here was
printed by a gate or a probe on the finished engine; the full tables are in
[`docs/engine-map.md`](../../engine-map.md) §11.

**Closed open points.**

- **The ENG slot** (§6): AIR at slot 4, BBD 5, Sampler 6 — Bastian's pick.
  The ENG pot's zones are not equal: five of 1/6 of the travel, a half zone
  at each stop, and the hysteresis band is 0.11 % of the travel.
- **A FLOW swap-in** (§5): no `silence()`. Swapped away and back in FLOW the
  frozen ring resumes at +0.7…+1.0 dB re steady, and a note changed while
  away arrives by the ordinary 60 ms glide — indistinguishable from the same
  note change on a playing deck (old-note energy −18.0 dB in the first 50 ms
  against −16.6 dB without a swap). Clearing instead costs −4.7 dB over the
  first 200 ms and leaves the deck silent until the next PITCH fire.
- **VOCAL's law** (§3.6): the straight crossfade made VOCAL a volume knob
  (6.9 dB from VOCAL 1 to 0 at FOCUS 0) and FOCUS one at VOCAL 0 (5.8 dB
  over its travel). Two
  measured laws fix it: a five-entry trim over VOCAL
  (`kVocalTrim`), and a make-up whose dB blends over VOCAL between
  `kFocusMakeupDb * focus^3` and `kFocusMakeupDryDb * focus^2` — the dry
  comb sum falls as a **square**, not a cube (the plan expected a second
  cube; it left 3.5 dB). After both, all 25 cells of VOCAL × FOCUS lie
  within 1.8 dB.
- **The deck trim** (§3.6): `kDeckGain` 0.235, parity with SYNTH within
  0.05 dB on four tones in FLOW. At LEVEL 1 the chord never comes near the
  ceiling; the loudest corner (HISS 1, GUST 1, FOCUS 1) spends 2.3 % of its
  samples above 0.9 of it. Open beside it: the same rig reads FEED 6.6 dB
  and WAVE about 4 dB above SYNTH, so AIR sits under both (by-ear list).

**Defects the gates found in the planned code, fixed.**

- **HISS rode the make-up.** It bypasses the combs, so it does not fall with
  FOCUS, but it passed through the gain that compensates their fall: the
  hiss alone rose 10.2 dB (VOCAL 1) and 15.7 dB (VOCAL 0) from FOCUS 0 to 1.
  The hiss gain is divided by the make-up now (0.03 dB).
- **"nullptr → silent" did not hold with HISS up** (§6): a deck without
  lines was audible through the hiss path at −10.6 dB. A hit on a dead bank
  is no hit now; the deck never wakes.

**Numbers in the text above that the engine corrects.**

- §3.9, tuning at the 2 kHz clamp: −1.40 ct at 880 Hz, not −1.35 (the
  earlier capture was 2^18 samples and its tail was DC mode); at 3.15 kHz
  −0.21 ct, not −0.25. `air_cut_hz(0.5, −1)` is clamped: one full turn of
  FILT spans exactly the clamp window, so at any one FOCUS at most one
  direction arrives unclamped.
- §3.9, ring at 880 Hz and FOCUS 1 over FILT, through the engine: 0.11,
  0.20, 1.46 s.
- §3.6, level over FOCUS at VOCAL 1: a spread of 0.19 dB, not 0.16.
- §3.2, the DC share without the high-pass is a speckle estimate: 16 s on
  eight seeds read 6–22 % at 220 Hz and 64–87 % at 880 Hz; 300 s on one seed
  15.4 % and 81.0 %. The spec's 12.8 % and 77 % sit inside that.
- §3.7, the gust spread on one tone at FOCUS 0.5: 3.33, 3.57, 6.15, 10.27,
  24.18 dB over GUST 0, 0.02, 0.25, 0.5, 1. The two middle values differ from
  the table's 4.47 and 8.54; the earlier setup was not recorded.
- §5, a STEP note at the tone end is quiet after the note: 311 Hz, FOCUS 1,
  one short note reads −82 dB one second on against −44 dB in its first
  50 ms. The bank does not fill in 0.2 s. The 9.7 s the deck stays awake is
  the DC mode decaying, not something to hear.

**Cost, counted** (§7). A steady held chord calls no libm at all in the
control tick. One FOCUS move costs K + 4 `expf`, one FILT move 2, one VOCAL
move 1; a retune costs K `expf` per tick for the 0.68 s the glide runs. A
lane on FOCUS therefore pays 12 `expf` per tick at K = 8 — no bench row
covers that yet, and it belongs in Task 9's workloads.

**The firmware** (§8). AIR was 11.1 KB of code as planned and it did not
fit: eight of the 32 shell images overflowed `SRAM_EXEC`, the worst by
9504 B (it had 1556 B free before AIR). What
made room: `process`, `_control_tick`, `set_chord` with its body and
`set_targets` execute from ITCM (6.9 KB); `init` is compiled for size; and
`Part`'s constructor, which was 9220 B of inline stores, is compiled once,
for size (3776 B) — a gain in every image. Rev A play image, measured:
`SRAM_EXEC` 225 840 of 262 880 B (37 040 free), ITCM 59 488 of 65 280 B.
The two tightest images: `reva_play_takes_stress` 1152 B of `SRAM_EXEC`,
`reva_remote_measure_dispatch` 1184 B of ITCM. The lines are 64 KB of SDRAM
for both decks. Two builds of the same switches differ in the four bytes of
the link stamp and nowhere else. **Flashing drops the persisted patch**:
ENGINE's range changed the parameter layout hash.

**Still open:** K and the lines' home (plan Task 9), the click line
(Task 10), the listening session (Task 12), and the single-comb candidate of
§13, which is needed only if the board says K < 8.

## 15. What the first listening changed (2026-12-10)

Bastian played the engine in Rack and reported three things. Each was
measured before it was changed; the gates are A7, A24–A26 and A29.

**1. "In STEP sometimes no note for a long time; the ATK lamp is on all the
time."** The factory patch's deck B boots with ATK 1 and DEC 1 in STEP. FALL's
top quarter is FLOOR (§4), and §5 held that floor in STEP as well as in FLOW.
Probe, a `Part` with those knobs, 180 s: the envelope read 1.0000 in every
100 ms window after the first rise. A hit "rises from the current level", so
no hit could do anything; the deck was a drone, and what moved its level was
GUST (deck B boots DPTH 0.5, the MOTION lane swings it, the breath rests at
0.15 for half a second at a time: dips of 10–20 dB) and the LEVEL lane.
**Change: FLOOR is FLOW's alone; in STEP the sustain is 0 and a note ends at
every FALL.** After it, with the same knobs, the envelope moves between about
0.6 and 1.0 — DEC 1 is still an eight-cycle fall. On the bare engine (gate
A29, one-second cycle) at DEC 0.8 it is at 0.017 two seconds after a hit and
the next hit takes it to 0.87; at DEC 1, 0.18 and 0.94. FEED has the same fold and still holds it in STEP; nobody
reported on FEED and it was not touched.

**2. "Too harsh overall; the classic filter you need to tame noise is
missing" — FILT becomes a DJ filter.** §3.9 (the vowel trim, the loop cutoff
and a tilt on one knob) is withdrawn, the day after it was picked from A/B
pairs. FILT is now one trapezoidal state-variable filter per channel on the
deck's sum — combs, hiss and vowel — in front of LEVEL and the ceiling:

- left of centre a low-pass closing from 16 kHz to 160 Hz, right of centre a
  high-pass opening from 40 Hz to 6 kHz, both 12 dB/octave with a mild edge
  (`kDjK` 1.0);
- a dead zone of ±0.05 around the centre in which the output is the
  unfiltered deck **to the bit** (the read-out is `1·x + 0·band + 0·low`),
  and a blend over the first tenth of the live travel, where the cutoff is
  still at the far end of the band, so the zone's edge is not a step;
- the knob is slewed at the tick (15 ms) and the coefficients follow it; the
  filter runs always, so its state is right when the knob leaves the centre.

Measured on a Dm7 chord with VOCAL 0.5 and HISS 0.3, against the centre:
at the left stop the power above 2 kHz is 55.8 dB down and the power below
200 Hz unchanged (0.1 dB); at half left 12.6 dB down. At the right stop the
power below 200 Hz is 64.7 dB down and the power above 2 kHz 0.9 dB; at half
right 17.7 dB. Stop to stop every 10 ms for 3 s and a random position every
tick for 3 s: finite, peak 0.06 at LEVEL 0.25. All numbers of the filter are
first tries and unheard; the topology is the decision.

What went with §3.9: FILT no longer moves the loop cutoff, so the 2 kHz clamp
is gone (FOCUS alone never goes below 3.15 kHz) and so is the top octave's
long ring — 880 Hz at FOCUS 1 rings 0.2 s again, at every FILT.

**3. "Rather the combo on TIMB" — FOCUS carries the vowel.** Asked where the
vowel should live once FILT is a filter (with FOCUS, on VOCAL, or on the lane
alone), he chose FOCUS: `vowel = SIZE lane + kVowelReach·(2·FOCUS − 1)`,
`kVowelReach` 0.5 — with the lane at its base the SOURCE knob runs from wind
on "u" to tone on "i". The SIZE lane still moves the vowel by itself.

That made FOCUS a volume knob again, because the vowels are not equally loud:
at VOCAL 1 the chord read −42.4, −41.3, −39.5, −41.5 and −37.7 dB over
FOCUS (4.7 dB). A five-entry trim on the vowel path over FOCUS
(`kFocusWetTrim`) brings it back: 0.42 dB over the five positions, 1.0 dB over
the eighths, and all 25 cells of VOCAL × FOCUS within 1.8 dB as before. Two
things it does not cover, both measured and bounded by a gate rather than
fixed: the SIZE lane moving the vowel away from the knob's path moves the
level (3.1 dB on 440 Hz, 3.5 dB on 880 Hz over the whole table, A8), and HISS
through the vowel now varies 2.3 dB over FOCUS at VOCAL 1 (A28; 0.01 dB at
VOCAL 0).

**The firmware after it.** The tilt left `process` and the filter entered:
`process` 2252 B, `_control_tick` 4502 B, the new `_dj_update` 408 B (cold,
in `SRAM_EXEC`). All 32 images link. The two tightest have less than before:
`reva_play_takes_stress` 624 B of `SRAM_EXEC` (was 1152),
`reva_remote_measure_dispatch` 640 B of ITCM (was 1184).

**Captions.** FILT reads FILT on an AIR deck again; VOWL is gone. The SOURCE
knob still reads FOCUS.
