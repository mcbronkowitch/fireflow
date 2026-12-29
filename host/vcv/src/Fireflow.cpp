#include <cassert>
#include <cmath>
#include <algorithm>
#include <atomic>
#include <vector>
#include <cstdlib>
#include <osdialog.h>
#include "plugin.hpp"
#include "generated_panel.hpp"   // enums + control table (generated from res/gen_panel.py)
#include "control/params.hpp"    // ranges, generated beside the panel (same PARAMS list)
#include "ff_knob.hpp"           // the panel's own knob: dark cap, deck-accent collar
#include "ff_port.hpp"           // the panel's own jack: dark barrel, pewter ring
#include "ff_button.hpp"         // the panel's own keycap: dark cap, accent edge
#include "ff_light.hpp"          // the panel's own lamp: accent glow, red on REC
#include "init_patch.hpp"       // sampler.vcvm snapshot + non-param init state
#include "form_song_migration.hpp"
#include "link_migration.hpp"
#include "sampler/rec_snap.h"         // kSnapMaxBeatFrames: the REC rings' size
#include "control/bbd_edge_state.hpp"  // ENG->BBD edge detector (dependency-free, unit-tested)
#include "control/song_rung_state.hpp"  // SONG rung tracker (dependency-free, unit-tested)
#include "control/drift_settle_state.hpp"  // DRIFT left-stop edge detector (dependency-free, unit-tested)
#include "control/led_law.hpp"   // the panel's LED display law (Rack-free, unit-tested, shared with the firmware)
#include "control/mod_layer.hpp"         // the MOD latch layer's host-computed math (Rack-free, unit-tested)
#include "control/mod_clear.hpp"         // SHIFT + MOD's clear, shared with the firmware
#include "control/control_law.h"       // the control law pushParams() runs (Rack-free, shared with the firmware)
#include "control/clock_law.hpp"       // CLOCK/RESET tempo, pulse and restart (Rack-free, shared with the firmware)

// The portable engine core -- exactly the same headers the desktop render host
// and (later) the Daisy firmware use. No hardware type crosses this boundary.
#include "instrument.h"
#include "feed/feed_config.h"    // kDepthBase, the LANE_MOTION base on a FEED deck
#include "mod/divisions.h"
#include "mod/song_ladder.h"
#include "sampler_ui.hpp"

using namespace spkyvcv;

struct RecQuantity : SwitchQuantity {   // REC: RECORD on the Sampler, HOLD on ZAP
    bool hold() {
        return module && std::lround(module->params[paramId == REC_B ? ENGINE_B : ENGINE_A].getValue()) == 4;
    }
    std::string getLabel() override { return hold() ? "Hold the rhythm" : SwitchQuantity::getLabel(); }
    std::string getDisplayValueString() override {
        if (!hold()) return SwitchQuantity::getDisplayValueString();
        return getValue() > 0.5f ? "Held" : "Developing (VARY)";
    }
};

// RATE tooltip: the division name while grid (COUPLE >= split) is on, free
// Hz otherwise. The free branch is multiplied by PACE (spec 2026-08-12
// modulation-pace): SuperModulator::set_pace scales _base_hz in both
// branches of _update_rate, and free_hz's own comment (mod/divisions.h:55-56)
// promises this tooltip shows exactly the Hz the engine runs -- so leaving
// PACE out here would make that promise false the moment PACE moves off
// centre.
//
// The grid branch does NOT multiply PACE in, on purpose: it prints a
// division NAME, not a Hz number, and that name states a ratio to the
// transport's own beat. _update_rate scales this lane's _base_hz by _pace
// (super_modulator.cpp:28) and Instrument::_apply_tempo scales the
// transport's bpm by the same _pace, so the lane still runs at exactly
// division d of the paced transport's beat whatever PACE is doing -- the
// ratio, and so the name, stays true without any PACE term of its own.
// Multiplying PACE into this branch would make the printed name wrong, not
// right.

struct RateQuantity : ParamQuantity {
    std::string getDisplayValueString() override {
        if (module && module->params[COUPLE].getValue() >= control::kCoupleZoneSplit)
            return spky::kDivisions[spky::division_index(getValue())].name;
        const float pace = module
            ? spky::pace_mult(module->params[PACE].getValue()) : 1.f;
        return string::f("%.3f Hz", spky::free_hz(getValue()) * pace);
    }
};

// TIDE tooltip: the ratio-ladder rung while grid is on, the free multiplier
// otherwise (same table the engine snaps to, mod/divisions.h).
struct TideQuantity : ParamQuantity {
    std::string getDisplayValueString() override {
        if (module && module->params[COUPLE].getValue() >= control::kCoupleZoneSplit)
            return spky::kTideNames[spky::tide_index(getValue())];
        return string::f("x%.2f", spky::tide_free(getValue()));
    }
};

// PACE tooltip: prints mod/divisions.h's own pace_mult curve, in the same
// fraction-below-x1 style that curve's doc comment uses ("x1/5.7"), so the
// panel never needs a second copy of what the number means.
static std::string paceNumStr(float v) {
    return std::fabs(v - std::round(v)) < 0.05f
        ? string::f("%.0f", std::round(v)) : string::f("%.1f", v);
}
struct PaceQuantity : ParamQuantity {
    std::string getDisplayValueString() override {
        const float m = spky::pace_mult(getValue());
        // Collapse near-unity BEFORE picking a branch. Without this, m just
        // below 1 (knob roughly (0.4929, 0.5)) takes the fraction branch,
        // 1.f / m rounds to 1 under the same 0.05 tolerance paceNumStr uses,
        // and the result is "x1/" + "1" == "x1/1" -- a real string a player
        // could see, not just a display case. The mirror band just above
        // centre already printed "x1" correctly (paceNumStr(m) rounds m
        // itself to 1 there), so this check makes both sides of centre use
        // the same rule instead of one relying on it by accident.
        if (std::fabs(m - 1.f) < 0.05f) return "x1";
        return m < 1.f ? "x1/" + paceNumStr(1.f / m) : "x" + paceNumStr(m);
    }
};

// FLUX RATE tooltip: the synced division name (always synced). The knob IS
// the index now (task 6, spec 2026-08-09 hw-control-reduction) -- no more
// flux_division_index() round-trip through a 0..1 float. PACE (spec
// 2026-08-12 modulation-pace) does not reach here: FLUX's own delay stays in
// real time and never sees PACE's paced BPM (engine/fx/flux.h:44), so this
// division name still means what it always meant -- the same is true, for a
// different reason, of RATE's grid-mode name above it in this file: PACE
// stretches the Hz a grid lane runs at, but stretches the transport's beat
// by the same factor, so that name is still an accurate ratio too. Neither
// tooltip needs a PACE term; only the free-Hz branches (both files) do.
struct FluxRateQuantity : ParamQuantity {
    std::string getDisplayValueString() override {
        int k = spky::kFluxRateOffset + (int)std::lround(getValue());
        return spky::kDivisions[k].name;
    }
};

// FLUX FB tooltip: percent, reaching >100% into the tanh bloom.
struct FluxFbQuantity : ParamQuantity {
    std::string getDisplayValueString() override {
        return string::f("%.0f%%", getValue() * 120.f);
    }
};

// REVERB DECAY tooltip: the room's loop gain as a percentage, the same way
// FLUX FB reads. Past 100% the room feeds itself and blooms, so the number
// tells you exactly where that starts instead of leaving it to be found by
// ear. The figure comes from the engine's own curve -- never recompute it
// here, or the panel and the room drift apart.
struct RevDecayQuantity : ParamQuantity {
    std::string getDisplayValueString() override {
        return string::f("%.0f%%",
                         spky::AmbientReverb::decay_loop_gain(getValue()) * 100.f);
    }
};

// The append-only STAGES parameter is retained for patch compatibility, but
// now supplies the BBD engine's normalized PITCH lane base.
struct StagesQuantity : ParamQuantity {
    std::string getDisplayValueString() override {
        return string::f("pitch %.0f%%", getValue() * 100.f);
    }
};

// Is the deck this parameter belongs to on ZAP? Slot 4 of the ENG order
// (control_law.h) -- the slot, not the EngineId, like SubQuantity below.
static bool on_zap_deck(ParamQuantity& q, int deck_b_id) {
    if (!q.module) return false;
    const int engineId = q.paramId == deck_b_id ? ENGINE_B : ENGINE_A;
    return (int)std::lround(q.module->params[engineId].getValue()) == 4;
}

// LINK tooltip: unipolar THIN depth over the full knob travel. On a ZAP deck
// the same knob is GLTCH (control_law.h).
struct LinkQuantity : ParamQuantity {
    std::string getDisplayValueString() override {
        const float v = getValue();
        if (on_zap_deck(*this, LINK_B))
            return v > 0.f ? string::f("glitch %.0f %%", 100.f * v) : "off";
        return v > 0.005f ? string::f("thin %.0f %%", 100.f * v) : "off";
    }
};

// LVL on a ZAP deck: level up to control::kLvlCompSplit, squash above it. The
// tooltip names the half the knob is in. Every other deck keeps Rack's display.
struct LevelQuantity : ParamQuantity {
    std::string getLabel() override {
        return on_zap_deck(*this, COMP_B) ? "Level / Squash" : ParamQuantity::getLabel();
    }
    std::string getDisplayValueString() override {
        if (!on_zap_deck(*this, COMP_B)) return ParamQuantity::getDisplayValueString();
        const float v = getValue(), split = control::kLvlCompSplit;
        return v <= split ? string::f("level %.0f %%, squash off", 100.f * v / split)
                          : string::f("squash %.0f %%", 100.f * (v - split) / (1.f - split));
    }
};

// DETUNE is a panel SMKNOB now (spec 2026-08-09 hw-control-reduction task
// 10, out of the context menu). pushParams squares the knob before it
// reaches the engine (the first ~20 ct is where the fine beating lives, and
// a linear map would squeeze it into a fifth of the travel now that the
// ceiling is 105 ct) -- this display mirrors that same taper so the tooltip
// reads the cents the engine actually applies, not the raw knob position.
//
// On a ZAP deck the knob is BANK: eight equal zones of knob travel, counted
// from 1. The engine holds the old bank for 1.2 % of travel past a border
// (zap_cfg::kBankHyst); right on a border the number can be one ahead.
struct DetuneQuantity : ParamQuantity {
    std::string getDisplayValueString() override {
        const float v = getValue();
        if (on_zap_deck(*this, DETUNE_B))
            return string::f("bank %d", 1 + std::min(spky::zap_cfg::kBanks - 1,
                                                    (int)(v * spky::zap_cfg::kBanks)));
        return string::f("%.1f ct",
            v * v * spky::SynthEngine::kDetuneCeilCt);
    }
};

// SUB tooltip on a BBD deck only, where the caption reads INPUT. The
// percentage is the literal quantity, not a knob position: BbdEngine::set_sub
// stores its argument unmapped as _in_gain and process_in() multiplies the
// incoming audio by exactly that (bbd_engine.cpp), so 40% means 40% of what
// arrives -- there is no curve in between to misreport.
//
// Every other engine falls through to Rack's default display on purpose. This
// movement renames one caption and gives that one caption a unit; re-uniting
// the rest of the panel is a separate decision (2026-08-04) and deliberately
// not started here.
//
// Resolves its own deck from paramId, never a hardcoded one, for the same
// reason MelodyQuantity does below: a part must never read the other part's
// ENG.
struct SubQuantity : ParamQuantity {
    bool bbd_deck() {
        if (!module) return false;
        const int engineId = paramId == SUB_B ? ENGINE_B : ENGINE_A;
        // The ENG slot, not the EngineId: slot 5 is the BBD (control_law.h;
        // 4 until ZAP took that slot on 2026-12-22). This compared against
        // spky::ENGINE_BBD until 2026-10-28 -- an EngineId, numerically 5
        // too, but then a different slot -- so the "Input" label landed on
        // the wrong deck. The two being equal today is a coincidence.
        return (int)std::lround(module->params[engineId].getValue()) == 5;
    }
    std::string getLabel() override {
        return bbd_deck() ? "Input" : ParamQuantity::getLabel();
    }
    std::string getDisplayValueString() override {
        if (!bbd_deck()) return ParamQuantity::getDisplayValueString();
        return string::f("%.0f %%", getValue() * 100.f);
    }
};

// MELODY tooltip: the job changes with the deck's own ENG (spec 2026-08-03
// vcv-engine-aware-captions) -- Variation off the Sampler, Scan on it, the
// same split the faceplate caption (VARY/SCAN) draws. Resolves its own deck
// from paramId (MELODY_A vs MELODY_B), never a hardcoded one, so A and B
// report independently and a part never reads the other part's ENG.
struct MelodyQuantity : ParamQuantity {
    std::string getLabel() override {
        if (!module) return "Variation";
        const int engineId = paramId == MELODY_B ? ENGINE_B : ENGINE_A;
        const int eng = (int)std::lround(module->params[engineId].getValue());
        return eng == 6 ? "Scan" : "Variation";   // slot 6 = Sampler
    }
};

// CHOKE tooltip: zone-aware since the knob went continuous (plan
// 2026-08-22-choke-sidechain-duck -- task 1 gave the engine three zones per
// side by |c| instead of 5 snapped detents; this reads the same zones back).
// |c| == 0 is bypass; the duck zone (0 < |c| <= 0.5) reports the depth
// percentage the engine's own ramp reaches at this knob position
// (instrument.cpp: depth = min(amt, 0.5) * 2.4, glided but the tooltip reads
// the target); past 0.5 the two choke zones read exactly what the old
// 5-state switch printed. Sign picks the side the same way instrument.cpp's
// own pri/yld split does: negative = A has priority (ducks/chokes B),
// positive = B has priority.
//
// The zone runs to 120 %, not to 100 %: past 100 % (|c| = 0.4167) the engine
// stops deepening the multiply and starts shortening the follower instead, so
// the reading is called "pumps" rather than "ducks" there. Same knob, same
// zone, different mechanism -- and the word is the only warning the panel gives
// that the last sixth behaves differently.
struct ChokeQuantity : ParamQuantity {
    std::string getDisplayValueString() override {
        const float c = getValue();
        const float amt = std::fabs(c);
        if (amt < 1e-6f) return "Off";
        const char* pri = c < 0.f ? "A" : "B";
        const char* yld = c < 0.f ? "B" : "A";
        if (amt <= 0.5f) {
            const float pct = std::min(amt, 0.5f) * 2.4f * 100.f;
            return string::f("%s %s %s %.0f %%", pri,
                              pct > 100.f ? "pumps" : "ducks", yld, pct);
        }
        if (amt <= 0.75f)
            return string::f("%s chokes %s while playing", pri, yld);
        return string::f("%s chokes %s thru decay", pri, yld);
    }
};

