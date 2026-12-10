# AIR, withdrawn

**Withdrawn 2026-12-10, on a listening decision — a failed engine, not a
parked one.** Not a technical failure: the engine was built, its gates were
green, every firmware image linked. Bastian played it in Rack for a day and
said it is not playable. That is a sufficient reason and the only one that
mattered.

AIR was the second of the three ambient directions queued on 2026-08-17
(SWARM, FEED, AIR). SWARM was withdrawn by ear on 2026-08-18
([`2026-08-18-swarm-withdrawn.md`](2026-08-18-swarm-withdrawn.md)); FEED
shipped. AIR was specced and planned on 2026-12-09, built the same day on
the branch `feat/air-engine`, changed once after a first listening on
2026-12-10, and withdrawn that afternoon. It was never merged into `main`,
never pushed, never released and never flashed, so nothing was wound back:
`main` only ever carried the spec, the plan and a roadmap section, and those
are what this commit moves and rewrites.

## What it was

A melodic noise engine, "tuned breath and vowel": `air_cfg::kCombs = 8`
feedback comb filters per deck, tuned to the chord tones, each driven by its
own white noise, followed by a four-band formant stage. One knob ran from
wind to tone (FOCUS, the ring time and the loop's cutoff), one mixed the
vowel in (VOCAL), HISS added untuned noise, GUST moved the breath. It ran as
`ENGINE_AIR = 7`, appended to the enum, and took ENG slot 4 on the panel,
which pushed BBD and Sampler up by one. Its delay lines were host memory,
32 KB per deck.

## Why it failed

Three statements, in order, are the whole case.

1. **First listening, 2026-12-10:** the sound is too harsh overall, and the
   plain filter one needs to tame noise is missing. (The same message
   reported a STEP deck that never played a new note; that was a real bug
   and was fixed, see below.) FILT became a DJ filter on the whole deck and
   the vowel moved onto FOCUS — spec §15.
2. **Second listening, the same day, with the filter:** "leider nicht
   spielbar, das noise nervt nach kürzester Zeit auch mit Filter" — not
   playable, the noise gets on one's nerves within moments, filter or not.
3. **A rescue audition**, six renders, changed what excites the combs
   instead of what follows them. His answer: this sounds like the Karplus
   voice, and the instrument already has that (BODY's string half is
   `engine/body/ks_string`).

Read together — and this reading is Claude's, not something Bastian said in
these words — the topology has no usable middle. A feedback comb driven by
continuous white noise passes that noise to the output between its teeth;
the comb only raises the chord tones above it. Measured on the engine as it
stood (FOCUS 0.7, VOCAL 0.5, HISS 0, a Dm7 chord in FLOW): spectral flatness
0.73, and 24.9 % of the power above 3 kHz. A filter behind the combs lowers
tone and noise together, which is why the DJ filter did not help. Taking
the noise out in front of the combs does help the numbers, and what is left
is a delay line with feedback and a soft exciter, which is a string.

### The rescue audition

A scratch copy of `air_bank.h` with a switchable exciter, compiled against
the branch's `AirEngine`; it was never committed. Three chords in FLOW, 12 s
each, every file normalised to the same RMS, no reverb.

| Render | Exciter | Flatness | Power above 3 kHz |
|---|---|---|---|
| as built | white noise per comb | 0.732 | 24.93 % |
| dark breath | the noise through two one-poles at 450 Hz | 0.034 | 0.01 % |
| dark breath, brighter | the same at 1500 Hz | 0.115 | 0.30 % |
| dust | about 5 random impulses a second per comb, FOCUS 0.92 | 0.234 | 0.97 % |
| swells | dark breath, and a slow random tide per comb (0.12 Hz) | 0.034 | 0.01 % |
| dust and swells | both | 0.248 | 1.28 % |

Bastian's verdict covered all five variants at once; none was singled out.

## What the two auditions cost, worth knowing next time

Twice in two days a choice made from short renders did not survive playing
the instrument: the comb topology itself (chosen on 2026-12-09 from ten
renders, against a resonator bank) and "FILT is colour" (chosen the same day
from five A/B pairs, withdrawn the next morning). A thirty-second render
answers "which of these two do I prefer"; it does not answer "can I stand
this for ten minutes", and for a noise engine the second question was the
one that decided. The resonator-bank alternative was never built, so nothing
here says whether it would have fared better.

## What was measured, and outlives the engine

The full record is section 11 of `docs/engine-map.md` **in the tag** (it was
never on `main`), plus spec §14 and §15, kept here. The parts that are not
about AIR:

- **A fold of FLOOR into DEC's top quarter turns a STEP deck into a drone.**
  On the factory patch's deck B (ATK 1, DEC 1, STEP 8) the envelope read
  1.0000 for 180 s: the floor was held in STEP, a hit "rises from the current
  level", so no hit could do anything, and Bastian heard it as "sometimes no
  note for a long time, the ATK lamp always on". On AIR the floor became
  FLOW-only. **FEED has the same fold and holds it in STEP.** Nobody has
  reported on FEED and no probe was run on it; whether FEED drones the same
  way at DEC 1 in STEP is open.
- **The denormal question from the SWARM rounds is answered for combs on the
  desktop:** a sleep gate (envelope idle and comb sum under 1e-6) leaves 0
  subnormal samples over 60 s without clearing the lines.
- **Spectral flatness through a formant stage reads the vowel and the
  dry/vowel mix**, not "noise to tone". A gate on it has to tap the signal in
  front of the formants.
- **A level trim over a vowel and a brightness knob is not separable**: "i"
  was 1.6 dB under "a" at FOCUS 0.5 and 1.8 dB over it at FOCUS 1, where the
  spectrum is lines and a formant either sits on one or does not.
- **A per-tick setter that takes a square root per comb** was 4000 `sqrtf` a
  second on a deck where nothing moved, until it was guarded on "did the
  value change". The same shape as the control-code cost found on the Daisy.
- **The firmware was nearly full with AIR in it.** `process` 2252 B and
  `_control_tick` 4502 B in ITCM; all 32 images linked, but the two tightest
  had 624 B of `SRAM_EXEC` (`reva_play_takes_stress`) and 640 B of ITCM
  (`reva_remote_measure_dispatch`) left. The next engine starts from that
  picture, less AIR's share.

## What was never established

- **K and the lines' home on Rev A** (plan Task 9) and **the click line**
  (Task 10). No AIR firmware was ever flashed; the CPU cost on the board is
  unmeasured, and `kCombsDecided` stood false, with the tripwire test
  `air_k_decided_guard` red on purpose to keep the branch from merging.
- **Every by-ear constant.** All of them were first tries; the only things
  heard on the engine were the three reports above.
- **The DJ filter and the vowel on FOCUS** were heard exactly once, inside
  the verdict "not playable".

## One thing salvaged

`test(part): the BODY VOICE row case can go red now` was written on a side
branch off `feat/air-engine` during the build. It is not about AIR, applies
to `main` unchanged, and is carried over as its own commit next to this one.

## What is in the attic, and what is only in the tag

Kept here as documents, in their final state from the branch:
[the spec](2026-12-09-air-tuned-breath-design.md) (with §14, what the build
changed, and §15, what the first listening changed) and
[the plan](2026-12-09-air-tuned-breath.md) (with its execution record). Both
were moved, so their relative links to the rest of `docs/` and to each other
no longer resolve; paths in them are as written at the time.

Only in the tag: `engine/air/` (1059 lines), `tests/test_air_bank.cpp` and
`tests/test_air_engine.cpp` (2002 lines), the seventh ENG slot in both VCV
panels, the shell and the bench workloads, `tools/remap_engine_slots.py`,
the render scenario `air_breath.json`, and the AIR sections of
`docs/engine-map.md`, `docs/gotchas.md` and `docs/by-ear-decisions.md`.

## How to recover

**Tag:** `attic/air-2026-12-10`, at `c496f75e` — the tip of `feat/air-engine`,
15 commits over `main` as it stood.

```bash
git show attic/air-2026-12-10:engine/air/                 # lists the tree
git show attic/air-2026-12-10:engine/air/air_engine.cpp
git log --oneline 382f7f2b..attic/air-2026-12-10          # everything withdrawn
git show attic/air-2026-12-10:docs/engine-map.md          # section 11 is AIR
```

To bring the whole thing back: `git checkout -b air-revival
attic/air-2026-12-10`. Before doing that, read "Why it failed": a revival
needs a different exciter *and* a reason it is not BODY.
