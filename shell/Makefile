# Die erste FireFlow-Firmware, die engine/ enthaelt. Auslieferbar gedacht,
# anders als bench/ -- deshalb KEIN USE_DAISYSP_LGPL hier (siehe unten).
#
# Modelled on bench/Makefile. (The repo root used to carry the upstream
# Spotykach firmware, which compiled no engine/ at all; it was removed on
# 2026-09-29, see docs/upstream-firmware.md.)

TARGET = shell

CPP_STANDARD = -std=c++17

LIBDAISY_DIR = ../lib/libDaisy
DAISYSP_DIR  = ../lib/DaisySP

# NICHT gesetzt, anders als in bench/Makefile: die Bench misst die
# LGPL-Module in Familie 2 und darf sie deshalb hereinziehen, weil sie nie
# ausgeliefert wird. Diese Firmware wird ausgeliefert. Geprueft, dass es
# reicht: engine/ inkludiert aus DaisySP nur Effects/{overdrive,
# sampleratereducer}.h, Filters/onepole.h, Utility/{dcblock,delayline,dsp}.h
# und Dynamics/crossfade.h -- alles im MIT-Teil (Effects/decimator.h
# inkludieren nur noch die Tests). Taucht hier je ein
# undefined reference auf einen LGPL-Typ auf, ist das eine Lizenzfrage und
# keine Build-Frage: dann gehoert der Aufrufer in engine/ geaendert, nicht
# diese Zeile eingeschaltet.
# USE_DAISYSP_LGPL = 1

# Same linkage as the bench, on purpose: that is what makes the bench's
# numbers say something about this firmware.
APP_TYPE = BOOT_SRAM
LDSCRIPT = ../alt_sram.lds

# Die Engine inkludiert DaisySP-Header relativ zu Source/ ("Effects/
# overdrive.h", "Utility/dsp.h"), also muss das Verzeichnis auf den Pfad.
# ../src/ ist fuer genau einen Header drauf: hw/board.h -- derselbe, den die
# Bench einbindet, und der einzige geteilte Code zwischen beiden Baeumen.
C_INCLUDES = -I. -I../ -I../src/ -I../engine/ -I../third_party/ -I../lib/DaisySP/Source/
# No -ffast-math / -funroll-loops on the libDaisy / shell side. A line
# `C_USR_FLAGS = -ffast-math -funroll-loops` stood here from the start, but
# libDaisy reads C_USER_FLAGS, so it never reached the compiler; the
# 2026-07-30 -O3 round found that and kept it that way (spec
# 2026-07-30-o3-lto-benchmark-design.md section 2), and every CPU figure in
# docs/bench/ older than 2026-10-30 is measured without the two flags. Turning
# them on is a measured round of its own: -ffinite-math-only can fold away the
# engine's isfinite/NaN guards. That round exists now as the SHELL_FAST_MATH
# switch below, which is ON by default since 2026-10-30 (class 2, nobody heard
# a difference): the shipping firmware compiles engine/ with
# -ffast-math -fno-finite-math-only, and math_guards.py checks the linked
# image. SHELL_FAST_MATH=0 gives back the plain flags this text describes.

# Dieses Board und nur dieses. Ein blankes -D ist hier zulaessig, obwohl die
# Bench fuer denselben Schalter einen generierten Header baut: dort ist
# BENCH_BOARD eine Make-Variable, die zwischen zwei Werten umgestellt wird,
# und ein bestehendes build/ wuerde ein veraltetes Objekt mit der Init des
# ANDEREN Boards relinken. Hier gibt es nichts umzustellen -- der Wert ist
# konstant, also kann er nicht veralten. Kommt jemals ein zweites Board in
# diesen Shell, wird daraus dieselbe Header-Konstruktion wie in bench/.
#
# Der Name sagt BENCH_, obwohl das hier Firmware ist. Das ist eine Altlast
# aus src/hw/board.h und stoert; umbenannt wird sie NICHT nebenbei, denn sie
# haengt an bench/main.cpp, anchor.cpp, Makefile, write_bench_board.py und
# run.py -- also an der Messkette, die gerade erst als bit-identisch
# nachgewiesen wurde. Eigener Commit, eigener Beweis.
C_DEFS += -DBENCH_BOARD_PATCH_SM

# The firmware drops the parameter-name strings (engine/param_table.h): nothing
# in shell/ reads ParamInfo::name, and the strings cost 752 B of SRAM_EXEC
# (measured) in a region the play images fill to the byte (spec 2026-10-02-rev-a-p6a-panel-scan-design.md
# section 6).
C_DEFS += -DSPKY_NO_PARAM_NAMES

# --- Selbsttest ----------------------------------------------------------
# Das Submodule hat keine Klinkenbuchse. "Macht es Ton" laesst sich deshalb
# ohne Verdrahtung nicht hoeren -- aber messen: der Shell laeuft seinen
# eigenen Ausgang eine Sekunde lang ueber einen Peak-Detektor und legt das
# Urteil auf die User-LED. Siehe main.cpp.
#
# Default AUS, und das ist der wichtige Teil: der Detektor sitzt IM
# Audio-Callback und kostet dort Zyklen. Task 6 misst genau an dieser Stelle
# den Shell-Aufschlag gegen 2,17 Punkte Reserve; ein mitgeschleppter
# Selbsttest wuerde in diese Zahl hineinlaufen. Wer misst, misst mit
# SHELL_SELFTEST=0 -- also mit dem Default.
SHELL_SELFTEST ?= 0

ifneq ($(filter $(SHELL_SELFTEST),0 1),$(SHELL_SELFTEST))
$(error SHELL_SELFTEST must be 0 or 1)
endif

# --- CPU-Sonde -----------------------------------------------------------
# Legt einen CpuLoadMeter um process() und meldet die Last ueber USB-CDC.
# Das ist das Verfahren, das Task 6 Schritt 7 ohnehin verlangt, hier schon
# gebaut, weil ein Stoerton auf der Blockrate ohne diese Zahl nicht zu
# beurteilen ist (shell/README.md, "Offener Befund").
#
# Default AUS, aus zwei Gruenden: der Meter kostet im Callback Zyklen, und
# USB-CDC kostet auf diesem Board zusaetzlich 6370 Zyklen pro Block (0,66 %,
# docs/bench/2026-08-07-transport-semihost-vs-usb.md) -- eine Firmware, die
# beides mitschleppt, misst sich selbst.
SHELL_CPU_PROBE ?= 0

ifneq ($(filter $(SHELL_CPU_PROBE),0 1),$(SHELL_CPU_PROBE))
$(error SHELL_CPU_PROBE must be 0 or 1)
endif

# --- Mux-Sonde -----------------------------------------------------------
# Drei Stellungen, nicht zwei: 0 aus, 1 der Scan IM Audio-Callback, 2 der
# Scan im Vordergrund, getaktet auf einen Schritt pro Block. Die Frage
# dieser Runde ist genau der Unterschied zwischen 1 und 2 -- deshalb muss
# derselbe Arbeitsumfang an beiden Stellen laufen und nicht ungefaehr
# derselbe. Plan:
# ../docs/superpowers/plans/2026-08-23-mux-scan-placement-probe.md
SHELL_MUX_PROBE ?= 0

ifneq ($(filter $(SHELL_MUX_PROBE),0 1 2),$(SHELL_MUX_PROBE))
$(error SHELL_MUX_PROBE must be 0, 1 or 2)
endif

# --- Leerlauf-Fuellung ---------------------------------------------------
# 0 `while(1) {}` -- Sprung auf sich selbst, kein Speicherzugriff. Die Form,
#   die das Audio-Bild bisher hatte.
# 1 eine Schleife, die pro Iteration ein volatile aus dem Speicher laedt --
#   die Form, die das CPU-Sonden-Bild hat.
# 2 dieselbe Schleife plus echte ALU-Arbeit.
#
# Der Zweck ist eine Ablation, KEIN Betriebsmodus: das 500-Hz-Artefakt liegt
# zwischen Audio-Bild und Sonden-Bild 15,5 dB auseinander, obwohl beide
# dieselbe Engine im selben Betriebspunkt fahren. Der Leerlauf ist der
# groesste unbeachtete Unterschied zwischen ihnen, und der 8. August hat
# gemessen, dass Leerlauf-Inhalt den Ton um 7,5 dB bewegt. Capture:
# ../docs/bench/2026-08-23-978cbaf-artifact-triage.md
SHELL_IDLE_FILL ?= 0

ifneq ($(filter $(SHELL_IDLE_FILL),0 1 2),$(SHELL_IDLE_FILL))
$(error SHELL_IDLE_FILL must be 0, 1 or 2)
endif

# --- Coupon-Sonde --------------------------------------------------------
# 0 aus, 1 der Bring-up-Scan fuer den Testcoupon (hardware/coupon/): laeuft
# im Vordergrund, haelt jeden Kanal 5 ms, liest den frei laufenden ADC und
# meldet pro Kanal ein Urteil ueber USB-CDC. KEIN Zeitmass -- die 1,6-us-
# Frage ist die Settle-Sonde, nicht diese.
#
# Stellung 1 baut ausserdem das Kettenprofil des Coupons statt des Panels;
# die beiden Platinen haben nicht eine Zahl gemeinsam. Plan:
# ../docs/superpowers/plans/2026-09-17-coupon-bring-up.md
SHELL_COUPON_PROBE ?= 0