struct ParamMenuSlider : ui::Slider {
    explicit ParamMenuSlider(ParamQuantity* pq) {
        box.size.x = 180.f;
        quantity = pq;
    }
};

// ENG is a seven-position switch (Synth/Wave/Body/Feed/Zap/BBD/Sampler). FfPadLatch
// retains Rack's native switch handling; this overlay only makes the
// non-Synth positions readable at a glance without changing its footprint.
// Indexed defensively: an out-of-range state (there isn't one today) reuses
// the last shade rather than reading past the array.
static const NVGcolor kEngineShades[] = {
    nvgRGBA(0, 0, 0, 0),          // Synth: no ring
    nvgRGBA(120, 210, 255, 145),  // Wave: blue
    nvgRGBA(160, 255, 150, 140),  // Body: green
    nvgRGBA(230, 140, 110, 140),  // Feed: warm ember
    nvgRGBA(255, 240, 110, 140),  // Zap: yellow (first try, 2026-12-22)
    nvgRGBA(230, 140, 255, 140),  // BBD: violet
    nvgRGBA(255, 174, 92, 105),   // Sampler: amber
};
struct EngineCycleLatch : FfPadLatch {
    void drawLayer(const DrawArgs& args, int layer) override {
        FfPadLatch::drawLayer(args, layer);
        if (layer != 1) return;
        engine::ParamQuantity* pq = getParamQuantity();
        if (!pq) return;
        const int state = static_cast<int>(std::round(pq->getValue()));
        if (state == 0) return;
        constexpr int kShadeCount = sizeof(kEngineShades) / sizeof(kEngineShades[0]);
        const NVGcolor color = kEngineShades[
            state >= 0 && state < kShadeCount ? state : kShadeCount - 1];
        const Vec c = box.size.div(2.f);
        nvgBeginPath(args.vg);
        nvgCircle(args.vg, c.x, c.y, 5.2f);
        nvgStrokeWidth(args.vg, 1.4f);
        nvgStrokeColor(args.vg, color);
        nvgStroke(args.vg);
    }
};

// SCALE tooltip: the raw index carried meaning at six entries and stopped
// carrying it at thirteen. Names come from the engine's table, never a copy.
struct ScaleQuantity : ParamQuantity {
    std::string getDisplayValueString() override {
        int i = (int)std::round(getValue());
        if (i < 0) i = 0;
        if (i >= spky::SCALE_LIST_COUNT) i = spky::SCALE_LIST_COUNT - 1;
        return spky::SCALE_NAMES[i];
    }
};

// Part A params occupy [0..PART_STRIDE), part B the next PART_STRIDE. The
// generator lays both part blocks out identically (same order, mirrored x) and
// emits PART_STRIDE; these guards catch any drift.
static_assert(RATE_B == RATE_A + PART_STRIDE, "part-block stride drifted from generator");
static_assert(TUNE_B == TUNE_A + PART_STRIDE, "part-block stride drifted from generator");
static_assert(SONG_B == SONG_A + PART_STRIDE, "part-block stride drifted from generator");

// REC is the exception and must never be read with pp()/ppb(). M5b appended it
// after the part blocks (gen_panel.py:359) so that adding it would not grow
// PART_STRIDE and shift every already-saved patch's part-B ids -- so REC_A/REC_B
// are adjacent trailing ids, not a strided pair. ppb(REC_A, 1) therefore indexed
// REC_A + 23 == 99 into a 78-element params vector: out of bounds, and part B
// could never record. Read them as `p ? REC_B : REC_A`, the way the REC lights
// already do.
static_assert(REC_B == REC_A + 1,
              "REC ids are trailing, not part-strided -- read them explicitly, never via pp()");

// REC used to close the param list; the MOD layer's appended block trails it
// now. The hazard the old assert guarded is UPGRADED, not gone: a pp()/ppb()
// read of any appended id no longer indexes out of bounds -- it silently
// aliases a mod-layer param. Appended params are read explicitly or through
// kModLayer, never via pp().
static_assert(MODBTN > REC_B, "mod-layer params must stay appended after REC");
static_assert(NUM_PARAMS == MODBTN + 51, "mod layer is 51 params: MODBTN + 50 depths");
static_assert((int)ffctl::NUM_PARAMS == (int)NUM_PARAMS, "control/params.hpp is stale");
static_assert((int)ffctl::MODBTN == (int)MODBTN, "control/params.hpp is stale");
static_assert((int)ffctl::NUM_LIGHTS == (int)NUM_LIGHTS, "control/params.hpp is stale");
static_assert((int)ffctl::MODBTN_L == (int)MODBTN_L, "control/params.hpp is stale");
static_assert((int)ffctl::SHIFTBTN_L == (int)SHIFTBTN_L, "control/params.hpp is stale");

// configControls() reads every range from the generated table, so the panel
// and the firmware's pot scaling cannot drift apart.
static const ffctl::ParamRange& rangeOf(int id) { return ffctl::kParamRange[id]; }

struct Fireflow : Module {
    spky::Instrument inst;
    spky::FxMem fxmem;

    // The 4 MiB stereo tape arena is heap-backed so each Rack Module remains
    // small enough for normal stack/value construction.
    std::vector<float> echoMem[spky::PART_COUNT][2];
    // The BBD part engine's two lines per deck, held by value like the echo
    // buffer above: 32 KB per line, 128 KB per module instance.
    float bbd[spky::PART_COUNT][2][spky::BbdEngine::kCells];
    // The ZAP part engine's GLTCH ring, one block of 256 KB per deck.
    // Heap-backed like the tape arena and sized once in the constructor, so
    // nothing allocates on the audio thread.
    std::vector<float> zapMem[spky::PART_COUNT];
    spky::AmbientReverb reverb;

    // The texture deck's record buffers. Unlike the echo/reverb memory above
    // these are NOT held by value: 42 s of stereo at 48 kHz is ~16 MB per
    // part. The engine's "no heap" contract binds engine/, not the host --
    // hosts allocate (desktop: std::vector, M6 firmware: SDRAM).
    static constexpr double kSamplerBufferSeconds = 42.0;
    std::vector<spky::SampleBuffer::Frame> samplerMem[spky::PART_COUNT];
    spkyvcv::SamplerPartState smp[spky::PART_COUNT];

    // REC on the bar (spec 2026-11-07-sampler-records-other-deck-on-the-bar
    // §4.2): one ring per deck, the longest beat the snap acts on plus the
    // writer's slack, frames at the engine rate. Always allocated (1.15 MB);
    // whether REC snaps is the menu's "REC snaps to bar", patch state under
    // the JSON key "recSnap", default off. The menu writes recSnap on the UI
    // thread; process() hands it to the engine.
    static constexpr size_t kRecRingFrames =
        static_cast<size_t>(spky::kSnapMaxBeatFrames) + spky::SamplerEngine::kRingSlack;
    std::vector<spky::SampleBuffer::Frame> recRing[spky::PART_COUNT];
    std::atomic<bool> recSnap { false };

    // First-use factory sample (Task 8): flipping ENG to Sampler on an empty
    // part autoloads res/factory.wav so the deck sounds within one gesture.
    // factoryTried[p] stops a failed load or a deliberate Clear from
    // re-triggering on the next control tick -- only onReset() clears it.
    //
    // The WAV itself must never be read from disk on the audio thread, so the
    // read is split from the decision: factoryNative holds the file decoded
    // at its OWN (native) sample rate, read at most once per module instance
    // in onAdd() (main thread, before process() ever runs for this
    // instance -- see onAdd() below). factoryL/factoryR hold that same audio
    // resampled to curSr, rebuilt in reinit() every time the engine rate
    // changes (so a device-rate change between part A's and part B's first
    // flip can't leave part B with audio pitched for the old rate).
    // pushParams (audio thread) only ever reads factoryL/factoryR -- a
    // memcpy via inst.load_sample, no disk I/O and no resample.
    bool factoryTried[spky::PART_COUNT] = {false, false};

    // DPTH was a menu slider for exactly one day (2026-08-19). It is a knob
    // now, so Rack persists it as a ParamId and this module holds no state
    // for it at all: the float array, its JSON key, its reset and the
    // slider all left together.
    spky::WavData factoryNative;
    bool factoryNativeTried = false;
    std::vector<float> factoryL, factoryR;

    float curSr = 0.f;
    dsp::ClockDivider ctrlDiv;              // throttle param push to control rate
    dsp::SchmittTrigger clockTrig, resetTrig;
    // A CLOCK / RESET edge since the last LED-law call. The law runs once in
    // 64 samples and an edge is one sample long, so it is latched here.
    bool clockSeen = false, resetSeen = false;
    // The CLOCK and RESET jack law (control/clock_law.hpp), called once per
    // sample. lastClockOut keeps its most recent result: the measured tempo
    // only changes on a pulse or on a knob takeover, so pushParams() reads it
    // from here at control rate.
    control::ClockLaw clockLaw;
    control::ClockOut lastClockOut;
    // Rack quantises to the hardware's brightness raster (spkyled::kLedSteps,
    // the board's block-rate latch) -- and applies the same perceptual gamma
    // curve on the way there (control/led_law.hpp's duty()) -- because a
    // module that breathes more finely, or more linearly, than the panel ever
    // can is validating itself against the wrong instrument.
    spkyled::Panel ledPanel;
    dsp::ClockDivider ledDiv;               // throttle the LED law; 750 Hz at 48 kHz, scales with sample rate
    int ledDuty[NUM_LIGHTS] = {0};
    std::atomic<bool> resyncReq { false };  // menu "Resync to bar" -> audio thread
    std::atomic<bool> modClearedReq { false };  // menu "Clear MOD layer" -> the lamp's receipt
    std::atomic<bool> zapBackReq[2] {{ false }, { false }};  // menu "Back to the held rhythm" -> audio thread
    std::atomic<bool> modClearedOneReq { false };            // a knob's "Clear modulation" -> one blink
    // TUNE's menu, the hardware's SHIFT + TUNE: hold the root, or let it ring
    // for kRootRingS after a pick. Not saved.
    std::atomic<bool> rootHold[2]    {{ false }, { false }};
    std::atomic<bool> rootRingReq[2] {{ false }, { false }};
    float rootRing[2] = {0.f, 0.f};                          // s left, audio thread only
    static constexpr float kRootRingS = 2.f;
    bool pendingRestore = false;    // dataFromJson ran before onAdd; content reload deferred

    Fireflow() {
        config(NUM_PARAMS, NUM_INPUTS, NUM_OUTPUTS, NUM_LIGHTS);
        configControls();
        for (int p = 0; p < spky::PART_COUNT; ++p) {
            fxmem.bbd[p][0] = bbd[p][0];
            fxmem.bbd[p][1] = bbd[p][1];
            zapMem[p].assign(spky::zap_cfg::kGlitchCells, 0.f);
            fxmem.zap[p] = zapMem[p].data();
        }
        fxmem.zap_cells = spky::zap_cfg::kGlitchCells;
        fxmem.reverb = &reverb;
        ctrlDiv.setDivision(16);
        ledDiv.setDivision(64);
    }

