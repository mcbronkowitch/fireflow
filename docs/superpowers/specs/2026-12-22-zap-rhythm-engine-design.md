# ZAP — clicks-and-blips rhythm engine

**Date:** 2026-12-22
**Status:** built and released in 2.24.0, measured on Rev A 2026-12-23
([`zap-measured.md`](../../hardware/zap-measured.md)). Every number below that is
called "measured" came from the prototype (section 12) unless it says otherwise.
**Plan:** [`../plans/2026-12-22-zap-rhythm-engine.md`](../plans/2026-12-22-zap-rhythm-engine.md)
**Supersedes:** [`2026-07-18-zap-percussion-engine-design.md`](2026-07-18-zap-percussion-engine-design.md).
Section 10 lists what changed against it and why.

## 1. What it is

A part engine that plays drums: one deck becomes a rhythm part made of short
clicks, blips, zaps and ticks on top of a real low kick and a short dry snare.
One mono voice changes into a different stored sound on every step. Twelve
sounds make a kit, eight kits make the banks, and every hit can mutate a
little around its stored sound.

The other deck keeps playing melody. Everything the deck already has — DENS,
RANGE, VARY, SONG, the echo, the reverb send — works on the rhythm.

## 2. The reference: Winter Modular Zaps

What the module does (official manual v1.1, see Sources), and what ZAP takes:

| Zaps | ZAP |
|---|---|
| Mono voice, two triangle-core VCOs, through-zero FM both ways, AM, noise, high-pass | One mono voice: two sines, phase modulation, AM, soft square, bright noise, a click, high-pass |
| 12 sound slots per bank, 12 banks per project | 12 slots, 8 banks |
| A trigger latches all parameters; the slot is chosen by CV | A hit latches all parameters; the slot is chosen by the beat and the phrase (section 4) |
| RANDOM: a range per parameter around the stored value, redrawn per trigger, one master fader | RAND: the same, one knob, per-parameter ranges fixed in a table |
| MORPH from slot A to slot B | COLOR leans every slot towards a partner slot |
| RANDOMIZE templates (BD, SD, tom, FM perc, glass, high tone …); FULL SET fills a bank with one template per slot | The generator that made banks 2–8 works per family with a fence (section 5) |
| Envelope retriggers, up to 12 | Bursts of up to 3 extra strikes, stored per slot (the clap) |

Two things we do differently on purpose. Zaps has no hi-hat template at all;
ZAP needs hats, so HAT is a family. And the review in Sound on Sound names the
module's weak spot: choosing slots by CV is fiddly, and a mono voice that
switches slots all the time makes the panel hard to use. In ZAP the choice
falls out of the beat, and every knob acts on all twelve sounds at once.

## 3. Decisions taken with Bastian, 2026-12-22

1. **The sound choice is a mix.** The beat proposes the family, the phrase may
   swap it. RANGE sets how often. The kick is on the one, always. DENS turned
   down leaves practically only the kick.
2. **Clicks with a foundation.** Micro-percussion plus a real low kick and a
   short dry snare. Hats are ticks. Noise stays short.
3. **Eight chosen banks.** Bank 1 is tuned by hand. Banks 2–8 were drawn around
   it at random; after the first session Bastian found them too alike, and since
   then each is written as a kit with one idea of its own (section 5).
4. **Monophonic, every hit cuts the one before it.** The kick included. A
   second voice is an option that is decided after the board measurement
   (section 9).
5. **More effects, in the direction of Qu-Bit Data Bender and Hologram
   Microcosm, in front of the echo, plus a hard squash compressor** — as ideas
   to be checked. Section 7 is the result of that check and still needs his
   ear and his yes.

## 4. Which sound plays: the slot law

A slot is `family * 3 + variant`. The families are KICK, SNARE, HAT, BLIP.

**The beat proposes the family** by the step's place in groups of eight:

| step mod 8 | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 |
|---|---|---|---|---|---|---|---|---|
| family | KICK | BLIP | HAT | BLIP | SNARE | BLIP | HAT | BLIP |

**The phrase may swap it.** `v` is the PITCH lane's held phrase value times
RANGE, −1..1. Inside ±0.25 the beat's family stands. Above it the hit gets
lighter, below it heavier:

| proposed | v > 0.25 | v < −0.25 |
|---|---|---|
| KICK (not on step 0) | HAT | SNARE |
| SNARE | BLIP | KICK |
| HAT | BLIP | KICK |
| BLIP | HAT | SNARE |

