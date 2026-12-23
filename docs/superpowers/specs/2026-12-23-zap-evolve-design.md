# ZAP evolves — rhythms that develop on demand, and five more effects

**Status: built 2026-12-23**, merged to `main` the same day, with the control as proposed
and with Ghost, Rise and Ping. Half and Tone were not chosen. How it sounds is
still to be judged by ear.

Bastian, 2026-12-23, after hearing the reworked GLTCH: *"Das mit dem glitch ist
cool kannst du einen Plan machen um noch weitere Effekte hinzuzufügen? Inkl
Konzept wie man das steuern könnte?"* and *"Es geht darum das sich die Rhythmen
auf Wunsch möglichst generativ weiter entwickeln"*.

So the goal is the second sentence: **the rhythm develops by itself when the
player asks for it, and stops when the player says so.** Effects are one of the
things that can develop.

## 1. What happens today

VARY is the knob that should do this. On a ZAP deck it changes which sound plays
on a step, but hardly ever **when** something plays. Measured: 16 steps, DENS
0.65, SONG off, 40 Part-style seeds, 65 passes each.

| VARY | steps whose rest/hit changed, per pass | sounds changed, per pass | different rest/hit patterns in 65 passes |
|---|---|---|---|
| −1.0 | 14.7 % | 36.6 % | 31.5 |
| −0.6 | 1.6 % | 10.7 % | 8.0 |
| −0.3 | 0.0 % | 2.2 % | 1.2 |
| 0 | 0 % | 0 % | 1 |
| +0.3 | 0.0 % | 2.3 % | 1.0 |
| +0.6 | 0.1 % | 10.0 % | 1.3 |
| +1.0 | 0.4 % | 27.5 % | 2.5 |

The cause on the right side: `sf_pattern_mutate_grow()` swaps two neighbouring
ranks, and that is only heard when the pair straddles the DENS line. For a melody
this is fine, for a drum pattern the rhythm stands still. The left side does move
the rhythm, but by throwing it again, not by developing it. Neither side ever
finds its way back.

## 2. The idea

A pattern is a row of **genes**, one per step: does it hit, which sound, how many
strikes (a roll). At the end of a pass a few genes change, one at a time. So the
next bar is always the last bar with one thing different, and the ear can follow.

| mutation | share | what is heard |
|---|---|---|
| move | 45 % | a hit moves to a neighbouring rest |
| sound | 30 % | a step changes its sound, as VARY does today |
| roll | 25 % | a step becomes 2, 3 or 4 strikes, or stops being one |

Rules that keep it a groove:

- Step 0 never changes: the kick stays on the one.
- Hits on 4, 8 and 12 are three times as sticky as the others.
- A move never changes the number of hits. **DENS stays the density knob.**
- At most three steps roll at the same time.

A roll strikes the voice again instead of repeating the buffer, so with RAND up
every strike of it is a little different.

## 3. Control

No new knob. Everything sits on controls that are weak or idle on a ZAP deck.

| control | on a ZAP deck |
|---|---|
| **VARY, centre** | the rhythm stands still |
| **VARY, right** | **develops**: it walks on and does not come back. Further right: more changes per pass |
| **VARY, left** | **wanders**: it leaves for three passes and is exactly home again on the fourth. Further left: it goes further away |
| **REC** (does nothing on ZAP today) | **HOLD**: what plays now repeats, figures included, and becomes the new home. Again: development goes on from here |
| **SHIFT + REC** | **back** to the rhythm held last, at the next pass |
| **GLTCH** | as today: how often a figure takes over, and how wild |
| **MOD layer on VARY / GLTCH** | exists already: a slow lane on VARY gives stretches that develop and stretches that rest |

Playing it: turn VARY right, listen, press REC when something good comes by, let
it develop on, come back with SHIFT + REC. No menu and no effect selector; the
instrument proposes, the player keeps.

**Lamp.** REC is lit while held. Otherwise it flashes once for a pass in which
something changed.

**Rack.** The REC button appears on ZAP decks, printed HOLD. Rack has no SHIFT
key, so "Back to the held rhythm" is a menu entry, as "Clear MOD layer" is.

**What HOLD does not freeze:** RAND. The sounds keep breathing while the rhythm
stands.

### Measured on the prototype

Same setup as section 1. Changes per pass: `3 VARY² + 0.25 |VARY|`.

