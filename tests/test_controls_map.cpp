// The control table: which (group, channel) drives which parameter, and how
// a 0..1 value becomes a knob in that parameter's VCV units. Pure data logic,
// host tested: on the board a wrong row is only audible as "the knob does the
// wrong thing". Spec: docs/superpowers/specs/
// 2026-09-28-coupon-panel-scan-design.md sections 3 and 5, and
// 2026-10-09-rev-a-p6b1-shared-control-law-design.md section 4.2.
#include <doctest/doctest.h>
#include <algorithm>
#include <cstdlib>
#include <memory>
#include <set>
#include <utility>
#include "../shell/controls.h"
#include "../shell/generated_panel_map.h"
#include "../shell/mux_plan.h"
#include "../shell/pot_plan.h"
#include "../shell/scan_value.h"
#include "instrument.h"
#include "control/control_law.h"

TEST_CASE("controls: the coupon table maps RV2, RV4 and RV6") {
    const shell::ControlTable& t = shell::kCouponTable;
    REQUIRE(t.count == 3);
    CHECK(t.entries[0].param == ffctl::RATE_A);
    CHECK(t.entries[1].param == ffctl::DENSITY_A);
    CHECK(t.entries[2].param == ffctl::FILT_A);
}

TEST_CASE("controls: the coupon table's channels are pot_plan.h's pots") {
    // One source of truth for where the pots sit: the pot round's table.
    const shell::ControlTable& t = shell::kCouponTable;
    REQUIRE(t.count == shell::kPotCount);
    for(int i = 0; i < t.count; ++i)
    {
        CHECK(t.entries[i].group == shell::kPots[i].group);
        CHECK(t.entries[i].ch == shell::kPots[i].channel);
    }
}

TEST_CASE("controls: find_control answers only for mapped channels") {
    const shell::ControlTable& t = shell::kCouponTable;
    REQUIRE(shell::find_control(t, 0, 6) != nullptr);
    CHECK(shell::find_control(t, 0, 6)->param == ffctl::DENSITY_A);
    CHECK(shell::find_control(t, 0, 3) == nullptr);    // a rail tie
    CHECK(shell::find_control(t, 1, 6) == nullptr);    // group 1's divider
    CHECK(shell::find_control(t, 5, 0) == nullptr);
    CHECK(shell::find_control(t, -1, 2) == nullptr);
}

TEST_CASE("controls: a pot becomes a knob in parameter units") {
    CHECK(shell::knob_from_pot(ffctl::RATE_A, 0.25f) == doctest::Approx(0.25f));
    CHECK(shell::knob_from_pot(ffctl::FILT_A, 0.0f) == doctest::Approx(-1.0f));
    CHECK(shell::knob_from_pot(ffctl::FILT_A, 1.0f) == doctest::Approx(1.0f));
    CHECK(shell::knob_from_pot(-1, 0.5f) == 0.0f);
}

TEST_CASE("controls: snapping pots reach both stops") {
    CHECK(shell::knob_from_pot(ffctl::ENGINE_A, 1.0f) == 6.f);
    CHECK(shell::knob_from_pot(ffctl::STEPS_B, 1.0f) == 16.f);
    CHECK(shell::knob_from_pot(ffctl::FLUXRATE_A, 1.0f) == 11.f);
    CHECK(shell::knob_from_pot(ffctl::SCALE, 1.0f) == 12.f);
    CHECK(shell::knob_from_pot(ffctl::SONG_B, 1.0f) == 13.f);
    CHECK(shell::knob_from_pot(ffctl::ENGINE_A, 0.0f) == 0.f);
    CHECK(shell::knob_from_pot(ffctl::ENGINE_A, 0.55f) == 3.f);   // 3.3 rounds down
    CHECK(shell::knob_from_pot(ffctl::ENGINE_A, 0.60f) == 4.f);   // 3.6 rounds up
}