Step 0 never swaps. The variant is `min(2, |v| * 6)`.

Measured over 100 phrases, STEP 16, DENS 0.7:

| RANGE | KICK | SNARE | HAT | BLIP | different slots per phrase |
|---|---|---|---|---|---|
| 0 | 18.2 % | 11.3 % | 20.5 % | 50.0 % | – |
| 0.5 | 18.8 % | 12.9 % | 22.2 % | 46.1 % | 4.91 |
| 1 | 21.5 % | 20.5 % | 23.5 % | 34.5 % | 5.57 |

Kick on the one: 100 % of phrases that play step 0. At DENS 0.10 and RANGE 0.5
the kick is 97 % of all hits.

**`v` must be read before SMOOTH.** Read from the lane's output, 44–45 % of the
hits pick the wrong slot at SMOOTH 0.3, 0.6 and 0.97, because at the fire the
slew has not arrived yet. The lane needs a new read-only accessor for the
unsmoothed, ranged target.

A manual trigger replays the current slot at full strength. FLOW uses the same
law on its own eight-slot phrase.

## 5. The sounds

**The voice.** Two sines (the second modulates the phase and the amplitude of
the first), a soft square, high-passed noise, a click, a pitch envelope, an
attack-hold-decay envelope with an adjustable curve, a burst, a one-pole
high-pass. `strike()` latches everything and may use libm; `process()` is
arithmetic only.

**Cutting without a click.** At a strike the old output is captured and decays
under the new hit with a 1.2 ms time constant. No latency, no second voice.

**The kit.** Bank 1:

| | variant 0 | variant 1 | variant 2 |
|---|---|---|---|
| KICK | sub | click | low zap |
| SNARE | snap | clap (burst) | rim |
| HAT | tick | open, short | metal |
| BLIP | blip | high zap | FM glass |

**The fence.** Each family has limits for tuning, noise, high-pass, sweep and
FM. The generator, RAND and the morph are clamped to them, so a mutated kick is
still a kick. The knobs come after the fence: the player may leave the
category, the machine may not.

**Eight kits, eight ideas.** Written 2026-12-22 after Bastian's first session:
the banks were fun but *"scheinen mir recht ähnlich"*. They were. Each had been
drawn as small random steps around bank 1, every slot on its own, and random
steps have no common direction. Now all twelve slots of a bank follow one idea:

| bank | name | idea |
|---|---|---|
| 1 | reference | the hand-tuned kit, unchanged |
| 2 | dust | clicks and specks; snares, hats and blips stay under 30 ms |
| 3 | rubber | round toms, brushes, drops, marimba; no edge |
| 4 | chip | square waves, straight decays, hard gates |
| 5 | bell | struck metal and glass, long tails |
| 6 | laser | everything is a pitch envelope, up or down |
| 7 | ratchet | every hit is two to four hits, ring-modulated |
| 8 | wreck | deep FM, clipped, torn off |

Measured as a mean difference in dB over ten bands and eight time slices
(`host/zapkit/zap_distance.h`): the closest pair of banks went from 4.9 to
8.6 dB and the mean from 6.6 to 12.3 dB, where two different sounds of one kit
are about 16 dB apart. Much of the character sits in length, hold, shape and
burst on purpose: on the factory patch deck A has CLANG and SWEEP at 0, and
there the mean went from 3.3 to 10.7 dB. The fence is wider for it.

**The banks are data.** The kits stand in `host/zapkit/zap_gen.h`. `zapkit`, a
desktop tool, matches every slot's loudness to the same slot of bank 1, refuses
a sound outside its family's fence and a kick that does not have most of its
energy under 1 kHz, renders the banks for listening and writes
`engine/zap/zap_banks.cpp`: 8 × 12 × 76 B = 7296 B. The tool never reaches
the firmware. On the board the table ships in QSPI and is copied to D2 SRAM at
boot, like the wavetable bank: a strike reads its sound in the audio interrupt,
and saving the panel state takes the QSPI out of memory-mapped mode while the
audio runs. (Corrected 2026-12-22; the first version read it from QSPI.)

**RAND** redraws every parameter per hit around the stored value. It keeps no
state: at RAND 0 the stored sound comes back to the bit.

## 6. Controls

