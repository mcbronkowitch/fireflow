# ZAP: board measurements

Rev A #1, 2026-12-23. Plan
[`2026-12-22-zap-rhythm-engine.md`](../superpowers/plans/2026-12-22-zap-rhythm-engine.md)
Tasks 8 and 9, method of [`cpu-hunt-measured.md`](cpu-hunt-measured.md) §4 and
§7. The board printed every cycle count below. Budget 960 000 cycles per
96-sample block, clicks from about 945 000.

**Result: ZAP is the cheapest engine that makes notes. Its engine section costs
34-68 k cycles per block where SYNTH costs 147-174 k. No ZAP patch came closer
to the click line than 864 k (848 k before the developing rhythm, §8). All gates of Task 9 pass.**

## 1. Setup

Asked whether to flash ZAP on Rev A and measure the load, Bastian answered
*"das board hängt an usb und ist außerdem per audio am apollo usb in 1+2
angeschlossen"*. Nobody touched the panel during the runs.

Clean builds of commit `435210b`, flashed remotely as pairs, QSPI first:

- measurement image, `SHELL_PANEL_SCAN=1 SHELL_KEYS_NC=1 SHELL_REMOTE=1
  SHELL_REMOTE_MEASURE=1`: the sections in §2. It runs about 55 k above the
  others.
- listener image, the same without `SHELL_REMOTE_MEASURE`: the block times in §3.
- the listener image of `81b835a`, the commit before ZAP was merged: the
  comparison in §4.
- play image, `SHELL_PANEL_SCAN=1 SHELL_KEYS_NC=1`: what stays on the board.

18 workloads were added (`tools/add_zap_workloads.py`, ids 326-343). Each is a
heavy vector of the CPU hunt with one deck turned to ZAP. `hot` also sets DENS,
STEPS, RAND and COLOR to full, so every step is a hit that is mutated and
morphed. The measurement image ran 12-20 s per workload, mostly two rounds; the
listener image 15 s, one round.

## 2. The engine section

Mean cycles per block of the ZAP deck's engine (`ae` / `be`), against the engine
it replaces in the same vector:

| workload | GLTCH | SQSH | ZAP | SYNTH there |
|---|---|---|---|---|
| 330 ZAP + SYNTH, knobs of 108 as they were | 0.46 | 0 | 47.7 k | 164.8 k (108, deck A) |
| 326 hot | 0 | 0 | 57.3 k | |
| 327 hot | 1 | 0 | 63.3 k | |
| 328 hot | 0 | 1 | 58.5 k | |
| 329 hot | 1 | 1 | 64.1 k | |
| 332 FLOW, a held kick | 0 | 1 | 59.0 k | |
| 333 FLOW, hot | 1 | 1 | 62.7 k | |
| 331 WAVE + ZAP, knobs of 127 as they were | 0.34 | 0.15 | 60.6 k | 174.3 k (127, deck B) |
| 337 WAVE + ZAP, hot | 1 | 1 | 68.0 k | |
| 334 ZAP + ZAP, hot | 1 | 1 | 63.7 k / 62.1 k | |
| 335 ZAP + ZAP, all pots at noon | 0.55 | 0 | 42.6 k / 33.7 k | |

- **GLTCH costs 5-6 k at full knob, SQSH about 1 k.**
- **One strike costs 17-18 k, and only in its own block.** Blocks with a PITCH
  step against blocks without one, everything else equal: +17.0 k (326), +18.4 k
  (327), +18.2 k (329). It is booked under modulation, not under the engine,
  because the control tick fires it. SYNTH's step costs nothing measurable there.
- No run tripped the overrun guard.

## 3. The whole block

Worst single block in the listener image:

| workload | p50 | worst |
|---|---|---|
| 331 WAVE + ZAP, knobs of 127 | 781 k | 848 k |
| 337 WAVE + ZAP, hot | 796 k | 844 k |
| 336 ZAP + WAVE, hot | 788 k | 809 k |
| 338 WAVE + ZAP on rnd8, hot | 787 k | 799 k |
| 340 SAMPLER + ZAP (from 99), hot | 735 k | 760 k |
| 341 BBD + ZAP, hot | 720 k | 750 k |
| 326-330, 332, 333 ZAP + SYNTH | 686-720 k | 738 k |
| 342 BODY + ZAP, hot | 720 k | 733 k |
| 343 FEED + ZAP, hot | 718 k | 727 k |
| 334 ZAP + ZAP, hot | 651 k | 667 k |
| 339 SAMPLER + ZAP (from 90), hot | 649 k | 660 k |
| 335 ZAP + ZAP, noon | 572 k | 596 k |

## 4. The other engines did not move

**Sound.** All 326 workloads of the hunt were rendered on the desktop through
the firmware's own control law, 6 s each, before and after the merge: every one
is bit-identical.

**Load.** The hunt's twenty hardest patches, 15 s each, once per image (90 and
127 more often). Median change of the p50: +2.9 k. The worst block after ZAP is
939 799 (90 SAMPLER_SYNTH_top1), before it 935 600.