TEST_CASE("controls: the ENGINE pot reads seven zones, one per law slot") {
    // The pot is read as round(v * 6): five inner zones one sixth of the
    // travel wide, centred on k/6, and a half-width zone at each stop --
    // rounding, not flooring, so each stop is a slot of its own without the
    // pot having to reach it exactly. Every slot is reachable and the
    // boundaries sit at (2k + 1) / 12.
    const ffctl::ParamRange& r = ffctl::kParamRange[ffctl::ENGINE_A];
    REQUIRE(r.lo == 0.f);
    REQUIRE(r.hi == 6.f);
    REQUIRE(r.snap);
    const int kSteps = 12000;                 // 1/12000 of the travel per step
    int first[8], count[7] = {};
    for(int s = 0; s < 8; ++s) first[s] = -1;
    int prev = -1;
    for(int i = 0; i <= kSteps; ++i)
    {
        const float v    = static_cast<float>(i) / static_cast<float>(kSteps);
        const int   slot = static_cast<int>(shell::knob_from_pot(ffctl::ENGINE_A, v));
        REQUIRE(slot >= 0);
        REQUIRE(slot <= 6);
        REQUIRE(slot >= prev);                // monotonic: no slot is revisited
        REQUIRE(slot - prev <= 1);            // and none is skipped
        if(slot != prev) first[slot] = i;
        ++count[slot];
        prev = slot;
    }
    CHECK(prev == 6);
    first[7] = kSteps + 1;
    // Zone k begins at (2k - 1) / 12 of the travel (1000 steps = 1/12).
    for(int k = 1; k <= 6; ++k)
    {
        CAPTURE(k);
        CHECK(std::abs(first[k] - (2 * k - 1) * 1000) <= 1);
    }
    for(int k = 1; k <= 5; ++k) CHECK(std::abs(count[k] - 2000) <= 2);   // 1/6 each
    CHECK(std::abs(count[0] - 1000) <= 2);                                // 1/12 at the stops
    CHECK(std::abs(count[6] - 1000) <= 2);

    // The widest hysteresis band on Rev A (scan_value.h, SENSE_0), over the
    // narrowest span panel_span() accepts as valid, is far narrower than the
    // narrowest zone: a pot resting inside a zone cannot chatter into the
    // next one from the band alone.
    int widest = shell::kPotHysteresis;
    for(int s = 0; s < 4; ++s) widest = std::max(widest, shell::pot_hysteresis(s));
    const float min_span  = static_cast<float>(shell::kRailFloor - shell::kRailMargin);
    const float band_frac = static_cast<float>(widest) / min_span;
    CHECK(band_frac < (1.f / 12.f) / 10.f);   // under a tenth of a stop zone
}

TEST_CASE("controls: an entry records its sense pin, -1 when unrecorded") {
    CHECK(shell::kCouponControls[0].sense == -1);
    // A local, not a braced temporary inside CHECK(): the preprocessor
    // splits macro arguments on the commas inside braces.
    const shell::ControlEntry e{3, 4, ffctl::RATE_B, 1};
    CHECK(e.sense == 1);
}

TEST_CASE("controls: the Rev A table has one row per pot") {
    CHECK(shell::kRevaTable.count == 73);
}

TEST_CASE("controls: every Rev A row is a channel the scan reads, on its own sense pin") {
    const shell::ChainProfile& p = shell::kRevaChain;
    for(int i = 0; i < shell::kRevaTable.count; ++i)
    {
        const shell::ControlEntry& e = shell::kRevaTable.entries[i];
        CAPTURE(i);
        REQUIRE(e.group >= 0);
        REQUIRE(e.group < p.groups);
        CHECK(e.sense == p.sense_of_group[e.group]);
        const int s = shell::step_of(p, e.group, e.ch);
        REQUIRE(s >= 0);
        CHECK(shell::group_at(p, s, e.sense) == e.group);
        CHECK(shell::channel_at(p, s, e.sense) == e.ch);
    }
}

TEST_CASE("controls: no two Rev A rows share an input, and none is a calibration channel") {
    // Review Focus 5.
    std::set<std::pair<int, int>> seen;
    for(int i = 0; i < shell::kRevaTable.count; ++i)
        seen.insert({shell::kRevaTable.entries[i].group, shell::kRevaTable.entries[i].ch});
    CHECK(static_cast<int>(seen.size()) == shell::kRevaTable.count);
    CHECK(shell::find_control(shell::kRevaTable, shell::kRevaCalZero.group,
                              shell::kRevaCalZero.ch) == nullptr);
    CHECK(shell::find_control(shell::kRevaTable, shell::kRevaCalRail.group,
                              shell::kRevaCalRail.ch) == nullptr);
}

TEST_CASE("controls: every Rev A pot sends a parameter, ROOT and WOBL included") {
    // Until 2026-10-19 three rows sent nothing: ROOT_A, ROOT_B and REV_MOD,
    // the pots the 9 mm raster reserved (spec 2026-10-07 section 4). Spec
    // 2026-10-18 root-and-wobl-knobs gave them ffctl ids, so no row is -1 now
    // and each of the three is the target of exactly one row.
    int none = 0, root_a = 0, root_b = 0, wobl = 0;
    for (int i = 0; i < shell::kRevaTable.count; ++i) {
        const int p = shell::kRevaTable.entries[i].param;
        none += p < 0;
        root_a += p == ffctl::ROOT_A;
        root_b += p == ffctl::ROOT_B;
        wobl += p == ffctl::REV_MOD;
    }
    CHECK(shell::kRevaTable.count == 73);
    CHECK(none == 0);
    CHECK(root_a == 1);
    CHECK(root_b == 1);
    CHECK(wobl == 1);
}