ifneq ($(filter $(SHELL_COUPON_PROBE),0 1),$(SHELL_COUPON_PROBE))
$(error SHELL_COUPON_PROBE must be 0 or 1)
endif

# Position 1 replaces the instrument with the settle probe: the coupon's mux
# channels are stepped one pair at a time and timed through the ADC. It needs
# the coupon chain profile, so it implies SHELL_COUPON_PROBE's board -- but
# not its scan, which is a different measurement.
# Spec:  ../docs/superpowers/specs/2026-09-17-coupon-settle-probe-design.md
# Plan:  ../docs/superpowers/plans/2026-09-17-coupon-settle-probe.md
SHELL_SETTLE_PROBE ?= 0

ifneq ($(filter $(SHELL_SETTLE_PROBE),0 1),$(SHELL_SETTLE_PROBE))
$(error SHELL_SETTLE_PROBE must be 0 or 1)
endif

ifeq ($(SHELL_SETTLE_PROBE),1)
ifneq ($(SHELL_COUPON_PROBE),1)
$(error SHELL_SETTLE_PROBE=1 needs SHELL_COUPON_PROBE=1: the probe drives the \
coupon chain profile, and the panel profile has none of its channels)
endif
endif

# Position 1 replaces the instrument with the crosstalk probe: one mux
# channel is held still and one controlled digital event is fired on the same
# board at a chosen time before the ADC's aperture. It needs the coupon chain
# profile, so it implies SHELL_COUPON_PROBE's board -- but not its scan, and
# not the settle probe's sweep either. The two probe switches are mutually
# exclusive: both dispatch before StartAudio and neither returns, so an image
# with both set would run whichever main.cpp reaches first and print the other
# one's name nowhere.
# Spec:  ../docs/superpowers/specs/2026-09-18-coupon-crosstalk-probe-design.md
# Plan:  ../docs/superpowers/plans/2026-09-18-coupon-crosstalk-probe.md
SHELL_XTALK_PROBE ?= 0

ifneq ($(filter $(SHELL_XTALK_PROBE),0 1),$(SHELL_XTALK_PROBE))
$(error SHELL_XTALK_PROBE must be 0 or 1)
endif

ifeq ($(SHELL_XTALK_PROBE),1)
ifneq ($(SHELL_COUPON_PROBE),1)
$(error SHELL_XTALK_PROBE=1 needs SHELL_COUPON_PROBE=1: the probe drives the \
coupon chain profile, and the panel profile has none of its channels)
endif
ifeq ($(SHELL_SETTLE_PROBE),1)
$(error SHELL_XTALK_PROBE=1 and SHELL_SETTLE_PROBE=1 are mutually exclusive: \
both dispatch before StartAudio and neither returns)
endif
endif

# Whether RV4 is fitted on the coupon. Spec section 4: with the 16:1 enabled,
# toggling MUX_A3 moves it between channel 6 -- RV4's wiper, FLOATING until
# the pot is in -- and channel 14 (AGND). Switching a floating node into
# ADC_9 is a different experiment, so those four cases are reported as
# skipped=1 until this says otherwise. A skipped case is a LINE in the
# output, never a silently shorter table.
#
# NOT a -D, and that is the same trap as the switch above: a bare -D is
# invisible to make's dependency graph and an existing build/ would happily
# reuse an xtalk_probe.o built with the other value -- an image that reports
# four cases as skipped when the pot is in, or measures a floating wiper when
# it is not, and either way looks exactly like a measurement. It rides in the
# generated header beside SHELL_XTALK_PROBE.
SHELL_XTALK_RV4 ?= 0

ifneq ($(filter $(SHELL_XTALK_RV4),0 1),$(SHELL_XTALK_RV4))
$(error SHELL_XTALK_RV4 must be 0 or 1)
endif

# Position 1 replaces the instrument with the codec-tone probe: a tone of
# chosen frequency and level runs on AUDIO_OUT_L/R through the analog domain
# while a mux channel is read. Unlike every other probe switch here it DOES
# call StartAudio -- that is the point, and it is why it cannot share an
# image with the crosstalk probe, whose floor is measured with the codec
# stopped.
# Spec:  ../docs/superpowers/specs/2026-09-18-coupon-codec-tone-probe-design.md
# Plan:  ../docs/superpowers/plans/2026-09-18-coupon-codec-tone-probe.md
SHELL_TONE_PROBE ?= 0

ifneq ($(filter $(SHELL_TONE_PROBE),0 1),$(SHELL_TONE_PROBE))
$(error SHELL_TONE_PROBE must be 0 or 1)
endif

ifeq ($(SHELL_TONE_PROBE),1)
ifneq ($(SHELL_COUPON_PROBE),1)
$(error SHELL_TONE_PROBE=1 needs SHELL_COUPON_PROBE=1: the probe drives the \
coupon chain profile, and the panel profile has none of its channels)
endif
ifeq ($(SHELL_SETTLE_PROBE),1)
$(error SHELL_TONE_PROBE=1 and SHELL_SETTLE_PROBE=1 are mutually exclusive)
endif
ifeq ($(SHELL_XTALK_PROBE),1)
$(error SHELL_TONE_PROBE=1 and SHELL_XTALK_PROBE=1 are mutually exclusive: \
the crosstalk probe measures its floor with the codec stopped, and an image \
that starts audio cannot produce that floor)
endif
endif

# Whether the submodule's audio output is DC-coupled at B1/B2 -- MEASURED
# 2026-09-18, handheld multimeter, DC volts, black probe on TP_AGND, red
# probe on TP_AUDIO_L, spec section 9 and the codec-tone plan's Task 1: the
# -6 dBFS constant read -4.34 V, steady, tracking the callback (collapses
# toward zero on RESET, returns to exactly -4.34 V when the callback
# restarts) -- no coupling capacitor. 1 adds the static-level row (the codec
# held at a constant, the simplest possible aggressor); 0 would leave it out,
# because a static row measured through a coupling capacitor reads as
# silence and looks like a clean result -- that was the conservative default
# before this reading. The question is answered, not open, so the default is
# now 1.
#
# LOAD-BEARING BEYOND THE FIRMWARE: CMakeLists.txt also reads this file, by
# an anchored regex, to derive the host test suite's SHELL_TONE_DC default,
# so that value is never hand-copied a second time. The anchor requires
# exactly one line shaped like this one; moving, duplicating, or
# reformatting it so the match disappears or stops being unique makes CMake
# configure fail loudly rather than silently keep a stale host default.
SHELL_TONE_DC ?= 1

ifneq ($(filter $(SHELL_TONE_DC),0 1),$(SHELL_TONE_DC))
$(error SHELL_TONE_DC must be 0 or 1)
endif

# Position 1 replaces the instrument with the wait-sweep probe: a settled mux
# channel is converted, the converter idles a commanded W, and the channel is
# converted again, for W from back to back to 50 ms. It runs the codec only
# inside its own bridge arm, so it is exclusive with every other probe
# switch for the same reason they are exclusive with each other: each
# dispatches before StartAudio and none returns.
# Spec:  ../docs/superpowers/specs/2026-09-27-coupon-wait-sweep-probe-design.md
# Plan:  ../docs/superpowers/plans/2026-09-27-coupon-wait-sweep-probe.md
SHELL_WAIT_PROBE ?= 0

ifneq ($(filter $(SHELL_WAIT_PROBE),0 1),$(SHELL_WAIT_PROBE))
$(error SHELL_WAIT_PROBE must be 0 or 1)
endif

ifeq ($(SHELL_WAIT_PROBE),1)
ifneq ($(SHELL_COUPON_PROBE),1)
$(error SHELL_WAIT_PROBE=1 needs SHELL_COUPON_PROBE=1: the probe drives the \
coupon chain profile, and the panel profile has none of its channels)
endif
ifeq ($(SHELL_SETTLE_PROBE),1)
$(error SHELL_WAIT_PROBE=1 and SHELL_SETTLE_PROBE=1 are mutually exclusive)
endif
ifeq ($(SHELL_XTALK_PROBE),1)
$(error SHELL_WAIT_PROBE=1 and SHELL_XTALK_PROBE=1 are mutually exclusive)
endif
ifeq ($(SHELL_TONE_PROBE),1)
$(error SHELL_WAIT_PROBE=1 and SHELL_TONE_PROBE=1 are mutually exclusive)
endif
endif

# Round four: adds the three pots (RV2, RV4, RV6 at mid travel) to the settle
# probe as six extra pairs, or to the wait probe as three extra victims. It
# selects nothing on its own, so it is an error without exactly one of those
# two probes. Position 0 is today's six-pair / five-victim image, unchanged.
# Spec:  ../docs/superpowers/specs/2026-09-28-coupon-pot-round-design.md
# Plan:  ../docs/superpowers/plans/2026-09-28-coupon-pot-round.md
SHELL_POT_ROUND ?= 0

ifneq ($(filter $(SHELL_POT_ROUND),0 1),$(SHELL_POT_ROUND))
$(error SHELL_POT_ROUND must be 0 or 1)
endif

ifeq ($(SHELL_POT_ROUND),1)
ifeq ($(filter 1,$(SHELL_SETTLE_PROBE) $(SHELL_WAIT_PROBE)),)
$(error SHELL_POT_ROUND=1 needs SHELL_SETTLE_PROBE=1 or SHELL_WAIT_PROBE=1: \
it adds the pots to one of those two probes and selects nothing on its own)
endif
endif