| Panel | on a ZAP deck | what it does |
|---|---|---|
| TIMB (MOD2) | CLANG | cross-modulation: left clean, centre as stored, right metal |
| FILT (MOD1) | FILT | DJ filter over the whole deck: left closes, right thins out |
| ATK | ATK | up to 40 ms of attack |
| DEC (MOD3) | DEC | length, ±2.5 octaves around the stored one |
| RES | SWEEP | depth of the pitch envelope, 0 to double |
| SUB | NOISE | 0 none, centre as stored, right the family's maximum |
| DTUN | BANK | eight equal zones with hysteresis |
| DPTH | RAND | mutation per hit |
| COLOR | COLOR | every slot leans towards a partner slot |
| LINK | **GLTCH** | section 7 |
| LVL (MOD4) | **SQSH** | level over the lower three fifths, squash above them (section 7) |
| TUNE | TUNE | tunes the drums, ±1 octave; BLIP follows the note instead |
| VARY, RANGE, DENS, SONG, STEPS, RATE | unchanged | rhythm and phrase |

**Pitch.** BLIP plays the phrase's quantized note, so it is in key and follows
PULL. KICK, SNARE and HAT have their own tuning. A ZAP deck offers PULL no
harmony: its notes are mostly not heard as notes.

**FLOW.** A kick or a blip holds until the next step, with its noise off. A
snare or a hat stays a hit. Continuous noise is what ended AIR. CHOKE releases.

**Accent.** Weak steps lose up to 70 % of level and half their length.

**First flip.** Knobs keep their position when ENG turns. On the factory patch
deck A lands on bank 1, deck B on bank 4; GLTCH is 0 on both (LINK boots at 0);
SQSH is up on both, because LVL boots in its upper zone.

## 7. GLTCH and SQSH

Order inside the engine: voice → GLTCH → SQSH → FILT → level. After it the
deck's own chain runs as before: GRIT → FLUX → COMP → reverb send.

### Why inside ZAP and not in every deck's FX chain

The hardest patches on Rev A already fill a block: the worst measured frame is
944 258 of 960 000 cycles, and about 600 k of a mean block is work that does
not depend on the engine (`docs/hardware/cpu-hunt-measured.md` §4, §6). A new
stage in `PartFx` would cost on exactly those patches. Inside ZAP it only costs
on a deck whose engine is cheap.

### GLTCH: one knob, a circuit-bent buffer

Taken from Data Bender: repeats as subdivisions of a clocked buffer, and a
macro knob on which every kind of failure is **added** to the ones below it.
Taken from Microcosm: hits trigger the glitch (Blocks), and the glitch replaces
the dry signal (Interrupt).

**Reworked for rhythm on 2026-12-23.** Bastian liked the fast rolls and asked for
more: *"dieses schnellen rolls sind schonmal ganz gut aber vielleicht können wir
rythmisch noch etwas kreativer werden so wie beim microcosm"*. The first version
played one slice at one spacing until it was over. Now it plays **figures**.

The voice runs into a ring of 262 144 samples, and the stage remembers where the
last eight hits began. On a hit it may take over, with a chance of up to 70 % at
full knob, and play a figure: up to 16 cells in a row. A cell is an earlier hit
played back from its first sample (pitched, reversed, gated, looped, quieter) or
the live deck let through. Taken from Microcosm: Seq (the last material in a new
order), Arp, Strum (chains of recent onsets), Pattern (rhythmic taps against the
playing).

| from knob | figure | what is heard |
|---|---|---|
| 0 | Stutter | the hit repeats in halves, thirds, quarters, later sixths and eighths of a step |
| 0.08 | Cross | the hit answers itself in 3-3-2, 5-3, three over four or five over eight; the deck plays on in between |
| 0.18 | Bounce | repeats that close up like a dropped ball, one time in three open out |
| 0.28 | Seq | the last four hits in a new order, said twice: A B C D A B C E |
| 0.40 | Arp | the hit as a run of fifths and octaves |
| 0.50 | Reverse | the slice backwards |
| 0.60 | Strum | the last three to six hits as one quick cascade |
| 0.70 | Stop | a tape stop |
| 0.80 | Gate | the repeats with holes |
| 0.90 | Buzz | repeats at audio rate |

Skip and Octave of the first version are gone as kinds of their own: Seq and Arp
do what they did, in rhythm.

**A figure comes back.** Which step takes over and with what is drawn per place in
the pattern, and the dice for the whole pattern are only thrown again on 30 % of
the passes. So a fill is a part of the groove for a few bars. What it plays back
is always the hits of now, so RAND and COLOR stay audible in it.