TEST_CASE("controls: the first tick after on_restore with init knobs fires nothing") {
    spky::Instrument inst; inst.init(48000.f);
    control::ControlLaw law; law.on_restore();
    float k[ffctl::NUM_PARAMS];
    for (int i = 0; i < ffctl::NUM_PARAMS; ++i) k[i] = ffctl::kInitParamDefaults[i];
    const control::Events ev = law.tick(k, control::Options{}, inst);
    CHECK_FALSE(ev.bbd_edge[0]); CHECK_FALSE(ev.bbd_edge[1]);
    CHECK_FALSE(ev.rec_started[0]); CHECK_FALSE(ev.rec_started[1]);
    // The first tick alone cannot fire: the engines it asks for land blocks
    // later (an engine switch completes inside process()), and only then
    // could the BBD edge or a REC start show. So the firmware's boot is run
    // on: process, tick, as the audio callback does, until the switch is long
    // done. With a recording Sampler deck in the init patch this goes red
    // (measured 2026-10-09). A BBD deck went red too until the law held the
    // edge across a restore; the two LiveRig cases below pin that.
    float il[96] = {}, ir[96] = {}, ol[96], orr[96];
    int fired = 0;
    for (int b = 0; b < 32; ++b) {
        inst.process(il, ir, ol, orr, 96);
        const control::Events e = law.tick(k, control::Options{}, inst);
        fired += e.bbd_edge[0] + e.bbd_edge[1] + e.rec_started[0] + e.rec_started[1];
    }
    CHECK(fired == 0);
}

namespace {
// A real Instrument and law run as the hosts run them: process one block,
// then tick. Engine switches land inside process(), blocks after the tick
// that asks for them -- the lag a recorder instrument does not have.
struct LiveRig {
    std::unique_ptr<spky::Instrument> inst = std::make_unique<spky::Instrument>();
    control::ControlLaw law;
    float k[ffctl::NUM_PARAMS];
    float il[96] = {}, ir[96] = {}, ol[96], orr[96];
    LiveRig() {
        inst->init(48000.f);
        for (int i = 0; i < ffctl::NUM_PARAMS; ++i) k[i] = ffctl::kInitParamDefaults[i];
        law.on_restore();
    }
    int run(int blocks) {   // BBD edges on deck A over the run
        int edges = 0;
        for (int b = 0; b < blocks; ++b) {
            inst->process(il, ir, ol, orr, 96);
            edges += law.tick(k, control::Options{}, *inst).bbd_edge[0];
        }
        return edges;
    }
};
} // namespace

TEST_CASE("controls: a restore onto BBD over a live non-BBD deck fires no edge") {
    // Rack, 2026-10-09: loading a patch whose deck A is on BBD while deck A
    // runs SYNTH dropped its FLUX to 0 -- the edge fired when the restored
    // engine landed, a few blocks after on_restore() had re-armed it.
    LiveRig r;
    r.k[ffctl::ENGINE_A] = 0.f;
    REQUIRE(r.run(32) == 0);
    REQUIRE(r.inst->engine_id(spky::PART_A) == spky::ENGINE_SYNTH);
    r.k[ffctl::ENGINE_A] = 5.f;                 // the loaded patch
    r.law.on_restore();
    CHECK(r.run(32) == 0);
    REQUIRE(r.inst->engine_id(spky::PART_A) == spky::ENGINE_BBD);
    // and the detector is armed again afterwards: a player turn still fires
    r.k[ffctl::ENGINE_A] = 0.f; CHECK(r.run(32) == 0);
    r.k[ffctl::ENGINE_A] = 5.f; CHECK(r.run(32) == 1);
}

TEST_CASE("controls: a player turn onto BBD fires the edge exactly once") {
    LiveRig r;
    r.k[ffctl::ENGINE_A] = 0.f;
    REQUIRE(r.run(32) == 0);
    r.k[ffctl::ENGINE_A] = 5.f;
    CHECK(r.run(32) == 1);
}

