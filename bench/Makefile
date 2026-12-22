# Standalone benchmark app. Never shipped -> full DaisySP (LGPL) is fine here.
# The shipping firmware is shell/ (own Makefile); nothing here touches it.

TARGET = bench

CPP_STANDARD = -std=c++17

LIBDAISY_DIR = ../lib/libDaisy
DAISYSP_DIR  = ../lib/DaisySP

# Full DaisySP, including the LGPL modules -- family 2 measures them.
USE_DAISYSP_LGPL = 1

# Same linkage as the shipping firmware, so the memory map the SRAM/SDRAM
# workloads observe is the map the firmware will actually have.
APP_TYPE = BOOT_SRAM
LDSCRIPT = ../alt_sram.lds

# The engine includes DaisySP headers relative to Source/ ("Effects/overdrive.h",
# "Filters/svf.h", "Utility/dsp.h"), so that directory has to be on the path.
# ../src/ is on the path for exactly one header: hw/board.h. That header is
# shared with the shipping firmware on purpose (see its own comment); nothing
# else from src/ is compiled in here.
C_INCLUDES = -I. -I../src/ -I../engine/ -I../third_party/ -I../lib/DaisySP/Source/
# No -ffast-math / -funroll-loops, deliberately: see the comment at the same
# place in shell/Makefile (the old C_USR_FLAGS line was never read by libDaisy).

GIT_HASH = $(shell git -C .. rev-parse --short HEAD)

# --- workload family selection ---------------------------------------
# Which families this image contains. Override on the command line, or let
# run.py pass it from a profile:
#
#   make BENCH_FAMILIES="system voice" build/bench.elf
#
# Selecting a subset drops the family's workload translation unit AND its
# BENCH_FAMILY_* define, so families.cpp's registry entry disappears too; the
# engine code only that family referenced then goes with --gc-sections. That
# is where the SRAM comes back.
BENCH_FAMILIES ?= system voice mem mod abl bbd body sampler
BENCH_ITCM_HOT ?= 0
BENCH_OPTIMIZATION ?= o2

# Movement 1's cross-deck bus (engine/parts/part.h), off only for the A/B
# pricing pair in the system family. Override on the command line:
#
#   make BENCH_DECK_BUS=0 build/bench.elf
#
# NOT `C_USER_FLAGS=-DSPKY_DECK_BUS=0` -- that form is invisible to Make's
# dependency graph the same way BENCH_GIT_HASH/BENCH_FAMILIES/BENCH_ITCM_HOT
# would be if passed as a bare `-D`, and because Part::process is `inline`
# in a header, a rebuild that misses even one translation unit under the
# stale value links an ODR violation, not merely a stale measurement (see
# bench_deck_bus.h below).
BENCH_DECK_BUS ?= 1

# How a measured number leaves the board.
#
#   semihost -- ARM SYS_WRITE0 through an attached debug probe. The default,
#               and the transport every historical number in docs/bench/ was
#               taken over.
#   usb      -- USB-CDC via daisy::Logger<LOGGER_INTERNAL>, for a board with
#               no debug pins soldered on. Needs the Daisy bootloader in
#               QSPI and dfu-util on the host; run.py --transport usb.
#
# Numbers from the two transports are comparable only because
# docs/bench/2026-08-XX-transport-semihost-vs-usb.md shows they are on one
# board. Do not assume it without that document.
BENCH_TRANSPORT ?= semihost

ifneq ($(filter $(BENCH_TRANSPORT),semihost usb),$(BENCH_TRANSPORT))
$(error BENCH_TRANSPORT must be semihost or usb)
endif

# Which board the image initializes. See src/hw/board.h.
#
#   seed     -- Daisy Seed. The default, and the board every historical
#               number in docs/bench/ was measured on.
#   patch_sm -- Daisy Patch Submodule, the M6 target. Same STM32H750, same
#               SDRAM and QSPI; whether the numbers travel is a measurement,
#               not an assumption (docs/bench/2026-08-07-seed-vs-patch-sm.md).
BENCH_BOARD ?= seed

ifneq ($(filter $(BENCH_BOARD),seed patch_sm),$(BENCH_BOARD))
$(error BENCH_BOARD must be seed or patch_sm)
endif

ifneq ($(filter $(BENCH_ITCM_HOT),0 1),$(BENCH_ITCM_HOT))
$(error BENCH_ITCM_HOT must be 0 or 1)
endif

ifneq ($(filter $(BENCH_DECK_BUS),0 1),$(BENCH_DECK_BUS))
$(error BENCH_DECK_BUS must be 0 or 1)
endif

ifneq ($(filter $(BENCH_OPTIMIZATION),o2 o3 o3-lto),$(BENCH_OPTIMIZATION))
$(error BENCH_OPTIMIZATION must be o2, o3, or o3-lto)
endif

BENCH_LAYOUT = $(if $(filter 1,$(BENCH_ITCM_HOT)),itcm-hot,axi)