Eight cells make a figure, each a half or a whole step (from knob 0.35), so it
lasts four or eight steps. At slow rates the step halves until it is 8192 samples
or less. Step 0 always hands the dry deck back, so the one stays the one and the
loop always finds its way home. Every seam is declicked with the voice's own
trick. Knob at 0: a wire.

### SQSH: levels hard, then clips

A peak detector (0.4 ms attack, 150 to 30 ms release), ratio infinity to one,
into a soft clip. It sits before the echo, so the echo rings out cleanly
instead of pumping. It takes over LVL's upper zone, where the other engines
have their glue compressor; that compressor is off on a ZAP deck.

Made stronger on 2026-12-22 after Bastian's first session (*"das squashing
müsste noch etwas kräftiger"*): threshold 24 → 36 dB, drive into the clip
1.5 → 3, fastest release 50 → 30 ms, output gain 1.6 → 1.3 to hand back most of
the loudness. Measured on one loop of bank 1: the crest factor falls from
16.8 dB to 6.4 dB at full knob (10.1 before) and to 7.8 dB at the factory
position of deck A (10.9 before). Two hits 20 dB apart come out 1.4 dB apart (4.6
before). At the top of LVL the banks reach 0.146–0.185 against SYNTH's 0.172
(95th percentile of 10 ms windows; bank 2 is too short for that measure).

### What it costs in controls

Nothing is added to the panel. LINK's normal job (thinning the echo by the
rhythm) is lost on a ZAP deck only. GRIT stays, with its crush side as Data
Bender's "Decimate" and the DJ filter as its "DJ Filter".

### Checked and left out