namespace {
// The Instrument with its two one-shot actions counted: the law is a template
// on the instrument, and these members hide the base's for it.
struct ActionSpy : spky::Instrument {
    int phrases = 0;
    int settles = 0;
    void new_phrase(int p) { ++phrases; spky::Instrument::new_phrase(p); }
    void settle()          { ++settles; spky::Instrument::settle(); }
};
} // namespace

TEST_CASE("controls: the first tick after on_restore with init knobs re-rolls and settles nothing") {
    // The firmware boots exactly this way (spec 2026-10-09-rev-a-p6b1 4.1):
    // a restored SONG rung and DRIFT position are a baseline, not a turn.
    ActionSpy inst; inst.init(48000.f);
    control::ControlLawT<ActionSpy> law; law.on_restore();
    float k[ffctl::NUM_PARAMS];
    for (int i = 0; i < ffctl::NUM_PARAMS; ++i) k[i] = ffctl::kInitParamDefaults[i];
    law.tick(k, control::Options{}, inst);
    law.tick(k, control::Options{}, inst);
    CHECK(inst.phrases == 0);
    CHECK(inst.settles == 0);
}

TEST_CASE("controls: on_restore over a live law makes the restored knobs a baseline") {
    // The init patch puts DRIFT and SONG at their left stops, so a fresh law
    // cannot show what on_restore() is for. Here the law has run at another
    // state first; the restore then lands on a new SONG rung and DRIFT in its
    // settle zone. Without on_restore() both would fire. (The BBD edge is not
    // checked here: an engine switch lands blocks after the tick that asks
    // for it, so a restore onto the BBD over a live non-BBD deck fires the
    // edge with or without on_restore() -- measured 2026-10-09. The firmware
    // boots a fresh Instrument onto ENGINE 5 and 2, neither of them the BBD.)
    ActionSpy inst; inst.init(48000.f);
    control::ControlLawT<ActionSpy> law;
    float k[ffctl::NUM_PARAMS];
    for (int i = 0; i < ffctl::NUM_PARAMS; ++i) k[i] = ffctl::kInitParamDefaults[i];
    k[ffctl::DRIFT] = 1.f;
    law.tick(k, control::Options{}, inst);
    for (int i = 0; i < ffctl::NUM_PARAMS; ++i) k[i] = ffctl::kInitParamDefaults[i];
    k[ffctl::SONG_A] = 5.f;
    inst.phrases = 0;
    inst.settles = 0;
    law.on_restore();
    law.tick(k, control::Options{}, inst);
    CHECK(inst.phrases == 0);
    CHECK(inst.settles == 0);
}

TEST_CASE("controls: the Rev A table carries STAGES for exactly the two ATTACK rows") {
    std::set<std::pair<int, int>> alts;
    for(int i = 0; i < shell::kRevaTable.count; ++i)
        if(shell::kRevaTable.entries[i].alt >= 0)
            alts.insert({shell::kRevaTable.entries[i].param, shell::kRevaTable.entries[i].alt});
    const std::set<std::pair<int, int>> want = {{ffctl::ATTACK_A, ffctl::STAGES_A},
                                                {ffctl::ATTACK_B, ffctl::STAGES_B}};
    CHECK(alts == want);
    for(int i = 0; i < shell::kCouponTable.count; ++i)
        CHECK(shell::kCouponTable.entries[i].alt == -1);
}

namespace {
const shell::ControlEntry* attack_row(int param) {
    for(int i = 0; i < shell::kRevaTable.count; ++i)
        if(shell::kRevaTable.entries[i].param == param) return &shell::kRevaTable.entries[i];
    return nullptr;
}
} // namespace