| VARY | rest/hit changed per pass | different from the start after 16 / 64 passes | different patterns in 65 | hits on 4, 8, 12 at the start / after 256 |
|---|---|---|---|---|
| −1.0 | 18.5 % | 0 / 0 % | 33.3 | 2.45 / 2.45 |
| −0.6 | 8.7 % | 0 / 0 % | 17.1 | 2.45 / 2.45 |
| −0.3 | 4.3 % | 0 / 0 % | 9.2 | 2.45 / 2.45 |
| +0.15 | 0.5 % | 9 / 25 % | 3.6 | 2.45 / 2.48 |
| +0.3 | 1.8 % | 22 / 39 % | 9.7 | 2.45 / 2.27 |
| +0.6 | 6.2 % | 37 / 40 % | 27.6 | 2.45 / 2.38 |
| +1.0 | 13.9 % | 42 / 44 % | 46.5 | 2.45 / 2.20 |

It stays 10 hits at every setting, and after 256 passes the beat still stands:
the development does not fall apart. The longest rest grows from 1.6 to about
2.2 steps.

**The factory patch sits at VARY +0.69 and +0.67.** A ZAP deck there develops
from the first bar, by about 1.6 changes per pass.

## 4. Five more effects

They join GLTCH as further figures. Each was rendered as an example.

| effect | what is heard | extra cost |
|---|---|---|
| **Rise** | repeats that climb or fall by an octave | none: a new row of cells |
| **Ghost** | quiet earlier hits in the gaps while the deck plays on | one addition per sample |
| **Half** | four steps at half speed, an octave down | none |
| **Tone** | the hit turns into a pitched rhythm, on the deck's note | none |
| **Ping** | figures jump left and right; today a ZAP deck is mono | a second output with its own declick |

Taken from Microcosm: Glide (Rise), Pattern (Ghost), the half speed of its
loops. Ping is a property of any figure, not a figure of its own.

Recommended: Ghost, Rise and Ping first. Ghost is the only one that adds to the
rhythm instead of replacing it, and Ping gives the most for the least. Tone is
the one most likely to leave the drum kit; it should be judged by ear.

The order on the knob keeps the rolls at the bottom. New thresholds, first try:
Ghost 0.12, Rise 0.35, Tone 0.55, Half 0.75.

## 5. How it is built

- `engine/zap/zap_evolve.h`, class `ZapEvolve`: mutates, remembers home, holds,
  goes back. One object per deck, in `Part`.
- `ModLane` gets a pointer to it, null by default. When set, the end of a pass
  calls it instead of `_evolve_outgoing_pattern()`, and `_mutate_slot()` rests.
  Only a ZAP deck sets it, so no other engine changes.
- A move swaps the **groove ranks** of a sounding and a resting step. GATE lamp,
  DENS, accents and the figures follow without further work.
- The object must not live in `ModLane` itself: there are ten lanes, and the
  tightest firmware image has 5 KB of AXI RAM left.
- Rolls: `Part` hands the count to `ZapEngine` with the step; the engine counts
  samples and strikes again. Such a strike is not remembered as a hit by GLTCH.
- NEW, a FORM or SONG change and a STEPS change build a new phrase. That phrase
  becomes home (`phrase_builds()` tells).
- SONG's pattern A and B each develop and each have a home.

Size: the prototype's mutation code is 756 B on the Cortex-M7 at `-Os`. Its state
is planned at under 0.5 KB per deck.

### Traps found on the way

- **SHIFT + REC deletes the sampler's take today, whatever engine the deck plays**
  (`shell/panel_scan.cpp`). On a ZAP deck it must not.
- **REC stays latched when ENG turns.** A held ZAP deck turned to SAMPLER would
  start recording at once. An engine change has to release the latch.
- **Room in the firmware.** `reva_play_takes_stress` has 80 B of SRAM_EXEC left
  and `reva_remote_measure_dispatch` 192 B of ITCM. The code cannot go to QSPI,
  because it runs inside the audio callback. Making room is a task of its own.

### Cost on the board

Measured 2026-12-23: 864 k in the worst block (`docs/hardware/zap-measured.md`
§8). Before it was built: the worst ZAP block is 848 k cycles against the
click line of 945 k; one strike costs 17–18 k in its block and rolls make more
such blocks, not heavier ones; a development step runs once per pass.

## 6. Left out

- **A selector for effects.** It would need a knob or a menu, and it works against
  "it develops by itself".
- **More hits when it develops.** That is DENS.
- **Developing the other engines too.** The cause in section 1 also holds for
  them. It can follow once it has proven itself on ZAP.
- **Saving the developed rhythm across power-off.** The deck starts from its
  phrase again.

## 7. Bastian decided (2026-12-23: yes to 1 and 2; Ghost, Rise and Ping)

1. VARY on a ZAP deck gets the new meaning (right develops, left wanders). The
   old one is gone there.
2. REC as HOLD, SHIFT + REC as back.
3. Which of the five effects.

Every number in sections 2 to 4 is a first try, to be set by ear.