    void configControls() {
        for (const auto& c : kParamCtls) {
            const std::string lbl = c.tip;
            const float init = initParamDefault(c.id);
            switch (c.kind) {
                case WK_BIGKNOB:
                case WK_SMKNOB:
                    if (c.id == RATE_A || c.id == RATE_B)
                        configParam<RateQuantity>(c.id, rangeOf(c.id).lo, rangeOf(c.id).hi, init, lbl);
                    else if (c.id == CHOKE)  // event-priority, continuous, zone-aware tooltip
                        configParam<ChokeQuantity>(c.id, rangeOf(c.id).lo, rangeOf(c.id).hi, init, lbl);
                    else if (c.id == PULL)  // bipolar chord gravity between the decks (spec 2026-07-19 pull-chord-gravity)
                        configParam(c.id, rangeOf(c.id).lo, rangeOf(c.id).hi, init,
                                    "Chord gravity: left = A leads, right = B leads");
                    else if (c.id == FILT_A || c.id == FILT_B)  // bipolar cutoff trim
                        configParam(c.id, rangeOf(c.id).lo, rangeOf(c.id).hi, init, lbl);
                    else if (c.id == PAN_A || c.id == PAN_B)  // per-deck balance, dry only (spec 2026-08-30 pan)
                        configParam(c.id, rangeOf(c.id).lo, rangeOf(c.id).hi, init, lbl);
                    else if (c.id == TIDE)  // texture-lane rate, snaps in the GRID zone
                        configParam<TideQuantity>(c.id, rangeOf(c.id).lo, rangeOf(c.id).hi, init, lbl);
                    else if (c.id == FLUXFB_A || c.id == FLUXFB_B)
                        configParam<FluxFbQuantity>(c.id, rangeOf(c.id).lo, rangeOf(c.id).hi, init, lbl);
                    else if (c.id == REV_DECAY)
                        configParam<RevDecayQuantity>(c.id, rangeOf(c.id).lo, rangeOf(c.id).hi, init, lbl);
                    else if (c.id == LINK_A || c.id == LINK_B)
                        configParam<LinkQuantity>(c.id, rangeOf(c.id).lo, rangeOf(c.id).hi, init, lbl);
                    else if (c.id == COMP_A || c.id == COMP_B)
                        configParam<LevelQuantity>(c.id, rangeOf(c.id).lo, rangeOf(c.id).hi, init, lbl);
                    else if (c.id == STAGES_A || c.id == STAGES_B)
                        configParam<StagesQuantity>(c.id, rangeOf(c.id).lo, rangeOf(c.id).hi, init, lbl);
                    else if (c.id == SUB_A || c.id == SUB_B)  // INPUT (%) on BBD
                        configParam<SubQuantity>(c.id, rangeOf(c.id).lo, rangeOf(c.id).hi, init, lbl);
                    else if (c.id == SOURCE_A || c.id == SOURCE_B) {
                        auto* source = configParam(
                            c.id, rangeOf(c.id).lo, rangeOf(c.id).hi, init,
                            c.id == SOURCE_A ? "SOURCE A" : "SOURCE B");
                        source->description =
                            "Controls Synth TIMB, Wave FRAME, Body MATL, Feed BOND, Zap CLANG, BBD DRIVE or Sampler ORG according to the selected engine.";
                    }
                    else if (c.id == DETUNE_A || c.id == DETUNE_B)
                        // DETUNE is a real panel control now (kParamCtls),
                        // same as every other control in this loop -- only
                        // the display quantity is still bespoke, for the
                        // squared-cents tooltip (see DetuneQuantity above).
                        configParam<DetuneQuantity>(c.id, rangeOf(c.id).lo, rangeOf(c.id).hi, init, lbl);
                    else if (c.id == PACE)
                        configParam<PaceQuantity>(c.id, rangeOf(c.id).lo, rangeOf(c.id).hi, init, lbl);
                    else
                        configParam(c.id, rangeOf(c.id).lo, rangeOf(c.id).hi, init, lbl);
                    break;
                case WK_KNOBC:
                    if (c.id == MELODY_A || c.id == MELODY_B)
                        // MELODY (bipolar): both decks loop — A drifts a
                        // little, B is frozen. Tooltip name follows ENG
                        // through MelodyQuantity.
                        configParam<MelodyQuantity>(c.id, rangeOf(c.id).lo, rangeOf(c.id).hi, init, lbl);
                    else
                        // GRIT (bipolar): sign picks Drive/Reduce, magnitude
                        // is the mix (spec 2026-08-09 hw-control-reduction
                        // task 4; see pushParams for the dead-zone math).
                        configParam(c.id, rangeOf(c.id).lo, rangeOf(c.id).hi, init, lbl);
                    break;
                case WK_KNOBI:
                    if (c.id == SCALE)
                        // The default comes from the snapshot like every other
                        // control's. It used to be hard-coded to
                        // spky::SCALE_LYDIAN here, which is how the module
                        // could boot Lydian while INIT_DEFAULTS said
                        // Mixolydian -- the bench audition read the table, the
                        // panel did not, and nothing compared them.
                        configParam<ScaleQuantity>(c.id, rangeOf(c.id).lo, rangeOf(c.id).hi,
                                                   init, "Scale");
                    else if (c.id == SONG_A || c.id == SONG_B) {
                        // SONG walks a curated 14-rung ladder through the
                        // (Principle, SongMode) grid (engine/mod/song_ladder.h)
                        // -- FORM is gone, absorbed into this one knob. Labels
                        // are composed from the ladder itself, one source, so
                        // the table and its labels can never drift apart.
                        static const char* kFormWords[] = {
                            "TWO MOTIFS", "ONE + VAR", "HIERARCHICAL",
                            "CALL / RESPONSE", "OSTINATO"};
                        static const char* kSongWords[] = {
                            "AAAB", "ABAB", "ABBB", "BUILD",
                            "ROTATE", "MIRROR", "OFF"};
                        std::vector<std::string> rungs;
                        for (int i = 0; i < spky::kSongLadderCount; ++i) {
                            const spky::SongRung& r = spky::song_ladder_at(i);
                            rungs.push_back(std::string(kFormWords[r.form]) +
                                            " / " + kSongWords[r.song]);
                        }
                        configSwitch(c.id, rangeOf(c.id).lo, rangeOf(c.id).hi,
                                     init, "Song", rungs);
                    }
                    // TIME: 12-detent knob over the synced FLUX divisions
                    // (task 6, spec 2026-08-09 hw-control-reduction). The
                    // knob value IS the index now -- 0..kFluxRateCount - 1,
                    // spky::kFluxRateCount reachable positions (0..11) --
                    // replacing the old 0..1 SMKNOB that ran through
                    // flux_division_index().
                    else if (c.id == FLUXRATE_A || c.id == FLUXRATE_B)
                        configParam<FluxRateQuantity>(
                            c.id, rangeOf(c.id).lo, rangeOf(c.id).hi,
                            init, lbl);
                    // ROOT per deck (spec 2026-10-18 root-and-wobl-knobs):
                    // 12 detents, E at the left stop, D# at the right. The
                    // tooltip names the note -- sharps, English names, the
                    // way SCALE's tooltip uses English scale names -- not
                    // the generic "Steps" an unknown KNOBI would get below.
                    else if (c.id == ROOT_A || c.id == ROOT_B)
                        configSwitch(c.id, rangeOf(c.id).lo, rangeOf(c.id).hi, init, "Root",
                                     {"E", "F", "F#", "G", "G#", "A",
                                      "A#", "B", "C", "C#", "D", "D#"});
                    else  // STEPS_A / STEPS_B
                        configParam(c.id, rangeOf(c.id).lo, rangeOf(c.id).hi, init, "Steps");
                    getParamQuantity(c.id)->snapEnabled = true;
                    break;
                case WK_SW2:
                    // Unreachable: no control in kParamCtls carries WK_SW2 any
                    // more (it was SYNC's kind; COUPLE absorbed SYNC as the
                    // right-hand end of its own axis, task 7, spec 2026-08-09
                    // hw-control-reduction). The enum entry stays alive only
                    // because the HW draft widget's own switch (below) still
                    // handles it. This branch used to silently configure
                    // WHATEVER lands here next as a switch named "Sync" with
                    // "Free"/"Synced" labels -- a loud stop instead: do not
                    // resurrect that call for a future WK_SW2 control, write
                    // fresh labels for whatever it actually is.
                    assert(false &&
                           "WK_SW2: no live control uses this kind in configControls()");
                    break;
                case WK_LATCH:
                    if (c.id == REC_A || c.id == REC_B)
                        configSwitch<RecQuantity>(c.id, rangeOf(c.id).lo, rangeOf(c.id).hi, init, "Record",
                                     {"Stopped", "Recording"});
                    else if (c.id == ENGINE_A || c.id == ENGINE_B) {
                        configSwitch(c.id, rangeOf(c.id).lo, rangeOf(c.id).hi, init, "Engine",
                                     {"Synth", "Wave", "Body", "Feed", "Zap",
                                      "BBD", "Sampler"});
                        getParamQuantity(c.id)->snapEnabled = true;
                    }
                    else {
                        // Unreachable: the old STEP pad's boolean latch merged
                        // into STEPS_A/STEPS_B (a WK_KNOBI knob) long before
                        // this branch, so no LATCH-kind control besides
                        // REC_A/B and ENGINE_A/B reaches here today. Loud stop
                        // instead of silently configuring a future third
                        // LATCH control as an "Off"/"On" STEP switch it may
                        // not be.
                        assert(false &&
                               "WK_LATCH: control is neither REC_A/B nor ENGINE_A/B");
                    }
                    break;
                case WK_SMBTN:
                    // Unreachable: no control in kParamCtls carries WK_SMBTN
                    // any more. The enum entry stays alive only because the HW
                    // draft widget's own switch (below) still handles it.
                    assert(false &&
                           "WK_SMBTN: no live control uses this kind in configControls()");
                    break;
                default: break;
            }
        }
        // DRIVE_A/B retired (spec 2026-08-09 hw-control-reduction task 9): the
        // menu-only quantity and its submenu slider are gone -- the value
        // never reached the engine (see the pushParams comment below where
        // its old id used to be read). DETUNE (task 10) rejoined kParamCtls
        // earlier and no longer needs an explicit call of its own -- see the
        // DETUNE_A/B branch inside the loop above.
        // panel labels are short ("L", "PIT"); the group legend carries the rest,
        // so tooltips use the control table's spelled-out tip instead
        for (const auto& c : kInputCtls)  configInput(c.id, c.tip);
        for (const auto& c : kHwModInputCtls) configInput(c.id, c.tip);
        for (const auto& c : kOutputCtls) configOutput(c.id, c.tip);

        // MOD latch layer (spec 2026-08-22). The depth params are deliberately
        // NOT in kParamCtls -- the big panel never shows them; the HW widget
        // stacks each one on its sound twin and the latch picks which is
        // visible. Names come from the generator, so the tooltip and the
        // wreath on the plate can never drift apart. Every depth is bipolar
        // -1..+1 whatever its sound twin's range is: it scales a swing and
        // picks which reading of the lane that swing follows (left = S&H), it
        // is not a second copy of the knob. Noon is standstill, dead-zoned in
        // mod_layer.hpp so it is reachable on a pot.
        configSwitch(MODBTN, rangeOf(MODBTN).lo, rangeOf(MODBTN).hi,
                     initParamDefault(MODBTN), "MOD layer", {"Off", "On"});
        for (const auto& t : kModLayer)
            configParam(t.depthId, rangeOf(t.depthId).lo, rangeOf(t.depthId).hi,
                        initParamDefault(t.depthId), t.name);
    }

    // Re-init the engine for a new sample rate. Without the snapshot below,
    // every rate change silently discarded a loaded or recorded sample (an
    // M5a finding). Two things destroy it: the buffers are sized in FRAMES so
    // a rate change resizes them, and inst.init() ends in SampleBuffer::clear()
    // which memsets the whole buffer. So the content must be copied OUT into
    // separate storage first and pushed back afterwards -- reading it out of
    // the buffer after init() would read zeroes.
    //
    // Up to 16 MB per part, twice, but only when the user changes their audio
    // device, and onSampleRateChange runs on the main thread with the engine
    // paused. The snapshot is NOT resampled -- it plays transposed at the new
    // rate. That is varispeed, and it is the instrument's idiom. (File LOADS
    // do resample, see sampler_ui.hpp: importing at the wrong pitch is a bug,
    // re-rating material already in the buffer is tape.)
    void reinit(float sr) {
        std::vector<float> snapL[spky::PART_COUNT], snapR[spky::PART_COUNT];
        for (int p = 0; p < spky::PART_COUNT; ++p) {
            const size_t n = inst.sampler_rec_size(p);
            const spky::SampleBuffer::Frame* f = inst.sampler_data(p);
            if (!n || !f) continue;
            snapL[p].resize(n);
            snapR[p].resize(n);
            for (size_t i = 0; i < n; ++i) { snapL[p][i] = f[i].l; snapR[p][i] = f[i].r; }
        }

        const float prevSr = curSr;
        curSr = sr;
        for (int p = 0; p < spky::PART_COUNT; ++p) {
            for (int ch = 0; ch < 2; ++ch) {
                if (echoMem[p][ch].size() != spky::Flux::kMaxSamples)
                    echoMem[p][ch].resize(spky::Flux::kMaxSamples);
                fxmem.echo[p][ch] = echoMem[p][ch].data();
            }
        }
        const size_t frames = (size_t)(kSamplerBufferSeconds * (double)sr);
        for (int p = 0; p < spky::PART_COUNT; ++p) {
            if (samplerMem[p].size() != frames) samplerMem[p].resize(frames);
            fxmem.sampler_buf[p] = samplerMem[p].data();
        }
        fxmem.sampler_frames = frames;
        for (int p = 0; p < spky::PART_COUNT; ++p) {
            if (recRing[p].size() != kRecRingFrames) recRing[p].resize(kRecRingFrames);
            fxmem.rec_ring[p] = recRing[p].data();
        }
        fxmem.rec_ring_frames = kRecRingFrames;

        // The song offset (spec 2026-10-18 root-and-wobl-knobs §2.1) latches
        // inside init() from the root the quantizer still holds -- init()
        // does not reset it. So the CURRENT params' root goes in first,
        // rounded exactly as the control law rounds it. On Initialize Rack
        // has already reset ROOT_A/B to A, so init() latches 0; without this
        // push it latched the pre-Initialize root, and since the next tick's
        // set_root() only moves the grid, the factory patch played
        // transposed until its next rebuild (final review, finding 1). An SR
        // change or a patch open latches the patch's own root the same way.
        // Guarded by test_panel.py's test_reinit_pushes_the_root_before_init.
        inst.set_root(spky::PART_A, control::root_from_knob(params[ROOT_A].getValue()));
        inst.set_root(spky::PART_B, control::root_from_knob(params[ROOT_B].getValue()));
        inst.init(sr, fxmem);
        inst.set_rec_snap(recSnap);
        // A new rate, a patch open or Initialize is a discontinuity for the
        // clock too: init() drops the period history, any held external tempo
        // and a pending reset, and the knob owns the tempo again (spec
        // 2026-10-19 clock-and-reset-jacks §6).
        clockLaw.init(sr);
        lastClockOut = control::ClockOut{};
        // A jack already high here is a level, not an edge: Rack's reset()
        // leaves the trigger UNINITIALIZED, and a high input then only sets
        // it HIGH, so a RESET held high does not restart on the first sample.
        clockTrig.reset();
        resetTrig.reset();
        // init() put every value the law ever sent back to its default; the
        // law's sent-value cache must forget them, or the next tick would
        // skip them as unchanged (control_law.h). Re-arms no edge detector.
        law.on_instrument_init();

        for (int p = 0; p < spky::PART_COUNT; ++p)
            if (!snapL[p].empty())
                inst.load_sample(p, snapL[p].data(), snapR[p].data(), snapL[p].size());

        // Rebuild the factory-drone cache for the (possibly new) rate.
        // factoryNative is decoded from disk exactly once, in onAdd() --
        // this only resamples the already-decoded buffer, so reinit() stays
        // disk-free even when it's called from process()'s reactive
        // sample-rate-change fallback. Skipped when the rate hasn't actually
        // changed and the cache is already built, so calling reinit() twice
        // in a row at the same rate (documented above, and onReset() does
        // exactly this) doesn't redo the resample for nothing.
        if (!factoryNative.l.empty() && (sr != prevSr || factoryL.empty())) {
            factoryL = factoryNative.l;
            factoryR = factoryNative.r;
            if (factoryNative.sample_rate > 0
                && (float)factoryNative.sample_rate != sr) {
                const double ratio = (double)sr / (double)factoryNative.sample_rate;
                spkyvcv::resample_linear(factoryL, ratio);
                spkyvcv::resample_linear(factoryR, ratio);
            }
        }
    }