TEST_CASE("controls: an ATTACK pot writes what FireflowHW shows -- STAGES on the BBD only") {
    // Every ENGINE slot on each deck, the other deck held on the opposite
    // choice, so a pot reading the wrong deck's ENGINE goes red. The slot is
    // held against the law: the slot that makes the law put the deck on
    // ENGINE_BBD is exactly the slot that picks STAGES.
    for(int deck = 0; deck < 2; ++deck)
    {
        const int attack = deck ? ffctl::ATTACK_B : ffctl::ATTACK_A;
        const int stages = deck ? ffctl::STAGES_B : ffctl::STAGES_A;
        const int engine = deck ? ffctl::ENGINE_B : ffctl::ENGINE_A;
        const int other  = deck ? ffctl::ENGINE_A : ffctl::ENGINE_B;
        const shell::ControlEntry* e = attack_row(attack);
        REQUIRE(e != nullptr);
        const int top = static_cast<int>(ffctl::kParamRange[engine].hi);
        REQUIRE(top == 6);                        // seven slots, ZAP among them
        int on_bbd_slots = 0;
        for(int slot = 0; slot <= top; ++slot)
        {
            CAPTURE(deck);
            CAPTURE(slot);
            float k[ffctl::NUM_PARAMS];
            for(int i = 0; i < ffctl::NUM_PARAMS; ++i) k[i] = ffctl::kInitParamDefaults[i];
            k[engine] = static_cast<float>(slot);
            // The other deck on the opposite choice: off the BBD when this
            // one is on it, on it otherwise.
            k[other]  = slot == 5 ? 0.f : 5.f;
            spky::Instrument inst; inst.init(48000.f);
            control::ControlLaw law; law.on_restore();
            float il[96] = {}, ir[96] = {}, ol[96], orr[96];
            for(int b = 0; b < 32; ++b) {
                law.tick(k, control::Options{}, inst);
                inst.process(il, ir, ol, orr, 96);
            }
            const bool on_bbd = inst.engine_id(deck ? spky::PART_B : spky::PART_A) == spky::ENGINE_BBD;
            CHECK(on_bbd == (slot == 5));
            CHECK(on_bbd == (slot == shell::kEngineSlotBbd));
            CHECK((inst.engine_id(deck ? spky::PART_B : spky::PART_A) == spky::ENGINE_ZAP)
                  == (slot == shell::kEngineSlotZap));
            CHECK(shell::knob_target(*e, k) == (on_bbd ? stages : attack));
            on_bbd_slots += on_bbd;
        }
        CHECK(on_bbd_slots == 1);
    }
    // A row without an alternate always writes its own id.
    float k[ffctl::NUM_PARAMS];
    for(int i = 0; i < ffctl::NUM_PARAMS; ++i) k[i] = ffctl::kInitParamDefaults[i];
    k[ffctl::ENGINE_A] = static_cast<float>(shell::kEngineSlotBbd);
    CHECK(shell::knob_target(shell::kCouponControls[0], k) == ffctl::RATE_A);
}

namespace {
// The knob vector at the init patch, as the firmware boots it.
void init_knobs(float* k) {
    for(int i = 0; i < ffctl::NUM_PARAMS; ++i) k[i] = ffctl::kInitParamDefaults[i];
}
int mod_depth_of(int sound) {
    for(const ffctl::ModTarget& m : ffctl::kModLayer)
        if(m.soundId == sound) return m.depthId;
    return -1;
}
} // namespace

TEST_CASE("controls: MOD latched sends a wreathed pot to its depth") {
    const shell::ControlEntry* e = attack_row(ffctl::FILT_A);
    REQUIRE(e != nullptr);
    const int depth = mod_depth_of(ffctl::FILT_A);
    REQUIRE(depth >= 0);
    float k[ffctl::NUM_PARAMS];
    init_knobs(k);
    k[ffctl::MODBTN] = 0.f;
    CHECK(shell::pot_target(*e, k) == ffctl::FILT_A);
    k[ffctl::MODBTN] = 1.f;
    CHECK(shell::pot_target(*e, k) == depth);
    CHECK(depth != ffctl::FILT_A);
}

TEST_CASE("controls: MOD latched leaves an unwreathed pot on its sound") {
    const shell::ControlEntry* e = attack_row(ffctl::ENGINE_A);
    REQUIRE(e != nullptr);
    REQUIRE(mod_depth_of(ffctl::ENGINE_A) == -1);
    float k[ffctl::NUM_PARAMS];
    init_knobs(k);
    k[ffctl::MODBTN] = 0.f;
    CHECK(shell::pot_target(*e, k) == ffctl::ENGINE_A);
    k[ffctl::MODBTN] = 1.f;
    CHECK(shell::pot_target(*e, k) == ffctl::ENGINE_A);
    // A reserved row (param -1) stays nowhere either way.
    const shell::ControlEntry reserved{2, 4, -1, 0};
    CHECK(shell::pot_target(reserved, k) == -1);
}

TEST_CASE("controls: ATTACK on a BBD deck writes nothing under MOD") {
    for(int deck = 0; deck < 2; ++deck)
    {
        const int attack = deck ? ffctl::ATTACK_B : ffctl::ATTACK_A;
        const int stages = deck ? ffctl::STAGES_B : ffctl::STAGES_A;
        const int engine = deck ? ffctl::ENGINE_B : ffctl::ENGINE_A;
        const shell::ControlEntry* e = attack_row(attack);
        REQUIRE(e != nullptr);
        REQUIRE(mod_depth_of(attack) >= 0);
        float k[ffctl::NUM_PARAMS];
        init_knobs(k);
        k[engine] = static_cast<float>(shell::kEngineSlotBbd);
        k[ffctl::MODBTN] = 0.f;
        CHECK(shell::pot_target(*e, k) == stages);
        k[ffctl::MODBTN] = 1.f;
        CHECK(shell::pot_target(*e, k) == -1);
        // Off the BBD the latch reaches ATTACK's depth.
        k[engine] = 0.f;
        CHECK(shell::pot_target(*e, k) == mod_depth_of(attack));
        k[ffctl::MODBTN] = 0.f;
        CHECK(shell::pot_target(*e, k) == attack);
    }
}

