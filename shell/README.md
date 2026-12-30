# `shell/` — die erste Firmware, die die Engine enthält

Der Shell ist die kleinste Firmware, die `engine/` auf einem Daisy Patch
Submodule laufen lässt: Board hoch, den Speicher injizieren, den `FxMem`
verdrahten, `spky::Instrument::process()` im Audio-Callback. Er ist der
Beweis, dass der portable Engine-Kern die Werkbank verlässt — bis hierhin
lief `engine/**` ausschließlich unter den Desktop-Hosts, den CMake-Tests und
der Bench. Seit dem 8. August 2026 läuft er auf dem Zielboard und liefert
dort messbar Signal (siehe „Der Selbsttest" unten).

Was er ausdrücklich **nicht** ist: kein UI, keine Panel-Logik, kein
Preset-System, keine Bedienelemente. Er startet an einem festen
Betriebspunkt (`set_rate 0.4`, `set_density 0.6` auf Part A, 96 BPM) und
bleibt dort. Dass dieser Punkt tatsächlich klingt, ist nicht geraten,
sondern vorher auf dem Desktop gemessen: derselbe Betriebspunkt als
Szenario durch `build/render.exe` liefert über 5 s Peak −7,5 dBFS und RMS
−26,9 dBFS. Die Boot-Default-Engine ist `ENGINE_SYNTH`, es muss also keine
Klangquelle erst gewählt werden. Der erste Poti kommt in Task 6 des
Phase-0-Plans dazu, nicht hier.

**The line against the other firmware tree**, because the two get confused:
**`bench/`** is the measuring tool — the same linkage, but packed with workload
families, a report transport and measurement arenas, and with full DaisySP
including the LGPL modules, because it never ships. **`shell/`** is the start
of the firmware that will ship. The two share exactly one board-init file,
`src/hw/board.h`, on purpose: if each had its own board init, no comparison
between bench numbers and shell behaviour would mean anything. (The repo root
used to hold a third tree, the upstream Spotykach firmware; it was removed on
2026-09-29 — see [`docs/upstream-firmware.md`](../docs/upstream-firmware.md).)

## Bauen

**Once per clone:** fetch the submodules and build the two libraries, from the
repo root. (This used to be the root `Makefile`'s `make libs` target.)

```bash
git submodule update --init --recursive
PATH="/c/Program Files/DaisyToolchain/bin:/c/Program Files/Git/usr/bin:$PATH"
make -C lib/libDaisy -j8
make -C lib/DaisySP -j8
```

Eigene Toolchain, ARM GCC über `make`. **Niemals `source env.sh`** — das ist
die Clang-Umgebung für Engine, Tests und Render-Host, und die beiden dürfen
sich nicht mischen.

```bash
PATH="/c/Program Files/DaisyToolchain/bin:/c/Program Files/Git/usr/bin:$PATH"
cd shell && make -j8 images
```

**Never use libDaisy's `make program-dfu` or `all` for this firmware**: they
build and flash the flat, unguarded `shell.bin`. Use `images` and the two
`dfu-util` commands below.

`images` (nicht `all`) ist der richtige Zielname. libDaisys Standardziel
baut ein flaches `shell.bin` über SRAM (`0x24000000`) **und** QSPI
(`0x90100000`) hinweg — rund 17 MB, fast alles Füllbytes, an die falsche
Adresse gezielt. `images` zerlegt stattdessen dieselbe gelinkte ELF in die
zwei physischen Artefakte, genau wie `bench/qspi_tools.py` es für die Bench
tut:

| Artefakt | Inhalt | Ziel |
|---|---|---|
| `build/shell-sram.bin` | everything except the bank, the boot-only code and the ITCM code | DFU nach `0x90040000` |
| `build/shell-qspi.bin` | the bank, then the boot-only code, then the ITCM code's load image | `0x90100000`; flash whenever its md5 changed |

Since the CPU headroom round (spec `2026-10-18-cpu-headroom-design.md` §4.2)
the per-sample audio path runs from ITCM (`itcm_hot.ld`, `SHELL_ITCM=1`, the
default): `shell::itcm_load()` copies it out of `shell-qspi.bin` at the top of
`main()`. An SRAM image over another build's QSPI image therefore jumps into
stale ITCM code — always flash the pair. `itcm_placement.py` refuses a link in
which anything could run ITCM code before the copy. The wavetable bank is read
from a copy in D2 SRAM (`wt_bank_d2.cpp`), not from QSPI.

Belegung beim ersten grünen Build (2026-08-08, `-O2`):

| Region | belegt | verfügbar | |
|---|---|---|---|
| SRAM_EXEC (Code) | 183 416 B | 262 880 B | 69,8 % |
| SRAM (`.bss`, davon ~131 KB Reverb) | 199 940 B | 261 408 B | 76,5 % |
| SDRAM (Echo, BBD, Sampler) | 36 581 376 B | 64 MiB | 54,5 % |

Läuft eine Region über, **nicht** an Puffergrößen drehen: `build/shell.map`
lesen und den Posten benennen, der überläuft. Die Bench kennt dasselbe
Problem und hat es dokumentiert.

The ctest entry `shell_images_build_guard` (`check_images_build.py`) builds
ten images from scratch — default, the Rev A play image
(`SHELL_PANEL_SCAN=1 SHELL_KEYS_NC=1`, persisting), the same with
`SHELL_PERSIST=0` (the init-patch boot), the same with
`SHELL_PERSIST_STRESS=1` (the persistence probe image), the coupon play
image (`SHELL_PANEL_SCAN=1 SHELL_COUPON_PROBE=1`), the remote CPU hunt's
listener (`SHELL_REMOTE=1` on top of the play flags), its measurement image
(`SHELL_REMOTE_MEASURE=1`), the listener with both class-2 savings switched
back, the measurement image with both reverb tanks (`SHELL_REVERB_HALF=0`) and
a `SHELL_FAST_MATH=2` build that must be refused by the math guard — each into
its own emptied directory under `build/shell_images/`, with the env.sh variables scrubbed, and
prints each image's SRAM_EXEC use. It never touches `shell/build`, and it is
skipped (exit 77) without the DaisyToolchain or the built libraries. A new
image that gets flashed belongs in its `IMAGES` list. It also builds the play
image with `SHELL_BOOTCMD=0` and holds, on the linked symbols, that the play
image links the boot-only listener and the save path but no workload code, that
the `SHELL_BOOTCMD=0` play image and the default image link no listener, and
that two bad values of the switch are refused.

### Turning a CPU saving back

Two savings of the CPU hunt change the sound slightly (class 2) and are ON in
every shell image, because a blind A/B listen heard no difference. Each is a
`make` switch, so either can be turned back with one word added to the
command line you already build that image with (no `make clean` needed: the
Makefile deletes the stale objects itself). The Rev A play image, for one, is
`make -j8 images SHELL_PANEL_SCAN=1 SHELL_KEYS_NC=1`, so with the reverb
turned back it is
`make -j8 images SHELL_PANEL_SCAN=1 SHELL_KEYS_NC=1 SHELL_REVERB_HALF=0`;
the listener adds `SHELL_REMOTE=1` to both. A bare `make images SHELL_REVERB_HALF=0`
builds the default image, which is the wrong firmware on the board. Either
switch changes BOTH bins, so flash both, QSPI first (see Flashen below): an
SRAM image over the other build's QSPI image stays dark. Use `images`, not
`all`: only the `images` target runs `math_guards.py` after the link, and
`all` would build a fast-math engine without the check.

| Switch | Default | What it does | Turn it back |
|---|---|---|---|
| `SHELL_REVERB_HALF` | `1` | the reverb's tank runs at 24 kHz between two halfband filters (a cheaper reverb; a duller top above ~4 kHz, same decay, size and wobble) | `SHELL_REVERB_HALF=0` added to the image's flags -- the full-rate reverb code, as it was before. The engine is still compiled with `-ffast-math` then, so for the pre-hunt build (the build before the CPU hunt's class-2 savings) add `SHELL_FAST_MATH=0` too, and `SHELL_LEAN_SVF1=0 SHELL_LEAN_GRAIN_WIN=0 SHELL_LEAN_EXP2=0` for the second round's three lean savings (below) |
| `SHELL_FAST_MATH` | `1` | the engine (only `engine/`, not libDaisy or the shell) is compiled with `-ffast-math -fno-finite-math-only` | `SHELL_FAST_MATH=0` added to the image's flags |

`SHELL_FAST_MATH=2` (full `-ffast-math`) exists only to prove the guard check:
it folds the engine's `isfinite` tests away and the build refuses it
(`math_guards.py`, run on the linked ELF by every image build). In the
measurement image (`SHELL_REMOTE_MEASURE=1`) `SHELL_REVERB_HALF=1` means the
half-rate reverb always, and toggle bit 9 selects nothing; with
`SHELL_REVERB_HALF=0` that image holds both tanks and bit 9 switches between
them. The VCV module and the desktop render never had either saving -- they
build the engine as before.

The second round's class-2 savings are `SHELL_LEAN_<NAME>` switches. A new
one starts at **0** (off) until Bastian accepts it; the three below were
accepted on 2026-10-31 without a listen, because each differs from the old
code only by rounding. Two are **1** (on) in every shell image;
`SHELL_LEAN_SVF1` went back to **0** the same day, because on the board's
listener images it cost more cycles than it saved. Each is
switched with `SHELL_LEAN_<NAME>=0` or `=1` added to the image's flags; with every
lean switch at 0 the engine is compiled as it was. One stamp
(`build/shell_engine_lean.h`, `write_shell_engine_lean.py`) holds them all and
deletes the objects when one changes, so no `make clean` is needed here either.
The measurement image (`SHELL_REMOTE_MEASURE=1`) ignores them: it holds both
paths and its toggle bit picks, with the old path at bit 0.

| Switch | Default | What it does | Turn it back |
|---|---|---|---|
| `SHELL_LEAN_SVF1` | `0` | the SYNTH and WAVE voices' low-pass runs one pass per sample instead of two (the same response up to rounding, about −100 dB); toggle bit 19 in the measurement image. Off: on Rev A's listener images it cost about 15 k cycles a block on workloads 90, 226 and 314 and saved 7 k at most elsewhere | already off; `SHELL_LEAN_SVF1=1` turns it on |
| `SHELL_LEAN_GRAIN_WIN` | `1` | a sampler grain's Hann window multiplies by reciprocals latched at spawn and when a fade is armed instead of dividing on every sample (the window moves by at most 3e-7); toggle bit 22 in the measurement image | `SHELL_LEAN_GRAIN_WIN=0` |
| `SHELL_LEAN_EXP2` | `1` | the SYNTH and WAVE oscillators' detune ratio 2^(cents/1200) comes from a fourth-order polynomial (`engine/util/fast_exp2.h`) instead of `std::pow` (the ratio moves by at most 7.2e-8); toggle bit 25 in the measurement image | `SHELL_LEAN_EXP2=0` |

## Flashen

Das Submodule hat **keine SWD-Pins**. Alles geht über DFU (USB), es gibt
keinen Debug-Probe-Weg und keinen Semihosting-Weg auf diesem Board.

```bash
dfu-util -a 0 -s 0x90100000 -D build/shell-qspi.bin
dfu-util -a 0 -s 0x90040000:leave -D build/shell-sram.bin
```

The board has to be in DFU mode for that. **The play image needs no hands**
(since 2026-11-01, `SHELL_BOOTCMD`, default on): it answers `BOOT` on its CDC
port by resetting into the Daisy bootloader with an infinite timeout, so

```bash
python ../tools/remote_run.py boot      # BOOT, then waits for the DFU device
dfu-util -a 0 -s 0x90100000 -D build/shell-qspi.bin
dfu-util -a 0 -s 0x90040000:leave -D build/shell-sram.bin
```

(or `python ../tools/remote_run.py flash build/shell-qspi.bin build/shell-sram.bin`
for the pair; `--expect-build` works on both, from the image's
`SHELL_REMOTE on build=<hash> cmds=boot` line). It also enters the bootloader
on a fault and on a failed `itcm_load()` (a mismatched pair). The coupon play
image (`SHELL_PANEL_SCAN=1 SHELL_COUPON_PROBE=1`) has the same. **The first
flash onto a board that still runs an older play image needs the hands once:
RESET, then BOOT within two seconds** -- and so does a board running an image
built with `SHELL_BOOTCMD=0`, the default (non-play) image or a probe image.

A `BOOT` loses the panel state the play image has not saved yet: a save
happens only after 15 s without a change, and at most once per 5 min
(`persist_policy.h`). So a pot moved less than about 15 s before the `BOOT`
(or within 5 min of the last save) is not in the record the next image boots
from. A `BOOT` that lands during a save (tens of ms) resets in the middle of
the write; by the code, the torn record fails its CRC and the boot scan takes
the newest valid one (`persist_record.h`) -- not tried on a board.

**Always flash both images, QSPI first**, as above. `shell-qspi.bin` carries
the wavetable bank (`.qspiflash_data`, at `0x90100000`) **and** the boot-only
code that executes in place from QSPI (`.qspi_cold`, at `0x90110000`; the list
and its rules are in `qspi_cold.ld`, the link-time guard is
`qspi_placement.py`). The SRAM image calls into that code at fixed addresses,
so the two images of one build are a pair. **A mismatched pair** -- a new
`shell-sram.bin` over an older shell's or the bench's QSPI contents -- jumps
into whatever lies at those addresses during boot: it hard-faults or hangs
before USB comes up, so the board stays dark and no serial port appears. The
cure is flashing the matching `shell-qspi.bin` (DFU buttons again), then the
SRAM image.

The QSPI map, top to bottom of what the shell uses: the SRAM image's DFU copy
at `0x90040000`, the bank at `0x90100000`, `.qspi_cold` and the ITCM load image
from `0x90110000` up to at most `0x907FE000` (`QSPI_COLD` in `qspi_cold.ld`),
and the **two panel-state sectors** at `0x907FE000` and `0x907FF000`, 4 KiB
each, the chip's last 8 KiB (spec
`docs/superpowers/specs/2026-10-28-panel-state-persistence-design.md` section
5.2). Those two are not part of any image: the Rev A play image appends a
record of its knob vector there at runtime (seven 576-byte slots per sector,
the other sector erased only when the active one is full), and boots from the
newest valid one. `qspi_placement.py` and `itcm_placement.py` refuse a link
that places anything there. Whether a DFU flash of `shell-qspi.bin` leaves
them alone is a board question (it writes from `0x90100000` for the image's
length); a parameter-list change invalidates the records anyway (layout hash).

Wear, an open point: every save also rewrites the flash's non-volatile status
register, because each libDaisy `SetMode()` re-runs `Init()` and with it the
unconditional WRSR of `QuadEnable()` -- about 2.3 writes per save, from about
13 000 to about 240 000 a year depending on how often a jittering owned pot
counts as a change. Whether the chip spends a cycle on a same-value WRSR, and
its status-register endurance, are owed from the datasheet; the fix (a
dead-band in `persist_differs()` or a read-before-write in libDaisy) waits for
the measured change rate. Spec
`docs/superpowers/specs/2026-10-28-panel-state-persistence-design.md` section
5.3.

The QSPI command has no `:leave`, so the bootloader stays in DFU mode and the
SRAM command follows directly; only if dfu-util then reports no DFU device,
press RESET, then BOOT within two seconds, and run the SRAM command. The bank
keeps `0x90100000`, where `bench/` and `bench/audition` expect it; coming back
from a bench or audition session, flash both images again before the shell
runs.

## Der Selbsttest, und warum es ihn gibt

Das Submodule hat keine Klinkenbuchse. „Macht es Ton" lässt sich ohne
Verdrahtung also nicht hören — aber messen: mit `SHELL_SELFTEST=1` läuft der
Shell seinen eigenen Ausgang eine Sekunde lang (500 Blöcke à 96 Samples)
über einen Peak-Detektor und legt das Urteil auf die User-LED.

| LED | Bedeutung |
|---|---|
| dunkel, bleibt dunkel | `main()` kam nie bis `StartAudio` — Init, SDRAM oder Audio |
| schnelles Flackern, 10 Hz | wir warten, der Callback kommt nicht durch |
| **Dauerlicht** | Callback lief 500 Blöcke, der Ausgang führte Signal |
| langsames Blinken, 2 Hz | Callback lief, der Ausgang war still |

Vier Zustände statt zwei, weil „dunkel" sonst gleichzeitig *still* und
*hängt beim Booten* hieße — das wäre kein Beweis, sondern ein Rätsel.

```bash
make -j8 SHELL_SELFTEST=1 images
```

**Default ist aus, und das ist der wichtige Teil:** der Detektor sitzt im
Audio-Callback und kostet dort Zyklen. Task 6 misst an genau dieser Stelle
den Shell-Aufschlag; ein mitgeschleppter Selbsttest liefe in diese Zahl
hinein.

**Ergebnis 2026-08-08, Submodule `3859386B3330`: Dauerlicht.** Vorher wurde
einmal bewiesen, dass die LED überhaupt „still" sagen *kann* — dasselbe
Image mit `kSilenceFloor` künstlich auf `1.0f` (über dem erwarteten Peak von
0,42) blinkt langsam. Ohne diesen Gegenbeweis wäre Dauerlicht keine Messung,
sondern eine Zusicherung. Was damit **nicht** gezeigt ist: wie es klingt.
Der Ausgang ist nicht verdrahtet, das Hören steht aus.

## Offener Befund: ein Störton auf der Blockrate

**Der Shell klingt, aber er klingt nicht sauber.** Am 8. August 2026 auf dem
zweiten Submodule (Seriennummer `385138563330`, Audio auf 3,5-mm-Buchsen)
gehört und gemessen: ein Störton mit konstanter Amplitude auf der
Audio-Blockrate, dazu hörbares Zerren des Synths. **Der Shell ist damit
nicht fertig, sondern gerade so weit, dass man den Fehler sehen kann.**

Was gemessen ist — Aufnahme über ein Audiointerface, FFT, Vergleich gegen
den Desktop-Render desselben Betriebspunkts:

| Beobachtung | Zahl |
|---|---|
| Störton relativ zum Gesamt-RMS, Board | 4,9 dB darunter |
| dieselbe Größe, Desktop-Render | 33,0 dB darunter |
| **Überschuss** | **28 dB** |

Was dadurch **ausgeschlossen** ist, jeweils durch eine eigene Messung:

- **Die Hardware.** Ein intern erzeugter Sinus und ein reiner Durchleiter
  laufen durch denselben Codec, dieselbe DMA, dieselbe Analogstufe, dieselbe
  Masse und dasselbe USB — und sind sauber (Störton −90 dBFS statt
  −59 dBFS). Kein Lötfehler, kein Brummen, keine Versorgungsfrage.
- **Der Audioeingang.** Der Durchleiter zeigt ihn als praktisch still
  (RMS −73,8 dBFS, kein Anteil auf der Blockrate).
- **Die Optimierung.** Der Ton überlebt den Wechsel von `-O2` auf `-O3`
  unverändert (−58,5 → −59,5 dBFS). `-O2` war trotzdem ein echter Fehler in
  diesem Makefile und ist korrigiert.
- **Das Steuerraster der Engine.** `Center::kCtrlInterval` steht fest auf 96
  Samples und hängt nicht an der Blockgröße. Bei Blockgröße 192 **wandert**
  der Ton von 500 Hz auf 250 Hz mit. Er gehört also zur **Blockgrenze**,
  nicht zum Steuerraster.

- **Eine CPU-Überlast.** Das war die naheliegende Erklärung, und sie ist
  **widerlegt**. `SHELL_CPU_PROBE=1` misst an diesem Betriebspunkt
  **62,78 % avg, 65,30 % max, 48,42 % min** (5 000 Blöcke, `sr=48000`,
  `block=96`, vom Board selbst gemeldet). Das sind 35 Punkte Luft. Zur
  Einordnung: die Bench-Zeile `instrument_init` liegt bei 66,58 / 77,96 %,
  die Messung ist also plausibel. Der Callback hält seine Frist.

Die Sonde hat nebenbei eine falsche Annahme korrigiert: die Blockgröße ist
**96**, nicht 48. Eine frühere Schätzung aus Phasendauern eines
Diagnose-Images war falsch — deshalb meldet die Sonde `sr` und `block` jetzt
selbst mit, denn eine Last in Prozent ist ohne die Blockgröße, gegen die sie
gerechnet wurde, bedeutungslos.

- **Die Blockarithmetik der Engine.** `tests/test_block_size_invariance.cpp`
  rendert denselben Betriebspunkt mit `n=1` und mit `n=96` und verlangt
  Übereinstimmung besser als −60 dB relativ zum Signal. Der Test ist grün.
  (Er hat eine echte Lücke geschlossen: `host/render/main.cpp` ruft
  `process(..., 1)` auf — **ein** Sample pro Aufruf, die gesamte
  Desktop-Historie ist mit `n=1` entstanden, die Firmware ruft mit `n=96`
  auf.)

### Und was es stattdessen ist

**Der Störton steht nicht in den Samples.** Ein Bau, in dem die Engine voll
läuft, ihr Ergebnis aber verworfen wird und der Callback nur Nullen
schreibt, liefert den Ton bei **exakt demselben Pegel**:

| Bau | RMS | 500 Hz |
|---|---|---|
| Engine, Ausgang normal | −54,6 dBFS | −59,5 dBFS |
| Engine läuft, Ausgang auf Stille gezwungen | −59,7 dBFS | **−59,5 dBFS** |
| Engine läuft, Stille, **Blockzeit leergedreht** | −63,9 dBFS | **−67,0 dBFS** |
| Engine aus, Durchleiter (Referenz) | −73,8 dBFS | −90,1 dBFS |

Er erreicht den Ausgang also, **ohne den Signalweg zu benutzen** — eine
Einkopplung, kein Rechenfehler. Und er hängt daran, wie die Rechenaktivität
innerhalb des Blocks verteilt ist: wird die Leerlauflücke mit einer
`nop`-Schleife gefüllt, fällt er um **7,5 dB**.

Nicht um mehr, und das ist die ehrliche Einschränkung dieses Versuchs: die
Füllschleife ist nur *zeitlich* konstant, nicht *inhaltlich*. Der
Engine-Anteil rechnet mit SDRAM und FPU, der Füllanteil dreht `nop` — das
Stromprofil bleibt im Blocktakt moduliert, nur schwächer. Der Versuch stützt
die Erklärung „block-periodisches Aktivitätsprofil", er beweist sie nicht,
und **zwischen Versorgungsrippel, Masseeinkopplung und Abstrahlung trennt er
gar nicht.**

**Konsequenz, und sie ist wichtiger als die Ursache:** das ist ein Befund
über den **Aufbau**, nicht über die Engine. Kein Grund, an `engine/` etwas
zu ändern. Für Phase 1 heißt es dagegen sehr wohl etwas — Entkopplung,
Trennung von analoger und digitaler Versorgung und der Abstand zwischen
Codec-Analogteil und den Schaltströmen des MCU gehören auf dem eigenen PCB
bewusst entworfen und nicht gehofft.

**Der nächste Schritt, wenn jemand die Ursache wirklich will:** denselben
Betriebspunkt auf einem Daisy Seed mit dessen eigenem Audioausgang messen.
Zeigt der es auch, steckt es im Modul; zeigt er es nicht, im Trägerboard.
Das ist eine Messung und keine Vermutung, und sie kostet einen Boardwechsel.

## Panel scan part 2: Rev A's pin map (P6a)

Spec: `docs/superpowers/specs/2026-10-02-rev-a-p6a-panel-scan-design.md`.

**The step model.** Rev A enables one 4051 per sense pin per step (P2 §3),
so a step reads up to four channels: 24 steps, 48 ms a sweep. `mux_plan.h`
calls this *parallel*. The coupon probes keep the *sequential* model they
were measured with (`kCouponChain`, unchanged). The coupon play image
(`SHELL_PANEL_SCAN=1 SHELL_COUPON_PROBE=1`) runs the coupon's wiring with
Rev A's model (`kCouponPlayChain`): the 4067 and the 4051 live together.

Since P6a, `mux_plan.o` builds with `-Os` and the firmware drops the `kParams`
name strings (`SPKY_NO_PARAM_NAMES`), so a `SHELL_MUX_PROBE` re-run is not
like-for-like with the 2026-08-23 bench numbers.

**The table is generated.** `python shell/gen_panel_map.py` writes
`shell/generated_panel_map.h` from `hardware/reva/panel-map.json`,
`hardware/reva/blocks.py` and `control/params.hpp`. Never edit the header;
`shell_panel_map_guard` regenerates and compares it. Since P6b-1 the 73 rows
split 73 that send the shared control law's id of their own name (the
`FireflowHW` control at that position) and none reserved: `ROOT_A`, `ROOT_B`
and `REV_MOD` (WOBL) were reserved pots until 2026-10-19 and now send their
parameters. The generator's `RESERVED` list is empty (the SHIFT key is read
and counted but is not a pot). P6a's "safe"/"unmapped" split is retired. A pot added to the panel with no
`control/params.hpp` id stops the generator until it gets one or is reserved.