    void onSampleRateChange(const SampleRateChangeEvent& e) override {
        reinit(e.sampleRate);
    }

    // A bypassed module is not called, so the clock law saw no samples while
    // CLOCK kept running: the first interval after the gap is not a period.
    // Drop the history; the clock counts as running again after two new valid
    // edges (spec 2026-10-19 clock-and-reset-jacks §6). The triggers forget
    // their level too: a jack that went high during the bypass is a level,
    // not an edge, on the first sample back.
    void onUnBypass(const UnBypassEvent& e) override {
        clockLaw.discontinuity();
        clockTrig.reset();
        resetTrig.reset();
    }

    // The host side of control/control_law.h: what needs Rack or a file.
    struct VcvHooks {
        Fireflow* m;
        void after_engine(int p, int eng, spky::Instrument& inst) {
            // moved verbatim from pushParams: the factory autoload (Task 8)
            // First-user experience: flipping ENG to Sampler on an empty part
            // loads the factory drone, so one pad press makes sound. It never
            // overwrites content -- sampler_empty() is the whole guard, and
            // once loaded it behaves like any other sample (REC overdubs it,
            // Clear clears it, and factoryLoaded keeps it out of patch
            // storage).
            // factoryL/factoryR are prepared off the audio thread (onAdd()
            // reads+decodes, reinit() resamples -- see the members' comment
            // above). load_sample() itself still begins with SampleBuffer::
            // clear(), which used to memset the WHOLE 42 s allocation (16.1
            // MB) unconditionally -- 1.5-3 ms inside one process() call
            // against a 5.3 ms budget at a 256-sample block, worse at 128/64
            // (I-3). This branch only ever fires when sampler_empty(p) is
            // true, i.e. the buffer's _size is already 0, so with
            // SampleBuffer::clear()'s _size==0 fast path (sample_buffer.cpp)
            // that memset is skipped here: what actually runs is the guard
            // check above plus a ~3.4 MB memcpy of the factory sample.
            if (eng == 6 && !m->smp[p].testTone && inst.sampler_empty(p)
                     && !m->factoryTried[p]) {
                m->factoryTried[p] = true;
                if (!m->factoryL.empty()) {
                    inst.load_sample(p, m->factoryL.data(), m->factoryR.data(),
                                     m->factoryL.size());
                    m->smp[p].factoryLoaded = true;
                }
            }
        }
    };
    control::ControlLawT<spky::Instrument, VcvHooks> law;
    float knobs[NUM_PARAMS] = {};

    void pushParams() {
        for (int i = 0; i < NUM_PARAMS; ++i) knobs[i] = params[i].getValue();
        control::Options opt;
        for (int p = 0; p < spky::PART_COUNT; ++p) {
            opt.deck[p] = {smp[p].tapeIdx, smp[p].reverse, smp[p].feedback,
                           smp[p].testTone, smp[p].exciteTape,
                           smp[p].exciteOtherDeck, smp[p].exciteAudioIn};
        }
        // The MOD jacks, hard-wired: MOD1..MOD4 = FILT, TIMB, DEC, LVL per
        // deck (control::CvJack). Clamped to +-5 V because that is all the
        // board's CV inputs take; no isConnected() test, for the reason CLOCK
        // and RESET have none -- an open jack reads 0 V, and 0 is "no jack"
        // to the law. Only FireflowHW draws them; on the 42 HP panel they
        // stay at 0.
        static const int kModJack[spky::PART_COUNT][control::CV_COUNT] = {
            {MOD1_A, MOD2_A, MOD3_A, MOD4_A}, {MOD1_B, MOD2_B, MOD3_B, MOD4_B}};
        for (int p = 0; p < spky::PART_COUNT; ++p)
            for (int j = 0; j < control::CV_COUNT; ++j)
                opt.cv[p][j] = clamp(inputs[kModJack[p][j]].getVoltage()
                                     / control::kCvVoltsPerTravel, -1.f, 1.f);
        // 0 = no external clock, the TEMPO knob sets the tempo.
        opt.measured_bpm = lastClockOut.measured_bpm;
        VcvHooks hooks{this};
        const control::Events ev = law.tick(knobs, opt, inst, hooks);
        for (int p = 0; p < spky::PART_COUNT; ++p) {
            if (ev.bbd_edge[p]) {            // spec 5.11 / 5.12, see control_law.h
                params[p ? FLUX_B : FLUX_A].setValue(0.f);
                smp[p].exciteOtherDeck = true;
            }
            if (ev.rec_release[p])           // HOLD on ZAP is not RECORD on Sampler
                params[p ? REC_B : REC_A].setValue(0.f);
            if (ev.rec_started[p]) {         // the buffer no longer matches a source
                smp[p].path.clear();
                smp[p].factoryLoaded = false;
            }
        }
    }

    void process(const ProcessArgs& args) override {
        if (args.sampleRate != curSr) reinit(args.sampleRate);

        // CLOCK and RESET go through control::ClockLaw, the same law the
        // firmware runs (spec 2026-10-19 clock-and-reset-jacks §6). There is
        // deliberately no isConnected() test on either jack: the board cannot
        // tell a plugged cable from an open input, so an unplugged jack here
        // reads 0 V, never edges, and times out exactly as it does there.
        // Identical behaviour in both hosts beats a VCV-only shortcut. The
        // Schmitt thresholds stay at 0.1 / 1 V. An unpatched input's voltage
        // is 0, so the triggers see no edge.
        const bool clockEdge = clockTrig.process(inputs[CLOCK].getVoltage(), 0.1f, 1.f);
        const bool resetEdge = resetTrig.process(inputs[RESET].getVoltage(), 0.1f, 1.f);
        lastClockOut = clockLaw.step(1, clockEdge, resetEdge,
                                     params[TEMPO].getValue(), inst.beat_phase());
        // Pulse first: a reset in the same call counts as arriving before its
        // pulse, and the restart then lands on that pulse as the 1. The pulse
        // that starts a clock whose first edge came with a RESET is counted,
        // not rounded (spec 2026-10-19 clock-and-reset-jacks §10).
        if (lastClockOut.pulse)
            lastClockOut.counted ? inst.clock_pulse_counted() : inst.clock_pulse();
        if (lastClockOut.restart) inst.restart(lastClockOut.restart_age);
        // The lamps show the jack, not the effect: latched here, cleared after
        // fill(). The menu's "Resync to bar" also resets the transport but is
        // not a pulse at the jack, and stays a bar-only reset.
        clockSeen |= lastClockOut.clock_lamp;
        resetSeen |= lastClockOut.reset_lamp;
        if (resyncReq.exchange(false))
            inst.reset_transport();
        for (int p = 0; p < spky::PART_COUNT; ++p)
            if (zapBackReq[p].exchange(false)) inst.zap_back(p);
        // The menu's "REC snaps to bar", on the audio thread. The rings are
        // always there, so the engine never refuses it and this fires once.
        if (recSnap != inst.rec_snap())
            inst.set_rec_snap(recSnap);

        if (ctrlDiv.process()) {
            for (int p = 0; p < spky::PART_COUNT; ++p) {
                if (rootRingReq[p].exchange(false)) rootRing[p] = kRootRingS;
                else if (rootRing[p] > 0.f)
                    rootRing[p] -= ctrlDiv.getDivision() * args.sampleTime;
                inst.set_tuning(p, rootHold[p] || rootRing[p] > 0.f);
            }
            pushParams();
        }

        const bool haveIn = inputs[IN_L].isConnected() || inputs[IN_R].isConnected();
        float inl = inputs[IN_L].getVoltage() * 0.2f;   // ±5V -> ±1
        float inr = inputs[IN_R].isConnected() ? inputs[IN_R].getVoltage() * 0.2f : inl;
        float outl = 0.f, outr = 0.f;
        inst.process(haveIn ? &inl : nullptr, haveIn ? &inr : nullptr,
                     &outl, &outr, 1);

        outputs[OUT_L].setVoltage(clamp(outl, -1.f, 1.f) * 5.f);
        outputs[OUT_R].setVoltage(clamp(outr, -1.f, 1.f) * 5.f);

        // per-part modulation taps -> the rest of the rack
        outputs[PITCH_A].setVoltage(clamp(inst.pitch_cv(0), -1.f, 1.f) * 5.f);
        outputs[PITCH_B].setVoltage(clamp(inst.pitch_cv(1), -1.f, 1.f) * 5.f);
        outputs[GATE_A].setVoltage(inst.gate(0) ? 10.f : 0.f);
        outputs[GATE_B].setVoltage(inst.gate(1) ? 10.f : 0.f);

        // One law, one call, every LightId -- control/led_law.hpp. Quantised
        // to spkyled::kLedSteps AND run through the same perceptual gamma even
        // here: that is the raster the hardware lamps get, and a Rack module
        // that breathes more finely, or more linearly, than the panel ever
        // can is validating itself against the wrong instrument.
        if (ledDiv.process()) {
            const float dt = ledDiv.getDivision() * args.sampleTime;
            spkyled::LedInputs in;
            in.mod_latched = params[MODBTN].getValue() > 0.5f;
            in.clock_pulse = clockSeen;
            in.reset_pulse = resetSeen;
            in.mod_cleared = modClearedReq.exchange(false);
            in.mod_cleared_one = modClearedOneReq.exchange(false);
            clockSeen = resetSeen = false;
            spkyled::fill(inst, ledPanel, dt, spkyled::kLedSteps, in, ledDuty);
            for (int i = 0; i < NUM_LIGHTS; ++i)
                lights[i].setBrightness(float(ledDuty[i]) / float(spkyled::kLedSteps - 1));
        }
    }

    void onReset() override {
        // Rack Initialize restores the complete init patch, including the
        // parameter defaults and an empty sampler ready for the bundled
        // factory WAV. A mid-session Clear still stays cleared.
        for (int p = 0; p < spky::PART_COUNT; ++p) {
            smp[p] = SamplerPartState{};
            inst.sampler_clear(p);
            factoryTried[p] = false;
            rootHold[p] = false;
        }
        // Rack resets params (including SONG_A/B) to their default
        // BEFORE calling onReset(). Without this re-arm, an
        // already-ticking module's stale pre-Initialize rung would make
        // the reset-to-default SONG value look like a giant turn of the
        // knob and fire a re-roll on the very next control tick
        // (song_rung_state.hpp).
        // Rack resets DRIFT to its default BEFORE calling onReset() too --
        // without this re-arm, an already-ticking module whose DRIFT was off
        // the stop would see the reset-to-default value and, if that default
        // sits in the settle zone, treat it as a genuine entry and fire
        // settle() on the very next control tick (drift_settle_state.hpp).
        law.on_reset();
        reinit(curSr > 0.f ? curSr : 48000.f);
    }

    // --- persistence -----------------------------------------------------
    // FORM and SONG themselves are ordinary Rack parameters. The marker lets
    // dataFromJson distinguish their new meanings from the stable numeric
    // slots used by older patches.
    json_t* dataToJson() override {
        json_t* root = json_object();
        json_object_set_new(root, "formSongVersion", json_integer(1));
        json_object_set_new(root, "linkVersion", json_integer(1));
        json_object_set_new(root, "recSnap", json_boolean(recSnap));

        json_t* parts = json_array();
        for (int p = 0; p < spky::PART_COUNT; ++p) {
            json_t* o = json_object();
            json_object_set_new(o, "path", json_string(smp[p].path.c_str()));
            json_object_set_new(o, "tape", json_integer(smp[p].tapeIdx));
            json_object_set_new(o, "reverse", json_boolean(smp[p].reverse));
            json_object_set_new(o, "feedback", json_real(smp[p].feedback));
            json_object_set_new(o, "testTone", json_boolean(smp[p].testTone));
            json_object_set_new(o, "factory", json_boolean(smp[p].factoryLoaded));
            // "autoload already consumed / user cleared this" -- without
            // persisting it, Clear -> Save -> reopen resets factoryTried to
            // its construction-time false, and the factory drone refills the
            // deliberately-cleared part on the first control tick after
            // patch open with no user gesture at all (I-1b).
            json_object_set_new(o, "factoryTried", json_boolean(factoryTried[p]));
            // BODY's excitation bus (design spec §6) -- patch state, not a
            // performance control. A missing key on load leaves the
            // constructor default (tape on, deck/audio off) in place, so old
            // patches load with tape-only excitation, matching what a
            // pre-Task-10 patch effectively had.
            json_object_set_new(o, "exciteTape", json_boolean(smp[p].exciteTape));
            json_object_set_new(o, "exciteOtherDeck", json_boolean(smp[p].exciteOtherDeck));
            json_object_set_new(o, "exciteAudioIn", json_boolean(smp[p].exciteAudioIn));
            json_array_append_new(parts, o);
        }
        json_object_set_new(root, "sampler", parts);
        return root;
    }

    // LINK migration must straddle Rack's base loader: paramsFromJson clamps
    // the old bipolar values to this build's 0..1 range before dataFromJson.
    // FORM/SONG stays in dataFromJson; the migrations touch disjoint ids.
    void fromJson(json_t* module_root) override {
        json_t* data = json_object_get(module_root, "data");
        json_t* link_version = data ? json_object_get(data, "linkVersion") : nullptr;
        const bool modern_link = is_modern_link_version(
            link_version && json_is_integer(link_version),
            link_version && json_is_integer(link_version)
                ? json_integer_value(link_version) : 0);

        bool have_raw[spky::PART_COUNT] = {};
        float migrated[spky::PART_COUNT] = {};
        if (!modern_link) {
            json_t* raw_params = json_object_get(module_root, "params");
            size_t i;
            json_t* raw_param;
            json_array_foreach(raw_params, i, raw_param) {
                json_t* id_json = json_object_get(raw_param, "id");
                json_t* value_json = json_object_get(raw_param, "value");
                if (!json_is_integer(id_json) || !json_is_number(value_json)) continue;
                const int id = (int)json_integer_value(id_json);
                for (int p = 0; p < spky::PART_COUNT; ++p) {
                    if (id != (p ? LINK_B : LINK_A)) continue;
                    have_raw[p] = true;
                    migrated[p] = migrate_legacy_link((float)json_number_value(value_json));
                }
            }
        }

        Module::fromJson(module_root);
        if (!modern_link)
            for (int p = 0; p < spky::PART_COUNT; ++p)
                if (have_raw[p])
                    params[p ? LINK_B : LINK_A].setValue(migrated[p]);
    }