TEST_CASE("controls: the precomputed depth table is the kModLayer walk") {
    for(int id = -2; id < ffctl::NUM_PARAMS + 2; ++id)
    {
        CAPTURE(id);
        const int want = (id >= 0 && id < ffctl::NUM_PARAMS) ? mod_depth_of(id) : -1;
        CHECK(shell::mod_depth_of(id) == want);
    }
}

TEST_CASE("controls: MOD re-points exactly the Rev A pots with a kModLayer row") {
    float k[ffctl::NUM_PARAMS];
    init_knobs(k);   // no deck on the BBD: every ATTACK row targets ATTACK
    for(int i = 0; i < shell::kRevaTable.count; ++i)
    {
        const shell::ControlEntry& e = shell::kRevaTable.entries[i];
        CAPTURE(i);
        k[ffctl::MODBTN] = 0.f;
        const int off = shell::pot_target(e, k);
        k[ffctl::MODBTN] = 1.f;
        const int on = shell::pot_target(e, k);
        CHECK((on != off) == (e.param >= 0 && mod_depth_of(e.param) >= 0));
    }
}

TEST_CASE("controls: a press toggles, a release does nothing, SHFT alone does nothing") {
    const shell::KeyMap& m = shell::kRevaKeyMap;
    REQUIRE(m.count == 4);
    CHECK(m.fn[0] == shell::KeyFn::RecA);
    CHECK(m.fn[1] == shell::KeyFn::RecB);
    CHECK(m.fn[2] == shell::KeyFn::Mod);
    CHECK(m.fn[3] == shell::KeyFn::Shift);
    float k[ffctl::NUM_PARAMS];
    init_knobs(k);
    k[ffctl::MODBTN] = 0.f; k[ffctl::REC_A] = 0.f; k[ffctl::REC_B] = 0.f;
    float before[ffctl::NUM_PARAMS];
    // The edge doubles as the held mask: a key is held on its press edge.
    auto press = [&](uint8_t e, const shell::KeyMap& map) {
        return shell::apply_key_edges(e, e, map, k);
    };

    // MOD (key 2): 0 -> 1 -> 0, and the return value says MODBTN changed.
    CHECK(press(1u << 2, m).mod_changed);
    CHECK(k[ffctl::MODBTN] == 1.f);
    CHECK(press(1u << 2, m).mod_changed);
    CHECK(k[ffctl::MODBTN] == 0.f);

    // REC A / REC B toggle their own latch, and do not report a MOD change.
    CHECK_FALSE(press(1u << 0, m).mod_changed);
    CHECK(k[ffctl::REC_A] == 1.f);
    CHECK(k[ffctl::REC_B] == 0.f);
    CHECK(k[ffctl::MODBTN] == 0.f);
    CHECK_FALSE(press(1u << 1, m).mod_changed);
    CHECK(k[ffctl::REC_B] == 1.f);
    CHECK_FALSE(press(1u << 0, m).mod_changed);
    CHECK(k[ffctl::REC_A] == 0.f);

    // SHFT alone changes no knob at all, and neither does an empty edge mask.
    for(int i = 0; i < ffctl::NUM_PARAMS; ++i) before[i] = k[i];
    const shell::KeyResult s = press(1u << 3, m);
    CHECK_FALSE(s.mod_changed);
    CHECK_FALSE(s.mod_cleared);
    CHECK_FALSE(press(0, m).mod_changed);
    for(int i = 0; i < ffctl::NUM_PARAMS; ++i) CHECK(k[i] == before[i]);

    // Two keys in one pass, and a bit past the map is ignored.
    CHECK(press((1u << 0) | (1u << 2) | (1u << 6), m).mod_changed);
    CHECK(k[ffctl::REC_A] == 1.f);
    CHECK(k[ffctl::MODBTN] == 1.f);

    // The coupon's single key is MOD.
    CHECK(shell::kCouponKeyMap.count == 1);
    CHECK(shell::kCouponKeyMap.fn[0] == shell::KeyFn::Mod);
    k[ffctl::MODBTN] = 0.f;
    CHECK(press(1u, shell::kCouponKeyMap).mod_changed);
    CHECK(k[ffctl::MODBTN] == 1.f);
}