- **Freeze / hold.** Needs a button; no free one.
- **Granular washes (Microcosm's Haze, Tunnel).** The sampler deck does this
  already, and one grain costs about 17.9 k cycles per block.
- **Dropout and vinyl noise.** Gate covers the first; the second is continuous
  noise.
- **Both stages for all engines.** See above. It can be asked again if a later
  round frees the cycles.

## 8. Integration

- `ENGINE_ZAP = 7`, appended. ENG slot 4: Synth, Wave, Body, Feed, **Zap**,
  BBD, Sampler. BBD and Sampler move up by one; saved patches may break.
- New files in `engine/zap/`: `zap_config.h`, `zap_law.h`, `zap_kit.h`,
  `zap_banks.cpp`, `zap_voice.h`, `zap_glitch.h`, `zap_squash.h`,
  `zap_engine.h`, `zap_engine.cpp`. New tool `host/zapkit/`.
- New accessors: `ModLane::ranged_target()`,
  `SuperModulator::pitch_phrase_value()`.
- `Part::_fire_trigger()` pushes step, phrase value and step length before
  every strike.
- `FxMem` gains `zap[PART_COUNT]` and `zap_cells`: 1 MB per deck, SDRAM. A
  host that forgets it gets ZAP without GLTCH, not a crash. The ring is never
  cleared (an engine switch runs in the audio callback); the stage remembers
  how much of it it wrote itself.
- `Instrument::set_zap_glitch`, `set_zap_squash`. The control law sends LINK
  and LVL's upper zone there on a ZAP deck and zero to `set_link` and
  `set_comp`.
- ZAP is a note deck (`set_flow_melody` stays on), but publishes no chord.

## 9. Cost

**Nothing here has been measured on the board.** What is known:

- Static instruction count, ARM GCC 10.2, −O3, Cortex-M7: `ZapVoice::process`
  275, `ZapGlitch::process` 138, `ZapSquash::process` 82, and
  `ZapEngine::process` as a whole 601. For comparison, **one** SYNTH voice is
  517, and a SYNTH deck runs four.
- So the estimate is that ZAP with both stages costs about as much as one SYNTH
  voice, roughly a quarter of a SYNTH deck's voices.
- The desktop says something else: 49.9 ns per sample against 45.5 for four
  SYNTH voices. The desktop does not rank the board (cpu-hunt §4), and the
  July claim that ZAP is "structurally the cheapest engine" is not proven by
  either number.
- Code size at −O3 with the strike path built for size: 7640 B. The ring adds
  2 MB of SDRAM.

**The gate:** no ZAP workload above 945 000 cycles per block, and the engine
section no higher than SYNTH's in the same image.

**The second voice.** If the board leaves room, the kick gets a voice of its
own: it rings under hats and blips and is cut only by the next kick. The sub
kick is 276 ms long and a sixteenth at 120 BPM is 125 ms, so today it is often
cut in half. By instruction count it adds about 275 of 601, somewhat under
half. It is built only if the measurement allows it **and** Bastian prefers it
in a comparison; the hard cut is also a style.

## 10. What changed against the July spec

1. **Slot by scale degree is gone.** Measured with that law: 46.5–70 % of the
   phrases had no kick at all, and at RANGE 0 the remaining slot was a hat or
   an open hat, never the kick. The cause is the centred RANGE law of
   2026-10-26, which came later.
2. **"MELODY down = kick" is now "DENS down = kick".**
3. **DETUNE** was four bank zones plus scatter; it is eight fixed banks.
4. **RES** was the envelope's shape; it is SWEEP. The shape is stored per slot.
5. **FILT** was a tone filter; it is the DJ filter from AIR (tag
   `attic/air-2026-12-10`), which Bastian asked for there.
6. **DECAY** follows no tempo.
7. **MOTION's mutation** sits on DPTH as RAND.
8. **`ENGINE_ZAP = 5`** is taken by the BBD; it is 7.
9. **FLOW** no longer holds snares and hats.
10. GLTCH and SQSH are new.

## 11. By ear

Every value in `zap_config.h` marked "BY EAR, first try", the kit table, the
mutation ranges, the fence and the glitch zones are Bastian's to confirm. Up to
now he has heard one sketch of the kit and the banks and called it not bad. He
has the first GLTCH and SQSH sketch, but has not answered on it, and it still
had a click at the seam that is fixed since.

Open questions for the listening sessions:

1. GLTCH on LINK and SQSH on LVL's upper zone: right places?
2. Does GLTCH stay fun for ten minutes, or does it need a slower dice?
3. ~~Hard cut, or a second voice for the kick?~~ Hard cut (2026-12-22).
4. How strong should RAND be at the factory setting (DPTH 0.5)?

**The lesson from AIR:** thirty-second renders do not answer "can I stand this
for ten minutes". The plan therefore puts a playable Rack build before the
expensive half of the work, as a stop gate.

## 12. Measurements

Probes on 2026-12-22 against `81b835a3`, real `Instrument`, 48 kHz.

- **Old law, scale degree = slot**, STEP 8, DENS 1, RANGE 0.5, 200 phrases per
  scale: kick share 10.2–20.9 %, phrases without any kick 46.5–70.0 %.
- **Kit:** energy under 200 Hz: sub kick 87.8 %, click kick 49.5 %, low zap
  24.8 %. Energy over 3 kHz: tick 70.9 %, open hat 98.8 %, metal 94.9 %.
  Lengths to −40 dB: 17 to 276 ms.
- **200 generated banks:** hats keep at least 50 % of their energy over 3 kHz;
  kick centroid 49–586 Hz, median 154 Hz.
- **Cut:** cutting a held kick at its crest leaves a largest sample step of
  0.0138, against 0.0090 inside the held kick itself.
- **Bounds:** 2000 random sounds at the fence: peak 2.47 before the deck gain
  of 0.30, always finite.
- **Deck level**, STEP 16, DENS 0.7, loudest 10 ms windows (95th percentile):
  ZAP 0.0876, SYNTH 0.0856. At the top of LVL: ZAP with SQSH 0.1592, SYNTH with
  its compressor 0.1757.
- **GLTCH at full knob** through the instrument: 61.7 % of the time taken at
  RATE 1.0, 26.0 % at RATE 0.5, 5.6 % at RATE 0.25. At slow rates it is rare.
- **Gates:** 32 engine cases and two control-law cases, all green in the scratch
  copy, each proven red once by a sabotage. The repo's own build has not seen
  them.

## Sources

- [Zaps manual v1.1 (PDF)](https://winter-modular.com/wp-content/uploads/2023/03/Zaps-Manual.pdf),
  [product page](https://winter-modular.com/product/zaps/)
- [Sound on Sound: Winter Plankton Zaps](https://www.soundonsound.com/reviews/winter-plankton-zaps)
- [Qu-Bit Data Bender manual v1.4.4 (PDF)](https://static1.squarespace.com/static/56feccc7a3360c08ffa34ed4/t/62f677fc1cfea9726dd6fe4a/1660319741626/Data_Bender_v1.4.4.pdf)
- [Hologram Microcosm manual (PDF)](https://cdn.shopify.com/s/files/1/0920/2928/8752/files/MC_manual_WEB.pdf)
- AIR's withdrawal: [`docs/attic/2026-12-10-air-withdrawn.md`](../../attic/2026-12-10-air-withdrawn.md)