    void dataFromJson(json_t* root) override {
        if (!root) return;
        {   // absent (an older patch) -> off
            json_t* v = json_object_get(root, "recSnap");
            recSnap = v && json_boolean_value(v);
        }
        json_t* version = json_object_get(root, "formSongVersion");
        const bool modern = is_modern_form_song_version(
            version && json_is_integer(version),
            version && json_is_integer(version) ? json_integer_value(version) : 0);
        if (!modern) {
            json_t* bases = json_object_get(root, "lastBasis");
            json_t* principles = json_object_get(root, "principle");
            for (int p = 0; p < spky::PART_COUNT; ++p) {
                json_t* basis = json_is_array(bases) ? json_array_get(bases, p) : nullptr;
                json_t* principle =
                    json_is_array(principles) ? json_array_get(principles, p) : nullptr;
                const FormSongMigration migrated = migrate_legacy_form_song(
                    bases != nullptr,
                    basis && json_is_integer(basis),
                    basis && json_is_integer(basis) ? json_integer_value(basis) : 0,
                    principle && json_is_integer(principle),
                    principle && json_is_integer(principle)
                        ? json_integer_value(principle) : 0);
                // The old FORM ParamIds no longer exist -- SONG absorbed them
                // (spec 2026-08-09 hw-control-reduction task 3). Land on the first
                // ladder rung that carries the migrated Principle; every
                // Principle appears in the ladder, so this always finds one.
                int rung = 0;
                for (int i = 0; i < spky::kSongLadderCount; ++i) {
                    if (spky::song_ladder_at(i).form == migrated.form) {
                        rung = i;
                        break;
                    }
                }
                params[p ? SONG_B : SONG_A].setValue((float)rung);
            }
        }

        json_t* parts = json_object_get(root, "sampler");
        if (!parts) return;
        for (int p = 0; p < spky::PART_COUNT; ++p) {
            json_t* o = json_array_get(parts, p);
            if (!o) continue;
            if (json_t* v = json_object_get(o, "path"))
                smp[p].path = json_string_value(v) ? json_string_value(v) : "";
            if (json_t* v = json_object_get(o, "tape"))     smp[p].tapeIdx = (int)json_integer_value(v);
            if (json_t* v = json_object_get(o, "reverse"))  smp[p].reverse = json_boolean_value(v);
            if (json_t* v = json_object_get(o, "feedback")) smp[p].feedback = (float)json_real_value(v);
            if (json_t* v = json_object_get(o, "testTone")) smp[p].testTone = json_boolean_value(v);
            if (json_t* v = json_object_get(o, "factory"))  smp[p].factoryLoaded = json_boolean_value(v);
            // Explicit default (not the `if (v)` pattern used above): a
            // legacy patch with no such key must still zero this out, not
            // silently inherit whatever the live module's factoryTried
            // happened to be before this load. Persisted intent otherwise
            // always wins -- see restoreSamplerContent()'s terminal branch,
            // which no longer overwrites this.
            json_t* v = json_object_get(o, "factoryTried");
            factoryTried[p] = v ? json_boolean_value(v) : false;
            // Read-guarded like every other field here: a patch saved before
            // this task has none of these keys, so the struct's own
            // defaults (tape on, deck/audio off) stand.
            if (json_t* e = json_object_get(o, "exciteTape"))
                smp[p].exciteTape = json_boolean_value(e);
            if (json_t* e = json_object_get(o, "exciteOtherDeck"))
                smp[p].exciteOtherDeck = json_boolean_value(e);
            if (json_t* e = json_object_get(o, "exciteAudioIn"))
                smp[p].exciteAudioIn = json_boolean_value(e);
        }
        // On a whole-patch open, dataFromJson runs before the module is in
        // the engine (curSr == 0.f, reinit() hasn't sized the sampler
        // buffers), so content restore is deferred to onAdd(). But Rack also
        // calls dataFromJson on an already-live module -- right-click preset
        // load and module paste go through ModuleWidget::loadAction/
        // pasteJsonAction, not Engine::addModule_NoLock, so onAdd() never
        // fires again for those. curSr > 0.f (Task 7) is the "already
        // initialised" test: restore immediately in that case instead of
        // leaving the buffer stale forever. pendingRestore stays reserved
        // for the fresh-add path -- exactly one of the two restores the
        // content for a given JSON load, never both.
        if (curSr > 0.f) {
            pendingRestore = false;
            restoreSamplerContent();
            // This is a restore into an ALREADY-LIVE module (right-click Load
            // preset / module paste), not a fresh add -- the law has already
            // ticked at least once, so its BBD edge state is seeded from
            // BEFORE this restore. law.on_restore() re-arms all of it (see
            // bbd_edge_state.hpp, song_rung_state.hpp, drift_settle_state.hpp)
            // so the very next control tick treats whatever ENG, SONG rung
            // and DRIFT position this JSON just set as a fresh baseline, not
            // a transition: no SONG re-roll from a rung that merely differs
            // from the module's previous one, no settle() from a DRIFT that
            // merely sits in the zone. The BBD edge is the same: an engine
            // switch lands inside process() blocks after the tick that asks
            // for it, so the law holds the edge re-armed until the restored
            // engine has landed -- a preset saved on BBD and loaded over a
            // deck live on another engine keeps its saved FLUX and
            // exciteOtherDeck (control_law.h, _bbdRestoring; this used to
            // drop FLUX to 0, fixed 2026-10-09). The fresh-add path (curSr == 0.f, the else branch
            // below) needs no re-arm: no tick has run yet, so the first-tick
            // baseline already applies.
            law.on_restore();
        } else {
            pendingRestore = true;
        }
    }

    std::string storedWavPath(int p) {
        return system::join(createPatchStorageDirectory(),
                            p ? "sample_b.wav" : "sample_a.wav");
    }

    // Same target file as storedWavPath(), but never creates the patch
    // storage directory. For check-and-delete callers: creating an empty
    // modules/<id>/ directory on every save (via createPatchStorageDirectory)
    // even for instances that never touched the sampler is pure litter.
    std::string storedWavPathNoCreate(int p) {
        return system::join(getPatchStorageDirectory(),
                            p ? "sample_b.wav" : "sample_a.wav");
    }

    void onSave(const SaveEvent& e) override {
        Module::onSave(e);
        // The recorded texture has no file of its own -- without this it dies
        // with the session. Only content that did not come from a file or the
        // factory WAV needs writing: those two reload from their source.
        for (int p = 0; p < spky::PART_COUNT; ++p) {
            // Any part this save will NOT write its own stored WAV for --
            // it now has a file path, is factory-loaded, or has nothing
            // recorded -- must not be left holding a stale one from an
            // earlier save. Rack garbage-collects patch storage per MODULE,
            // not per file, so e.g. record -> save (writes a stored WAV) ->
            // load a WAV over it -> save again would otherwise leave that
            // first recording (up to 16 MB) sitting in patch storage
            // forever, unreachable but real disk weight inside the user's
            // patch (I-1a's empty-part case, generalised to every reason a
            // part might skip writing). Hoisted above the old skip guard so
            // it fires for the path/factory cases too, not just the empty
            // one. Deliberately structured so this can never race the write
            // below: willWrite and the delete are mutually exclusive by
            // construction, so a part about to be (re)written this save
            // never has its about-to-be-overwritten file deleted out from
            // under it first.
            const bool willWrite = smp[p].path.empty() && !smp[p].factoryLoaded
                                  && inst.sampler_rec_size(p) != 0;
            if (!willWrite) {
                // Uses the no-create variant: a pure check-and-delete must
                // not mkdir a patch storage directory that would otherwise
                // never exist for an instance that never touched the
                // sampler.
                const std::string stored = storedWavPathNoCreate(p);
                if (system::isFile(stored) && !system::remove(stored)) {
                    // Windows in particular can leave a locked or read-only
                    // file undeletable; failing silently here would let the
                    // stale WAV survive and restoreSamplerContent() reload it
                    // right back on reopen -- the original I-1a bug, with no
                    // diagnostic to explain why.
                    WARN("Fireflow: could not remove stale sampler %d WAV %s",
                         p, stored.c_str());
                }
                continue;
            }
            std::string err;
            if (!spkyvcv::save_wav_from(inst, p, storedWavPath(p), curSr, err))
                WARN("Fireflow: could not store sampler %d: %s", p, err.c_str());
        }
    }

    // Shared by onAdd() (fresh patch-open add) and dataFromJson() (preset
    // load / paste on an already-live module) -- exactly one of those two
    // call sites invokes this per JSON load, see the comments at each.
    void restoreSamplerContent() {
        // Engine::addModule_NoLock dispatches AddEvent *before*
        // SampleRateChangeEvent, so for a freshly-added instance curSr is
        // still its construction-time 0 and inst/samplerMem have never been
        // sized (reinit() has not run yet) -- loading here would write into
        // an uninitialised engine. reinit() is safe to call twice in a row
        // (it snapshots any already-loaded content out and back in around
        // the resize/init), so forcing it now does not race the
        // SampleRateChangeEvent that follows this call. On the already-live
        // path (called from dataFromJson) curSr is already > 0.f, so this
        // is a no-op there.
        // Captured BEFORE the reinit() above can change curSr: it is the
        // "this is the fresh-add path" test, not merely "was curSr 0 a
        // moment ago" -- see the stored-WAV comment below.
        const bool freshAdd = (curSr <= 0.f);
        if (freshAdd) reinit(APP->engine->getSampleRate());
        for (int p = 0; p < spky::PART_COUNT; ++p) {
            std::string err;
            if (!smp[p].path.empty()) {
                if (spkyvcv::load_wav_into(inst, p, smp[p].path, curSr, err))
                    continue;
                WARN("Fireflow: sampler %d could not reload %s: %s",
                     p, smp[p].path.c_str(), err.c_str());
                // Deliberately falls through instead of continue-ing: the
                // file may have moved, been renamed, or the patch may have
                // been opened on another machine -- the ordinary case for a
                // user-loaded WAV, not a rare one. Without this the live
                // buffer keeps whatever audio the module was already playing
                // while path/menu/JSON all describe a load that never
                // actually happened (the same I-2 symptom, surviving in this
                // error path). Falls into the stored-WAV check below (fresh-
                // add only, harmless no-op on the live path) and then the
                // terminal clear if that also finds nothing.
            }
            // getPatchStorageDirectory() is scoped to the CURRENT patch and
            // module id, not to the preset being loaded. On a live preset
            // load or module paste (freshAdd == false) it points at THIS
            // patch's own autosave directory, so reading a stored WAV there
            // would pull content that belongs to neither the preset nor the
            // user's intent into a part the preset describes as empty.
            // Restrict the stored-WAV branch to the fresh-add path, where
            // the directory really is the patch being opened (I-2 note).
            if (freshAdd) {
                const std::string stored = system::join(getPatchStorageDirectory(),
                                                        p ? "sample_b.wav" : "sample_a.wav");
                if (system::isFile(stored)) {
                    if (spkyvcv::load_wav_into(inst, p, stored, curSr, err))
                        continue;
                    WARN("Fireflow: sampler %d could not reload stored %s: %s",
                         p, stored.c_str(), err.c_str());
                }
            }
            // Neither a file path nor (fresh-add only) a stored WAV exists
            // for this part. This function must be total: on the live path
            // (preset load / paste) the buffer may already hold whatever the
            // module was playing before, and nothing else will clear it --
            // the menu, the JSON and the REC LED would all describe the new
            // preset while the old audio kept playing (I-2). Safe on the
            // fresh-add path too: the buffer there is already zeroed by the
            // reinit() above.
            //
            // Deliberately does NOT touch factoryTried[p] here. dataFromJson
            // just restored it from this same JSON (defaulting to false for
            // legacy patches with no such key) -- overwriting it back to
            // false would discard exactly the intent a deliberate Clear ->
            // Save persisted, and the factory drone would refill a part the
            // user emptied on purpose, on the very first control tick after
            // reopen with no user gesture at all. onReset() (Rack
            // Initialize) remains the only thing that un-consumes this guard.
            inst.sampler_clear(p);
        }
    }

    // Decode res/factory.wav at its native rate, at most once per module
    // instance. Must only ever be called from onAdd() (main thread): onAdd()
    // completes as part of the synchronous addModule() call, before the
    // module widget exists for the user to touch and before process() ever
    // runs for this instance -- the same happens-before guarantee
    // restoreSamplerContent()'s onAdd() call already relies on. reinit()
    // deliberately does NOT read disk itself (only resamples this cache), so
    // that process()'s reactive `sampleRate != curSr` fallback -- which does
    // run on the audio thread -- can never trigger a file read.
    void loadFactoryNative() {
        if (factoryNativeTried) return;
        factoryNativeTried = true;
        std::string err;
        const std::string fp = asset::plugin(pluginInstance, "res/factory.wav");
        if (!spky::read_wav(fp, factoryNative, err)) {
            WARN("Fireflow: factory sample unavailable: %s", err.c_str());
            factoryNative.l.clear();
            factoryNative.r.clear();
        }
    }

    void onAdd(const AddEvent& e) override {
        Module::onAdd(e);
        // Must run before restoreSamplerContent() (which may force an
        // immediate reinit() below): reinit() only resamples factoryNative,
        // it doesn't read it, so the cache has to already be populated (or
        // confirmed unreadable) by the time any reinit() call happens.
        loadFactoryNative();
        if (!pendingRestore) return;
        pendingRestore = false;
        restoreSamplerContent();
    }
};

// --- live LED ring ------------------------------------------------------------
// One per part. Draws 32 dots in the light layer (glows additively over Rack's
// darkened room). Each of the five lanes lights a moving dot at its position;
// a lane that just fired flashes. Idle -> dark (no fake motion).
struct SpkyRing : Widget {
    Fireflow* module = nullptr;
    int part = 0;