TEST_CASE("controls: SHFT + MOD clears every depth twin but the super modulators' own") {
    const shell::KeyMap& m = shell::kRevaKeyMap;
    float k[ffctl::NUM_PARAMS];
    init_knobs(k);
    // Every depth twin dialled away from both of its possible clear values.
    for(const ffctl::ModTarget& t : ffctl::kModLayer) k[t.depthId] = -0.37f;
    float before[ffctl::NUM_PARAMS];
    for(const float latch : {0.f, 1.f})
    {
        CAPTURE(latch);
        k[ffctl::MODBTN] = latch;
        for(int i = 0; i < ffctl::NUM_PARAMS; ++i) before[i] = k[i];

        // SHFT held, MOD's edge arrives (SHFT pressed earlier: not in edges).
        const shell::KeyResult r =
            shell::apply_key_edges(1u << 2, (1u << 2) | (1u << 3), m, k);
        CHECK(r.mod_cleared);
        CHECK_FALSE(r.mod_changed);
        CHECK(k[ffctl::MODBTN] == latch);   // the latch does not toggle

        int tdepth = 0;
        for(const ffctl::ModTarget& t : ffctl::kModLayer)
        {
            CAPTURE(t.depthId);
            if(t.kind == ffctl::MODK_TDEPTH)
            {
                ++tdepth;
                CHECK(k[t.depthId] == ffctl::kInitParamDefaults[t.depthId]);
            }
            else
                CHECK(k[t.depthId] == 0.f);
            before[t.depthId] = k[t.depthId];
        }
        // TIMB/DPTH/FILT on both decks, and nothing else is spared.
        CHECK(tdepth == 6);
        CHECK(k[ffctl::MODD_FILT_A] != 0.f);
        CHECK(k[ffctl::MODD_SUB_B] == 0.f);   // a factory extra goes too
        // No sound knob moves.
        for(int i = 0; i < ffctl::NUM_PARAMS; ++i) CHECK(k[i] == before[i]);
        for(const ffctl::ModTarget& t : ffctl::kModLayer) k[t.depthId] = -0.37f;
    }

    // MOD with SHFT not held still toggles, and clears nothing.
    k[ffctl::MODBTN] = 0.f;
    const shell::KeyResult r = shell::apply_key_edges(1u << 2, 1u << 2, m, k);
    CHECK(r.mod_changed);
    CHECK_FALSE(r.mod_cleared);
    CHECK(k[ffctl::MODD_SUB_B] == -0.37f);
}

TEST_CASE("controls: SHFT + REC clears that deck and releases its latch") {
    // Spec 2026-11-06-sampler-takes-on-sd §4.5. Keys: 0 REC A, 1 REC B,
    // 2 MOD, 3 SHFT (kRevaKeyMap).
    const shell::KeyMap& m = shell::kRevaKeyMap;
    float k[ffctl::NUM_PARAMS];
    for(const float latch : {0.f, 1.f})
    {
        CAPTURE(latch);
        init_knobs(k);
        k[ffctl::REC_A] = latch;
        k[ffctl::REC_B] = 1.f;
        k[ffctl::MODBTN] = 1.f;
        float before[ffctl::NUM_PARAMS];
        for(int i = 0; i < ffctl::NUM_PARAMS; ++i) before[i] = k[i];

        const shell::KeyResult r =
            shell::apply_key_edges(1u << 0, (1u << 0) | (1u << 3), m, k);
        CHECK(r.rec_cleared[0]);
        CHECK_FALSE(r.rec_cleared[1]);
        CHECK_FALSE(r.mod_changed);
        CHECK_FALSE(r.mod_cleared);
        CHECK(k[ffctl::REC_A] == 0.f);        // released, never toggled on
        before[ffctl::REC_A] = 0.f;
        for(int i = 0; i < ffctl::NUM_PARAMS; ++i) CHECK(k[i] == before[i]);   // nothing else
    }
    init_knobs(k);
    k[ffctl::REC_B] = 1.f;
    const shell::KeyResult rb = shell::apply_key_edges(1u << 1, (1u << 1) | (1u << 3), m, k);
    CHECK(rb.rec_cleared[1]);
    CHECK_FALSE(rb.rec_cleared[0]);
    CHECK(k[ffctl::REC_B] == 0.f);
}

