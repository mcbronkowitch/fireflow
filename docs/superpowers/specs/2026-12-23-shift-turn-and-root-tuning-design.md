# SHIFT + turn clears a knob's modulation; SHIFT + TUNE tunes to the root

**Status: built 2026-12-23**, merged to `main` the same day. Checked by tests and
by compiling every firmware image; the play image (`d7c1b45`) runs on Rev A. The
gestures themselves are not yet tried on the board, and nothing is heard yet.

Bastian, 2026-12-23: *"ich \[brauche\] eine Möglichkeit \[...\] dass der Grundton
bei den Synth ausgegeben wird beim aufdrehen von Tone ohne Raster ist es sonst
fast unmöglich korrekt zu stimmen"*. And: *"Shift plus drehen eines Parameters
löscht eigentlich die mod kannst du das vorab checken ?"* It did not; it does now.

## 1. The problem

TUNE has no detents, and a turn is only heard through a running melody. A note
deck's melody moves around semitone 18 + TUNE + song offset, and the quantizer
puts it on the scale. Measured on the desktop engine:

- the melody's centre is a root on 3 to 6 % of TUNE's travel per octave;
- with TUNE at noon the centre is the fourth of the key, not the root;
- ROOT's note names were wrong: the knob on C sounded an A.

## 2. ROOT's names are the notes that sound

The engine counts a root in semitones above 110 Hz, which is an A. The knob's C
went in as 0. `control/root_law.hpp` now does the conversion in one place, for
every host. The factory patch has ROOT on A and sounds as before.

A patch saved earlier plays three semitones higher until its ROOT is set again.
There is no migration (dev alpha).

**Changed 2026-12-29:** the knob now runs from E at the left stop to D# at the
right (Bastian plays with a guitarist). The octave drop between D# and E
(section 4) sits at the ends of the travel now, so the register rises all the way.

## 3. The tuning aid

While it is on, a SYNTH, WAVE, BODY or FEED deck sounds one held note: the root
nearest to the melody's centre.

- With a freshly latched song offset the centre is a root exactly when TUNE is
  12j - 18 semitones, whatever the key (`engine/pitch/root_tune.h`). An A key has
  five such positions inside the pitch span, every other key four.
- A new note starts and what still rings goes, through the engine's own fade.
- The lanes rest at their knobs, COLOR's chord is one note, CHOKE and PULL are
  overruled. DRIFT still detunes the deck (at most 12.5 cents on A, 22.5 on B);
  the melody would
  be detuned the same way.
- The sequencer runs on silently. When the aid ends, the melody is where it would
  have been, around the new centre.
- SAMPLER, BBD and ZAP have no root to hold; the aid does nothing there.

API: `Instrument::set_tuning(part, on)`, `can_tune(part)`,
`root_tune_at(part, position)`.

## 4. On the hardware

| gesture | effect |
|---|---|
| SHIFT + turn a knob | that knob's modulation depth goes to its rest position. The knob's value does not move. The MOD lamp blinks once. |
| SHIFT + turn TUNE | the same, and TUNE goes to one of the four or five roots, spread evenly over the travel. The deck holds that root until SHIFT is let go. |
| SHIFT + turn ROOT | ROOT follows its pot, and the deck sounds each new root until SHIFT is let go. |

- The rest position is the one SHIFT + MOD uses: 0, and the init value for TIMB,
  DPTH and FILT.
- It takes a real turn (`kPotTouch`), so a trembling pot clears nothing.
- After SHIFT the value stands until the pot is turned again without SHIFT. Then
  the parameter jumps to the pot, as after any change of layer.
- It works with MOD latched or not. A knob without a depth does nothing, except
  ROOT.
- With SHIFT + ROOT the running song moves along with the root at once. A plain
  turn of ROOT moves only the scale grid; the song's offset waits for the next
  rebuild. The register follows that offset (-5 to +6 semitones), so the held
  note drops an octave between D# and E.
  Measured: the right root at all twelve positions, steady, the same turning up
  and down, at TUNE 0.4, 0.45, 0.5, 0.55 and 0.6667.
- On a SAMPLER, BBD or ZAP deck SHIFT + ROOT turns ROOT without holding a note.

## 5. In Rack

Rack has no working SHIFT key. A right-click on a knob with a modulation depth
has **Clear modulation**. On TUNE of a SYNTH, WAVE, BODY or FEED deck it also has
the roots by name, for example C2 to C5: a pick sets TUNE, clears its modulation
and sounds the root for two seconds. **Hold the root** keeps it sounding until it
is unticked; it is not saved with the patch. ROOT on the same decks has the twelve
notes to pick from, and **Hold the root** as well.

## 6. Room on the chip

The aid's code runs only while tuning, so it is out of line and compiled for
size. The panel's own logic (`controls`, `panel_step`, `keys`, `remote_cmd`) is
now compiled for size too. What that costs per block is not measured on its own.
The whole callback stays under the budget of 960 000 cycles: `cb_max` 767 942 in
the first 45 s after boot on Rev A, no key pressed.

SRAM_EXEC left, in bytes: play image 32 368, `reva_sd_duplex` 448,
`reva_sd_buffer` 36. The next feature in the scan path has to make room first.