    SpkyRing(Fireflow* m, int p) : module(m), part(p) {
        float d = mm2px(2.f * (kRingR + kRingDotR + 0.5f));
        box.size = Vec(d, d);
    }

    void drawLayer(const DrawArgs& args, int layer) override {
        if (layer != 1) return;
        const float TWO_PI = 6.2831853f;
        Vec c = box.size.div(2.f);
        float R  = mm2px(kRingR);
        float dr = mm2px(kRingDotR);

        float bright[kRingDots] = {};
        if (module) {
            for (int s = 0; s < spky::LANE_COUNT; ++s) {
                float v = clamp(module->inst.lane_output(part, s), -1.f, 1.f);
                float posf = (v * 0.5f + 0.5f) * kRingDots;      // 0..32
                int i0 = ((int)std::floor(posf)) % kRingDots;
                if (i0 < 0) i0 += kRingDots;
                int i1 = (i0 + 1) % kRingDots;
                float frac = posf - std::floor(posf);
                float boost = module->inst.lane_fired(part, s) ? 1.f : 0.6f;
                bright[i0] = std::max(bright[i0], (1.f - frac) * boost);
                bright[i1] = std::max(bright[i1], frac * boost);
            }
        }
        // per-part glow colour from the generator (A solder green, B copper)
        const unsigned gc = kColGlow[part];
        const float cr = ((gc >> 16) & 0xFF) / 255.f;
        const float cg = ((gc >> 8)  & 0xFF) / 255.f;
        const float cb = ( gc        & 0xFF) / 255.f;
        for (int i = 0; i < kRingDots; ++i) {
            float b = bright[i];
            if (b <= 0.02f) continue;
            float a = TWO_PI * i / kRingDots;
            Vec p = c.plus(Vec(std::sin(a), -std::cos(a)).mult(R));
            nvgBeginPath(args.vg);
            nvgCircle(args.vg, p.x, p.y, dr * 2.6f);
            nvgFillColor(args.vg, nvgRGBAf(cr, cg, cb, 0.25f * b));
            nvgFill(args.vg);
            nvgBeginPath(args.vg);
            nvgCircle(args.vg, p.x, p.y, dr);
            nvgFillColor(args.vg, nvgRGBAf(cr, cg, cb, b));
            nvgFill(args.vg);
        }

        // --- sampler read position (spec 2026-07-21 morphagene-controls) ---
        // Drawn separately rather than through bright[]: that array carries
        // brightness only, and every dot in it is kColGlow[part], so a head
        // folded into it would be indistinguishable from a lane. Warm white
        // at full brightness reads as "this one is different" without a
        // second palette. On a synth part, or with nothing recorded, nothing
        // is drawn -- an idle ring stays dark, as it does today.
        //
        // sampler_last_spawn_pos(), NOT sampler_scan_pos(): scan_pos() is only
        // the tape-head OFFSET accumulated by SCAN, not where grains actually
        // read from -- that is clamp(SOURCE)*span + scan_pos + jitter, folded
        // (SamplerEngine::_spawn_one). With ORGANIZE parked mid-buffer,
        // scan_pos() sits at 0 while the cloud reads from the middle, which
        // would show the dot in the wrong place. last_spawn_pos() is the
        // actual centre of the most recently spawned grain, which is what
        // the spec's "Der Kopf wird sichtbar" asks for.
        if (module && module->inst.engine_id(part) == spky::ENGINE_SAMPLER) {
            const size_t content = module->inst.sampler_rec_size(part);
            if (content > 0) {
                const float frac =
                    module->inst.sampler_last_spawn_pos(part) / float(content);
                const float a = TWO_PI * frac;
                Vec hp = c.plus(Vec(std::sin(a), -std::cos(a)).mult(R));
                nvgBeginPath(args.vg);
                nvgCircle(args.vg, hp.x, hp.y, dr * 3.0f);
                nvgFillColor(args.vg, nvgRGBAf(1.f, 0.95f, 0.85f, 0.20f));
                nvgFill(args.vg);
                nvgBeginPath(args.vg);
                nvgCircle(args.vg, hp.x, hp.y, dr * 1.15f);
                nvgFillColor(args.vg, nvgRGBAf(1.f, 0.95f, 0.85f, 0.95f));
                nvgFill(args.vg);
            }
        }
    }
};

// --- panel text ---------------------------------------------------------------
// Rack's SVG loader (NanoSVG) ignores <text>, so the faceplate ships with none
// of its lettering visible. Every caption is drawn here with nvgText, straight
// out of the generated tables: position, anchor, size and colour all come from
// res/gen_panel.py (PanelCtl::lbl/anchor/lblSize/lblRgb), so the SVG preview and
// Rack can never drift apart. Font is a stock Rack asset, present in every
// v2 install -- note it has no bold cut, so the SVG's bold legends render
// regular here. That is accepted.
static int roundedEngineState(Fireflow* module, int engineId) {
    return module
        ? static_cast<int>(std::round(module->params[engineId].getValue()))
        : 0;
}

static bool isBbdSelected(Fireflow* module, int engineId) {
    return roundedEngineState(module, engineId) == 5;
}

// One definition of "the REC key has a job on this deck" -- RECORD on the
// Sampler, HOLD on ZAP -- shared by the pad's visibility rule (ctlVisible
// below) and the REC LED's (RecDeckOnly below). Duplicating the comparison would let the two drift, and this
// file's guards match on source text, so a second copy of an expression can
// also silently redirect a mutation test elsewhere.
static bool recDeck(Fireflow* m, int engineId) {
    const int e = roundedEngineState(m, engineId);
    return e == 4 || e == 6;
}

// A control is visible only where it does something. Two share the upper-left
// VOICE coordinate -- ATTACK on four engines, STAGES on the BBD -- so only one
// may ever draw there. REC has a coordinate of its own but no job outside ZAP
// and the Sampler: the control law gates it on the engine, and its LED is dark
// elsewhere.
static bool ctlVisible(Fireflow* m, int id) {
    switch (id) {
        case ATTACK_A: return !isBbdSelected(m, ENGINE_A);
        case ATTACK_B: return !isBbdSelected(m, ENGINE_B);
        case STAGES_A: return  isBbdSelected(m, ENGINE_A);
        case STAGES_B: return  isBbdSelected(m, ENGINE_B);
        case REC_A: return recDeck(m, ENGINE_A);
        case REC_B: return recDeck(m, ENGINE_B);
        default:       return true;
    }
}

// Widget half of ctlVisible. The caption loop and the widget must answer the
// same question from the same place, or a control can be hidden while its
// word is still drawn.
template <typename W>
struct SlotVisible : W {
    Fireflow* fireflow = nullptr;
    int ctlId = 0;

    void step() override {
        this->setVisible(ctlVisible(fireflow, ctlId));
        W::step();
    }
};

// MOD latch layer (spec 2026-08-22 §5). Module absent -- the browser
// preview -- counts as unlatched, so the browser shows the sound panel.
static bool modLatched(Fireflow* m) {
    return m && m->params[MODBTN].getValue() > 0.5f;
}

// The sound half of a wreathed knob: hidden while the layer holds. Combines
// with ctlVisible so ATTACK keeps its BBD hiding under the layer too.
template <typename W>
struct ModSound : W {
    Fireflow* fireflow = nullptr;
    int ctlId = 0;
    void step() override {
        this->setVisible(ctlVisible(fireflow, ctlId) && !modLatched(fireflow));
        W::step();
    }
};

// The depth half: visible only while latched, and only where its sound twin
// would be (an ATTACK depth has no business on a BBD deck).
template <typename W>
struct ModDepth : W {
    Fireflow* fireflow = nullptr;
    int soundId = 0;
    void step() override {
        this->setVisible(ctlVisible(fireflow, soundId) && modLatched(fireflow));
        W::step();
    }
};

// The LED half of the REC rule. It takes the deck's ENGINE PARAM id,
// not the light's own id: a LightId is a different enum from a ParamId and the
// two spaces must never meet (REC_A_L == 2 == DENSITY_A). See the captions
// note further below (PanelText's `dynamic` flag) for what happened the last
// time an id crossed enum spaces here.
template <typename W>
struct RecDeckOnly : W {
    Fireflow* fireflow = nullptr;
    int engineId = ENGINE_A;

    void step() override {
        this->setVisible(recDeck(fireflow, engineId));
        W::step();
    }
};

struct PanelText : Widget {
    Fireflow* module;
    explicit PanelText(Fireflow* m) : module(m) {}