# The panel scan's measurement image (spec 2026-09-28-coupon-panel-scan-
# design.md section 4). The engine plays at the fixed operating point, the
# scan runs at the start of the callback in three arms, and nothing it reads
# reaches the engine. Coupon only: its arms walk the coupon's 24 steps.
SHELL_SCAN_CHECK ?= 0

ifneq ($(filter $(SHELL_SCAN_CHECK),0 1),$(SHELL_SCAN_CHECK))
$(error SHELL_SCAN_CHECK must be 0 or 1)
endif

ifeq ($(SHELL_SCAN_CHECK),1)
ifneq ($(SHELL_COUPON_PROBE),1)
$(error SHELL_SCAN_CHECK=1 needs SHELL_COUPON_PROBE=1: its arms walk the \
coupon's 24 steps)
endif
ifneq ($(filter 1,$(SHELL_SETTLE_PROBE) $(SHELL_XTALK_PROBE) $(SHELL_TONE_PROBE) $(SHELL_WAIT_PROBE) $(SHELL_CPU_PROBE)),)
$(error SHELL_SCAN_CHECK=1 excludes the settle, xtalk, tone, wait and CPU probes)
endif
ifneq ($(SHELL_MUX_PROBE),0)
$(error SHELL_SCAN_CHECK=1 excludes SHELL_MUX_PROBE)
endif
endif

# The playing image (spec 2026-09-28-coupon-panel-scan-design.md section 5):
# the scan runs first in the callback and drives the engine through the
# board's control table. With SHELL_COUPON_PROBE=1 it is the coupon's chain
# and table; without it, kRevaChain and the generated 70-row table
# (generated_panel_map.h).
SHELL_PANEL_SCAN ?= 0

ifneq ($(filter $(SHELL_PANEL_SCAN),0 1),$(SHELL_PANEL_SCAN))
$(error SHELL_PANEL_SCAN must be 0 or 1)
endif

ifeq ($(SHELL_PANEL_SCAN),1)
ifneq ($(filter 1,$(SHELL_SETTLE_PROBE) $(SHELL_XTALK_PROBE) $(SHELL_TONE_PROBE) $(SHELL_WAIT_PROBE) $(SHELL_CPU_PROBE) $(SHELL_SCAN_CHECK)),)
$(error SHELL_PANEL_SCAN=1 excludes the settle, xtalk, tone, wait, CPU and \
scan-check images)
endif
ifneq ($(SHELL_MUX_PROBE),0)
$(error SHELL_PANEL_SCAN=1 excludes SHELL_MUX_PROBE)
endif
endif

# Rev A's keys read closed at rest (docs/hardware/reva-bring-up.md 6.1 and
# its fault list entry): 1 flips the key polarity so the board plays without
# resoldering. A workaround for one board's assembly, so it only exists on the
# Rev A play image; the coupon image keeps its active-low key.
SHELL_KEYS_NC ?= 0

ifneq ($(filter $(SHELL_KEYS_NC),0 1),$(SHELL_KEYS_NC))
$(error SHELL_KEYS_NC must be 0 or 1)
endif

ifeq ($(SHELL_KEYS_NC),1)
ifneq ($(SHELL_PANEL_SCAN)$(SHELL_COUPON_PROBE),10)
$(error SHELL_KEYS_NC=1 needs SHELL_PANEL_SCAN=1 without SHELL_COUPON_PROBE: \
only the Rev A play image reads the panel keys)
endif
endif

# Fault R3 (docs/hardware/reva-bring-up.md 5.3, 5.5, 5.7): 1 adds the raw-count
# readout to the Rev A play image -- per mux channel the min and max of the raw
# 16-bit word over a 20-sweep (one-second) window, printed as SHELL_PLAY_R
# lines once per window and judged by read_play.py --raw. A measuring aid;
# the shipping image keeps 0.
SHELL_RAW_SPREAD ?= 0

ifneq ($(filter $(SHELL_RAW_SPREAD),0 1),$(SHELL_RAW_SPREAD))
$(error SHELL_RAW_SPREAD must be 0 or 1)
endif

ifeq ($(SHELL_RAW_SPREAD),1)
ifneq ($(SHELL_PANEL_SCAN)$(SHELL_COUPON_PROBE),10)
$(error SHELL_RAW_SPREAD=1 needs SHELL_PANEL_SCAN=1 without SHELL_COUPON_PROBE: \
only the Rev A play image prints SHELL_PLAY_V rows)
endif
endif

# 1 adds the external-clock readout to the Rev A play image: SHELL_CLK lines,
# one per block that saw a CLOCK or RESET edge (block, DWT stamp, the law's
# tempo, the transport's correction), and SHELL_CLKE lines, the CLOCK pin's
# own edges between two DWT stamps. Judged by read_clock.py. A measuring aid;
# the shipping image keeps 0.
SHELL_CLOCK_PROBE ?= 0

ifneq ($(filter $(SHELL_CLOCK_PROBE),0 1),$(SHELL_CLOCK_PROBE))
$(error SHELL_CLOCK_PROBE must be 0 or 1)
endif

ifeq ($(SHELL_CLOCK_PROBE),1)
ifneq ($(SHELL_PANEL_SCAN)$(SHELL_COUPON_PROBE),10)
$(error SHELL_CLOCK_PROBE=1 needs SHELL_PANEL_SCAN=1 without SHELL_COUPON_PROBE: \
only the Rev A play image reads the CLOCK jack)
endif
endif

# Panel-state persistence (spec 2026-10-28-panel-state-persistence-design.md):
# the Rev A play image boots the pot positions plus the hidden state of its
# last save, and saves rarely to the top two QSPI sectors. Default ON, and
# deliberately NOT an error in any other image: there it is inert. The switch
# that counts is persist_flash.h's SHELL_PERSIST_ON = SHELL_PERSIST and
# SHELL_PANEL_SCAN and not SHELL_COUPON_PROBE and not a SHELL_BOOT_PATCH != 0
# (which arrives through C_USER_FLAGS, so only the preprocessor sees it). 0
# gives today's boot exactly -- init patch, no boot take, no save -- for the
# desktop-render comparisons and every measurement that needs the init patch.
SHELL_PERSIST ?= 1

ifneq ($(filter $(SHELL_PERSIST),0 1),$(SHELL_PERSIST))
$(error SHELL_PERSIST must be 0 or 1)
endif

# The persistence probe image (plan 2026-10-28-panel-state-persistence.md,
# Task 6): a save forced every 2 s with an erase on every save, so 100 saves
# are 100 erase+write cycles, and each save line carries the callback's
# worst cycles and its worst entry-to-entry interval since the previous one.
# A measuring aid that wears the two sectors on purpose; the shipping image
# keeps 0. Acts only where SHELL_PERSIST is effective (persist_flash.h).
SHELL_PERSIST_STRESS ?= 0

ifneq ($(filter $(SHELL_PERSIST_STRESS),0 1),$(SHELL_PERSIST_STRESS))
$(error SHELL_PERSIST_STRESS must be 0 or 1)
endif

# The per-sample audio path in ITCM (spec 2026-10-18-cpu-headroom-design.md
# section 4.2): itcm_hot.ld places it, itcm_load.cpp copies it out of QSPI at
# the top of main(), itcm_placement.py refuses a link that could run it first.
# On by default; 0 keeps the hot set in SRAM -- the comparison image of the
# ITCM measurement, and nothing else.
SHELL_ITCM ?= 1

ifneq ($(filter $(SHELL_ITCM),0 1),$(SHELL_ITCM))
$(error SHELL_ITCM must be 0 or 1)
endif

# The remote listener (spec 2026-10-29-cpu-hunt-remote-design.md section 5.3):
# USB CDC commands, BOOT into the bootloader from the USB interrupt, and a
# failed itcm_load() or a hard fault entering the bootloader instead of
# blinking or locking up. Rev A has no SWD, so this is what lets an image be
# left without a hand on BOOT and RESET. The listener starts in the play
# image's report loop, so it needs SHELL_PANEL_SCAN=1. 0 builds none of it.
SHELL_REMOTE ?= 0

ifneq ($(words $(SHELL_REMOTE))-$(filter $(SHELL_REMOTE),0 1),1-$(SHELL_REMOTE))
$(error SHELL_REMOTE must be 0 or 1)
endif

ifeq ($(SHELL_REMOTE),1)
ifneq ($(SHELL_PANEL_SCAN),1)
$(error SHELL_REMOTE=1 needs SHELL_PANEL_SCAN=1: the listener starts in the \
play image's report loop)
endif
endif

# The boot-only listener in the play image: BOOT and PING on the CDC port,
# handled in the USB interrupt by remote_listen.cpp as the full listener does,
# and a failed itcm_load() or a fault entering the bootloader -- so the play
# image can be reflashed without a hand on BOOT and RESET (Rev A has no SWD).
# Nothing else of the listener: no workloads, no overrun guard, no command
# poll in the callback, and the panel-state saves stay as they are. Default
# ON. It acts only in a play image (SHELL_PANEL_SCAN=1) without SHELL_REMOTE,
# whose full listener already does all of it; SHELL_BOOTCMD_ON is that
# effective value, and it is what write_shell_bootcmd.py stamps into
# shell_bootcmd.h, so every other image compiles as before the switch existed.
# SHELL_BOOTCMD=0 gives back the play image without it.
SHELL_BOOTCMD ?= 1

ifneq ($(words $(SHELL_BOOTCMD))-$(filter $(SHELL_BOOTCMD),0 1),1-$(SHELL_BOOTCMD))
$(error SHELL_BOOTCMD must be 0 or 1)
endif

ifeq ($(SHELL_BOOTCMD)$(SHELL_PANEL_SCAN)$(SHELL_REMOTE),110)
SHELL_BOOTCMD_ON := 1
else
SHELL_BOOTCMD_ON := 0
endif

# The measurement image of the remote CPU hunt (spec
# 2026-10-29-cpu-hunt-remote-design.md sections 5.3-5.5, plan Task 6): the
# listener image plus the callback's section split (SHELL_SEC, SHELL_SECMAX),
# the outside-window busy loop in place of the report loop's 500 ms delay
# (SHELL_OUT), LATE's injected late block and the candidate toggles (TOG,
# engine/util/probe_toggles.h). It turns on SPKY_PROBE_MARKS (cb_profile's
# per-sample stamps) and SPKY_PROBE_TOGGLES, both of which reach every engine
# object -- which is why write_shell_remote_measure.py deletes EVERY object of
# the build directory when the switch flips, not a list of them. It costs
# more outside the callback and prints far more, so engine worst cases are
# judged on the listener image (spec 5.3, "Which image judges what").
SHELL_REMOTE_MEASURE ?= 0

ifneq ($(words $(SHELL_REMOTE_MEASURE))-$(filter $(SHELL_REMOTE_MEASURE),0 1),1-$(SHELL_REMOTE_MEASURE))
$(error SHELL_REMOTE_MEASURE must be 0 or 1)
endif

ifeq ($(SHELL_REMOTE_MEASURE),1)
ifneq ($(SHELL_REMOTE),1)
$(error SHELL_REMOTE_MEASURE=1 needs SHELL_REMOTE=1: its commands (TOG, LATE, \
RST) arrive through the listener)
endif
endif

ifeq ($(SHELL_REMOTE_MEASURE),1)
C_DEFS += -DSPKY_PROBE_MARKS=1 -DSPKY_PROBE_TOGGLES=1
endif

# The SD bring-up image (spec 2026-10-31-sd-bring-up-design.md, bring-up
# section 11): the listener image with the raw readout, plus a card test on
# the first report pass (mount, write, remount, read back and verify, timed)
# and a stream that reads the card in every other ten raw windows in place of
# the report loop's Delay(500). It needs the listener, so a hang or a fault in
# the SD code ends in the bootloader and the persistence record is never
# written; the raw readout, whose window counter times the stream's phases
# (row 11.2 compares the pots' spread streaming against idle); and not the
# measurement image, whose busy loop takes the same Delay(500). FatFs is
# linked in this image only.
SHELL_SD ?= 0

ifneq ($(words $(SHELL_SD))-$(filter $(SHELL_SD),0 1),1-$(SHELL_SD))
$(error SHELL_SD must be 0 or 1)
endif

ifeq ($(SHELL_SD),1)
ifneq ($(SHELL_REMOTE)$(SHELL_RAW_SPREAD),11)
$(error SHELL_SD=1 needs SHELL_REMOTE=1 and SHELL_RAW_SPREAD=1: the listener \
gets the board out of a hung card, and the raw windows time the stream)
endif
ifeq ($(SHELL_REMOTE_MEASURE),1)
$(error SHELL_SD=1 excludes SHELL_REMOTE_MEASURE: both take the report loop's Delay(500))
endif
USE_FATFS = 1
endif

# The SD use-case tests' probe mode (spec 2026-10-31-sd-use-cases-tests-design.md
# section 5): what the SD image does with the card. `stream` is the bring-up
# image's own stream; the others are the board tests A1.., one per mode, and
# each needs the SD image around it. write_shell_sd_probe.py turns the value
# into a header at parse time and deletes sd_probe.o, panel_scan.o and
# wt_bank_d2.o (the bank mode's second slot) when it changes -- two switch
# positions must never share an object.
SHELL_SD_PROBE ?= stream

ifneq ($(words $(SHELL_SD_PROBE))-$(filter $(SHELL_SD_PROBE),stream burst rtail wtail bank buffer duplex patch),1-$(SHELL_SD_PROBE))
$(error SHELL_SD_PROBE must be one of: stream burst rtail wtail bank buffer duplex patch)
endif

ifneq ($(SHELL_SD_PROBE),stream)
ifneq ($(SHELL_SD),1)
$(error SHELL_SD_PROBE=$(SHELL_SD_PROBE) needs SHELL_SD=1: the probe modes run on the SD image)
endif
endif

# The reverb grain layer of the SD use-case tests (spec
# 2026-10-31-sd-use-cases-tests-design.md section 5, B1 and B2): throwaway
# measurement code, not a feature. Up to eight sampler grains (spky::Grain,
# unchanged) play a generated 2 s sample from SDRAM and are summed into the
# reverb input through Instrument::set_reverb_inject(), so a board session can
# price a grain in callback cycles. 1 is B1's fixed-N sweep (rgrain_n(): N =
# 0, 8, 2, 4, 4, 2, 8, 0 per 20 frames), 2 is B2's load-dependent cap
# (rgrain_cap_on() alternates off and on per 60 frames, rgrain_grant() decides
# per block). It runs on the listener image (the price of a grain does not
# depend on where its sample came from, spec B1), so it needs SHELL_REMOTE=1;
# it excludes the SD image (its card traffic would land in the price) and the
# measurement image (its probe stamps change the engine it prices). A non-zero
# position compiles the engine with the inject hook, which reaches
# Instrument's layout -- which is why write_shell_rgrain.py deletes EVERY
# object of the build directory when the switch flips.
SHELL_RGRAIN ?= 0

ifneq ($(words $(SHELL_RGRAIN))-$(filter $(SHELL_RGRAIN),0 1 2),1-$(SHELL_RGRAIN))
$(error SHELL_RGRAIN must be 0, 1 or 2)
endif

ifneq ($(SHELL_RGRAIN),0)
ifneq ($(SHELL_REMOTE),1)
$(error SHELL_RGRAIN=$(SHELL_RGRAIN) needs SHELL_REMOTE=1: the board tests load their \
workloads through the listener)
endif
ifeq ($(SHELL_SD),1)
$(error SHELL_RGRAIN=$(SHELL_RGRAIN) excludes SHELL_SD=1: the card traffic would land in \
the grain's price)
endif
ifeq ($(SHELL_REMOTE_MEASURE),1)
$(error SHELL_RGRAIN=$(SHELL_RGRAIN) excludes SHELL_REMOTE_MEASURE=1: its probe stamps \
change the engine the grains are priced on)
endif
C_DEFS += -DSPKY_PROBE_REVERB_INJECT=1
endif

# Sampler takes on the SD card (spec 2026-11-06-sampler-takes-on-sd-design.md):
# each deck's take is saved to the card 5 s after it last changed and loaded
# again at boot. The play image's feature, not a probe: it needs the Rev A
# panel scan, and it is refused with everything that measures -- the SD probe
# image (both own the card), the listener and its measurement image, the
# grain layer -- so card traffic never lands in a CPU or workload number.
# SHELL_BOOT_PATCH arrives through C_USER_FLAGS, which only the preprocessor
# sees: take_card.cpp refuses it there. The card work runs in the report loop,
# after StartAudio(), the boot-only listener and the boot take, so a hung card
# still leaves BOOT working. Default 0 until the board sessions pass (spec
# section 7). FatFs is linked in this image and in the SD image only.
SHELL_TAKES ?= 0

ifneq ($(words $(SHELL_TAKES))-$(filter $(SHELL_TAKES),0 1),1-$(SHELL_TAKES))
$(error SHELL_TAKES must be 0 or 1)
endif

# The takes' stress image, hands-free measurement (plan Task 9): deck A gets a
# 10 s pattern if it loads empty, a save of it is forced every 30 s, each save
# is read back and compared, and the raw windows are printed so the pots can
# be judged as A1 judged them.
SHELL_TAKES_STRESS ?= 0

ifneq ($(words $(SHELL_TAKES_STRESS))-$(filter $(SHELL_TAKES_STRESS),0 1),1-$(SHELL_TAKES_STRESS))
$(error SHELL_TAKES_STRESS must be 0 or 1)
endif

ifeq ($(SHELL_TAKES_STRESS),1)
ifneq ($(SHELL_TAKES),1)
$(error SHELL_TAKES_STRESS=1 needs SHELL_TAKES=1)
endif
ifneq ($(SHELL_RAW_SPREAD),1)
$(error SHELL_TAKES_STRESS=1 needs SHELL_RAW_SPREAD=1: the pots are judged on the raw windows)
endif
endif

ifeq ($(SHELL_TAKES),1)
ifneq ($(SHELL_PANEL_SCAN)$(SHELL_COUPON_PROBE),10)
$(error SHELL_TAKES=1 needs SHELL_PANEL_SCAN=1 and not SHELL_COUPON_PROBE=1: \
the takes are the Rev A play image's)
endif
ifeq ($(SHELL_SD),1)
$(error SHELL_TAKES=1 excludes SHELL_SD=1: both own the card)
endif
ifeq ($(SHELL_REMOTE),1)
$(error SHELL_TAKES=1 excludes SHELL_REMOTE=1: card traffic must not land in a workload run)
endif
ifeq ($(SHELL_REMOTE_MEASURE),1)
$(error SHELL_TAKES=1 excludes SHELL_REMOTE_MEASURE=1)
endif
ifneq ($(SHELL_RGRAIN),0)
$(error SHELL_TAKES=1 excludes SHELL_RGRAIN=$(SHELL_RGRAIN): card traffic would land in the grain's price)
endif
USE_FATFS = 1
endif

# REC on the bar (spec 2026-11-07-sampler-records-other-deck-on-the-bar
# §4.2). 1: each deck gets a one-beat ring in SDRAM (2 x 72128 frames,
# 1.15 MB) and a REC press snaps to the bar line; 0: no rings, and REC acts
# at the press exactly as before -- the A/B image for the board session.
# Read by main.cpp (set_rec_snap) and sdram_mem.cpp (the rings).
SHELL_REC_SNAP ?= 1

ifneq ($(words $(SHELL_REC_SNAP))-$(filter $(SHELL_REC_SNAP),0 1),1-$(SHELL_REC_SNAP))
$(error SHELL_REC_SNAP must be 0 or 1)
endif

CPP_SOURCES = \
	main.cpp \
	log_gate.cpp \
	cb_profile.cpp \
	itcm_load.cpp \
	wt_bank_d2.cpp \
	zap_banks_d2.cpp \
	sdram_mem.cpp \
	mux_plan.cpp \
	coupon_expect.cpp \
	coupon_scan.cpp \
	settle_plan.cpp \
	probe_adc.cpp \
	settle_probe.cpp \
	xtalk_plan.cpp \
	xtalk_probe.cpp \
	tone_probe.cpp \
	tone_plan.cpp \
	wait_probe.cpp \
	wait_plan.cpp \
	pot_report.cpp \
	scan_check_plan.cpp \
	scan_check.cpp \
	scan_value.cpp \
	controls.cpp \
	boot_patch.cpp \
	control_tick.cpp \
	keys.cpp \
	pot_owner.cpp \
	panel_step.cpp \
	led_out.cpp \
	panel_scan.cpp \
	mux_scan.cpp \
	persist_record.cpp \
	persist_policy.cpp \
	boot_take.cpp \
	persist_flash.cpp \
	../engine/body/mode_bank.cpp \
	../engine/body/ks_string.cpp \
	../engine/body/body_voice.cpp \
	../engine/mod/lane.cpp \
	../engine/mod/super_modulator.cpp \
	../engine/sampler/sampler_engine.cpp \
	../engine/sampler/sample_buffer.cpp \
	../engine/sampler/slice_map.cpp \
	../engine/parts/part.cpp \
	../engine/parts/bbd_engine.cpp \
	../engine/feed/feed_engine.cpp \
	../engine/zap/zap_engine.cpp \
	../engine/zap/zap_banks.cpp \
	../engine/instrument.cpp \
	../engine/center/center.cpp \
	../engine/fx/grit.cpp \
	../engine/fx/flux.cpp \
	../engine/fx/bbd.cpp \
	../engine/fx/reverb.cpp \
	../engine/fx/part_fx.cpp \
	../engine/fx/comp.cpp \
	../engine/synth/voice.cpp \
	../engine/synth/synth_engine.cpp \
	../engine/synth/wt_bank.cpp

# The CLOCK / RESET edge latch on Gate In 1/2 (gate_latch.h), in the Rev A
# play image alone: the coupon's B9/B10 float, and its images must not read
# them (spec 2026-10-19-clock-and-reset-jacks section 6). Its only callers,
# panel_scan.cpp and main.cpp, sit under the same condition, so any other image
# that called it would fail to link. The file reads no build switch, so it
# needs no place in SWITCH_OBJECTS. shell/test_clock_wiring.py holds this.
ifeq ($(SHELL_PANEL_SCAN)$(SHELL_COUPON_PROBE),10)
CPP_SOURCES += gate_latch.cpp
endif

# The remote listener and its pure half, in SHELL_REMOTE images alone, so the
# default image is the one it was. Their callers in main.cpp and
# panel_scan.cpp sit under #if SHELL_REMOTE; shell/test_remote_wiring.py
# holds this.
ifeq ($(SHELL_REMOTE),1)
CPP_SOURCES += remote_cmd.cpp remote_listen.cpp
# The workloads, gestures and overrun guard (plan Task 5). Its generated tables
# (generated_workloads.h) go to .qspi_rodata, i.e. QSPI (qspi_cold.ld).
CPP_SOURCES += workload_run.cpp
endif
# The boot-only listener's two files, unchanged (SHELL_BOOTCMD above): its
# callers in main.cpp and panel_scan.cpp sit under #if SHELL_BOOTCMD.
ifeq ($(SHELL_BOOTCMD_ON),1)
CPP_SOURCES += remote_cmd.cpp remote_listen.cpp
endif

# The card test and the stream, in SHELL_SD images alone; its callers in
# panel_scan.cpp sit under #if SHELL_SD.
ifeq ($(SHELL_SD),1)
CPP_SOURCES += sd_probe.cpp sd_schedule.cpp
endif

# The take card worker and the pot hold, in SHELL_TAKES images alone; their
# callers in panel_scan.cpp sit under #if SHELL_TAKES. take_file.cpp and
# take_policy.cpp are the host-tested halves (tests/test_take_*.cpp);
# sd_schedule.cpp holds SdHold.
ifeq ($(SHELL_TAKES),1)
CPP_SOURCES += take_card.cpp take_file.cpp take_policy.cpp sd_hold.cpp sd_schedule.cpp
endif

# The reverb grain layer and the schedules it runs on, in SHELL_RGRAIN images
# alone (SHELL_SD, the other user of sd_schedule.cpp, is excluded there); its
# callers in panel_scan.cpp sit under #if SHELL_RGRAIN.
ifneq ($(SHELL_RGRAIN),0)
CPP_SOURCES += rgrain.cpp sd_schedule.cpp
endif

# -O3, und das ist nicht optional. libDaisys core/Makefile setzt `OPT ?= -O2`,
# und mit dem Default lief dieser Shell am 8. August hoerbar in den Ueberlauf:
# ein Stoerton mit konstanter Amplitude auf 48000/96 = 500 Hz, dazu Zerren.
# JEDE Zahl in docs/bench/ ist mit -O3 gemessen (bench/Makefile, o3), also ist
# -O2 hier nicht "etwas langsamer", sondern eine Firmware, ueber deren CPU-Last
# nichts bekannt ist. Wer das aendert, macht die gesamte Messhistorie fuer
# diese Firmware ungueltig.
#
# `override`, weil OPT aus dem eingebundenen Makefile mit ?= kommt und eine
# Kommandozeilen-Zuweisung sonst gewinnen wuerde -- dieselbe Form, die
# bench/Makefile fuer seinen Optimierungsschalter benutzt.
override OPT := -O3

SYSTEM_FILES_DIR = $(LIBDAISY_DIR)/core
include $(SYSTEM_FILES_DIR)/Makefile

# The one exception to -O3 above: the parallel step model's runtime loops in
# mux_plan.cpp are inlined by -O3 into ~2.6 KB that the play images have no
# room for (SRAM_EXEC, spec 2026-10-02-rev-a-p6a-panel-scan-design.md section 6,
# decided 2026-10-03). The scan path runs once per block, not per sample.
# After the include on purpose: BUILD_DIR is defined there, and above it this
# line would name the target "/mux_plan.o" and silently do nothing.
$(BUILD_DIR)/mux_plan.o: override OPT := -Os

# And the CLOCK / RESET edge read, once per block: a handful of register reads
# and one short loop (edge_age.h). The SD images have no room for it unrolled.
$(BUILD_DIR)/gate_latch.o: override OPT := -Os

# The same for the panel's own logic: key debounce, pot ownership, key edges, the
# remote command parser, the saved record and the boot take. Once per block at
# most, a few pots each. It pays for the log gate (log_gate.h) and for
# SHIFT + turn (spec 2026-12-23-shift-turn-and-root-tuning) in the SD images,
# which have the least SRAM_EXEC left.
$(BUILD_DIR)/controls.o $(BUILD_DIR)/panel_step.o $(BUILD_DIR)/keys.o \
$(BUILD_DIR)/remote_cmd.o $(BUILD_DIR)/remote_listen.o \
$(BUILD_DIR)/persist_record.o $(BUILD_DIR)/boot_take.o: override OPT := -Os

# The second exception: the shared control law (control/control_law.h), which
# control_tick.cpp alone instantiates. At -O3 it cost the Rev A image 14.3 KB
# of SRAM_EXEC and left 2.7 KB free, under the 8 KB floor of spec
# 2026-10-09-rev-a-p6b1 section 5; the spec names -Os as the fallback. After
# the slew and setter-cache fixes, -O2 measured on the coupon 2026-10-09:
# 11 800 cycles per tick against 15 800 at -Os, for about 1 KB of SRAM_EXEC
# (Rev A 16 928 B free). It runs once per block, not per sample, and
# SHELL_PLAY_LAW reports its cycles.
$(BUILD_DIR)/control_tick.o: override OPT := -O2

# Two CPU savings of the remote CPU hunt that change the output (class 2,
# spec 2026-10-29-cpu-hunt-remote-design.md section 4). Both were listened to
# blind against today's build and made no audible difference, so both are ON by
# default in every shell image; each has a switch back (shell/README.md,
# "Turning a CPU saving back"). VCV and the desktop render never had them.
#
# SHELL_FAST_MATH (default 1): -ffast-math on engine/'s translation units only
# -- not libDaisy, not the shell's own code.
#   0: today's flags.
#   1: -ffast-math -fno-finite-math-only. Reassociation, reciprocal division,
#      no errno, no signed zeros -- but isnan / isfinite stay real, so the
#      engine's input guards (transport.h, bbd.h, instrument.cpp) survive.
#   2: full -ffast-math, i.e. -ffinite-math-only too: the compiler folds
#      every isfinite() to true. NOT a candidate; it exists so that the guard
#      check (math_guards.py, run on the linked ELF by every image build)
#      has something to fail on.
# Every image build runs math_guards.py after the link: each engine
# isfinite guard must still be in the disassembly of its function.
# The value is resolved at parse time and stamped into build/shell_fast_math.h
# (write_shell_fast_math.py, which deletes the engine objects on a flip), so
# two positions cannot yield the same image. The denormal floors in the engine
# are explicit compares and are not affected; nothing sets FPSCR.FZ either way.
SHELL_FAST_MATH ?= 1

ifneq ($(words $(SHELL_FAST_MATH))-$(filter $(SHELL_FAST_MATH),0 1 2),1-$(SHELL_FAST_MATH))
$(error SHELL_FAST_MATH must be 0, 1 or 2)
endif

# SHELL_REVERB_HALF (default 1): the reverb tank at 24 kHz between two halfband
# converters (engine/fx/halfband.h), every time constant kept in seconds / Hz.
# 1 compiles ONLY the half-rate tank, in every image -- the measurement image
# too, where toggle bit 9 then selects nothing (it is retired). 0 compiles the
# full-rate tank only: exactly the code of 2ac8ee07 -- except in the
# measurement image, which then holds both tanks and bit 9 switches between
# them (third_party/oliverb/stmlib_shim.h). The simplest rule: the switch says
# which reverb the image has; bit 9 only exists where the image has both.
# build/itcm_hot.ld, written at parse time by write_shell_reverb_half.py, is the
# linker script with the tank's hot-list entries for this build; the writer
# also deletes every object when the state changes.
SHELL_REVERB_HALF ?= 1

ifneq ($(words $(SHELL_REVERB_HALF))-$(filter $(SHELL_REVERB_HALF),0 1),1-$(SHELL_REVERB_HALF))
$(error SHELL_REVERB_HALF must be 0 or 1)
endif

ifeq ($(SHELL_REVERB_HALF),1)
C_DEFS += -DSPKY_REVERB_HALF_ONLY=1
endif

# The lean switches: class-2 candidates of CPU round 2 (spec
# 2026-10-30-cpu-engine-kernels-design.md section 4), each a saving that
# changes the output. A new one defaults to 0 until Bastian has accepted it;
# 1 compiles the engine with SPKY_LEAN_<NAME>=1. With every switch at 0 the
# engine is the code it was, instruction for instruction. The three below were
# accepted on 2026-10-31; GRAIN_WIN and EXP2 default to 1, SVF1 went back to 0
# the same day (its comment says why). The measurement image ignores them
# for its candidates: it holds both paths and a toggle bit picks
# (engine/util/probe_toggles.h). VCV and the desktop render never see them.
# All of them go through one stamp, build/shell_engine_lean.h, written at parse
# time by write_shell_engine_lean.py, which deletes every object when any of
# them changes (a switch can change an engine class's layout, and shell
# objects embed engine types).
#
# SHELL_LEAN_SVF1 (candidate V6): the SYNTH and WAVE voices' low-pass runs one
# pass per sample instead of two (SvfLp::ProcessSingle, engine/util/svf_lp.h:
# the two passes folded into one step, the same response up to rounding).
# Toggle bit 19 in the measurement image. The sampler's and FEED's filters
# stay two-pass either way. Off (0): Bastian accepted it without a listen on
# 2026-10-31 (the difference is rounding, about -100 dB), but the listener
# images on Rev A the same day showed no saving to take. With it on, the frame
# maximum's median went UP by about 15 k cycles on workloads 90, 226 and 314
# (90 a sampler deck whose filters never take the one-pass path) and down by
# only 7 k on 127 and 4 k on 313 (docs/hardware/cpu-hunt-measured.md, section
# 7). The measurement image's -13.7 k on 313 did not carry over.
SHELL_LEAN_SVF1 ?= 0

ifneq ($(words $(SHELL_LEAN_SVF1))-$(filter $(SHELL_LEAN_SVF1),0 1),1-$(SHELL_LEAN_SVF1))
$(error SHELL_LEAN_SVF1 must be 0 or 1)
endif

ifeq ($(SHELL_LEAN_SVF1),1)
C_DEFS += -DSPKY_LEAN_SVF1=1
endif

# SHELL_LEAN_GRAIN_WIN (candidate G2): a sampler grain's Hann window multiplies
# by 1/atk, 1/dec and 1/fade length, latched at spawn and when a fade is armed
# (engine/sampler/grain.h), instead of dividing on every sample (the same
# window up to rounding). Toggle bit 22 in the measurement image. On (1) since
# 2026-10-31, accepted without a listen (the window moves by at most 3e-7).
SHELL_LEAN_GRAIN_WIN ?= 1

ifneq ($(words $(SHELL_LEAN_GRAIN_WIN))-$(filter $(SHELL_LEAN_GRAIN_WIN),0 1),1-$(SHELL_LEAN_GRAIN_WIN))
$(error SHELL_LEAN_GRAIN_WIN must be 0 or 1)
endif

ifeq ($(SHELL_LEAN_GRAIN_WIN),1)
C_DEFS += -DSPKY_LEAN_GRAIN_WIN=1
endif

# SHELL_LEAN_EXP2 (candidate V5): the detune ratio 2^(ct / 1200) of the SYNTH
# and WAVE voices' oscillators comes from a fourth-order polynomial
# (engine/util/fast_exp2.h) instead of std::pow (the same ratio to within
# 0.01 ct). Toggle bit 25 in the measurement image. On (1) since 2026-10-31,
# accepted without a listen (the ratio moves by at most 7.2e-8).
SHELL_LEAN_EXP2 ?= 1

ifneq ($(words $(SHELL_LEAN_EXP2))-$(filter $(SHELL_LEAN_EXP2),0 1),1-$(SHELL_LEAN_EXP2))
$(error SHELL_LEAN_EXP2 must be 0 or 1)
endif

ifeq ($(SHELL_LEAN_EXP2),1)
C_DEFS += -DSPKY_LEAN_EXP2=1
endif

ENGINE_OBJECTS := $(addprefix $(BUILD_DIR)/,$(patsubst %.cpp,%.o,$(notdir $(filter ../engine/%,$(CPP_SOURCES)))))
# The grain layer's object counts as an engine object: its grain loop is the
# sampler's kernel (sampler/grain.h, inlined), and B1 prices it compiled the
# way SamplerEngine is, fast-math flags included; write_shell_fast_math.py
# then deletes it on a flip like the others.
ifneq ($(SHELL_RGRAIN),0)
ENGINE_OBJECTS += $(BUILD_DIR)/rgrain.o
endif

ifeq ($(SHELL_FAST_MATH),1)
$(ENGINE_OBJECTS): override OPT += -ffast-math -fno-finite-math-only
else ifeq ($(SHELL_FAST_MATH),2)
$(ENGINE_OBJECTS): override OPT += -ffast-math
endif

# Boot-only code executes in place from QSPI (spec 2026-10-09-rev-a-p6b1
# section 5); the list and the rules for what may go on it are in
# qspi_cold.ld. As -Wl,-T and not as a second plain -T: gcc puts -Wl options
# ahead of the -T$(LDSCRIPT) in LDFLAGS, and the fragment has to be read first
# for its names to win over the main script's *(.text*). The edge makes an
# edit to the list relink.
LDFLAGS += -Wl,-T,qspi_cold.ld
# Every line of the status log goes through log_gate.cpp, which gives it up when
# no PC reads the port. Without it the foreground loop waits for good.
LDFLAGS += -Wl,--wrap=CDC_Transmit_FS
$(BUILD_DIR)/$(TARGET).elf: qspi_cold.ld
# The ITCM hot set, read after qspi_cold.ld: its load address lies in the
# QSPI_COLD region that script declares.
ifeq ($(SHELL_ITCM),1)
LDFLAGS += -Wl,-T,$(BUILD_DIR)/itcm_hot.ld
$(BUILD_DIR)/$(TARGET).elf: $(BUILD_DIR)/itcm_hot.ld
endif
NM := $(CP:objcopy=nm)
OBJDUMP := $(CP:objcopy=objdump)

# --- generierte Schalter-Header ------------------------------------------
# Als echte Header und mit echter Abhaengigkeitskante, nicht als blankes
# -D. Die Begruendung steht in write_shell_selftest.py; es ist dieselbe
# stale-Objekt-Falle, an der die Bench schon einmal haengengeblieben ist.
#
# UND DIE KANTE ALLEIN REICHT NICHT -- warum, steht im naechsten Block. Wer
# hier ein Objekt vergisst, das einen Schalter liest, bekommt genau diesen
# Fehler zurueck, und er sieht wie eine Messung aus.
C_INCLUDES += -I$(BUILD_DIR)

SWITCH_OBJECTS = $(BUILD_DIR)/main.o $(BUILD_DIR)/itcm_load.o $(BUILD_DIR)/mux_scan.o $(BUILD_DIR)/coupon_scan.o $(BUILD_DIR)/settle_probe.o $(BUILD_DIR)/probe_adc.o $(BUILD_DIR)/xtalk_probe.o $(BUILD_DIR)/tone_probe.o $(BUILD_DIR)/wait_probe.o $(BUILD_DIR)/scan_check.o $(BUILD_DIR)/panel_scan.o $(BUILD_DIR)/control_tick.o $(BUILD_DIR)/persist_flash.o

# ZUR PARSE-ZEIT, nicht als Regel, und das ist der Kern der Reparatur vom
# 2026-08-23. Als Regel mit FORCE hat es ZWEIMAL nicht gehalten:
#
#   1. Die Zeitstempel-Kante allein reicht nicht. Der geschriebene Header lag
#      0,36 s hinter main.o -- dieselbe Wanduhrsekunde, fuer Make also "nicht
#      neuer", also kein Neuuebersetzen.
#   2. Das Objekt aus dem Rezept heraus zu loeschen reicht auch nicht: Make
#      hat den Verzeichnisinhalt zu diesem Zeitpunkt laengst gelesen und
#      merkt das Verschwinden innerhalb desselben Laufs nicht.
#
# Beide Male kamen Images heraus, die sich byte-identisch verglichen, obwohl
# der Schalter anders stand. $(shell ...) laeuft, waehrend das Makefile
# gelesen wird -- also bevor Make den Graphen baut und bevor es irgendetwas
# gestattet hat. Aendert sich der Wert, ist main.o weg, wenn der Graph
# entsteht, und es gibt nichts zu glauben.
SWITCH_HEADERS := \
  $(shell python write_shell_selftest.py $(BUILD_DIR)/shell_selftest.h $(SHELL_SELFTEST) $(SWITCH_OBJECTS)) \
  $(shell python write_shell_cpu_probe.py $(BUILD_DIR)/shell_cpu_probe.h $(SHELL_CPU_PROBE) $(SWITCH_OBJECTS)) \
  $(shell python write_shell_mux_probe.py $(BUILD_DIR)/shell_mux_probe.h $(SHELL_MUX_PROBE) $(SWITCH_OBJECTS)) \
  $(shell python write_shell_idle_fill.py $(BUILD_DIR)/shell_idle_fill.h $(SHELL_IDLE_FILL) $(SWITCH_OBJECTS)) \
  $(shell python write_shell_coupon_probe.py $(BUILD_DIR)/shell_coupon_probe.h $(SHELL_COUPON_PROBE) $(SWITCH_OBJECTS)) \
  $(shell python write_shell_settle_probe.py $(BUILD_DIR)/shell_settle_probe.h $(SHELL_SETTLE_PROBE) $(SWITCH_OBJECTS)) \
  $(shell python write_shell_xtalk_probe.py $(BUILD_DIR)/shell_xtalk_probe.h $(SHELL_XTALK_PROBE) $(SHELL_XTALK_RV4) $(SWITCH_OBJECTS)) \
  $(shell python write_shell_tone_probe.py $(BUILD_DIR)/shell_tone_probe.h $(SHELL_TONE_PROBE) $(SHELL_TONE_DC) $(SWITCH_OBJECTS)) \
  $(shell python write_shell_wait_probe.py $(BUILD_DIR)/shell_wait_probe.h $(SHELL_WAIT_PROBE) $(SWITCH_OBJECTS)) \
  $(shell python write_shell_pot_round.py $(BUILD_DIR)/shell_pot_round.h $(SHELL_POT_ROUND) $(SWITCH_OBJECTS)) \
  $(shell python write_shell_scan_check.py $(BUILD_DIR)/shell_scan_check.h $(SHELL_SCAN_CHECK) $(SWITCH_OBJECTS)) \
  $(shell python write_shell_panel_scan.py $(BUILD_DIR)/shell_panel_scan.h $(SHELL_PANEL_SCAN) $(SWITCH_OBJECTS)) \
  $(shell python write_shell_keys_nc.py $(BUILD_DIR)/shell_keys_nc.h $(SHELL_KEYS_NC) $(BUILD_DIR)/panel_scan.o) \
  $(shell python write_shell_raw_spread.py $(BUILD_DIR)/shell_raw_spread.h $(SHELL_RAW_SPREAD) $(BUILD_DIR)/panel_scan.o) \
  $(shell python write_shell_clock_probe.py $(BUILD_DIR)/shell_clock_probe.h $(SHELL_CLOCK_PROBE) $(BUILD_DIR)/panel_scan.o) \
  $(shell python write_shell_persist.py $(BUILD_DIR)/shell_persist.h $(SHELL_PERSIST) $(BUILD_DIR)/panel_scan.o $(BUILD_DIR)/control_tick.o $(BUILD_DIR)/persist_flash.o) \
  $(shell python write_shell_persist_stress.py $(BUILD_DIR)/shell_persist_stress.h $(SHELL_PERSIST_STRESS) $(BUILD_DIR)/panel_scan.o $(BUILD_DIR)/control_tick.o $(BUILD_DIR)/persist_flash.o) \
  $(shell python write_shell_itcm.py $(BUILD_DIR)/shell_itcm.h $(SHELL_ITCM) $(SWITCH_OBJECTS)) \
  $(shell python write_shell_remote.py $(BUILD_DIR)/shell_remote.h $(SHELL_REMOTE) $(BUILD_DIR)/main.o $(BUILD_DIR)/panel_scan.o $(BUILD_DIR)/control_tick.o) \
  $(shell python write_shell_bootcmd.py $(BUILD_DIR)/shell_bootcmd.h $(SHELL_BOOTCMD_ON) $(BUILD_DIR)/main.o $(BUILD_DIR)/panel_scan.o) \
  $(shell python write_shell_remote_measure.py $(BUILD_DIR)/shell_remote_measure.h $(SHELL_REMOTE_MEASURE) $(BUILD_DIR)) \
  $(shell python write_shell_sd.py $(BUILD_DIR)/shell_sd.h $(SHELL_SD) $(BUILD_DIR)/panel_scan.o) \
  $(shell python write_shell_sd_probe.py $(BUILD_DIR)/shell_sd_probe.h $(SHELL_SD_PROBE) $(BUILD_DIR)/sd_probe.o $(BUILD_DIR)/panel_scan.o $(BUILD_DIR)/wt_bank_d2.o) \
  $(shell python write_shell_rgrain.py $(BUILD_DIR)/shell_rgrain.h $(SHELL_RGRAIN) $(BUILD_DIR)) \
  $(shell python write_shell_takes.py $(BUILD_DIR)/shell_takes.h $(SHELL_TAKES) $(BUILD_DIR)/panel_scan.o $(BUILD_DIR)/take_card.o $(BUILD_DIR)/sd_hold.o $(BUILD_DIR)/main.o) \
  $(shell python write_shell_takes_stress.py $(BUILD_DIR)/shell_takes_stress.h $(SHELL_TAKES_STRESS) $(BUILD_DIR)/panel_scan.o $(BUILD_DIR)/take_card.o $(BUILD_DIR)/sd_hold.o $(BUILD_DIR)/main.o) \
  $(shell python write_shell_rec_snap.py $(BUILD_DIR)/shell_rec_snap.h $(SHELL_REC_SNAP) $(BUILD_DIR)/main.o $(BUILD_DIR)/sdram_mem.o) \
  $(shell python write_shell_fast_math.py $(BUILD_DIR)/shell_fast_math.h $(SHELL_FAST_MATH) $(ENGINE_OBJECTS)) \
  $(shell python write_shell_engine_lean.py $(BUILD_DIR)/shell_engine_lean.h SVF1=$(SHELL_LEAN_SVF1) GRAIN_WIN=$(SHELL_LEAN_GRAIN_WIN) EXP2=$(SHELL_LEAN_EXP2) -- $(BUILD_DIR)) \
  $(shell python write_shell_reverb_half.py itcm_hot.ld $(BUILD_DIR)/itcm_hot.ld $(BUILD_DIR)/shell_reverb_half.state $(SHELL_REVERB_HALF) $(SHELL_REMOTE_MEASURE) $(BUILD_DIR)) \
  $(shell python write_shell_link_stamp.py $(BUILD_DIR)/shell_link_stamp.h $(BUILD_DIR)/itcm_load.o) \
  $(shell python write_git_hash.py $(BUILD_DIR)/shell_git_hash.h $(BUILD_DIR)/xtalk_probe.o $(BUILD_DIR)/tone_probe.o $(BUILD_DIR)/wait_probe.o $(BUILD_DIR)/pot_report.o $(BUILD_DIR)/scan_check.o $(BUILD_DIR)/remote_listen.o)

# The git stamp deletes only xtalk_probe.o, tone_probe.o, wait_probe.o, pot_report.o, scan_check.o and remote_listen.o, because those are the only objects that read it (remote_listen.cpp hands it to panel_scan.cpp's `SHELL_REMOTE on build=` line, so panel_scan.o is not rebuilt per commit). Listing the whole SWITCH_OBJECTS there would
# force a full rebuild of seven objects on every commit for a string in one
# format argument.

$(BUILD_DIR)/main.o $(BUILD_DIR)/itcm_load.o: $(BUILD_DIR)/shell_itcm.h
$(BUILD_DIR)/itcm_load.o: $(BUILD_DIR)/shell_link_stamp.h
$(BUILD_DIR)/main.o: $(BUILD_DIR)/shell_selftest.h $(BUILD_DIR)/shell_cpu_probe.h $(BUILD_DIR)/shell_mux_probe.h $(BUILD_DIR)/shell_idle_fill.h $(BUILD_DIR)/shell_coupon_probe.h $(BUILD_DIR)/shell_xtalk_probe.h $(BUILD_DIR)/shell_tone_probe.h $(BUILD_DIR)/shell_wait_probe.h $(BUILD_DIR)/shell_scan_check.h $(BUILD_DIR)/shell_panel_scan.h
$(BUILD_DIR)/wait_probe.o: $(BUILD_DIR)/shell_git_hash.h $(BUILD_DIR)/shell_coupon_probe.h
$(BUILD_DIR)/xtalk_probe.o: $(BUILD_DIR)/shell_xtalk_probe.h $(BUILD_DIR)/shell_git_hash.h $(BUILD_DIR)/shell_coupon_probe.h
$(BUILD_DIR)/tone_probe.o: $(BUILD_DIR)/shell_tone_probe.h $(BUILD_DIR)/shell_git_hash.h $(BUILD_DIR)/shell_coupon_probe.h
$(BUILD_DIR)/mux_scan.o $(BUILD_DIR)/coupon_scan.o: $(BUILD_DIR)/shell_coupon_probe.h $(BUILD_DIR)/shell_panel_scan.h
$(BUILD_DIR)/settle_probe.o $(BUILD_DIR)/wait_probe.o: $(BUILD_DIR)/shell_pot_round.h
$(BUILD_DIR)/pot_report.o: $(BUILD_DIR)/shell_git_hash.h
$(BUILD_DIR)/remote_listen.o: $(BUILD_DIR)/shell_git_hash.h
$(BUILD_DIR)/main.o $(BUILD_DIR)/panel_scan.o $(BUILD_DIR)/control_tick.o: $(BUILD_DIR)/shell_remote.h
$(BUILD_DIR)/main.o $(BUILD_DIR)/panel_scan.o: $(BUILD_DIR)/shell_bootcmd.h
# The objects that read the header; the writer deletes every object on a flip
# anyway (the probe defines reach the engine), so this edge is the ordering.
$(BUILD_DIR)/main.o $(BUILD_DIR)/panel_scan.o: $(BUILD_DIR)/shell_remote_measure.h
$(BUILD_DIR)/panel_scan.o: $(BUILD_DIR)/shell_sd.h
$(BUILD_DIR)/panel_scan.o $(BUILD_DIR)/sd_probe.o $(BUILD_DIR)/wt_bank_d2.o: $(BUILD_DIR)/shell_sd_probe.h
# The rgrain writer deletes every object on a flip (the inject define reaches
# the engine); this edge is the ordering for the object that reads the header.
$(BUILD_DIR)/panel_scan.o: $(BUILD_DIR)/shell_rgrain.h
$(BUILD_DIR)/panel_scan.o $(BUILD_DIR)/take_card.o: $(BUILD_DIR)/shell_takes.h $(BUILD_DIR)/shell_takes_stress.h
$(BUILD_DIR)/main.o $(BUILD_DIR)/sdram_mem.o: $(BUILD_DIR)/shell_rec_snap.h
$(ENGINE_OBJECTS): $(BUILD_DIR)/shell_fast_math.h
# The lean stamp: the writer deletes every object on a change; this edge is
# the ordering for the objects that read the defines it stands for.
$(ENGINE_OBJECTS): $(BUILD_DIR)/shell_engine_lean.h
$(BUILD_DIR)/scan_check.o: $(BUILD_DIR)/shell_scan_check.h $(BUILD_DIR)/shell_coupon_probe.h $(BUILD_DIR)/shell_git_hash.h
$(BUILD_DIR)/panel_scan.o: $(BUILD_DIR)/shell_panel_scan.h $(BUILD_DIR)/shell_coupon_probe.h $(BUILD_DIR)/shell_keys_nc.h $(BUILD_DIR)/shell_raw_spread.h $(BUILD_DIR)/shell_persist.h $(BUILD_DIR)/shell_persist_stress.h
$(BUILD_DIR)/control_tick.o: $(BUILD_DIR)/shell_panel_scan.h $(BUILD_DIR)/shell_coupon_probe.h $(BUILD_DIR)/shell_persist.h $(BUILD_DIR)/shell_persist_stress.h
# persist_flash.h folds all four into SHELL_PERSIST_ON and
# SHELL_PERSIST_STRESS_ON; every object that includes it reads them.
$(BUILD_DIR)/persist_flash.o: $(BUILD_DIR)/shell_panel_scan.h $(BUILD_DIR)/shell_coupon_probe.h $(BUILD_DIR)/shell_persist.h $(BUILD_DIR)/shell_persist_stress.h

.PHONY: FORCE
FORCE:

# --- die zwei physischen Images -----------------------------------------
# libDaisys `all` wuerde ein flaches shell.bin ueber SRAM (0x24000000) UND
# QSPI (0x90100000) bauen -- 17 MB, fast alles Fuellbytes, an die falsche
# Adresse gezielt. Stattdessen zwei Artefakte aus derselben gelinkten ELF,
# genau wie bench/qspi_tools.py es fuer die Bench macht:
#
#   shell-sram.bin  -- everything but QSPI_SECTIONS below; goes over DFU to
#                      0x90040000 and is copied to SRAM by the Daisy
#                      bootloader.
#   shell-qspi.bin  -- the bank and the boot-only code behind it (see below).
#                      Since 2026-10-09 it changes with the code: always flash
#                      both images, QSPI first.
# .qspiflash_text (alt_sram.lds) sits in FRONT of the wavetable bank and is
# empty, and must stay empty: anything placed there shifts the bank off
# 0x90100000, where bench/, bench/audition and qspi_programmer expect it.
# Cold code goes to .qspi_cold (qspi_cold.ld), BEHIND the bank at 0x90110000.
# All three travel as one image, shell-qspi.bin, which pairs with the
# shell-sram.bin of the same build: always flash both, QSPI first.
QSPI_SECTIONS = .qspiflash_text .qspiflash_data .qspi_cold
# The SHELL_REMOTE workload tables (qspi_cold.ld), read at a LOAD / GEST only.
# Listed in every build: an empty section is not emitted, and left out of the
# list a filled one would stretch shell-sram.bin from 0x24000000 to QSPI.
QSPI_SECTIONS += .qspi_rodata
# The ITCM code travels in shell-qspi.bin too, behind .qspi_cold: the SRAM
# image of an ITCM build is only ever correct with its own QSPI image.
ifeq ($(SHELL_ITCM),1)
QSPI_SECTIONS += .itcm_hot
endif

# FORCE an allen drei Ableitungen, und das ist kein Schluderfix. Make hat auf
# diesem Rechner Sekundenaufloesung und vergleicht mit "echt neuer": werden
# zwei Schalterstellungen kurz hintereinander gebaut, liegt die frisch
# gelinkte shell.elf in DERSELBEN Sekunde wie das shell-sram.bin der
# vorigen Stellung -- und objcopy laeuft nicht. Am 2026-08-23 sind so zwei
# Images herausgekommen, die sich byte-identisch verglichen, obwohl ihre
# ELFs verschieden waren. objcopy kostet Millisekunden, die Kante kostet
# eine Messung.
.PHONY: images
images: $(BUILD_DIR)/$(TARGET)-sram.bin $(BUILD_DIR)/$(TARGET)-qspi.bin

# The QSPI placement guard (qspi_placement.py): refuses an ELF with hot code in
# QSPI, or code that runs before the QSPI is memory-mapped -- by name on the
# nm listing, and by call graph on the disassembly and the ELF's stored words
# (nothing hot, pre-QSPI or address-taken may reach QSPI code). Both images
# depend on it, so a refused link yields no fresh image; the old ones are
# deleted too, so nothing stale is left to flash. One shell line on purpose: a
# failing nm or objdump takes the same deleting branch as a refusal.
# The ITCM placement guard (itcm_placement.py) joins the same chain when the
# hot set is linked: it reads the undemangled nm, because itcm_hot.ld names
# its functions mangled.
ITCM_GUARD = $(if $(filter 1,$(SHELL_ITCM)),&& $(NM) -S $< > $(BUILD_DIR)/$(TARGET).rawnm && python itcm_placement.py $(BUILD_DIR)/$(TARGET).rawnm $(BUILD_DIR)/$(TARGET).dis $(BUILD_DIR)/itcm_hot.ld)
$(BUILD_DIR)/$(TARGET).nm: $(BUILD_DIR)/$(TARGET).elf FORCE
	( $(NM) -C -S $< > $@ && $(OBJDUMP) -d -C --no-show-raw-insn $< > $(BUILD_DIR)/$(TARGET).dis && python qspi_placement.py $@ $(BUILD_DIR)/$(TARGET).dis $< && python math_guards.py $(BUILD_DIR)/$(TARGET).dis $(ITCM_GUARD) ) || (rm -f $@ $(BUILD_DIR)/$(TARGET).dis $(BUILD_DIR)/$(TARGET)-sram.bin $(BUILD_DIR)/$(TARGET)-qspi.bin && exit 1)

$(BUILD_DIR)/$(TARGET)-sram.elf: $(BUILD_DIR)/$(TARGET).elf $(BUILD_DIR)/$(TARGET).nm FORCE
	$(CP) $(foreach s,$(QSPI_SECTIONS),--remove-section=$(s)) $< $@

$(BUILD_DIR)/$(TARGET)-sram.bin: $(BUILD_DIR)/$(TARGET)-sram.elf FORCE
	$(CP) -O binary -S $< $@

$(BUILD_DIR)/$(TARGET)-qspi.bin: $(BUILD_DIR)/$(TARGET).elf $(BUILD_DIR)/$(TARGET).nm FORCE
	$(CP) -O binary $(foreach s,$(QSPI_SECTIONS),--only-section=$(s)) $< $@