TEST_CASE("controls: REC without SHFT still toggles and clears nothing") {
    const shell::KeyMap& m = shell::kRevaKeyMap;
    float k[ffctl::NUM_PARAMS];
    init_knobs(k);
    k[ffctl::REC_A] = 0.f;
    const shell::KeyResult r = shell::apply_key_edges(1u << 0, 1u << 0, m, k);
    CHECK_FALSE(r.rec_cleared[0]);
    CHECK(k[ffctl::REC_A] == 1.f);
    const shell::KeyResult r2 = shell::apply_key_edges(1u << 0, 1u << 0, m, k);
    CHECK_FALSE(r2.rec_cleared[0]);
    CHECK(k[ffctl::REC_A] == 0.f);
}

TEST_CASE("controls: the key maps are as long as their pads") {
    CHECK(shell::kRevaKeyMap.count == shell::kRevaKeys.count);
    CHECK(shell::kCouponKeyMap.count == shell::kCouponKeys.count);
}

TEST_CASE("controls: the Rev A LED bits follow panel-map.json") {
    const int8_t* b = shell::kRevaLedBit;
    CHECK(b[ffctl::SHIFTBTN_L] == 0);
    CHECK(b[ffctl::SONG_A_L] == 1);
    CHECK(b[ffctl::GATE_A_L] == 2);
    CHECK(b[ffctl::FTIME_A_L] == 3);
    CHECK(b[ffctl::LVL_A_L] == 4);
    CHECK(b[ffctl::REC_A_L] == 5);
    CHECK(b[ffctl::CLK_L] == 6);
    CHECK(b[ffctl::TEMPO_L] == 7);
    CHECK(b[ffctl::RST_L] == 8);
    CHECK(b[ffctl::REC_B_L] == 9);
    CHECK(b[ffctl::LVL_B_L] == 10);
    CHECK(b[ffctl::FTIME_B_L] == 11);
    CHECK(b[ffctl::SONG_B_L] == 12);
    CHECK(b[ffctl::GATE_B_L] == 13);
    CHECK(b[ffctl::MODBTN_L] == 14);
    // FLOW_A / FLOW_B are not on the plate.
    CHECK(b[ffctl::FLOW_A_L] == -1);
    CHECK(b[ffctl::FLOW_B_L] == -1);
    // The 15 placed lamps are a permutation of the LED field 0..14.
    std::set<int> seen;
    for(int i = 0; i < ffctl::NUM_LIGHTS; ++i)
        if(b[i] >= 0) seen.insert(b[i]);
    CHECK(seen.size() == 15);
    CHECK(*seen.begin() == 0);
    CHECK(*seen.rbegin() == 14);
    CHECK(shell::kRevaChain.led_bits == 15);
}

TEST_CASE("controls: the coupon has one lamp, MODBTN_L on bit 0") {
    int placed = 0;
    for(int i = 0; i < ffctl::NUM_LIGHTS; ++i)
        if(shell::kCouponLedBit[i] >= 0) ++placed;
    CHECK(placed == 1);
    CHECK(shell::kCouponLedBit[ffctl::MODBTN_L] == 0);
}

TEST_CASE("controls: SHFT + REC on a ZAP deck goes back, the take stays") {
    // Spec 2026-12-23-zap-evolve: the key means HOLD there, so with SHFT it
    // is the way back, and the latch and the deck's take are left alone.
    const shell::KeyMap& m = shell::kRevaKeyMap;
    float k[ffctl::NUM_PARAMS];
    for(int deck = 0; deck < 2; ++deck)
        for(int slot = 0; slot <= 6; ++slot)
            for(const float latch : {0.f, 1.f})
            {
                CAPTURE(deck); CAPTURE(slot); CAPTURE(latch);
                const int rec = deck ? ffctl::REC_B : ffctl::REC_A;
                init_knobs(k);
                k[ffctl::ENGINE_A] = k[ffctl::ENGINE_B] = slot == 4 ? 0.f : 4.f;   // the other deck
                k[deck ? ffctl::ENGINE_B : ffctl::ENGINE_A] = static_cast<float>(slot);
                k[rec] = latch;
                const uint8_t key = static_cast<uint8_t>(1u << deck);
                const shell::KeyResult r =
                    shell::apply_key_edges(key, static_cast<uint8_t>(key | (1u << 3)), m, k);
                const bool zap = slot == shell::kEngineSlotZap;
                CHECK(r.zap_back[deck] == zap);
                CHECK(r.rec_cleared[deck] == !zap);
                CHECK(k[rec] == (zap ? latch : 0.f));
                CHECK_FALSE(r.zap_back[1 - deck]);
                CHECK_FALSE(r.rec_cleared[1 - deck]);
            }
}