    void draw(const DrawArgs& args) override {
        std::shared_ptr<Font> font =
            APP->window->loadFont(asset::system("res/fonts/ShareTechMono-Regular.ttf"));
        if (!font) return;
        nvgFontFaceId(args.vg, font->handle);
        nvgTextAlign(args.vg, NVG_ALIGN_CENTER | NVG_ALIGN_BASELINE);

        auto col = [](unsigned rgb) {
            return nvgRGB((rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF);
        };
        auto text = [&](float xmm, float ymm, float szmm, NVGcolor c, const char* s) {
            nvgFontSize(args.vg, mm2px(szmm));
            nvgFillColor(args.vg, c);
            Vec p = mm2px(Vec(xmm, ymm));
            nvgText(args.vg, p.x, p.y, s, NULL);
        };
        auto alignOf = [](unsigned char a) {
            return a == 1 ? NVG_ALIGN_LEFT : a == 2 ? NVG_ALIGN_RIGHT
                                                    : NVG_ALIGN_CENTER;
        };
        // Every caption that depends on state resolves here, out of the
        // generated table. Position, anchor, size and colour still come from
        // the same PanelCtl, so a dynamic word can never land anywhere its
        // resting word would not have.
        auto caption = [&](const PanelCtl& c) -> const char* {
            for (const auto& d : kDynCaptions) {
                if (d.id != c.id) continue;
                if (!module) return d.words[0];   // browser preview = Synth
                int v = (int)std::round(module->params[d.driverId].getValue());
                if (v < 0) v = 0;
                if (v >= d.count) v = d.count - 1;
                return d.words[v];
            }
            return c.label;
        };
        // PanelCtl::id is a different enum per table -- a ParamId in
        // kParamCtls, an InputId in kInputCtls, an OutputId in kOutputCtls --
        // and all three start counting at 0. kDynCaptions/ctlVisible only
        // know about ParamIds, so resolving them against an Input/OutputId
        // is not "the same id, different table": it is a coincidence that a
        // jack id happens to equal some param's id, and the caption for that
        // unrelated param would draw on the jack instead. The `dynamic` flag
        // keeps that lookup inside the param id-space it was built for; do
        // not "simplify" it away by calling caption()/ctlVisible() for every
        // table unconditionally.
        auto captions = [&](const PanelCtl* t, size_t n, bool dynamic) {
            for (size_t i = 0; i < n; ++i) {
                if (!t[i].label[0]) continue;
                if (dynamic && !ctlVisible(module, t[i].id)) continue;
                nvgTextAlign(args.vg, alignOf(t[i].anchor) | NVG_ALIGN_BASELINE);
                text(t[i].lbl.x, t[i].lbl.y, t[i].lblSize, col(t[i].lblRgb),
                     dynamic ? caption(t[i]) : t[i].label);
            }
            nvgTextAlign(args.vg, NVG_ALIGN_CENTER | NVG_ALIGN_BASELINE);
        };
        captions(kParamCtls,  sizeof(kParamCtls)  / sizeof(kParamCtls[0]),  true);
        captions(kInputCtls,  sizeof(kInputCtls)  / sizeof(kInputCtls[0]),  false);
        captions(kOutputCtls, sizeof(kOutputCtls) / sizeof(kOutputCtls[0]), false);

        // section titles + brand -- the shared TEXTS table from the generator,
        // so runtime lettering matches the SVG preview one-to-one. PanelTxt
        // carries the same (x, y, anchor, size, colour) shape as PanelCtl.lbl
        // for that reason alone: every row here sits middle-anchored. What
        // actually needs a non-middle anchor is PanelCtl's own lettering --
        // the radial orbit captions and the white-on-well jack labels --
        // not anything drawn from this table.
        for (const auto& t : kPanelTexts) {
            nvgTextLetterSpacing(args.vg, mm2px(t.spacing));
            nvgTextAlign(args.vg, alignOf(t.anchor) | NVG_ALIGN_BASELINE);
            text(t.mm.x, t.mm.y, t.size, col(t.rgb), t.str);
        }
        nvgTextAlign(args.vg, NVG_ALIGN_CENTER | NVG_ALIGN_BASELINE);
        nvgTextLetterSpacing(args.vg, 0.f);
    }
};


// --- sampler edit-layer menu ---------------------------------------------------
// Overdub feedback is a continuous value with no panel home -- the menu
// slider is its only surface. 0.95 (~-3 dB) is the engine default. The knob
// is normalised 0..1; the engine maps it to -60..0 dB internally
// (SampleBuffer::set_feedback), so the display is a percentage of the knob,
// not a dB figure.
struct FeedbackQuantity : Quantity {
    float* v;
    explicit FeedbackQuantity(float* p) : v(p) {}
    void  setValue(float x) override { *v = clamp(x, 0.f, 1.f); }
    float getValue() override        { return *v; }
    float getMinValue() override     { return 0.f; }
    float getMaxValue() override     { return 1.f; }
    float getDefaultValue() override { return 0.95f; }
    std::string getLabel() override  { return "Overdub feedback"; }
    std::string getDisplayValueString() override {
        return string::f("%.0f%%", getValue() * 100.f);
    }
};

struct FeedbackSlider : ui::Slider {
    explicit FeedbackSlider(float* v) {
        box.size.x = 180.f;
        quantity = new FeedbackQuantity(v);
    }
    ~FeedbackSlider() override { delete quantity; }
};

// --- shared context menu --------------------------------------------------
// Lifted out of FireflowWidget::appendContextMenu verbatim (refactor only,
// no behaviour change) so the HW draft widget can share it: both widgets
// wrap the same Fireflow module, so the menu content is identical, just the
// panel around it differs.
static void appendFireflowMenu(Menu* menu, Fireflow* m) {
    menu->addChild(new MenuSeparator);
    // Same gesture as a pulse into RST: zero the downbeat and restart the
    // loops at the bar start (a live STEPS turn leaves them free-running).
    menu->addChild(createMenuItem("Resync loops to bar", "",
                                  [m]() { m->resyncReq = true; }));
    // The hardware's SHIFT + MOD (control/mod_clear.hpp). Rack has no SHIFT
    // key, so the gesture lives here.
    menu->addChild(createMenuItem("Clear MOD layer", "", [m]() {
        for (const ffctl::ModTarget& t : ffctl::kModLayer)
            m->params[t.depthId].setValue(ffctl::mod_clear_value(t));
        m->modClearedReq = true;
    }));
    // The hardware's SHIFT + REC on a ZAP deck (spec 2026-12-23 zap-evolve).
    for (int p = 0; p < spky::PART_COUNT; ++p) {
        if (roundedEngineState(m, p ? ENGINE_B : ENGINE_A) != 4) continue;
        menu->addChild(createMenuItem(
            p ? "Back to the held rhythm (deck B)" : "Back to the held rhythm (deck A)", "",
            [m, p]() { m->zapBackReq[p] = true; }));
    }
    // REC on the bar (spec 2026-11-07-sampler-records-other-deck-on-the-bar):
    // a REC press in the first beat after a bar line records from the line,
    // one in the last beat waits for the next. Off by default in Rack.
    menu->addChild(createBoolMenuItem("REC snaps to bar", "",
        [m]() { return m->recSnap.load(); },
        [m](bool on) { m->recSnap = on; }));

    // DRIVE_A/B retired (spec 2026-08-09 hw-control-reduction task 9): the
    // menu-only slider never reached the engine (its BBD drive target is a
    // mod lane, not a panel/menu control -- see bbd_engine.cpp's
    // set_targets()), so it leaves with no replacement. DETUNE used to have
    // the same widgetless shape, but task 10 moved it back onto the panel as
    // a real performance control -- its slider lives there now
    // (kParamCtls/DetuneQuantity), not in this menu.

    if (isBbdSelected(m, ENGINE_A)) {
        menu->addChild(createSubmenuItem("BBD A — Freeze Attack", "", [m](Menu* sub) {
            sub->addChild(new ParamMenuSlider(m->getParamQuantity(ATTACK_A)));
        }));
    }
    if (isBbdSelected(m, ENGINE_B)) {
        menu->addChild(createSubmenuItem("BBD B — Freeze Attack", "", [m](Menu* sub) {
            sub->addChild(new ParamMenuSlider(m->getParamQuantity(ATTACK_B)));
        }));
    }

    // BODY's excitation bus (design spec §6) plus, since the
    // cross-deck-audio-bus branch (spec 2026-07-31 bbd-part-engine §4.4),
    // the audio-rate cross-deck tap: patch state, not a performance
    // control -- there is no panel knob for any of this, so it lives
    // here, same shape as Detune A/B above. Defaults: tape on, other
    // deck / audio in off.
    //
    // "Excite: FLUX tape" and "Excite: audio in" are still exactly what
    // they say: BODY-only, inert everywhere else. "Excite: other deck"
    // is NOT -- exciteOtherDeck feeds Part::_src_deck, which now gates
    // THREE paths: BODY's control-rate excitation bus (unchanged), the
    // audio-rate cross-deck bus SAMPLER consumes (process_in()), and now
    // the same bus BBD consumes to feed its delay line (spec 5.12's
    // silence-trap fix -- a BBD deck with no external cabling still has
    // something to echo). So on a SAMPLER or BBD deck this flag went
    // from inert to live: it audibly routes (and, for SAMPLER, records)
    // the neighbouring deck, and -- because the bound is
    // fast_tanh(engine_in + neighbour) rather than a separate path -- it
    // also puts the deck's own external audio-in through fast_tanh for
    // the first time even when the neighbour is silent (tanh(1) ~ 0.76),
    // measurably attenuating audio-in monitoring/recording on that deck.
    // A patch saved with this flag on for a SAMPLER or BBD deck
    // therefore behaves differently after upgrading to this branch.
    // Neither consequence is a bug -- see the spec sections above -- but
    // the label has to say so, because the old name promised BODY-only
    // and nothing here enforces that anymore.
    for (int p = 0; p < spky::PART_COUNT; ++p) {
        const std::string name = p ? "Excite B" : "Excite A";
        menu->addChild(createSubmenuItem(name, "", [m, p](Menu* sub) {
            sub->addChild(createBoolPtrMenuItem("Excite: FLUX tape", "",
                                                &m->smp[p].exciteTape));
            sub->addChild(createBoolPtrMenuItem(
                "Route: other deck (BODY excite, SAMPLER feed+rec, "
                "BBD feed)", "",
                &m->smp[p].exciteOtherDeck));
            sub->addChild(createBoolPtrMenuItem("Excite: audio in", "",
                                                &m->smp[p].exciteAudioIn));
        }));
    }

    menu->addChild(new MenuSeparator);
    for (int p = 0; p < spky::PART_COUNT; ++p) {
        const std::string name = p ? "Sampler B" : "Sampler A";
        menu->addChild(createSubmenuItem(name, "", [m, p](Menu* sub) {
            sub->addChild(createMenuItem("Load sample...", "", [m, p]() {
                char* path = osdialog_file(OSDIALOG_OPEN, nullptr, nullptr, nullptr);
                if (!path) return;
                std::string err;
                if (spkyvcv::load_wav_into(m->inst, p, path, m->curSr, err)) {
                    m->smp[p].path = path;
                    m->smp[p].factoryLoaded = false;
                } else {
                    osdialog_message(OSDIALOG_ERROR, OSDIALOG_OK, err.c_str());
                }
                std::free(path);
            }));
            sub->addChild(createMenuItem("Save sample...", "", [m, p]() {
                char* path = osdialog_file(OSDIALOG_SAVE, nullptr, "sample.wav", nullptr);
                if (!path) return;
                std::string err;
                if (!spkyvcv::save_wav_from(m->inst, p, path, m->curSr, err))
                    osdialog_message(OSDIALOG_ERROR, OSDIALOG_OK, err.c_str());
                std::free(path);
            }));
            sub->addChild(createMenuItem("Clear sample", "", [m, p]() {
                m->inst.sampler_clear(p);
                m->smp[p].path.clear();
                m->smp[p].factoryLoaded = false;
            }));
            sub->addChild(new MenuSeparator);
            sub->addChild(createIndexPtrSubmenuItem(
                "Speed mode", {"Digital", "Tape"}, &m->smp[p].tapeIdx));
            sub->addChild(createBoolPtrMenuItem("Reverse", "", &m->smp[p].reverse));
            sub->addChild(createSubmenuItem("Overdub feedback", "", [m, p](Menu* fb) {
                fb->addChild(new FeedbackSlider(&m->smp[p].feedback));
            }));
            sub->addChild(new MenuSeparator);
            sub->addChild(createBoolPtrMenuItem("Engine: test tone (dev)", "",
                                                &m->smp[p].testTone));
        }));
    }
}

// --- widget -------------------------------------------------------------------
// The hardware's SHIFT + turn (spec 2026-12-23-shift-turn-and-root-tuning): a
// knob's own modulation cleared, its value left alone. Rack has no SHIFT key, so
// it sits in the knob's right-click menu, on both halves of a wreathed knob.
static void clearKnobMod(Fireflow* m, const ffctl::ModTarget& t) {
    m->params[t.depthId].setValue(ffctl::mod_clear_value(t));
    m->modClearedOneReq = true;
}

static const char* const kNotes[12] = {"C", "C#", "D", "D#", "E", "F",
                                       "F#", "G", "G#", "A", "A#", "B"};

// SYNTH, WAVE, BODY, FEED, the first four places of ENG, have a root to hold.
static bool rootDeck(Fireflow* m, int p) {
    return roundedEngineState(m, p ? ENGINE_B : ENGINE_A) < 4;
}

// The hardware's SHIFT held down: the deck sounds its root while TUNE and ROOT
// are turned.
static void appendHoldRoot(Menu* menu, Fireflow* m, int p) {
    menu->addChild(createBoolMenuItem("Hold the root", "",
        [m, p]() { return m->rootHold[p].load(); },
        [m, p](bool on) { m->rootHold[p] = on; }));
}

// SHIFT + ROOT: a new root, which then sounds alone.
static void appendRootMenu(Menu* menu, Fireflow* m, int p) {
    menu->addChild(new MenuSeparator);
    menu->addChild(createMenuLabel("Set the root and hear it"));
    const int id = p ? ROOT_B : ROOT_A;
    for (int k = 0; k < 12; ++k)
        // The knob's own order; the engine counts from A, kNotes from C.
        menu->addChild(createCheckMenuItem(kNotes[(control::root_from_knob(float(k)) + 9) % 12], "",
            [m, id, k]() { return std::lround(m->params[id].getValue()) == k; },
            [m, id, p, k]() {
                m->params[id].setValue(static_cast<float>(k));
                m->rootRingReq[p] = true;
            }));
    appendHoldRoot(menu, m, p);
}

// SHIFT + TUNE: TUNE onto a root of the deck's key, which then sounds alone.
static void appendTuneMenu(Menu* menu, Fireflow* m, int p, const ffctl::ModTarget& depth) {
    const int off = spky::song_offset_for_root(
        control::root_from_knob(m->params[p ? ROOT_B : ROOT_A].getValue()));
    menu->addChild(createMenuLabel("Tune to the root"));
    for (int k = 0; k < spky::root_tune_count(off); ++k) {
        const int midi = 45 + spky::root_tune_semis(off, k);   // 0 is 110 Hz, A2
        const float knob = spky::root_tune_knob(off, k);
        menu->addChild(createMenuItem(
            string::f("%s%d", kNotes[midi % 12], midi / 12 - 1), "",
            [m, p, knob, depth]() {
                m->params[p ? TUNE_B : TUNE_A].setValue(knob);
                clearKnobMod(m, depth);
                m->rootRingReq[p] = true;
            }));
    }
    appendHoldRoot(menu, m, p);
}

static void appendKnobMenus(ModuleWidget* w, Fireflow* m) {
    if (!m) return;   // the module browser
    for (ParamWidget* pw : w->getParams()) {
        auto* k = dynamic_cast<FfKnob*>(pw);
        if (!k) continue;
        if (k->paramId == ROOT_A || k->paramId == ROOT_B) {
            const int p = k->paramId == ROOT_B ? 1 : 0;
            k->extraMenu = [m, p](Menu* menu) {
                if (rootDeck(m, p)) appendRootMenu(menu, m, p);
            };
            continue;
        }
        for (const ffctl::ModTarget& t : ffctl::kModLayer) {
            if (k->paramId != t.soundId && k->paramId != t.depthId) continue;
            k->extraMenu = [m, t](Menu* menu) {
                menu->addChild(new MenuSeparator);
                menu->addChild(createMenuItem("Clear modulation", "",
                                              [m, t]() { clearKnobMod(m, t); }));
                const int p = t.soundId == TUNE_A ? 0 : t.soundId == TUNE_B ? 1 : -1;
                if (p >= 0 && rootDeck(m, p)) appendTuneMenu(menu, m, p, t);
            };
            break;
        }
    }
}

struct FireflowWidget : ModuleWidget {
    FireflowWidget(Fireflow* module) {
        setModule(module);
        setPanel(createPanel(asset::plugin(pluginInstance, "res/Fireflow.svg")));

        // panel lettering (NanoSVG can't render the SVG's <text>; see PanelText)
        auto* labels = new PanelText(module);
        labels->box.size = box.size;
        addChild(labels);

        // Indexed, not range-for: a knob needs its row in kParamAccent, and the
        // two tables are generated in lockstep (static_assert'd same length).
        for (size_t i = 0; i < sizeof(kParamCtls) / sizeof(kParamCtls[0]); ++i) {
            const auto& c = kParamCtls[i];
            Vec pos = mm2px(Vec(c.mm.x, c.mm.y));
            switch (c.kind) {
                case WK_BIGKNOB: case WK_KNOBC: {
                    auto* k = createParamCentered<FfKnobBig>(pos, module, c.id);
                    k->setAccent(kParamAccent[i]);
                    addParam(k);
                    break;
                }
                case WK_SMKNOB: case WK_KNOBI:
                    if (c.id == ATTACK_A || c.id == ATTACK_B
                            || c.id == STAGES_A || c.id == STAGES_B) {
                        auto* knob = createParamCentered<SlotVisible<FfKnobSmall>>(
                            pos, module, c.id);
                        knob->fireflow = module;
                        knob->ctlId = c.id;
                        knob->setAccent(kParamAccent[i]);
                        addParam(knob);
                    }
                    else {
                        auto* k = createParamCentered<FfKnobSmall>(pos, module, c.id);
                        k->setAccent(kParamAccent[i]);
                        addParam(k);
                    }
                    break;
                case WK_SW2:
                    addParam(createParamCentered<CKSS>(pos, module, c.id)); break;
                case WK_LATCH:
                    if (c.id == ENGINE_A || c.id == ENGINE_B) {
                        auto* pad = createParamCentered<EngineCycleLatch>(pos, module, c.id);
                        pad->setAccent(kParamAccent[i]);
                        addParam(pad);
                    }
                    else if (c.id == REC_A || c.id == REC_B) {
                        auto* pad = createParamCentered<SlotVisible<FfPadLatch>>(
                            pos, module, c.id);
                        pad->fireflow = module;
                        pad->ctlId = c.id;
                        pad->setAccent(kParamAccent[i]);
                        addParam(pad);
                    }
                    else {
                        auto* pad = createParamCentered<FfPadLatch>(pos, module, c.id);
                        pad->setAccent(kParamAccent[i]);
                        addParam(pad);
                    }
                    break;
                case WK_SMBTN: {
                    auto* pad = createParamCentered<FfPadMomentary>(pos, module, c.id);
                    pad->setAccent(kParamAccent[i]);
                    addParam(pad);
                    break;
                }
                default: break;
            }
        }
        for (const auto& c : kInputCtls)
            addInput(createInputCentered<FfPort>(mm2px(Vec(c.mm.x, c.mm.y)), module, c.id));
        for (const auto& c : kOutputCtls)
            addOutput(createOutputCentered<FfPort>(mm2px(Vec(c.mm.x, c.mm.y)), module, c.id));
        for (size_t i = 0; i < sizeof(kLightCtls) / sizeof(kLightCtls[0]); ++i) {
            const auto& c = kLightCtls[i];
            Vec pos = mm2px(Vec(c.mm.x, c.mm.y));
            if (c.id == REC_A_L || c.id == REC_B_L) {   // record = red, Sampler-only
                auto* led = createLightCentered<RecDeckOnly<FfLight>>(
                    pos, module, c.id);
                led->fireflow = module;
                led->engineId = (c.id == REC_A_L) ? ENGINE_A : ENGINE_B;
                led->setAccent(kLightAccent[i]);
                addChild(led);
            }
            else {                                     // gate glow = the deck's own
                auto* led = createLightCentered<FfLight>(pos, module, c.id);
                led->setAccent(kLightAccent[i]);
                addChild(led);
            }
        }

        // live LED rings, centred on each ring (same coords as the gate lights)
        for (int p = 0; p < 2; ++p) {
            auto* ring = new SpkyRing(module, p);
            Vec ctr = mm2px(Vec(kLightCtls[p].mm.x, kLightCtls[p].mm.y));
            ring->box.pos = ctr.minus(ring->box.size.div(2.f));
            addChild(ring);
        }

        appendKnobMenus(this, module);
        addChild(createWidget<ScrewSilver>(Vec(RACK_GRID_WIDTH, 0)));
        addChild(createWidget<ScrewSilver>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, 0)));
        addChild(createWidget<ScrewSilver>(Vec(RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));
        addChild(createWidget<ScrewSilver>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));
    }

    void appendContextMenu(Menu* menu) override {
        appendFireflowMenu(menu, getModule<Fireflow>());
    }
};