FAMILY_SOURCE_system  = workloads_system.cpp
FAMILY_SOURCE_voice   = workloads_daisysp.cpp
FAMILY_SOURCE_mem     = workloads_memory.cpp
FAMILY_SOURCE_mod     = workloads_mod.cpp
FAMILY_SOURCE_abl     = workloads_abl.cpp
FAMILY_SOURCE_sampler = workloads_sampler.cpp
FAMILY_SOURCE_body    = workloads_body.cpp
FAMILY_SOURCE_bbd     = workloads_bbd.cpp
FAMILY_SOURCE_sweep   = workloads_sweep.cpp
FAMILY_SOURCE_instr   = workloads_instr.cpp
FAMILY_SOURCE_feed    = workloads_feed.cpp

FAMILY_DEFINE_system  = BENCH_FAMILY_SYSTEM
FAMILY_DEFINE_voice   = BENCH_FAMILY_VOICE
FAMILY_DEFINE_mem     = BENCH_FAMILY_MEM
FAMILY_DEFINE_mod     = BENCH_FAMILY_MOD
FAMILY_DEFINE_abl     = BENCH_FAMILY_ABL
FAMILY_DEFINE_sampler = BENCH_FAMILY_SAMPLER
FAMILY_DEFINE_body    = BENCH_FAMILY_BODY
FAMILY_DEFINE_bbd     = BENCH_FAMILY_BBD
FAMILY_DEFINE_sweep   = BENCH_FAMILY_SWEEP
FAMILY_DEFINE_instr   = BENCH_FAMILY_INSTR
FAMILY_DEFINE_feed    = BENCH_FAMILY_FEED

# Fail loudly on a typo rather than silently building a smaller image.
$(foreach f,$(BENCH_FAMILIES),\
  $(if $(FAMILY_SOURCE_$(f)),,$(error unknown bench family '$(f)')))
# Guard FAMILY_DEFINE_* the same way as FAMILY_SOURCE_* above. A family added
# with a source entry but no define entry would compile its workloads.cpp in
# (FAMILY_SOURCES) while silently contributing an empty FAMILY_DEFINES entry,
# so families.cpp's `#if BENCH_FAMILY_*` guard for it is never true and its
# registry entry disappears -- the image then self-reports fewer families
# than were requested, which run.py's validate_captures surfaces as "the
# flashed image and the --profile argument disagree", pointing the reader at
# a stale image instead of this Makefile's actual omission.
$(foreach f,$(BENCH_FAMILIES),\
  $(if $(FAMILY_DEFINE_$(f)),,$(error bench family '$(f)' has no FAMILY_DEFINE_ entry)))

FAMILY_SOURCES = $(foreach f,$(BENCH_FAMILIES),$(FAMILY_SOURCE_$(f)))
FAMILY_DEFINES = $(foreach f,$(BENCH_FAMILIES),$(FAMILY_DEFINE_$(f)))

CPP_SOURCES = \
	main.cpp \
	report.cpp \
	qspi_digest.cpp \
	rand_shim.cpp \
	runner.cpp \
	families.cpp \
	anchor.cpp \
	mem.cpp \
	$(FAMILY_SOURCES) \
	../engine/body/mode_bank.cpp \
	../engine/body/ks_string.cpp \
	../engine/body/body_voice.cpp \
	../engine/mod/lane.cpp \
	../engine/sampler/sampler_engine.cpp \
	../engine/sampler/sample_buffer.cpp \
	../engine/sampler/slice_map.cpp \
	../engine/mod/super_modulator.cpp \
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

ifeq ($(BENCH_OPTIMIZATION),o2)
override OPT := -O2
else ifeq ($(BENCH_OPTIMIZATION),o3)
override OPT := -O3
else
override OPT := -O3 -flto
endif

SYSTEM_FILES_DIR = $(LIBDAISY_DIR)/core
include $(SYSTEM_FILES_DIR)/Makefile

$(OBJECTS): $(BUILD_DIR)/bench_optimization.h

ifeq ($(BENCH_OPTIMIZATION),o3-lto)
LDFLAGS += -flto
endif

# --- git hash header --------------------------------------------------
# `-DBENCH_GIT_HASH=...` on the compile line is invisible to Make's
# dependency graph, so a stale build/main.o survives a HEAD move and keeps
# reporting the old hash (this bit once: a run labelled itself 5555422
# while HEAD was 0e6eeb5). Emit the hash as a real header instead, and make
# it a real prerequisite of the one object that uses it.
#
# Written by a tiny cross-platform helper only when content differs, so the
# header's mtime -- and therefore whether main.o rebuilds -- reflects whether
# the hash actually changed, not merely whether `make` ran.
C_INCLUDES += -I$(BUILD_DIR)

.PHONY: FORCE
FORCE:

$(BUILD_DIR)/git_hash.h: FORCE | $(BUILD_DIR)
	@python write_git_hash.py $@ $(GIT_HASH)

$(BUILD_DIR)/main.o: $(BUILD_DIR)/git_hash.h

# --- bench family selection header -------------------------------------
# `-DBENCH_FAMILY_*` on the compile line has the exact same hazard as
# `-DBENCH_GIT_HASH` above, and it is not hypothetical: switching
# BENCH_FAMILIES leaves a stale build/families.o believing it still holds
# the old family set. Narrow-after-wide dies at link on an undefined
# reference to a family the narrower rebuild dropped (families.o still
# references it); wide-after-narrow links *silently*, producing an image
# that reports the wide build's size while only containing the narrow
# family's workloads. Same fix, same shape as the git hash: emit the
# selection into a real header, written only when its content differs, and
# declare it a real prerequisite of the one object that reads it.
$(BUILD_DIR)/bench_families.h: FORCE | $(BUILD_DIR)
	@python write_bench_families.py $@ $(FAMILY_DEFINES)

$(BUILD_DIR)/families.o: $(BUILD_DIR)/bench_families.h

# --- execution layout header -------------------------------------------
# Like the hash and family headers above, this gives Make a real dependency
# edge when one build directory is switched between AXI and ITCM modes.
$(BUILD_DIR)/bench_layout.h: FORCE | $(BUILD_DIR)
	@python write_bench_layout.py $@ $(BENCH_LAYOUT)

$(BUILD_DIR)/report.o: $(BUILD_DIR)/bench_layout.h

$(BUILD_DIR)/bench_optimization.h: FORCE | $(BUILD_DIR)
	@python write_bench_optimization.py $@ $(BENCH_OPTIMIZATION)

$(BUILD_DIR)/report.o: $(BUILD_DIR)/bench_optimization.h

# --- transport header ---------------------------------------------------
# Same shape as the headers above, for the same reason: a bare
# `-DBENCH_TRANSPORT_USB` is invisible to Make, so switching transports
# would relink a stale report.o that still writes to a bkpt no debugger is
# there to service -- a board that runs, says nothing, and looks dead.
# Two objects read it: report.cpp for the write path, main.cpp for opening
# the line and for the jump back into the bootloader after BENCH_END.
$(BUILD_DIR)/bench_transport.h: FORCE | $(BUILD_DIR)
	@python write_bench_transport.py $@ $(BENCH_TRANSPORT)

$(BUILD_DIR)/report.o: $(BUILD_DIR)/bench_transport.h
$(BUILD_DIR)/main.o: $(BUILD_DIR)/bench_transport.h

# --- board header -------------------------------------------------------
# Same shape and the same reason as the transport header above, and the
# consequence here is the worst of the set: a bare -DBENCH_BOARD_PATCH_SM is
# invisible to Make, so switching boards in an existing build directory would
# relink a stale main.o or anchor.o carrying the OTHER board's init -- an
# image that runs, reports, and is labelled patch_sm while having brought up
# the Seed's clocks. That is a wrong number wearing a right label, which is
# exactly what this whole day exists to avoid.
#
# Two objects read it, both through src/hw/board.h: main.cpp for the board
# object and its init, anchor.cpp for the reference in run_anchors's
# signature.
$(BUILD_DIR)/bench_board.h: FORCE | $(BUILD_DIR)
	@python write_bench_board.py $@ $(BENCH_BOARD)

$(BUILD_DIR)/main.o: $(BUILD_DIR)/bench_board.h
$(BUILD_DIR)/anchor.o: $(BUILD_DIR)/bench_board.h

# --- cross-deck bus header -----------------------------------------------
# Same shape again: SPKY_DECK_BUS is read (transitively, via
# engine/parts/part.h's `#ifndef`/`#define`) by essentially every engine
# translation unit, not just one, so this header is a prerequisite of
# $(OBJECTS) as a whole -- like bench_optimization.h above -- rather than of
# a single .o. `-include` (C_INCLUDES below) puts the `#define` ahead of
# part.h's own `#ifndef SPKY_DECK_BUS` in every TU, so the header's value
# wins and the ad hoc `-DSPKY_DECK_BUS=0` compile-line form is never needed.
$(BUILD_DIR)/bench_deck_bus.h: FORCE | $(BUILD_DIR)
	@python write_bench_deck_bus.py $@ $(BENCH_DECK_BUS)

$(OBJECTS): $(BUILD_DIR)/bench_deck_bus.h
C_INCLUDES += -include $(BUILD_DIR)/bench_deck_bus.h

# Put the selector before the normal map so it consumes the chosen input
# sections first; alt_sram.lds then places every remaining section normally.
ifeq ($(BENCH_ITCM_HOT),1)
LDFLAGS := -Titcm_hot.lds $(LDFLAGS)
$(BUILD_DIR)/$(TARGET).elf: itcm_hot.lds
endif