- 90 read a p50 of 898-928 k before ZAP and 865-918 k with it, against 857 k in
  October (`cpu-hunt-measured.md` §8). ZAP did not cause that; the RATE and PACE
  windows changed in between, so the vector plays other material. **Its worst
  block is 5 k under the click line: the patch to look at first.**
- One round is a thin sample for single patches. 64 FEED_SYNTH_top2 read
  709 k, 746 k and 746 k in three runs of the same image.
- 169 BBD_SYNTH_rnd4 read 681 k once with ZAP, 786-801 k before it and 793 k in a
  second run with it (§7).

## 5. Memory

`reva_play`, clean build of `435210b`:

| what | where | size |
|---|---|---|
| `ZapEngine::process` | ITCM | 2180 B |
| `_strike` / `ZapGlitch::hit` / `zap_fence` | ITCM | 1250 / 924 / 828 B |
| eight kits | QSPI, copied to D2 SRAM at boot | 7296 B |
| two GLTCH rings | SDRAM | 512 KB |
| free in ITCM_HOT / SRAM_EXEC / AXI | | 6688 / 36 072 / 35 060 B |

The tightest image is `reva_play_takes_stress` with 32 B left in SRAM_EXEC.

## 6. The board afterwards

- It runs the play image of `a50710d` (§7). All 73 pots read as before.
- **The stored panel state was dropped once, as announced**
  (`SHELL_PERSIST src=init seq=0`, before: `src=flash seq=623`), because the
  parameter layout changed with the seventh ENG slot. What has no pot of its own,
  the MOD depths above all, is back at the factory value. The same pots therefore
  play 20-30 dB quieter than before.
- Audio through the Twin, inputs 1/2: the board plays. **ZAP itself was not
  recorded from the board**, because no deck stands on ZAP and nobody was there
  to turn the knob.
- The old image had printed `cb_max` 812 794 on this patch, the new one 780 986.

## 7. GLTCH with figures, commit `a50710d`

The same day GLTCH was reworked into rhythmic figures (spec section 7). Measured
again with fresh clean builds, 14 s per run:

| | first GLTCH (`435210b`) | figures (`a50710d`) |
|---|---|---|
| ZAP engine section, 327 / 329 / 333 | 63.3 / 64.1 / 62.7 k | 62.4 / 63.6 / 61.3 k |
| ZAP + ZAP, 334 | 63.7 / 62.1 k | 63.6 / 62.2 k |
| a strike in its block, 327 / 329 | 18.4 / 18.2 k | 17.9 / 17.9 k |
| worst block, listener image, 337 / 331 | 844 / 848 k | 848 / 845 k |

**The figures cost nothing measurable.** One cell plays at a time, as before, and
drawing a figure is lost in the cost of the strike.

Memory: `ZapGlitch::hit` 924 -> 2180 B plus 0.4 KB of helpers in ITCM (4896 B free
in `reva_play`, 192 B in `reva_remote_measure_dispatch`), the rings 512 KB -> 2 MB
of SDRAM. `reva_play_takes_stress` had overflowed by 288 B; compiling
`take_card_boot()` and `load_deck()` for size leaves 80 B free.

Captures: [`zap-2026-12-23-listener.csv`](captures/zap-2026-12-23-listener.csv),
[`zap-2026-12-23-sections.txt`](captures/zap-2026-12-23-sections.txt).

## 8. The developing rhythm, commit `e036181`

VARY develops the rhythm, steps can roll, GLTCH has Ghost, Rise and Ping (spec
`2026-12-23-zap-evolve-design.md`). Three workloads were added, ids 344-346: VARY,
GLTCH and everything of `hot` at full. Clean builds, the same three images.

Worst block, listener image, 14 s, ids 344-346 twice 30 s:

| workload | worst block |
|---|---|
| 344 `zap_zap_evolve` | 689 k |
| 345 `wave_zap_evolve` | **864 k** |
| 346 `sampler_zap_evolve` | 790 k |
| 337 `wave_zap_hot` | 833 k (848 k before) |
| 331 `wave_zap_swap` | 798 k (845 k before) |

**81 k below the click line of 945 k.** No guard trip in any run.

| measurement image | figures (`a50710d`) | developing (`e036181`) |
|---|---|---|
| ZAP engine section, 327 / 329 | 62.4 / 63.6 k | 63.8 / 64.1 k |
| ZAP + ZAP, 334 | 63.6 / 62.2 k | 62.2 / 65.1 k |
| a strike in its block, 327 / 329 | 17.9 / 17.9 k | 18.2 / 18.1 k |

Not measured by itself: the one step of development at the end of a pass. It is in
the worst blocks above.

Room: ZAP's code grew past two images. Moving the take images' main-loop code to
ITCM, taking ZAP's fence and filter update out of it and compiling the draw
helpers once left more than before: 396 B of SRAM_EXEC in the tightest image
(`reva_sd_buffer`), 808 B in `reva_play_takes_stress` (80 B before), 896 B of ITCM
in `reva_remote_measure_dispatch` (192 B before), 6016 B of ITCM in `reva_play`.

The board runs the play image of `e036181`.

Captures: the rows of `e036181` in the two files above.