Model* modelFireflow = createModel<Fireflow, FireflowWidget>("Fireflow");

#include "generated_hw_panel.hpp"

// The 60 HP hardware-envelope draft (envelope spec 2026-08-08 §4): same
// Module, same param ids, different sheet metal. Deliberately dumb -- no LED
// rings, no dynamic captions, no engine-aware hiding beyond the shared
// ATTACK/BEND knob and the sampler-only REC pads. An aluminium panel can do
// none of those tricks, so neither does its rehearsal.
//
// One knowing exception since 2026-08-30: HwModRing appears and vanishes with
// the MOD latch, which no printed plate can. It is the owner's call (spec
// 2026-08-22 §5 revision 3) and its price is stated there -- the real panel
// marks its modulatable knobs nowhere at all.
//
// Font handling follows PanelText's proven idiom (loadFont from the shared
// system asset, not APP->window->uiFont) rather than the brief's sketch --
// uiFont is the Rack UI's own font, not the panel's ShareTechMono, and would
// have drawn every label in the wrong face.
struct HwPanelText : Widget {
    void draw(const DrawArgs& args) override {
        std::shared_ptr<Font> font =
            APP->window->loadFont(asset::system("res/fonts/ShareTechMono-Regular.ttf"));
        if (!font) return;
        nvgFontFaceId(args.vg, font->handle);

        auto text = [&](float x, float y, float size, float spacing,
                        unsigned rgb, unsigned char anchor, const char* s) {
            nvgFontSize(args.vg, mm2px(size));
            nvgTextLetterSpacing(args.vg, mm2px(spacing));
            nvgFillColor(args.vg, nvgRGB((rgb >> 16) & 0xFF,
                                         (rgb >> 8) & 0xFF, rgb & 0xFF));
            nvgTextAlign(args.vg, (anchor == 1 ? NVG_ALIGN_LEFT :
                                   anchor == 2 ? NVG_ALIGN_RIGHT :
                                   NVG_ALIGN_CENTER) | NVG_ALIGN_BASELINE);
            Vec p = mm2px(Vec(x, y));
            nvgText(args.vg, p.x, p.y, s, nullptr);
        };
        for (const auto& c : spkyhw::kParamCtls)
            if (c.label[0])
                text(c.lbl.x, c.lbl.y, c.lblSize, 0.f, c.lblRgb, c.anchor, c.label);
        for (const auto& c : spkyhw::kInputCtls)
            text(c.lbl.x, c.lbl.y, c.lblSize, 0.f, c.lblRgb, c.anchor, c.label);
        for (const auto& c : spkyhw::kOutputCtls)
            text(c.lbl.x, c.lbl.y, c.lblSize, 0.f, c.lblRgb, c.anchor, c.label);
        for (const auto& c : spkyhw::kHwOnlyCtls)
            if (c.label[0])
                text(c.lbl.x, c.lbl.y, c.lblSize, 0.f, c.lblRgb, c.anchor, c.label);
        for (const auto& t : spkyhw::kPanelTexts)
            text(t.mm.x, t.mm.y, t.size, t.spacing, t.rgb, t.anchor, t.str);
    }
};

// The mod ring, latch-gated (spec 2026-08-22 §5 revision 3, 2026-08-30). It
// draws exactly the stroke the plate printed from 2026-08-22 to 2026-08-30 --
// the knob's own body ring at the body radius, 0.3 mm hairline, zone accent --
// but only while MOD is latched, which silkscreen cannot do. Colour and radius
// arrive from spkyhw::kModRing; no ACC / ZONE_A / W literals live here. That
// duplication is what sank the first ModDepthRing, and the ring came back on
// the owner's call (2026-08-30) with the plate print given up in exchange.
struct HwModRing : Widget {
    Fireflow* fireflow = nullptr;
    int soundId = 0;
    NVGcolor colour = nvgRGB(0, 0, 0);
    float rMm = 0.f;

    // Same predicate as the depth knob it belongs to: a ring around a hidden
    // ATTACK on a BBD deck would outlive its own control.
    void step() override {
        setVisible(ctlVisible(fireflow, soundId) && modLatched(fireflow));
        Widget::step();
    }
    void draw(const DrawArgs& args) override {
        nvgBeginPath(args.vg);
        nvgCircle(args.vg, box.size.x * 0.5f, box.size.y * 0.5f, mm2px(rMm));
        nvgStrokeColor(args.vg, colour);
        nvgStrokeWidth(args.vg, mm2px(0.3f));
        nvgStroke(args.vg);
    }
};

struct FireflowHWWidget : ModuleWidget {
    FireflowHWWidget(Fireflow* module) {
        setModule(module);
        setPanel(createPanel(asset::plugin(pluginInstance, "res/FireflowHW.svg")));
        auto* labels = new HwPanelText();
        labels->box.size = box.size;
        addChild(labels);
        for (size_t i = 0; i < sizeof(spkyhw::kParamCtls) / sizeof(spkyhw::kParamCtls[0]); ++i) {
            const auto& c = spkyhw::kParamCtls[i];
            Vec pos = mm2px(Vec(c.mm.x, c.mm.y));
            // Knob size comes from the hardware class, never from c.kind:
            // KNOBC is bipolar and KNOBI is detented, and a centre-detent pot
            // ships in every size (spec 2026-08-10 §1). A rehearsal that
            // shows a big RATE while the plate prints a small one cannot be
            // used to judge grip.
            const bool big = spkyhw::kParamSize[i] != 0;
            switch (c.kind) {
                case WK_BIGKNOB: case WK_KNOBC: case WK_SMKNOB: case WK_KNOBI: {
                    // depth twin lookup, module-independent so the browser
                    // preview (no module) agrees with a live module
                    int depthId = -1;
                    for (const auto& t : kModLayer)
                        if (t.soundId == c.id) { depthId = t.depthId; break; }

                    if (depthId < 0) {
                        // not a mod target: exactly the pre-layer code.
                        // ATTACK dissolved out of this branch -- it is
                        // always a mod target now -- STAGES stays, it owns
                        // no depth.
                        if (big) {
                            auto* k = createParamCentered<FfKnobBig>(pos, module, c.id);
                            k->setAccent(spkyhw::kParamAccent[i]);
                            addParam(k);
                        } else if (c.id == STAGES_A || c.id == STAGES_B) {
                            auto* knob = createParamCentered<SlotVisible<FfKnobSmall>>(pos, module, c.id);
                            knob->fireflow = module;
                            knob->ctlId = c.id;
                            knob->setAccent(spkyhw::kParamAccent[i]);
                            addParam(knob);
                        } else {
                            auto* k = createParamCentered<FfKnobSmall>(pos, module, c.id);
                            k->setAccent(spkyhw::kParamAccent[i]);
                            addParam(k);
                        }
                        break;
                    }
                    // The ring goes on before the knobs so the pointer stays
                    // on top of it. It is drawn, not printed, since
                    // 2026-08-30 -- the plate is one flat ring colour again.
                    if (spkyhw::kModRing[i].rgb) {
                        const unsigned c32 = spkyhw::kModRing[i].rgb;
                        auto* ring = new HwModRing();
                        ring->fireflow = module;
                        ring->soundId = c.id;
                        ring->colour = nvgRGB((c32 >> 16) & 0xFF,
                                              (c32 >> 8) & 0xFF, c32 & 0xFF);
                        ring->rMm = spkyhw::kModRing[i].rMm;
                        const float d = mm2px(2.f * (ring->rMm + 0.3f));
                        ring->box.size = Vec(d, d);
                        ring->box.pos = pos.minus(Vec(d, d).div(2.f));
                        addChild(ring);
                    }
                    // wreathed: sound half hides under the latch (ModSound
                    // still runs ctlVisible first, so ATTACK keeps its BBD
                    // hiding under the layer too)...
                    if (big) {
                        auto* k = createParamCentered<ModSound<FfKnobBig>>(pos, module, c.id);
                        k->fireflow = module; k->ctlId = c.id;
                        k->setAccent(spkyhw::kParamAccent[i]);
                        addParam(k);
                    } else {
                        auto* k = createParamCentered<ModSound<FfKnobSmall>>(pos, module, c.id);
                        k->fireflow = module; k->ctlId = c.id;
                        k->setAccent(spkyhw::kParamAccent[i]);
                        addParam(k);
                    }
                    // ...and the depth twin surfaces with it, inside the ring
                    // added above.
                    if (big) {
                        auto* d = createParamCentered<ModDepth<FfKnobBig>>(pos, module, depthId);
                        d->fireflow = module; d->soundId = c.id;
                        d->setAccent(spkyhw::kParamAccent[i]);
                        addParam(d);
                    } else {
                        auto* d = createParamCentered<ModDepth<FfKnobSmall>>(pos, module, depthId);
                        d->fireflow = module; d->soundId = c.id;
                        d->setAccent(spkyhw::kParamAccent[i]);
                        addParam(d);
                    }
                    break;
                }
                case WK_SW2:
                    addParam(createParamCentered<CKSS>(pos, module, c.id)); break;
                case WK_LATCH:
                    if (c.id == ENGINE_A || c.id == ENGINE_B) {
                        // Detent pot on the hardware draft (spec 2026-08-10 §5);
                        // the big module keeps the cycle latch.
                        if (big) {
                            auto* pad = createParamCentered<EngineCycleLatch>(pos, module, c.id);
                            pad->setRadiusMm(spkyhw::kFfPadR);
                            pad->setAccent(spkyhw::kParamAccent[i]);
                            addParam(pad);
                        }
                        else {
                            auto* k = createParamCentered<FfKnobSmall>(pos, module, c.id);
                            k->setAccent(spkyhw::kParamAccent[i]);
                            addParam(k);
                        }
                    }
                    else if (c.id == REC_A || c.id == REC_B) {
                        auto* pad = createParamCentered<SlotVisible<FfPadLatch>>(pos, module, c.id);
                        pad->fireflow = module;
                        pad->ctlId = c.id;
                        pad->setRadiusMm(spkyhw::kFfPadR);
                        pad->setAccent(spkyhw::kParamAccent[i]);
                        addParam(pad);
                    } else {
                        auto* pad = createParamCentered<FfPadLatch>(pos, module, c.id);
                        pad->setRadiusMm(spkyhw::kFfPadR);
                        pad->setAccent(spkyhw::kParamAccent[i]);
                        addParam(pad);
                    }
                    break;
                case WK_SMBTN:
                    {
                        auto* pad = createParamCentered<FfPadMomentary>(pos, module, c.id);
                        pad->setRadiusMm(spkyhw::kFfPadR);
                        pad->setAccent(spkyhw::kParamAccent[i]);
                        addParam(pad);
                    }
                    break;
                default: break;
            }
        }
        for (const auto& c : spkyhw::kInputCtls)
            addInput(createInputCentered<FfPort>(mm2px(Vec(c.mm.x, c.mm.y)), module, c.id));
        for (const auto& c : spkyhw::kOutputCtls)
            addOutput(createOutputCentered<FfPort>(mm2px(Vec(c.mm.x, c.mm.y)), module, c.id));
        for (size_t i = 0; i < sizeof(spkyhw::kLightCtls) / sizeof(spkyhw::kLightCtls[0]); ++i) {
            const auto& c = spkyhw::kLightCtls[i];
            Vec pos = mm2px(Vec(c.mm.x, c.mm.y));
            if (c.id == REC_A_L || c.id == REC_B_L) {
                auto* led = createLightCentered<RecDeckOnly<FfLight>>(pos, module, c.id);
                led->fireflow = module;
                led->engineId = (c.id == REC_A_L) ? ENGINE_A : ENGINE_B;
                led->setAccent(spkyhw::kLightAccent[i]);
                addChild(led);
            } else {
                auto* led = createLightCentered<FfLight>(pos, module, c.id);
                led->setAccent(spkyhw::kLightAccent[i]);
                addChild(led);
            }
        }
        appendKnobMenus(this, module);
        addChild(createWidget<ScrewSilver>(Vec(RACK_GRID_WIDTH, 0)));
        addChild(createWidget<ScrewSilver>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, 0)));
        addChild(createWidget<ScrewSilver>(Vec(RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));
        addChild(createWidget<ScrewSilver>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));
    }
    void appendContextMenu(Menu* menu) override {
        appendFireflowMenu(menu, getModule<Fireflow>());
    }
};

Model* modelFireflowHW = createModel<Fireflow, FireflowHWWidget>("FireflowHW");
