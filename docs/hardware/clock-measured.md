# The CLOCK jack on Rev A, measured

2026-12-29, Rev A #1, Bastian's external clock on CLOCK, RESET open. Image:
`SHELL_CLOCK_PROBE=1` on the play flags, read by `shell/read_clock.py`.

## The source

About 113.14 BPM, a 50 % square (266 ms high). Its periods take only the values
528.34, 529.35, 530.36 and 531.37 ms: it runs on a tick of about 1.01 ms.
Against a straight line its edges wander by 1.5 to 2.0 ms rms. That is in the
source and no firmware here removes it.

## Edges stamped by block (before)

255 edges in 75 s and 60 s, every one a pulse, no loss, no RESET edge: the
pending bits latch with CPUIMR1 unmasked and the NVIC line off.

- Tempo right to 0.01 BPM on the mean, steps up to 0.107 BPM.
- Beat correction at each pulse 1.26 ms rms, -2.25 to +3.00 ms.

## Edges stamped by the timer capture (after)

PG13 is `HRTIM_EEV10` as well. 245 edges in two runs, every one with an age.

- The captured time agrees with the pin watched by the foreground to 0.24 us
  peak to peak (offset 2.3 us, mostly the watch loop's bracket).
- The block grid itself: the take jitters by 10 us peak to peak.
- Tempo steps up to 0.081 BPM. Beat correction 0.82 and 0.76 ms rms.

The runs are not the same stretch of the source, so the fair comparison is the
132 captured edges of one run replayed on the desktop through both ways:

| | beat error mean | rms | tempo step max | correction rms |
|---|---|---|---|---|
| by block | -0.96 ms | 0.75 ms | 0.107 BPM | 1.18 ms |
| by capture | 0.00 ms | 0.47 ms | 0.081 BPM | 0.84 ms |

What is left is the source's own wander. With a perfect source the beat error is
within 0.02 ms (`tests/test_edge_age.cpp`).

## Output latency: nothing to add

A block's samples leave one block (2 ms) after the callback that wrote them.
The control tick at the top of that block already moves the beat on by one
block, so the two cancel: on the desktop a STEP deck's notes leave the audio
buffer within 0.03 ms of the source's edge (same test file, which goes red if
either side moves). Not included, and not measured: the codec's own filter
delay, 17.4 or 20 samples in the PCM3060 datasheet, about 0.4 ms.

## The edge (2026-12-30, by ear)

The falling edge at the pin is the right one. Source: a Qu-Bit Bloom v1, whose
Clock Out is a 50 % square, so a swapped edge would sit half a beat off; with
Bloom's kick on its own clock FireFlow sits on the kick (Bastian).

A trap on the way: pressing Bloom's RESET had moved its sequence off its own
Clock Out, and FireFlow followed the clock 167 ms (0.246 beat, sd 0.9 ms) behind
the kick. A kick from the source's sequencer proves nothing about the edge
unless that sequencer is on the clock it sends.

## Not shown

- RESET's edge. It goes through the same kind of input, but nothing was patched.
- The output against the jack in one recording (needs clock and audio on two
  inputs), the input threshold, a 1 ms trigger.