**Keys and LEDs.** Every step reads the 165 in the same pass as the write;
keys debounce over three reads (6 ms). LED bits only ever travel in the latch
that carries the mux address (P2 §4). Since P6b-2 the keys act on their
debounced press and the lamps show the shared LED law (see "Knob ownership,
keys and lamps" below).

**The span** comes from CAL_GND and CAL_3V3 once per sweep; until a sweep has
measured a valid one, no knob reaches the engine.

**Reading it.** The coupon prints part 1's `SHELL_PLAY` line plus
`SHELL_PLAY_IO keys= presses= adc11= adc12=`. Rev A prints eight
`SHELL_PLAY_V r=<first row> <up to ten values>` lines — 73 rows, so the
last line carries three (row order and names are in
the generated header's comments; values ×1000, −1000 = never emitted: no valid span yet, i.e. calibration
never succeeded) and one
`SHELL_PLAY` summary line with key mask and press counts. **Rev A's lines
are read by `shell/read_play.py`** (guard `test_read_play.py`, ctest
`read_play_guard`): `python read_play.py PORT capture.txt [seconds]` records
the raw lines for `docs/hardware/captures/` and prints, live, every row that
changed since the last frame by name — turn one pot, read which row moved;
`--file capture.txt` reports per row last/min/max and whether 0 and 1000
were reached, the span, the key presses, the sweep rate (`--seconds S`) and
the three cycle maxima against the 900 000 criterion. `--rest` fails on any
row that changed (hands off: that is row 5.3's hysteresis criterion, since a
value is printed only after a move of more than `kPotHysteresis` counts),
`--stops` fails on any row that did not reach both stops (row 5.2). Raw counts
are not printed, so H itself is not measurable from this image. Both images then
print `SHELL_PLAY_LAW cyc_last=<n> cyc_max=<n> led_last=<n> led_max=<n>
cb_last=<n> cb_max=<n>`, three DWT cycle counters, each as the last block's
value and the worst since the first second (the first 500 blocks are left
out of every maximum, which reads 0 until then, so a cold-cache boot tick
cannot pin it). What each one covers:

- `cyc_*`: `control_tick()` alone, the shared control law (spec
  2026-10-09-rev-a-p6b1 §6: above 9600 cycles, one point, the tick moves to
  every second block).
- `led_*` (since P6b-2): `led_tick()` (the LED law's `fill()`) plus
  `led_word()` and `set_leds()`, counted apart from the law.
- `cb_*` (since the P6b-2 review): the whole audio callback, from before
  `panel_scan_tick()` to after `inst.process()`. It is the only counter that
  sees the scan step and the pot loop (target, ownership, filter), the key
  edges, the law's events, and everything inside `process()` — the engine
  itself, the per-sample deck and input followers behind the lamp observers,
  and FLUX's per-sample phase. `cb_* − cyc_* − led_*` is that remainder; it
  does not include the callback's own entry and exit. **Measured on the coupon, init patch, `-O2`
(2026-10-09): `cyc_last` 11 800, `cyc_max` 13 900** (1.23 and 1.45 points),
over the 9600 budget; the tick stays once per block by decision (spec §6,
"Outcome"). Plan B is the two-block split, triggered by clicks or by
`cyc_max` above 2.9 points on the Rev A board with the full panel.

**Measured on the coupon, P6b-2 image (`7aa0daad`, 2026-10-18, about ten
minutes of playing, `SHELL_PLAY_LAW`):** `cyc_max` 14 976, `cyc_last` about
11 900-12 600; `led_max` 1 580, `led_last` about 1 140-1 280; `cb_last` p50
889 912, p99 916 730, largest seen 922 220 of the 960 000-cycle block. `cb_max`
climbed 945 665, 982 104, 985 308, 1 020 977: at least three overruns past
960 000. The clicks that go with them predate P6b-2 (the P6b-1 image clicked
too, `cyc_max` 13 905), so Plan B's trigger is met and is a round of its own
(`docs/hardware/p6b2-led-and-touch-measured.md`, "Session 2"). Spec §6's own
rule does not fire: 14 976 + 1 580 = 16 556, under the reserve of about 28 000.

**The measured window's real deadline is about 945 000, not 960 000**
(CPU headroom round, 2026-10-18, spec `2026-10-18-cpu-headroom-design.md`
§2.1): recordings aligned to the probe log showed every click on a block with
`cb` above ~945 k and none below ~947 k; roughly 12–15 k of every block run
outside the window (interrupt entry, libDaisy's sample conversion, the other
priority-0 interrupts). Quote callback targets against 945 000. Where the
block goes, per deck, is the callback profile's job (below); its figures are in
`docs/hardware/cpu-headroom-measured.md`.

**Coupon session** (spec §7) on the coupon play image. The 2026-10-03 session
ran checks 2 and 3 with the P6a gesture "SW1 held, LED_1 lit"; since P6b-2
SW1 is MOD and LED_1 shows `MODBTN_L`, so they read:
1. All three pots reach both stops; at rest their printed values do not change.
2. Press SW1 five times: `presses=5`; each press toggles MOD, and LED_1 shows
   MOD's double pulse while latched, otherwise the master limiter.
3. MOD latched (LED_1 switching), pots untouched: `rv2`/`rv4`/`rv6` do not
   change.
4. Jumper `TP_ADC12` (D9) to `TP_AGND` and `TP_ADC11` (D8) to `TP_A3V3`:
   `adc11` reads near `zero`, `adc12` near `rail`. Swap the jumpers: they
   swap. (The coupon's test points carry its netlist's old D8/D9 names; P2 §2
   corrected them.)

## The shared control law (P6b-1)

Spec: `docs/superpowers/specs/2026-10-09-rev-a-p6b1-shared-control-law-design.md`.

The playing images no longer hand a pot to an engine setter. A pot that
emits writes `lo + v·(hi − lo)` of its parameter's VCV range into a knob
vector (`knob_from_pot()`, rounded for a parameter Rack snaps), and once per
audio block `control_tick()` runs the whole vector through
`control::ControlLaw` — the law `FireflowHW` runs in Rack — so every pot
drives what its VCV twin drives. At boot the vector is the init patch,
depths included, and the law is re-armed as for a patch restore. Rev A's
ATTACK rows carry STAGES as an alternate id (`ControlEntry::alt`, from
`panel-map.json`'s `ids`), written while the deck is on the BBD
(`knob_target()`). The law
builds with `-O2` (`control_tick.o`; it was `-Os` first, like `mux_plan.o`): at `-O3` the Rev A
image kept 2.7 KB of `SRAM_EXEC` free, under the spec's 8 KB floor; with
`-Os` it keeps 10 088 B. The generated tables in `control/params.hpp` being
`inline` and linked once brought that to 11 584 B; the ATTACK alternate and
the `cyc_max` warm-up then cost 376 B, leaving 11 208 B (2026-10-09).
After the retiming setters' unchanged-value early-outs and the repeated
squaring in `ModLane::_update_slew`, which took newlib's double `pow` out of
the image (it had no other caller), 19 592 B are free (2026-10-09). The
law's sent-value cache (a setter is called only when its value changed) and
two reorderings in `mv()` and the depth loop then cost 1 704 B, leaving
17 888 B (2026-10-09). `-O2` for the law instead of `-Os` cost 960 B more
and took the tick from 15 800 to 11 800 cycles: 16 928 B free (2026-10-09).

**Known divergences from VCV (P6b-1, updated in P6b-2)** — spec §8:

- A Sampler deck is silent until REC has recorded something: no factory
  sample. (Rev A's REC A/B keys toggle the record latch; the coupon has no
  REC key.)
- No CV or gate outputs on the hardware (PITCH A/B, GATE A/B). The eight MOD
  inputs are hard-wired since 2026-12-12, in the Rev A play image only:
  MOD1..MOD4 add to FILT, TIMB, DEC and LVL of their deck, in the shared
  control law, as in FireflowHW (`cv_in.h`, `control::CvJack`). Built and
  host-tested, **not yet read on a board**: sign, open-jack offset and noise
  are libDaisy's word, and the law's cost with a moving CV is unmeasured
  (`docs/hardware/reva-bring-up.md` §7.9). CLOCK and RESET are read in the
  Rev A play image only, see "CLOCK and RESET (Gate In 1/2)" below; the
  coupon images read no gate or CV pin and their CLK/RST lamps stay dark.
  SHFT works together with a knob or another key, see "Keys" below.
- The ATTACK pot is two Rack knobs at one position: it writes STAGES
  ("BBD Bend") while its deck's ENGINE is on the BBD and ATTACK otherwise,
  as FireflowHW shows them. Turning ENGINE does not copy the pot's position
  into the newly shown parameter: since P6b-2 that one keeps its last value
  until the pot moves more than `kPotTouch` from where it stood (ownership,
  see "Knob ownership, keys and lamps" below), where Rack shows the other
  knob at its own value.

## Knob ownership, keys and lamps (P6b-2)

Spec: `docs/superpowers/specs/2026-10-18-rev-a-p6b2-mod-keys-leds-design.md`.

**Ownership** (`pot_owner.h`). Every parameter has a stored value and the
stored value sounds. A pot writes its knob only after it has moved more than
`kPotTouch` raw counts from its reference reading; then the parameter jumps to
the pot's position and follows it. At boot every pot is released, so the init
patch plays wherever the knobs stand. A pot whose target changes (MOD latched
or unlatched, ATTACK ↔ STAGES) is released by `pot_own()` itself; a `bbd_edge`
from the law sets FLUX to 0 and releases the FLUX pot, and the deck's
`excite_other_deck` turns on, as in VCV. `kPotTouch` (144) is the coupon's
untouched-pot spread through the plan's rule
(`docs/hardware/p6b2-led-and-touch-measured.md`). The per-pot step
(target, ownership, the jump on the taking move, filter, gated write) and the
event application live in `panel_step.h` as pure functions, so ctest runs
them (`tests/test_panel_step.cpp`); `panel_scan.cpp` only calls them.

**Keys** (`apply_key_edges()`), on the debounced press: MOD toggles
`MODBTN`, and while it is latched a pot with a `kModLayer` row edits that
row's depth; REC A / REC B toggle their latches; SHFT alone does nothing.
MOD pressed while SHFT is held does not toggle the latch: it clears the MOD
layer (`control/mod_clear.hpp`) -- every depth twin to 0, except TIMB/DPTH/FILT,
which return to their init positions so the super modulators keep running --
and releases every pot, so the cleared values stand until a pot is moved. VCV
has the same clear as the context-menu item "Clear MOD layer". The coupon's
one key is MOD. On a deck whose ENGINE knob says ZAP, REC is HOLD and SHFT +
REC goes back to the held rhythm; the deck's take is left alone. On every other
deck SHFT + REC clears the take.

**SHFT + a turned knob** (`pot_shift_step()`, spec
`docs/superpowers/specs/2026-12-23-shift-turn-and-root-tuning-design.md`)
clears that knob's modulation depth and leaves its value alone; the MOD lamp
blinks once. SHFT + TUNE also puts TUNE on a root of the deck's key, spread over
the travel in four or five equal parts, and the deck holds that root until SHFT
is let go (SYNTH, WAVE, BODY, FEED). SHFT + ROOT turns ROOT and the deck sounds
each new root the same way. The value stands until the pot is turned again
without SHFT.

**Lamps.** After `control_tick()` the firmware runs the shared LED law
(`control/led_law.hpp`, through `led_tick()`) and turns its duties into the
LED word with `led_word()` (`led_out.h`): a lamp of duty d is on d blocks in
every `kLedSteps - 1`, spread rather than bunched. The word reaches the 595s
only through `set_leds()`, once per block. Rev A maps lamps with
`kRevaLedBit`, the coupon puts `MODBTN_L` on LED_1 (`kCouponLedBit`).
`kLedSteps` (8) is the largest step count the coupon showed without visible
flicker (`docs/hardware/p6b2-led-and-touch-measured.md`).

**Memory** (2026-10-18, against the same tree before the wiring):
`SRAM_EXEC` Rev A 246 360 → 250 852 B (12 028 B free, floor 8 192),
coupon 245 840 → 248 964 B (13 916 B free); the LED law's `fill()` is about
2.1 KB of it, and newlib's `powf` (about 1.1 KB) comes in only for the gamma
table's one-time build (in `control_boot()`, before `StartAudio()`, since the
P6b-2 review; it used to happen in the first audio block). `SRAM` Rev A 217 876 → 220 092 B. `.qspi_cold`
16 168 → 16 320 B. The review fixes (`panel_step.cpp`, the depth table, the
`cb_*` counters, the gamma table at boot) then took `SRAM_EXEC` to
251 412 B on Rev A (11 468 B free) and 249 548 B on the coupon (13 332 B
free); `.qspi_cold` 16 312 B (2026-10-18).

## CLOCK and RESET (Gate In 1/2)

Spec: `docs/superpowers/specs/2026-10-19-clock-and-reset-jacks-design.md`.
Built 2026-10-19; **not yet tried on a board.** Rev A's CLOCK is on B10 (Gate In
1) and RESET on B9 (Gate In 2).

**Rev A play image only.** `gate_latch.cpp` is in the Makefile only under
`SHELL_PANEL_SCAN=1` without `SHELL_COUPON_PROBE`. The coupon leaves B9/B10
unconnected with no pull resistor, so a gate read there would turn floating
pins into tempos and restarts; the coupon images link no `gate_latch` symbol
(checked in the ELFs, 2026-10-19) and pass `measured_bpm = 0` and false lamps.

**The edges are latched, not polled.** `gate_latch_init()` routes EXTI lines 13
and 14 to port G, selects the falling edge (`GateIn` inverts: falling at the
pin is rising at the jack; CLOCK confirmed by ear, 2026-12-30), unmasks CPUIMR1 and leaves
`EXTI15_10_IRQn` **disabled in the NVIC**, written first. Nothing takes an
interrupt. Once per block `gate_latch_take()` reads `EXTI->PR1` and clears the
bits it read, so a trigger that rose and fell between two blocks (1 ms
included) is still caught. `gate_latch_arm()` clears the pending bits as the
last statement before `StartAudio`, so boot glitches are no edges. A CLOCK edge
is stamped when it came: PG13 is also `HRTIM_EEV10` (AF2), so the same edge
captures two HRTIM counters in hardware, and `edge_age.h` turns them into the
time since the edge. No interrupt. RESET has no such pin and is stamped at its
block, 0..2 ms late. Measured: `docs/hardware/clock-measured.md`.
Why not `GateIn::Trig()` or libDaisy's EXTI layer, and the trap that waits if
anything enables `EXTI15_10_IRQn`: `docs/gotchas.md`.

**Per block** (`panel_scan_tick`, in this order, pinned by
`shell_clock_wiring_guard`): take the edges; `ClockLaw::step()` with the block
length from `AudioBlockSize()` and the TEMPO knob; `clock_pulse()` on a pulse,
then `restart(age)` on a restart; `control_tick()` with the law's
`measured_bpm`; the law events; `apply_clock_events()`; the LED law with the
CLK/RST lamps. The shared law is the only clock logic in `shell/`; the guard
fails on a second one. The behaviour (tempo from the period across 8 periods, a
held tempo after 2 periods without a pulse, RESET armed until the next pulse or
restarting at once with no clock, STEP decks only) is described in
`host/vcv/README.md`, "CLOCK and RESET". One timing case in short: a reset
armed when the clock is lost restarts on the first CLOCK edge that comes back,
and without one on FireFlow's own next beat, which carries PACE (at the factory
PACE x1/16 up to 16 quarters away).

**Start from stop.** Starting from "not running", RESET with edge 1 restarts at
once, edge 1 is only a reference, and the beat up to edge 2 runs at the stale
tempo (held or knob). The law marks that pulse `counted`, and
`panel_scan_tick()` runs VCV's line, `clk.counted ? inst.clock_pulse_counted()
: inst.clock_pulse()`, so the bar lands one pace step after the restart instead
of rounding a far-off stale tempo a quarter off (spec §10;
`shell_clock_wiring_guard` pins the line). A clock started without a RESET
still rounds at edge 2. Details in `host/vcv/README.md`, "CLOCK and RESET".

**TEMPO pot on clock loss.** When the law reports the loss,
`apply_clock_events()` releases the TEMPO pot's ownership (the same release the
BBD/FLUX event uses). The pot then has to move past `kPotTouch` before its value
reaches the knob, so the noise an owned pot passes above `kPotHysteresis` cannot
take the tempo back.

**Boot.** `panel_scan_init(hw)` calls the law's init, which makes the boot the
first discontinuity. The first audio block returns before the law runs (no mux
reading yet), so an edge latched in it is taken in block 2.

**Memory** (2026-10-19): Rev A `SRAM_EXEC` 205 780 B used, **57 100 B free** of
262 880 B (60 656 B in the CPU headroom record); `g_clock` is 0xa8 B of SRAM.
The cycle cost of the law is not measured.

**For P7** (spec §8.8): the CLK lamp flashing with a clock patched (whether the
pending bit latches with the line unmasked and the NVIC line off is unconfirmed
on a board), RESET's edge polarity, the input threshold, a 1 ms trigger caught, and
the 2 ms edge jitter by ear and on the CLK lamp. If the lamp never flashes,
the latch is the first suspect.

## Where the work stands, and where it goes next

*Rewritten 2026-09-28 in English, like everything added to the repo since
mid-August. The section it replaces (German, last touched 2026-08-23) still
pointed at a first pot on a breadboard `74HC4051`; that path was overtaken by
the test coupon. Git history has the old text.*

**What this shell is today: the measuring firmware for the control
hardware.** Since 2026-09-17 it drives the test coupon (`hardware/coupon/`) —
a small board with the real 74HC4067/4051 multiplexers, the 595/165 chain,
seven pots and fixed reference dividers — through a family of probe images,
each behind its own build switch, each with a host reader and a guard, each
written up under `docs/hardware/`:

| switch | what it measures | reader | write-up |
|---|---|---|---|
| `SHELL_COUPON_PROBE=1` (alone) | bring-up: every channel, rescanned live | `read_coupon.py` | `hardware/coupon/README.md` |
| `+ SHELL_SETTLE_PROBE=1` | settle time after a channel change | `read_settle.py` | `settle-measured.md` |
| `+ SHELL_XTALK_PROBE=1` (`SHELL_XTALK_RV4`) | crosstalk from the board's own digital edges | `read_xtalk.py` | `crosstalk-measured.md` |
| `+ SHELL_TONE_PROBE=1` (`SHELL_TONE_DC`) | the codec's own output against a settled channel | `read_tone.py` | `codec-tone-measured.md` |
| `+ SHELL_WAIT_PROBE=1` | the wait between conversions | `read_wait.py` | `wait-measured.md` |
| `+ SHELL_POT_ROUND=1` (on settle or wait) | the pots at mid travel, both questions | `read_pots.py` | `pots-measured.md` |
| `+ SHELL_SCAN_CHECK=1` | the panel scan's pattern: clean at one step per block, with the engine running | `read_scan_check.py` | `scan-measured.md` |
| `SHELL_PANEL_SCAN=1` (± `SHELL_COUPON_PROBE=1`) | the playing image: the scan drives the engine through the board's control table | Rev A: `read_play.py` (coupon: the `SHELL_PLAY` line by eye) | `reva-bring-up.md` §5, §6, §10 |
| `+ SHELL_KEYS_NC=1` (Rev A only) | the panel keys read closed at rest: Rev A #1 as assembled, a workaround until Rev B | `read_play.py` (`keys=`, `presses=`) | `reva-bring-up.md` 6.1, fault R1 |
| `+ SHELL_RAW_SPREAD=1` (Rev A only) | adds `SHELL_PLAY_R` lines once per 20-sweep (one-second) window: per row the min and max of the raw 16-bit word in that window | `read_play.py --raw` (worst spread per row and per sense pin, 5.7's touch rule) | `reva-bring-up.md` 5.3, 5.5, 5.7, fault R3 |
| `+ SHELL_CLOCK_PROBE=1` (Rev A only) | adds `SHELL_CLK` lines (one per block with a CLOCK or RESET edge: block, DWT stamp, the law's tempo, the beat phase before and after the pulse, the edge's age) and `SHELL_CLKE` lines (the CLOCK pin's own edges between two DWT stamps) | `read_clock.py` (source jitter, tempo steps, beat correction per pulse) | `clock-measured.md` |
| `SHELL_PERSIST=1` (default; effective on Rev A only) | panel-state persistence: boot plays the init patch plus the newest saved record, then the boot take writes every pot's position once (ENGINE rows first) and releases them; a save goes to the top two QSPI sectors after 15 s unchanged, at most once per 5 min. Inert on the coupon, in the non-playing images and under `SHELL_BOOT_PATCH` ≠ 0; `SHELL_PERSIST=0` is today's init-patch boot exactly. Prints `SHELL_PERSIST src=flash\|init seq=N` and `SHELL_PERSIST chg=N` (passes whose vector changed, since boot) on the first report pass and every 10th after it (about every 5 s), `SHELL_PERSIST boot ex=a,b eng=a,b take=0\|1` latched about a second in and repeated beside every src line, `SHELL_PERSIST save seq=N us=T ok=0\|1` per save (T from DWT cycles), and `SHELL_PERSIST take=partial seen=N/M` once only if the boot take fell back to the rows it had after three sweeps (a missed row: a bug) | the `SHELL_PERSIST` lines by eye | spec `2026-10-28-panel-state-persistence-design.md` |
| `+ SHELL_PERSIST_STRESS=1` (Rev A, with persistence effective) | the board probes' image: a save forced every 2 s with an erase on every save (100 saves = 100 erase+write cycles, alternating sectors), each save line adding `cb_max=` (since the first second), `win=` (worst callback cycles since the previous save line) and `gap=` (worst interval between callback entries in DWT cycles; a 2 ms block is 960 000). Wears the two sectors and the status register on purpose: bounded runs only | the `SHELL_PERSIST save` lines | plan `2026-10-28-panel-state-persistence.md` Task 6 |
| `+ C_USER_FLAGS=-DSHELL_CB_WINDOW=1` (clean build; with `SHELL_PANEL_SCAN=1`, not with `SHELL_PERSIST_STRESS=1`) | adds `SHELL_PLAY_WIN win= gap= over= n=` after every `SHELL_PLAY_LAW` line, for the window since the previous frame: the worst callback in DWT cycles, the worst interval between two callback entries, the blocks above 930 000 (the low end of the deadline band, `docs/gotchas.md`) and the blocks counted. Unlike `cb_max` it shows every late block, not only a new record since boot; for aligning a recording's clicks with the log | the `SHELL_PLAY_WIN` lines | clicks session 2026-10-28 |
| `+ C_USER_FLAGS=-DSPKY_PROBE_MARKS=1` (clean build) | the callback profile: per-deck and mix cycles per block, the worst blocks with their lane events, a histogram of the whole callback, and since fault R4 each deck split into modulation + control / engine / FX (`CBP_WIN2` per 2 s window, `CBP_SUM3` since boot) and the FX chain into smoothers / GRIT / FLUX / tap + mix + COMP / send (`CBP_WIN3`, `CBP_SUM4`), and the mix into observers + taps / blend + duck / reverb / return + sleep / limiter (`CBP_WIN4`, `CBP_SUM5`), and each deck's modulation + control half into before-the-deck / lanes / fade + swap + fire bookkeeping / control tick / trigger (`CBP_WIN5`, `CBP_SUM6`), the lanes into pitch lane / step clock + onset ring / texture tick (`CBP_WIN6`, `CBP_SUM7`), each block's worst sample broken down per segment (`CBP_WORST`), each hot ring block's own deck split (`CBP_REC3`: modulation / engine / FX per deck; `CBP_REC4`: lanes, control tick, FLUX; `CBP_REC5` per WAVE deck: strewn tones / control tick / voices and its strikes), a WAVE deck's engine split per window (`CBP_WIN9`), its voice calls timed and counted by voice state -- decay / decay + mip crossfade / attack / attack + crossfade / idle -- per ring block (`CBP_REC6`, cycles and calls) and per window (`CBP_WIN10`, cycles per call and calls), plus every reverb clear's cost (`CBP_RVCLR`); `read_cbp.py` tabulates, and prints the hot blocks' excess over the window means (`cb_profile.cpp`, `engine/util/probe_mark.h`; the stamp order is held on the desktop by `spky_probe_tests`) | `CBP_*` lines | `cpu-headroom-measured.md`, `reva-bring-up.md` 10.1 |
| `+ C_USER_FLAGS=-DSPKY_PROBE_LAW=1` (clean build; with `SHELL_PANEL_SCAN=1`) | the TIDE split of the control block that set `cyc_max`: `set_tide`, `_apply_steps`, the live re-slots, the slew rebuilds behind them, `_apply_rate` and its rate pushes, in cycles (`SHELL_PLAY_TIDE`, `n` = how often the maximum moved) and in calls (`SHELL_PLAY_TIDEN`); its stamps cost ≈ 575 cycles of the block (`engine/util/probe_law.h`; the call counts and the nesting are held on the desktop by `spky_probe_tests`) | `SHELL_PLAY_TIDE*` lines | `reva-bring-up.md` 10.3 |
| `+ C_USER_FLAGS=-DSHELL_BOOT_PATCH=N` (clean build) | boots a stress patch instead of the init patch: 1 = W2 (both decks WAVE), 2 = F2 (both decks FEED), 3 = fault R4's all-noon pot frame (`generated_boot_patch_noon.h`, from the R4 capture via `gen_boot_patch_noon.py`; Rev A only, the pots at noon hold it); combinable with the probe flag | `CBP_BOOT` line | `cpu-headroom-measured.md`, `reva-bring-up.md` 10.1 |
| `SHELL_ITCM=0` | the hot set stays in SRAM: only the comparison image of the ITCM measurement | — | `cpu-headroom-measured.md` |
| `SHELL_BOOTCMD=1` (default; acts only with `SHELL_PANEL_SCAN=1` and `SHELL_REMOTE=0`: the Rev A and coupon play images) | the boot-only listener: the play image answers `BOOT` (reset into the Daisy bootloader, infinite timeout, from inside the USB interrupt) and `PING` (`SHELL_REMOTE pong` from the report loop, at most a pass late) on the CDC port, and a fault (NMI, HardFault, MemManage, BusFault, UsageFault) or a failed `itcm_load()` enters the bootloader too -- the `SHELL_REMOTE=1` listener's `remote_listen.cpp` / `remote_cmd.cpp`, unchanged, and nothing else of it: no workloads, no overrun guard, no command poll in the callback, no `SHELL_PLAY_WIN`, and the panel-state saves stay as they are. Any other command is queued and never read (the ring fills, then drops). Prints `SHELL_REMOTE on build=<hash> cmds=boot` on the first report pass and every 10th after it, so `tools/remote_run.py boot` / `flash --expect-build` work as with the listener (see "Flashen" for the flow and what a `BOOT` costs the unsaved panel state). With `SHELL_REMOTE=1` the full listener does all of it and the switch has no effect; `SHELL_BOOTCMD=0` gives back the play image without it (the Makefile resolves the effective value at parse time into `shell_bootcmd.h`, `write_shell_bootcmd.py`, which deletes `main.o` and `panel_scan.o` when it changes) | `SHELL_REMOTE` lines, `remote_run.py` | this file, "Flashen" |
| `+ SHELL_REMOTE=1` (clean build; with `SHELL_PANEL_SCAN=1`) | the remote listener: text commands on the CDC port (`PING`, `BOOT`, `HOME`, `LOAD`, `GEST`, `TOG`, `RST`, `LATE`, `remote_cmd.h`); `BOOT` resets into the Daisy bootloader with an infinite timeout from inside the USB interrupt, so it works while the callback starves the foreground but still leaves gaps between blocks; a callback that runs back to back starves the USB interrupt too (both at NVIC priority 0, and the audio DMA's lower exception number wins every time), so no command arrives and only the overrun guard below gets the board out -- with the guard off (measurement image, bit 31) it needs BOOT + RESET by hand. A failed `itcm_load()` (a mismatched pair) and NMI / HardFault / MemManage / BusFault / UsageFault go to the bootloader too, instead of the 5 Hz blink or libDaisy's default handler; but a mismatched pair runs the other build's cold QSPI code in `board_init()` before the stamp check, and comes back only if that code faults (spec §8), so `tools/remote_run.py` retries a failed flash step as a whole pair and refuses `boot` while a begun pair is unfinished. Prints `SHELL_REMOTE on build=<hash>` on the first report pass and every 10th after it, and `SHELL_REMOTE pong` once per `PING`. The other commands go to the audio callback, which takes one per block (after the boot take): `LOAD <id>` loads workload `<id>` of `generated_workloads.h` (from `workloads.json` by `gen_workloads.py`) as the desktop sweep did -- init patch, the rows through `apply_boot_patch_rows()`, the law re-armed, every pot let go, the excite bits held across the engine switch, REC latched on SAMPLER decks until the settle ends -- then settles 500 blocks (2500 with a SAMPLER deck) before it counts; `GEST <id>` loads the gesture's base (`r4_noon`) and replays its steps from the first counted block through the pot / key path; `HOME` restores the panel as it was at the first load; `RST` resets the maxima. `LOAD`, `GEST`, `HOME` and `RST` reset `cb_max` and the `SHELL_PLAY_WIN` maxima (on, in this image) and clear the overrun guard at once. The guard: 8 callbacks in a row over 965 000 cycles (above the 960 000 block period; raised from 950 000 on 2026-10-29), or 8 entry-to-entry periods in a row over 965 000 cycles (back to back with `cb` under the limit: the next audio interrupt is already pending when the callback returns), trip it, and a tripped guard silences the output instead of calling `process()`. It re-arms itself (Bastian, 2026-10-29: a patch that overruns for real must still be counted): after 500 silent blocks (1 s), and at a run's settle end, so a trip in the load's own engine switch does not silence the counted blocks; output and `process()` then resume and its counters restart. The measurement image's bit-30 LATE burn stops while the guard is tripped, so after a re-arm it resumes and simply trips again; bit 31 (guard off) is unchanged. The guard has no warm-up exemption: the first blocks after boot can run 8 in a row over 965 k, which silences a freshly flashed image for 1 s (printing `guard tripped`, then `guard rearm`). `TOG` / `LATE` answer `unsupported` (the measurement switch's). Lines: `SHELL_REMOTE load id= gen= gest= name= input= settle= excite= rec=` (gen: the run's number, low 16 bits; gest: -1 for a `LOAD`, else the gesture whose base this is, announced by `SHELL_REMOTE gest id= gen= name= base= steps= blocks=` just before; input is what the sweep fed the input; the board synthesises none), `SHELL_REMOTE run id= gen= counting= void= tripped= trips= gest= tog=` before every `SHELL_PLAY_LAW` (counting=1: the whole frame window holds settled blocks of that gen only, tripped or not; void=1: a pot took over during the run, each take logged as `SHELL_REMOTE take row=`; tripped=1: the guard was tripped at some block of this frame's window; trips: the trips since the run's ack, cumulative; tog: the toggle word, `00000000` in this image), `SHELL_REMOTE guard tripped blk= by=` once per trip and on every report pass while silenced (by: `cb` or `period`, the criterion that tripped it), `SHELL_REMOTE guard rearm blk= by=silence|settle` when it re-armed itself; `tools/run_stats.py` counts a frame only after the run's ack, with the ack's gen and counting=1, whether or not the guard was tripped in it (`summary.json` also carries `trips`, `tripped_frames` and `untripped`, the same statistics over the counted frames the guard was not tripped in; a gesture run counts only up to its `SHELL_REMOTE gest done id=`), `SHELL_REMOTE error ...` for a bad id. Persistence saves are suppressed (`SHELL_PERSIST save suppressed`; `persist_write()` is not even linked). The workload tables (~40 KB) live in QSPI (`.qspi_rodata`, `qspi_cold.ld`). `workload_run.cpp` is built only here, `remote_cmd.cpp` and `remote_listen.cpp` here and in the boot-only play image (`SHELL_BOOTCMD`, the row above) | the `SHELL_REMOTE` lines by eye | spec `2026-10-29-cpu-hunt-remote-design.md` §5.3 |
| `+ SHELL_REMOTE_MEASURE=1` (with `SHELL_REMOTE=1`; without it the Makefile stops with an error) | the measurement image: the listener image plus `-DSPKY_PROBE_MARKS=1 -DSPKY_PROBE_TOGGLES=1`, so every `CBP_*` line of the callback profile too (a flip of the switch deletes every object of the build directory, `write_shell_remote_measure.py`). Per frame, after `SHELL_PLAY_WIN` and for the same window: `SHELL_SEC worst=<cb> scan= law= led= gate= persist= a= b= mix=` -- the window's worst callback and that block's own sections (scan + keys + pot loop; the control law; the LED law + lamp word; the boot gate; the boot take + the per-sweep save snapshot; deck A, deck B and the mix of `process()` from `cb_profile_split()`); worst minus their sum is the unsectioned rest: commands and a `LOAD`, the clock law, a sweep's span, a `LATE` burn, bookkeeping -- and `SHELL_SECMAX scan= law= led= gate= persist= a= b= mix=`, each section's maximum over the window, from different blocks. The report loop's `Delay(500)` becomes a 500 ms DWT busy loop (240 000 000 cycles) that adds every jump of more than 64 cycles between two reads as interrupt time and prints, with the next frame, `SHELL_OUT busy_max= busy_p50= out_max= tail_max= tail_p50= ext_max= neg=` in cycles per block (neg a count) (busy: from one callback's start to the next's; out: busy minus that block's `cb`, which includes this image's own probe tail -- the block end after `cb`'s stamp: the guard, the WIN window, the sections and `cb_profile`'s per-block accumulation; tail: that tail, stamped as the callback's last statement; ext: out minus the tail, the time outside the callback without the probe -- USB, SysTick, the audio interrupt's entry and exit, and the callback's code ahead of its `cb0` stamp; neg: the blocks whose split saturated at 0 -- busy under `cb`, or out under the tail -- so their out / ext are not figures; a jump that held two callbacks is not counted). It changes what the foreground does while idle, which moves the block-rate artifact (`SHELL_IDLE_FILL`), so recordings of this image are not compared by level with plain images. `TOG <bit> <0\|1>` sets a bit of `spky::probe::toggles()`, which `Instrument::process` latches once per block (`engine/util/probe_toggles.h`, the bit table): `SHELL_REMOTE tog bit= v= word=`, and 200 blocks after the TOG's block (that block and the 199 after it are the switch-over) the maxima reset, `SHELL_REMOTE tog settled word= gen= rst`. A TOG during a run re-settles it for those 200 blocks (or until the run's own settle ends, if that is later) under a new gen, which the settled line names: `tools/run_stats.py` follows that gen and drops the frames it had counted before the TOG. Candidates use bits 0-29; bit 30 repeats the last `LATE` on every block and bit 31 stops consulting the overrun guard (its streak restarts whenever a TOG flips the bit), so together they saturate the callback on purpose (bit 30 alone trips the guard, which then stops the burn until it re-arms itself 500 blocks later and trips again; with bit 31 too nothing stops it and the board needs BOOT + RESET by hand) -- `tools/remote_run.py` sets the word it wants before every run (the board keeps it across runs) and `run_stats.py` reports a counted frame with another word as `ToggleMismatch`; it makes a run void, with a `ProbeBits` error and a non-zero `remote_run.py` exit, when either bit is set in a counted frame's `tog=`. `LATE <k>` burns k x 1000 cycles in the callback after the tick and before `process()` -- nothing while the guard is tripped, and a LATE that arrives then is dropped: `SHELL_REMOTE late k= blk=`. `SHELL_REMOTE on build=<hash> measure=1 tog=<word>` | `tools/remote_run.py`, the `SHELL_*` lines | spec `2026-10-29-cpu-hunt-remote-design.md` §5.3-5.5, plan Task 6 |
| `+ SHELL_SD=1` (clean build; with `SHELL_REMOTE=1` and `SHELL_RAW_SPREAD=1`, not with `SHELL_REMOTE_MEASURE=1`; the Makefile stops otherwise) | the SD card bring-up on `J_SD` (SDMMC1, 4-bit, 50 MHz; libDaisy's `SdmmcHandler` + FatFs, which only this image links). The bus clock stops between transfers (`clock_powersave`, printed as `ps=1`): left running, libDaisy's default, it raised SENSE_2/3's idle raw spread about 15× (`reva-bring-up.md` 11.2, fault R5). Once, right after the listener starts (audio running, so `BOOT` works if the card hangs): mount `0:`, delete the `FFSDTEST.BIN` an earlier image left (the Daisy bootloader scans the root for a `.bin` to start, so the test file is now `FFSDTEST.DAT`), list the root, verify the `FFSDTEST.DAT` an earlier boot left, write it again (8 MiB in 32 KB calls, a hash of the word index), read it back and compare every word. Then, in place of the report loop's `Delay(500)`, a stream: while the raw window counter `w` has `(w / 10)` odd, the pass reads the file in verified chunks (wrapping) until its 500 ms are up, else it waits. The on-phases rotate through three arms (test A3, spec `2026-10-31-sd-use-cases-tests-design.md`): on-phase `k = w / 20` (counting the odd phases `(w / 10)`) is `sdram-16` when `k % 3 == 0` (16 KB chunks into the SDRAM buffer), `axi-16` when it is 1 (16 KB chunks into a buffer in AXI SRAM `.bss`), `sdram-32` when it is 2 (32 KB chunks into the SDRAM buffer, the 11.2 pattern). The AXI buffer is 16 KB, not 32, because AXI SRAM had 30 088 B free and 32 KB overflowed it by 2 680 B; two arms alone would therefore have differed in location and chunk size at once (moderator correction 2026-10-31). Now `sdram-16` against `axi-16` differs in location alone and `sdram-16` against `sdram-32` in chunk size alone, which `read_sd.py` reports as two contrasts. `buf=` and `chunk=` on the line name the arm. No pot hold in this mode. Lines on the first pass and every 10th: `SHELL_SD mount=<FRESULT> fs= total_mib= free_mib= bus=4 mhz=50 ps=1`, `SHELL_SD root=<n> bin=<k> names=<A,B,...>` (n: entries in the root; k: files ending in `.bin`, any case, which fail the card verdict; names: the first whole 8.3 names, cut to 72 characters), `SHELL_SD prev=none\|ok\|bad\|skip fr= off=`, `SHELL_SD write kib= us= kib_s= worst_us= fr=`, `SHELL_SD verify=ok\|bad\|skip kib= us= kib_s= worst_us= fr= off=` (us: inside the `f_write` / `f_read` calls only, `f_close` included in the write; worst_us: the worst single call; off: the first bad byte); every pass `SHELL_SD_S w= on= mode=stream [buf=sdram|axi] chunk= kib= ms= kib_s= worst_us= bad= fr=` (buf: the buffer this pass read into, absent when idle, and absent on captures from before the alternation, which read SDRAM; chunk: KiB per `f_read`, 16 or 32, 0 when idle, absent on captures from before the three arms (there SDRAM read 32 KB and AXI 16 KB); bad: chunks that failed the compare; fr: the stream's first error, which stops it; at most 119 of the 128 log bytes). The FatFs objects sit in one 32-byte-aligned block in AXI SRAM and the AXI transfer buffer is `alignas(32)` with a size that is a multiple of 32, the SDRAM one likewise, so the driver's cache invalidate never reaches a line the audio interrupt writes. The AXI buffer grows `.bss` by 16 384 B (SRAM 231 320 to 247 704 B of 261 408). Never touches QSPI, and the listener never saves the panel state (`sd_probe.cpp`) | `read_sd.py` (on a `read_play.py` recording: card verdict, stream rate, the raw spread per sense pin streaming against idle; and, from `SHELL_PLAY_WIN` frames on a `SHELL_CB_WINDOW` image, the callback by phase -- idle, sdram16, axi16, sdram32: frames, mean of the per-frame `sum / n`, p99 and max of `win`, each frame assigned to the latest `SHELL_SD_S` line, the first frame after every phase change and `n=0` frames dropped; verdict printed, not in the exit code: each of the three arms' mean within 9 600 cycles of idle's, no `win` over 945 000, and every class has frames; the contrasts `location (axi16 - sdram16)` and `chunk (sdram32 - sdram16)` are printed, not judged) | spec `2026-10-31-sd-bring-up-design.md`; `reva-bring-up.md` §11; A3 in `2026-10-31-sd-use-cases-tests-design.md` |
| `+ SHELL_SD_PROBE=<mode>` (default `stream`: the row above, unchanged; any other value needs `SHELL_SD=1`, the Makefile stops otherwise; values `stream burst rtail wtail bank buffer duplex patch`, each with its pass) | the SD use-case tests' probe mode, one switch for the board tests A1 and after. `write_shell_sd_probe.py` writes the value as `shell_sd_probe.h` while the Makefile is parsed and deletes `sd_probe.o`, `panel_scan.o` and `wt_bank_d2.o` when it changes, so two switch positions never share an object (a clean build is still the habit). **`burst`** (test A1, fault R5): the pass follows `burst_phase()` of `sd_schedule.cpp` over the raw window counter: phase `(w / 10) % 12`, even phases idle, odd phases one verified 32 KB `f_read` of `FFSDTEST.DAT` every 83 ms (phases 1, 3, 5, about 395 KB/s) or 41 ms (7, 9, 11, about 799 KB/s), wrapping; between reads the pass waits with the bus clock stopped. The three phases of each rate carry a tail of 0, 1, 2 blocks. **The pot hold:** the foreground sets `g_sd_seen` before every transfer (and `g_sd_busy` for its duration, and `g_sd_seen` again when it returns), the audio callback decides once per block (`sd_hold_block()`, `SdHold`) whether the block's pot readings are dropped -- a block that saw a transfer, and `tail` blocks after it -- and a dropped block's readings reach neither the raw min/max window, nor the calibration pair, nor the pot filter. What stays is what the test judges against the noise floor. Every pass `SHELL_SD_S w= on= mode=burst per= tail= kib= ms= kib_s= worst_us= bad= fr= held= hmax=` (`on`, `per`, `tail`: the phase the pass started in, `per` and `tail` 0 when idle; `ms`: the time inside the `f_read` calls, so `kib_s` is the card's rate while it transfers; `held`, `hmax`: blocks dropped in this pass and the longest run of them, of the 250 blocks a pass holds; `fr` sticky, `on=0` from the pass after an error). **`rtail` and `wtail`** (tests C1 and C2, the latency tails that size the streaming and recording ring buffers): 10 min per kind, one pass is still 500 ms. `rtail` first makes sure `FFSDBIG.DAT` (512 MiB, the bring-up's pattern) exists -- missing, not 512 MiB, or a last chunk that does not match the pattern means it is written again, spread over the passes (about 70 s, `SHELL_SD_H fill mib=<64..512> ms= fr=` every 64 MiB; a reset mid-fill leaves the size of the last sync, which counts as short; libDaisy's `_USE_EXPAND` is 0, so no `f_expand`: the file is written in sequence) -- then reads 32 KB, verified: `seq` sequentially (wrapping), `rand` at random 32 KB-aligned offsets (xorshift32 seeded from the DWT count), `randfs` the same through FatFs's fast seek (a 256-DWORD CLMT in AXI `.bss`; `SHELL_SD_H clmt at=<pre\|randfs> frags= dwords= cap= fr=`: `dwords = 2 + 2 x frags`, so `frags=1` means the file is contiguous; `at=pre` is printed once right after the file is known good (`fill have=1`, or the fill's end), before `seq` and `rand` read it, and `fr=17` (not enough core) still carries the needed size in `dwords`, any other failure prints `frags=0 dwords=0`). `wtail` truncates `FFSDW.DAT` and writes 32 KB: `w16` at 192 KB/s, `w24` at 288 KB/s, `wmax` as fast as the card takes it, wrapping to 0 before the FAT32 4 GiB limit (`fill` and `setup` in the line format are failures before the first kind, not phases). The transfers are back to back unless the build constant `kTailBurst` (top of the tail section in `sd_probe.cpp`, with `kTailHoldTail` and `kTailBurstMs`) says A1 passed: then `rtail` reads one chunk per 41 ms, and the pot hold is on with A1's tail for `rtail`, `w16` and `w24` (these two keep their own rate periods); `wmax` is always back to back and unheld, and its `pat=` says `b2b`. With the hold on, every card access of those kinds is marked, not only the transfers: the FAT walks of `f_lseek`, `f_open`, `f_close`, `f_sync`, `f_stat`. The constants are set from A1's result row (2026-11-01, `docs/hardware/sd-use-cases-measured.md` section 3): `kTailBurst = true`, `kTailHoldTail = 0`, `kTailBurstMs = 41`. Every 10 s per kind three prints with one `seq` (the 16 counts do not fit one 128-byte line): `SHELL_SD_H kind=<seq\|rand\|randfs\|w16\|w24\|wmax> seq= n= worst_us= seek_worst_us= fr= bad= pat=<burst\|b2b>`, then `... seq= b0=<buckets 0-7>` and `... seq= b1=<buckets 8-15>`. The counts are of that interval; bucket `i` counts the transfers that took `[2^i, 2^(i+1))` x 64 us (bucket 0 everything under 128 us, bucket 15 open); `worst_us` is the worst `f_read`/`f_write`, `seek_worst_us` the worst `f_lseek`; `fr` is the first failure, sticky (`-2` a short transfer, `-3` no card-test file to start from; a failure before the first kind prints as `kind=fill` (the rtail fill and the early CLMT look) or `kind=setup` (`-3`), and `read_sd.py` reports it under that name), after which nothing is transferred and the lines keep saying why. After the last kind `SHELL_SD_H done phases=3` every 10 s. **`bank`, `buffer` and `patch`** (tests D1, D2, D4): one card operation now and then, run whole inside one pass (the buffer's take seconds, so that pass is longer than 500 ms; the others are padded to 500 ms), one line per operation. Every transfer is **16 KB** (A3, 2026-11-01: 32 KB reads cost the callback more than 16 KB reads on every workload; SDRAM against AXI had no consistent effect). Every card access, `f_open` to `f_close` and `f_sync`, is marked for the pot hold with A1's tail of 0, and `held=` counts the blocks it dropped during that operation. `fr` is sticky (`-2` short transfer, `-3` no card test or no record, `-4` a load that did not compare), after which nothing runs and `SHELL_SD_<K\|B\|P> stop fr=` comes every 10 s. **`bank`** (D1): a second wavetable slot in `.d2_bss` (`wt_bank_d2.cpp`, `wt_bank_slot()`, this image only); on the first pass the factory bank is written raw (int16 LE, `kBankSamples`' layout, 65 024 B) to `FFBANK.WTB` (`SHELL_SD_K export kib= us= worst_us= fr=`); then 10 s phases, idle and loading in turn, and in a loading phase every 2 s the file is read (through the SDRAM buffer) into the slot the engine does not play, compared with `kBankSamples` and handed over; the audio callback swaps it in with `wt::set_bank()` at the top of its next block (`sd_bank_block()`, first thing in `panel_scan_tick()`), and no load starts while a swap is pending: `SHELL_SD_K load_us= worst_us= cmp=<ok\|bad> held= fr= slot=`. Both slots hold the factory bank, so a swap is inaudible by construction (whether a swap between different banks clicks is a feature question). **`buffer`** (D2): a 16.1 MB scratch in `.sdram_bss`, one part's `SampleBuffer::Frame` array in size (never the live buffer); the cycle f32 save, f32 load, s16 save, s16 load, 10 s idle after each: the scratch filled with `pattern()` as float bits and written raw to `FFBUF.F32`, cleared, read back and compared word by word; then filled with the pattern mapped to [-1, 1), written as int16 per channel (`lrint(x * 32767)`) to `FFBUF.S16`, cleared, read back and converted to float, every sample within 1 LSB of the quantised source: `SHELL_SD_B fmt=<f32\|s16> op=<save\|load> ms= worst_us= held= fr= cmp=<ok\|bad\|-> off=` (`off` the first bad byte of the file). **`patch`** (D4): `persist_latest()`'s record (QSPI, read memory-mapped, never written: the image links no save path, `check_images_build.py` holds that) copied to `PATCH.FFP` with `f_sync`, read back and compared, 100 times, one per second; the file stays on the card as D5's backup: `SHELL_SD_P i= write_us= sync_us= read_us= cmp= seq= held= fr=`, then `SHELL_SD_P done n= ok=` every 10 s. **`duplex`** (D3, idea 2 and master recording end to end): two rings in SDRAM, the read ring `kReadRing` = 1152 KB (one foreground thread serves both rings, so the read ring has to outlast the longest blocking call of either stream: C2's worst write stall of 1.97 s as well as C1's read tail, a 32 KB ring at 384 KB/s, and the report loop's prints between passes; 1152 KB holds 3.0 s at 384 KB/s, and that cover holds because the top-up reads keep the ring near full -- from half it would last 1.5 s) and the write ring `kWriteRing` = 1152 KB (the largest ring C2 printed over all patterns and runs: one ~2 s card stall in a 16-bit run; a garbage-collection stall does not depend on the sample format); C1/C2, board session 2, 2026-11-01. Every block the audio callback (`sd_duplex_block()`, called from `panel_scan_gate()` after the boot gate, so inside the measured callback) takes 96 stereo float frames (768 B, 384 KB/s) out of the read ring and sums them as words into a volatile checksum (not played), and puts the output as 24-bit packed stereo (576 B, 288 KB/s) into the write ring; a block either ring cannot serve whole is an underrun or an overrun and is skipped. The foreground refills the read ring from `FFSDBIG.DAT` (left by `rtail`'s fill, opened read-only; missing, the mode stops with `fr=4`, FR_NO_FILE) and drains the write ring to `FFREC.DAT` (truncated at the start), one 16 KB transfer per turn of the pass's loop: a read while the read ring is below half (the emergency, ahead of everything), else a write while at least 16 KB is queued, else a top-up read while a chunk fits, else a 1 ms wait -- so the write ring runs near empty and the read ring near full, its steady level; `FFREC.DAT` is synced (`f_sync`, inside the hold) every 4 MiB written, and the sync's time is included in `worst_w_us`; both files wrap (the read at the file's last whole chunk, the record before 4 GiB). One FatFs and one bus serve both, so a stalled write stops the refills too, which the read ring's size covers. The first pass opens both files and fills the read ring (72 reads) before the callback starts. Every card access is marked for the pot hold with A1's tail of 0. Every pass `SHELL_SD_D w= under= over= rfill= wfill= worst_r_us= worst_w_us= held= fr=` (under, over: blocks of this pass; rfill: the read ring's lowest fill this pass, wfill the write ring's highest, in bytes; the worst f_read, and the worst f_write or f_sync, of the pass; held: blocks the hold dropped; fr sticky, -2 short transfer, -3 no card test, after which nothing is transferred and the callback stops counting; 121 of the 128 bytes at realistic widths) | `read_sd.py` (a duplex capture is detected by its `SHELL_SD_D` lines: `duplex_stats()` -- the totals of under and over, the read ring's minimum and the write ring's maximum fill, the worst calls, the held share; a line cut short is counted as malformed and left out; the pots as the burst mode's (`burst_summary()` over the raw windows after the first pass, with A1's verdict: none over its band, none over `kPotTouch`); the callback over the `SHELL_PLAY_WIN` frames after the first pass's (frames, mean, p99, max, the click line); exit 0 when the card test passed and the rings had 0 underruns, 0 overruns and no `fr`; the pot and callback verdicts are printed, not in the exit code, and the duplex mode has no idle phases, so A3's 1 % callback comparison is made against a separate no-stream run of the same workload, not inside the capture; a bank, buffer or patch capture is detected by its `SHELL_SD_K`/`_B`/`_P` lines: `bank_stats()` -- every load `cmp=ok`, `buffer_stats()` -- both formats saved and loaded, every load `cmp=ok`, a bad one named with its `off`, `patch_stats()` -- 100 of 100; in all three no `fr` and no stop line, exit 0 when that and the card test pass; the callback is priced by operation, `ops_by_phase()`: the frame right after an operation line is busy, every other frame idle, frames before the first operation nobody's, the verdict A3's -- busy mean within 9 600 cycles of idle, no win over 945 000 -- printed, not in the exit code; a tail capture is detected by its `SHELL_SD_H` lines: `tails(lines)` joins the three prints of an interval and merges the intervals of a kind -- buckets and `n` add, worst is the max -- with p99.9 (the upper edge of its bucket, cut at the worst) and the ring size `2 x worst x rate`, 384 KB/s for reads and 288 KB/s for writes, rounded up to 32 KB; an interval with `fr` or `bad` is an error of its kind and is not merged, one with a lost bucket line is counted `incomplete` (its worst still counts); exit 0 when the card test passed, every kind of the mode has merged intervals and none has an error; the pass criterion, two runs within 2x on the worst call, compares two captures and is left to the result row). A burst capture is detected by `mode=burst`: classes keyed by `(on, per, tail)`, each with its own windows only, the first window of a phase and the card test's window not judged; per class and sense pin the worst and median kept spread, the pots over their pin's band and over `kPotTouch` (144), the held share; a class with `fr` or `bad` is reported as `error`, not averaged, and exits 1) | spec `2026-10-31-sd-use-cases-tests-design.md` section 5, A1 |
| `+ SHELL_RGRAIN=<1\|2>` (clean build; with `SHELL_REMOTE=1`, not with `SHELL_SD=1` or `SHELL_REMOTE_MEASURE=1`; the Makefile stops otherwise; default 0) | the reverb grain layer of tests B1 and B2, **throwaway measurement code, not a feature**: up to 8 sampler grains (`spky::Grain` unchanged, `rgrain.cpp`, compiled with the engine's fast-math flags) play a generated 2 s stereo sample in SDRAM (an exponential sine sweep 100 Hz to 4 kHz plus white noise, peaking at -12 dBFS together; a fixed, well-mixed xorshift32 seed) and are summed into the reverb input through `Instrument::set_reverb_inject()`, which exists only under `-DSPKY_PROBE_REVERB_INJECT` (this switch adds it; `write_shell_rgrain.py` deletes every object of the build directory on a flip, and `Instrument::process` of every other image is instruction for instruction the one before). Each grain: 100 ms, attack and decay a quarter each, a random start inside the sample, ratio 1, centred, respawned in place when it ends; staggered at boot by an eighth of a grain. The layer runs in `panel_scan_tick()` right after the scan's step (whose read and next select must stay one block apart) and ahead of `process()`, inside the measured callback; grains past `n` are not processed, `n = 0` hands the engine no buffer, and a block the overrun guard silences runs no grains. **1** (B1): `n = rgrain_n(frame)`, the sequence 0, 8, 2, 4, 4, 2, 8, 0 per 20 frames. **2** (B2): while `rgrain_cap_on(frame)` (off and on per 60 frames, off first) `n = rgrain_grant()` from the previous block's callback cycles, its grant and whether it was silenced, budget 920 000 and `kRgrainCycles` per grain (`rgrain.h`, 16 400 from B1's board slope), at most 8; else 0. The frame is the `SHELL_PLAY_WIN` window: the foreground counts one per WIN line, the callback latches it in the block that resets the window, so `n` is constant over exactly the window's blocks. Right after every `SHELL_PLAY_WIN`: `SHELL_RGRAIN mode=<1\|2> n=<fixed n, or -1 in mode 2> cap=<0\|1> granted_sum= blocks= swing= rms_x1e6=` (granted_sum: `n` summed over the window's blocks; swing: the largest change of `n` from one block to the next, so B2 shows whether the cap oscillates; rms_x1e6: the rms of the layer's output over the window x 10^6; at most 108 bytes) | `read_rgrain.py` (B1: per workload and `n` the mean of the per-window `sum / n`, a least-squares slope against `n` with one intercept per workload, the same over the first and the second half of each cell's frames in time order, the verdict halves within 10 % of each other, and per workload the room in grains to 945 000 at the N=0 mean, p99 and worst block; tripped frames are left out. B2: per workload and cap the frames, worst `win`, mean, guard trips (`SHELL_REMOTE guard tripped` lines, once per `blk`) and the distribution of the per-frame mean grant, the verdict `worst(cap) <= worst(off) + kRgrainCycles` (or `--slope`) and `trips(cap) <= trips(off)` on every workload. Both: `rms_x1e6 > 0` exactly when `n > 0` (mode 1) or `granted_sum > 0` (mode 2). Exit 0 when every mode in the capture passes) | spec `2026-10-31-sd-use-cases-tests-design.md` section 5, B1 and B2 |
| `+ SHELL_TAKES=1` (clean build; with `SHELL_PANEL_SCAN=1` on Rev A, not with `SHELL_SD=1`, `SHELL_REMOTE=1`, `SHELL_REMOTE_MEASURE=1`, `SHELL_RGRAIN` or a `SHELL_BOOT_PATCH`; the Makefile, or for the boot patch `take_card.cpp`, stops otherwise; default 0 until the board sessions pass) | **sampler takes on the SD card**: each deck's take survives a restart. **Card layout:** `/FIREFLOW/A0/TAKE.WAV`, `A1`, `B0`, `B1` -- two slots per deck, each in its own directory, each a RIFF/WAVE file (float32 stereo, 48 kHz) preallocated once at 16 132 104 B and from then on overwritten in place: a 4 096 B header block (RIFF, `fmt `, `fact`, the `ffsm` meta chunk with seq, frames, the slice map and a CRC-32, the `data` header at 4 088), the data from 4 096, a `JUNK` chunk to the fixed size (`take_file.h`). A computer plays the take as a WAV. **Boot order:** nothing touches the card before `StartAudio()`; the report loop starts the card work once the boot take is done (the boot-only listener is up, so a hung card still leaves `BOOT` working): mount with the bus clock stopped between transfers, create the directories and any missing slot (all-zero header, so it reads invalid), log the worst slot's fragments, then per deck: begin a load (the deck plays empty, REC locked out), read both headers, load the newer valid slot back to back in 16 KB pieces while folding the CRC, the other slot on a mismatch, hand frames and slice map to the callback through the mailbox (`take_block()`, top of `panel_scan_tick()`), seed the save policy. A deck has 10 s (5 000 blocks) to load; past that it stays empty and saves stay off. **Saving** (`take_policy.h`): 5 s after a deck's content generation last changed and it is not recording, to the slot it did not load from: header block with seq 0 and `f_sync`, the data in 16 KB pieces one per 40 blocks (80 ms; 42 ms held the pots on more than 10 % of a save's blocks, board session A) straight from the SDRAM buffer, the slice map, `JUNK`, the final header, `f_sync`; any REC, clear or new content aborts it (the slot stays invalid, the other one loads); three failed saves in a row stop saving for the session. Every card call is marked for the pot hold (`sd_hold.h`, tail 0). **SHIFT + REC A / B clears that deck** in every play image (O(1), the written-frame watermark), and 5 s later the empty take is saved. Lines on the first pass and every 10th: `SHELL_TAKE mount fr= mk= frags= sdram_align= saves=<on\|off> fails=`, per deck `SHELL_TAKE load deck= slot= seq= frames= ms= crc=<ok\|bad\|-> src=<card\|empty\|deadline\|rejected\|nomail>`, and for the latest save `SHELL_TAKE save deck= slot= seq= frames= ok=<run\|1\|0\|abort> fr= n=<ok>/<fail>/<abort>` plus `SHELL_TAKE save_t ms= worst_us= held= blocks=` (held: blocks the pot hold dropped during that save). FatFs adds about 34 KB of code to SRAM_EXEC (9 580 B free, against 44 096 in the plain play image) | the `SHELL_TAKE` lines | spec `2026-11-06-sampler-takes-on-sd-design.md`; plan `2026-11-06-sampler-takes-on-sd.md` Task 8 |
| `+ SHELL_TAKES_STRESS=1` (with `SHELL_TAKES=1` and `SHELL_RAW_SPREAD=1`) | the takes' hands-free probe image (plan Task 9): if deck A loads empty, a 10 s xorshift pattern (±0.5) is written into its buffer and restored without markers, and the CRC is timed over it once (`SHELL_TAKE crc sw_ms= kib=`); a save of deck A is forced every 30 s regardless of the generation, and after each save the slot is read back, header and data, and compared with the buffer (`SHELL_TAKE cmp=<ok\|bad> ok= bad=`); the raw windows (`SHELL_PLAY_R`) let the pots be judged as A1 judged them | the `SHELL_TAKE` and `SHELL_PLAY_R` lines | plan `2026-11-06-sampler-takes-on-sd.md` Task 9 |
| `SHELL_REC_SNAP=0` (default 1, every image) | **REC on the bar** off: no rings, and REC starts and stops at the press, as before. With the default 1 each deck gets a one-beat ring in SDRAM (`g_rec_ring`, 2 x 72 128 frames = 1.15 MB; `.sdram_bss` 37.7 MB against 36.6 MB without) and `main.cpp` calls `set_rec_snap(true)`: a REC press in the first beat after a bar line records from that line, a press in the last beat waits for the next line (the REC lamp blinks at 8 Hz meanwhile), anything else acts at the press; the writer runs one beat behind the input. A bar is 4 transport beats. The snap stands down at a beat longer than 1.5 s. TEMPO lights beat 1 at full and the other beats at 0.35 while it acts. The A/B image for the board session | none | spec `2026-11-07-sampler-records-other-deck-on-the-bar-design.md`; plan `2026-11-07-sampler-records-other-deck-on-the-bar.md` Task 8 |

The probe switches are mutually exclusive; the Makefile refuses a
combination that makes no sense. Older switches still in the Makefile —
`SHELL_SELFTEST`, `SHELL_CPU_PROBE`, `SHELL_MUX_PROBE`, `SHELL_IDLE_FILL` —
belong to the August engine-on-board work above.

**Two results from August still hold and still steer the design.** The mux
scan goes **in the audio callback**: it costs less than the CPU measurement
resolves, and a foreground scan raised the block-rate tone by 7.3 dB while
the callback left it unmoved (2026-08-23,
[`docs/bench/2026-08-23-978cbaf-shell-mux-placement.md`](../docs/bench/2026-08-23-978cbaf-shell-mux-placement.md)).
And the engine's CPU reserve on this board is **~2.9 points**, measured
directly (`docs/bench/2026-08-19-3def5d5-feed-axi-o2-patch_sm-usb.md`) — no
Seed number may stand in for it.

**What the coupon has settled** (details in the write-ups): the ADC clock is
6.146 MHz, not the 12.29 MHz libDaisy's comments imply; a channel change
settles within 2.0–4.8 µs at pot impedance, measured on real pots; and a
channel read once per audio block at the working sampling rung reads a pot up
to ~650 counts low, which the 387.5-cycle rung removes at every wait.

**And the scan budget is done** (arithmetic,
[`docs/hardware/scan-budget.md`](../docs/hardware/scan-budget.md)): the long
rung is not needed. The ~650 counts come from converting after an idle. The
pattern this shell already runs never idles: libDaisy's free-running DMA,
twelve channels, `SPEED_16CYCLES_5`, `OVS_32`. It reads at pot impedance what
the long rung reads, and it fits one mux step per block, written in the
callback and read one block later, with ~300 µs to spare. Full sweep 64 ms on
the 16:1, 48 ms on the 8:1.

**Next, in order:**

1. **Part 1 of the panel scan is done.** Spec
   [`docs/superpowers/specs/2026-09-28-coupon-panel-scan-design.md`](../docs/superpowers/specs/2026-09-28-coupon-panel-scan-design.md),
   measured on the coupon and written up in
   [`docs/hardware/scan-measured.md`](../docs/hardware/scan-measured.md).
   Board session 2 played `SHELL_PANEL_SCAN` on the coupon, and RV2, RV4 and
   RV6 all moved the engine audibly, and all three reached both stops (RV4's
   low stop in a later read the same day). **Part 2 (P6a) is built**: the
   Rev A scan, the generated table (70 rows at P6a, 73 since the 9 mm panel pass; keyed by global mux 0-9 plus
   channel, unique; the sense pin rides along as a host-tested check field),
   35 pots sending, the four keys on the 165, and the span calibrated from
   two channels. Code space is tight: `SRAM_EXEC` is 99.10 % on the coupon
   play image and 99.35 % on the Rev A play image. The coupon session
   (2026-10-03, `docs/hardware/scan-measured.md`) passed checks 1–3; check 4,
   D8/D9 as ADC_12/ADC_11, is deferred to P7 bring-up by decision.
2. **Skipped on the coupon, by decision (Bastian, 2026-09-28):** round one's
   four RV4 cases (`SHELL_XTALK_RV4=1`) — the scan check already read every
   channel clean in the real pattern, with the engine running — and a second
   populated board, which is worth building only once a control-PCB decision
   hangs on the LED-word finding (`crosstalk-measured.md` row 7). Both remain
   runnable; neither blocks anything.

**The switch headers are written while the Makefile is parsed, not by a
rule** — with a rule, the build produced two byte-identical images for two
switch positions on 2026-08-23, because make has one-second resolution here
and the header landed in the same second as `main.o`. The reasoning sits in
the Makefile above `SWITCH_HEADERS`; whoever tidies it away reopens a
measurement trap. `cmp` two switch positions before flashing either.
