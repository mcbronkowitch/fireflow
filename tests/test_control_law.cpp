#include <doctest/doctest.h>
#include <algorithm>
#include <cmath>
#include <memory>
#include <string>
#include <vector>
#include "control/control_law.h"
#include "control_recorder.h"
#include "instrument.h"
#include "vcv/src/sampler_ui.hpp"

using Law = control::ControlLawT<Rec>;
using namespace ffctl;

namespace {
struct Rig {
    Law law; Rec inst; float k[NUM_PARAMS];
    control::Options opt;
    Rig() { for (int i = 0; i < NUM_PARAMS; ++i) k[i] = kInitParamDefaults[i];
            law.on_restore(); }
    control::Events tick() { inst.calls.clear(); return law.tick(k, opt, inst); }
};
}

TEST_CASE("law: LVL/COMP split -- gain below 0.6, compressor above") {
    Rig r;
    r.k[COMP_A] = 0.3f; r.tick();
    CHECK(r.inst.last("set_part_level", 0) == doctest::Approx(0.5f));
    CHECK(r.inst.last("set_comp", 0) == 0.f);
    r.k[COMP_A] = 1.0f; r.tick();
    CHECK(r.inst.last("set_part_level", 0) == 1.f);
    CHECK(r.inst.last("set_comp", 0) == doctest::Approx(0.7f));
    r.k[COMP_A] = 0.8f; r.tick();
    CHECK(r.inst.last("set_comp", 0) == doctest::Approx(0.7f * std::pow(0.5f, 0.6f)));
}

TEST_CASE("law: GRIT dead zone, sign picks the mode; FLUX on above 1e-4") {
    Rig r;
    r.k[GRIT_B] = 0.02f; r.tick();
    CHECK(r.inst.last("set_grit_mix", 1) == 0.f);
    CHECK(r.inst.last("set_fx_on/" + std::to_string(int(spky::FxBlock::Grit)), 1) == 0.f);
    // Rev A #1's noon (fault R4, 2026-10-24): GRIT_B read +0.044 with the pot
    // set to noon by eye, past the old 0.03 zone. It is off now; the
    // 0.06 zone's edge still engages with a mix rescaled from 0.
    r.k[GRIT_B] = 0.044f; r.tick();
    CHECK(r.inst.last("set_grit_mix", 1) == 0.f);
    CHECK(r.inst.last("set_fx_on/" + std::to_string(int(spky::FxBlock::Grit)), 1) == 0.f);
    r.k[GRIT_B] = 0.0614f; r.tick();
    CHECK(r.inst.last("set_fx_on/" + std::to_string(int(spky::FxBlock::Grit)), 1) == 1.f);
    CHECK(r.inst.last("set_grit_mix", 1) == doctest::Approx(0.0014f / 0.94f).epsilon(1e-3));
    r.k[GRIT_B] = -0.53f; r.tick();
    CHECK(r.inst.last("set_grit_mix", 1) == doctest::Approx(0.5f));
    CHECK(r.inst.last("set_grit_mode", 1) == float(int(spky::GritMode::Reduce)));
    r.k[FLUX_A] = 5e-5f; r.tick();
    CHECK(r.inst.last("set_fx_on/" + std::to_string(int(spky::FxBlock::Flux)), 0) == 0.f);
    r.k[FLUX_A] = 0.2f; r.tick();
    CHECK(r.inst.last("set_fx_on/" + std::to_string(int(spky::FxBlock::Flux)), 0) == 1.f);
}

TEST_CASE("law: ENGINE remap, test tone only on the sampler slot") {
    Rig r;
    // ENG order since 2026-12-22: ZAP took slot 4, BBD and Sampler moved up.
    const float want[7] = {float(spky::ENGINE_SYNTH), float(spky::ENGINE_WAVE),
                           float(spky::ENGINE_BODY), float(spky::ENGINE_FEED),
                           float(spky::ENGINE_ZAP), float(spky::ENGINE_BBD),
                           float(spky::ENGINE_SAMPLER)};
    // The knob's own range ends on the last slot: no slot without a snap.
    REQUIRE(kParamRange[ENGINE_A].hi == 6.f);
    REQUIRE(kParamRange[ENGINE_B].hi == 6.f);
    for (int e = 0; e < 7; ++e) {
        r.k[ENGINE_A] = float(e); r.tick();
        CHECK(r.inst.last("set_engine", 0) == want[e]);
    }
    r.opt.deck[0].test_tone = true;
    r.k[ENGINE_A] = 6.f; r.tick();
    CHECK(r.inst.last("set_engine", 0) == float(spky::ENGINE_TEST_TONE));
    // The test tone overrides the Sampler slot only: the BBD keeps its engine.
    r.k[ENGINE_A] = 5.f; r.tick();
    CHECK(r.inst.last("set_engine", 0) == float(spky::ENGINE_BBD));
    r.k[ENGINE_A] = 0.f; r.tick();
    CHECK(r.inst.last("set_engine", 0) == float(spky::ENGINE_SYNTH));
}

TEST_CASE("law: on a ZAP deck LINK is GLTCH and LVL's upper zone is SQSH") {
    for (int d = 0; d < 2; ++d) {
        CAPTURE(d);
        Rig r;
        r.k[d ? ENGINE_B : ENGINE_A] = 4.f; r.tick();
        CHECK(r.inst.last("set_engine", d) == float(spky::ENGINE_ZAP));
        REQUIRE(r.inst.engine_id(d) == spky::ENGINE_ZAP);
        r.k[d ? LINK_B : LINK_A] = 0.7f; r.k[d ? COMP_B : COMP_A] = 0.8f; r.tick();
        CHECK(r.inst.last("set_zap_glitch", d) == doctest::Approx(0.7f));
        CHECK(r.inst.last("set_link", d) == 0.f);
        CHECK(r.inst.last("set_zap_squash", d) == doctest::Approx(0.5f));
        CHECK(r.inst.last("set_comp", d) == 0.f);
        CHECK(r.inst.last("set_part_level", d) == 1.f);
        r.k[d ? COMP_B : COMP_A] = 0.3f; r.tick();
        CHECK(r.inst.last("set_zap_squash", d) == 0.f);
        CHECK(r.inst.last("set_part_level", d) == doctest::Approx(0.5f));
        // Leaving ZAP gives both knobs their normal job back.
        r.k[d ? COMP_B : COMP_A] = 0.8f; r.k[d ? ENGINE_B : ENGINE_A] = 0.f;
        r.tick(); r.tick();
        CHECK(r.inst.last("set_link", d) == doctest::Approx(0.7f));
        CHECK(r.inst.last("set_zap_glitch", d) == 0.f);
        CHECK(r.inst.last("set_comp", d) == doctest::Approx(0.7f * std::pow(0.5f, 0.6f)));
        CHECK(r.inst.last("set_zap_squash", d) == 0.f);
    }
}

TEST_CASE("law: ZAP re-points no lane base and takes the squared DETUNE") {
    // The control map of the ZAP spec (section 6): CLANG is LANE_SOURCE from
    // the SOURCE knob, RAND is LANE_MOTION from DPTH, SIZE stays at the
    // neutral 0.5 (it modulates FILT inside the engine), and BANK goes through
    // set_voice_detune squared like every note engine but FEED. Neither of
    // the two LANE_SIZE re-points (Sampler: SUB, FEED: DETUNE) may fire.
    const std::string size   = "set_target_base/" + std::to_string(int(spky::LANE_SIZE));
    const std::string source = "set_target_base/" + std::to_string(int(spky::LANE_SOURCE));
    const std::string motion = "set_target_base/" + std::to_string(int(spky::LANE_MOTION));
    const std::string pitch  = "set_target_base/" + std::to_string(int(spky::LANE_PITCH));
    for (int deck = 0; deck < 2; ++deck) {
        INFO("deck " << deck);
        Rig r;
        const int eng    = deck ? ENGINE_B : ENGINE_A;
        const int detune = deck ? DETUNE_B : DETUNE_A;
        const int sub    = deck ? SUB_B : SUB_A;
        const int src    = deck ? SOURCE_B : SOURCE_A;
        const int depth  = deck ? DEPTH_B : DEPTH_A;
        const int stages = deck ? STAGES_B : STAGES_A;
        r.k[eng] = 4.f; r.tick();                  // asks for ZAP
        CHECK(r.inst.last("set_engine", deck) == float(spky::ENGINE_ZAP));
        REQUIRE(r.inst.engine_id(deck) == spky::ENGINE_ZAP);
        // Five values that differ from each other, from 0.5 and from their
        // squares, so each check below names exactly one source.
        r.k[detune] = 0.6f; r.k[sub] = 0.3f; r.k[src] = 0.8f; r.k[depth] = 0.2f;
        r.k[stages] = 0.9f;
        r.tick();                                  // the deck reads ZAP now
        CHECK(r.inst.last(size, deck) == 0.5f);
        CHECK(r.inst.last(source, deck) == doctest::Approx(0.8f));
        CHECK(r.inst.last(motion, deck) == doctest::Approx(0.2f));
        CHECK(r.inst.last(pitch, deck) == 0.5f);   // STAGES is the BBD's alone
        CHECK(r.inst.index("set_voice_detune", deck) >= 0);
        CHECK(r.inst.last("set_voice_detune", deck) == doctest::Approx(0.36f));
        CHECK(r.inst.last("set_variation", deck)
              == doctest::Approx(r.k[deck ? MELODY_B : MELODY_A]));
        CHECK(r.inst.count("sampler_scan") == 0);
    }
}

TEST_CASE("law: DETUNE squared, skipped on FEED; SPREAD raw on FEED") {
    // The init patch boots deck A on FEED (ENGINE_A = 3) and deck B on WAVE;
    // Rec itself starts both on SYNTH. DETUNE's branch reads engine_id()
    // BEFORE this tick's set_engine, so each tick sees the engine the
    // previous tick set.
    Rig r;
    r.k[ENGINE_A] = 0.f; r.k[ENGINE_B] = 0.f; r.tick();   // both decks now SYNTH
    // 0.6, not 0.5: raw (0.6), squared (0.36) and the LANE_SIZE base a deck
    // that is neither SAMPLER nor FEED gets (0.5) must all differ, or the
    // SPREAD check below cannot tell the FEED branch from the else branch.
    r.k[DETUNE_A] = 0.6f; r.tick();
    CHECK(r.inst.last("set_voice_detune", 0) == doctest::Approx(0.36f));
    r.k[ENGINE_A] = 3.f; r.tick();                        // A becomes FEED
    // Both DETUNE knobs move on the tick A reads FEED: the law's sent-value
    // cache does not repeat an unchanged value, so only a changed one shows
    // which deck the FEED gate lets through. 0.7 keeps raw, squared and the
    // else-branch 0.5 apart for the SPREAD check, as 0.6 did above.
    r.k[DETUNE_A] = 0.7f; r.k[DETUNE_B] = 0.5f;
    r.tick();                                             // A reads FEED now
    CHECK(r.inst.count("set_voice_detune") == 1);         // deck B only
    CHECK(r.inst.last("set_voice_detune", 1) == doctest::Approx(0.25f));
    CHECK(r.inst.last("set_target_base/" + std::to_string(int(spky::LANE_SIZE)), 0)
          == doctest::Approx(0.7f));
}

TEST_CASE("law: COUPLE zone split and DRIFT settle edge") {
    Rig r;
    r.k[COUPLE] = 0.25f; r.tick();
    CHECK(r.inst.last("set_sync") == 0.f);
    CHECK(r.inst.last("set_couple") == doctest::Approx(0.5f));
    r.k[COUPLE] = 0.9f; r.tick();
    CHECK(r.inst.last("set_sync") == 1.f);
    CHECK(r.inst.last("set_couple") == doctest::Approx(0.8f));
    r.k[DRIFT] = 0.5f; r.tick();
    CHECK(r.inst.count("settle") == 0);
    r.k[DRIFT] = 0.01f; r.tick();
    CHECK(r.inst.count("settle") == 1);
    CHECK(r.inst.last("set_drift") == 0.f);
    r.tick();
    CHECK(r.inst.count("settle") == 0);              // parked: no re-fire
}

TEST_CASE("law: ROOT per deck, rounded") {
    // ROOT_A/ROOT_B are an appended pair (spec 2026-10-18 root-and-wobl-knobs
    // §6), read as prm(ROOT_A)/prm(ROOT_B) -- never through mvp(), which
    // adds PART_STRIDE to ROOT_A and lands on some other id. Each deck must
    // get its own knob and nothing of the other's: the routing half of the
    // isolation claim (the engine half is Instrument::set_root touching only
    // _parts[p]). The knob names a note, E first, and the engine counts from
    // A (control/root_law.hpp): E is 7, A is 0.
    Rig r;
    for (int k = 0; k < 12; ++k) {
        INFO("ROOT_A " << k);
        r.k[ROOT_A] = float(k); r.k[ROOT_B] = 0.f; r.tick();
        CHECK(r.inst.last("set_root", 0) == float((k + 7) % 12));
        CHECK(r.inst.last("set_root", 1) == 7.f);
    }
    for (int k = 0; k < 12; ++k) {
        INFO("ROOT_B " << k);
        r.k[ROOT_A] = 0.f; r.k[ROOT_B] = float(k); r.tick();
        CHECK(r.inst.last("set_root", 0) == 7.f);
        CHECK(r.inst.last("set_root", 1) == float((k + 7) % 12));
    }
    // A pot hands the law a float; the law rounds, as it does SCALE.
    r.k[ROOT_A] = 4.4f; r.tick();
    CHECK(r.inst.last("set_root", 0) == 11.f);
    r.k[ROOT_A] = 4.6f; r.tick();
    CHECK(r.inst.last("set_root", 0) == 0.f);
}

TEST_CASE("law: WOBL drives set_reverb_mod") {
    // WOBL got its knob back (spec 2026-10-18 root-and-wobl-knobs §2.2): the
    // law reads REV_MOD instead of pinning 0.15f. The init snapshot boots it
    // at that same 0.15, so the factory patch does not move.
    Rig r;
    r.tick();
    CHECK(std::fabs(r.inst.last("set_reverb_mod") - 0.15f) < 1e-6f);
    r.k[REV_MOD] = 0.f; r.tick();
    CHECK(r.inst.last("set_reverb_mod") == 0.f);
    r.k[REV_MOD] = 1.f; r.tick();
    CHECK(r.inst.last("set_reverb_mod") == 1.f);
    // Only WOBL left the fixed-by-ear block: PUSH and SMEAR stay constants.
    CHECK(r.inst.last("set_reverb_smear") == 0.30f);
    CHECK(r.inst.last("set_master_drive") == 0.40f);
}

TEST_CASE("law: TEMPO from the knob, CLOCK override only inside 20..400") {
    Rig r;
    r.k[TEMPO] = 0.5f; r.tick();
    CHECK(r.inst.last("set_tempo_bpm") == doctest::Approx(140.f));
    r.opt.measured_bpm = 90.f; r.tick();
    CHECK(r.inst.last("set_tempo_bpm") == doctest::Approx(90.f));
    r.opt.measured_bpm = 500.f; r.tick();
    CHECK(r.inst.last("set_tempo_bpm") == doctest::Approx(140.f));
    r.opt.measured_bpm = 10.f; r.tick();
    CHECK(r.inst.last("set_tempo_bpm") == doctest::Approx(140.f));
}

TEST_CASE("law: mv() -- lane, mirror and centre terms, clamped to the range") {
    Rig r;
    for (int i = MODBTN + 1; i < NUM_PARAMS; ++i) r.k[i] = 0.f;   // all depths at noon
    r.k[MOD_A] = 1.f; r.k[MOD_B] = 1.f;
    r.k[RATE_A] = 0.5f; r.k[MODD_RATE_A] = 1.f;
    for (int s = 0; s < spky::LANE_COUNT; ++s) r.inst.lane[0][s] = 1.f;
    r.tick();
    CHECK(r.inst.last("set_rate", 0) > 0.5f);         // lane pushed it up
    CHECK(r.inst.last("set_rate", 0) <= 1.f);         // and the range holds it
    r.k[RATE_A] = 1.f; r.tick();
    CHECK(r.inst.last("set_rate", 0) == 1.f);         // clamp at hi
    for (int s = 0; s < spky::LANE_COUNT; ++s) r.inst.lane[0][s] = -1.f;
    r.k[RATE_A] = 0.3f; r.tick();
    CHECK(r.inst.last("set_rate", 0) == 0.f);         // clamp at lo (0.3 - 1)
    for (int s = 0; s < spky::LANE_COUNT; ++s) r.inst.lane[0][s] = 1.f;
    // PAN_B mirrors deck A's lane, negated
    r.k[PAN_B] = 0.f; r.k[MODD_PAN_B] = 1.f; r.tick();
    CHECK(r.inst.last("set_pan", 1) < 0.f);
    // a centre target mixes both decks: deck A's lane at 1, deck B's at 0,
    // both masters up -> half of deck A's term
    r.k[REV_SIZE] = 0.2f; r.k[MODD_REV_SIZE] = 1.f; r.tick();
    CHECK(r.inst.last("set_reverb_size") == doctest::Approx(0.7f));
    // a depth at noon returns the knob exactly
    r.k[MODD_RATE_A] = 0.f; r.k[RATE_A] = 0.3f; r.tick();
    CHECK(r.inst.last("set_rate", 0) == 0.3f);
}

TEST_CASE("law: engine-backed depths go to the Part, host ones never do") {
    Rig r;
    r.tick();
    int tdepth = 0, fxdepth = 0;
    for (auto& c : r.inst.calls) {
        tdepth  += c.fn.rfind("set_target_depth/", 0) == 0;
        fxdepth += c.fn.rfind("set_fx_target_depth/", 0) == 0;
    }
    CHECK(tdepth == 6);     // SOURCE, DEPTH, FILT x 2 decks
    CHECK(fxdepth == 6);    // FLUX, FLUXFB, REV_MIX x 2 decks
}

TEST_CASE("law: BBD edge fires once per genuine entry, never on restore") {
    Rig r;
    r.inst.eng[0] = spky::ENGINE_BBD; r.k[ENGINE_A] = 5.f;
    CHECK_FALSE(r.tick().bbd_edge[0]);                // restore seeded it
    r.inst.eng[0] = spky::ENGINE_SYNTH; r.k[ENGINE_A] = 0.f; r.tick();
    r.inst.eng[0] = spky::ENGINE_BBD; r.k[ENGINE_A] = 5.f;
    control::Events ev = r.tick();
    CHECK(ev.bbd_edge[0]);
    CHECK(ev.bbd_part[0]);            // the level, not only the edge
    ev = r.tick();
    CHECK_FALSE(ev.bbd_edge[0]);
    CHECK(ev.bbd_part[0]);            // still on BBD after the edge tick
    r.inst.eng[0] = spky::ENGINE_SYNTH; r.k[ENGINE_A] = 0.f;
    CHECK_FALSE(r.tick().bbd_part[0]);   // and off once the deck leaves
}

TEST_CASE("law: sampler_part follows the running engine") {
    Rig r;
    r.k[ENGINE_A] = 6.f;                         // knob slot 6 = SAMPLER (control_law.h)
    control::Events ev = r.tick();
    CHECK(ev.sampler_part[0]);
    CHECK_FALSE(ev.sampler_part[1]);
    CHECK_FALSE(ev.bbd_part[0]);
    // The knob asks for SYNTH but the sampler still runs (the swap's fade):
    // the level follows the running engine, not the knob.
    r.inst.deferEngine = true;
    r.k[ENGINE_A] = 0.f;
    CHECK(r.tick().sampler_part[0]);
    r.inst.land_engines();
    CHECK_FALSE(r.tick().sampler_part[0]);
}

TEST_CASE("law: SONG rung change re-rolls, the first tick after restore does not") {
    Rig r;
    // A non-init rung on the very first tick: the seed must adopt it. (At the
    // init value 0 a seed that failed to adopt would be silent too, because
    // SongRungState::rung also starts at 0.) DRIFT's init 0 sits in the
    // settle zone, so the same first tick also pins DRIFT's seed.
    r.k[SONG_B] = 10.f; r.tick();
    CHECK(r.inst.count("new_phrase") == 0);
    CHECK(r.inst.count("settle") == 0);
    r.k[SONG_B] = 2.f; r.tick();
    CHECK(r.inst.last("new_phrase", 1) == 1.f);
}

TEST_CASE("law: on_restore re-arms song and drift too") {
    Rig r;
    r.k[DRIFT] = 0.5f; r.tick();                    // DRIFT out of the zone
    r.k[SONG_B] = 10.f; r.k[DRIFT] = 0.01f;         // both change across the restore
    r.law.on_restore(); r.tick();
    CHECK(r.inst.count("new_phrase") == 0);
    CHECK(r.inst.count("settle") == 0);
}

TEST_CASE("law: on_reset re-arms song and drift but not the BBD edge") {
    Rig r;
    // song and drift: a change that lands across on_reset() is adopted as the
    // new baseline, not fired as a turn
    r.k[DRIFT] = 0.5f; r.tick();
    r.k[DRIFT] = 0.01f; r.k[SONG_B] = 10.f;
    r.law.on_reset(); r.tick();
    CHECK(r.inst.count("settle") == 0);
    CHECK(r.inst.count("new_phrase") == 0);
    r.inst.eng[0] = spky::ENGINE_SYNTH; r.k[ENGINE_A] = 0.f; r.tick();
    r.law.on_reset();
    r.inst.eng[0] = spky::ENGINE_BBD; r.k[ENGINE_A] = 5.f;
    CHECK(r.tick().bbd_edge[0]);                      // still armed: fires
    r.inst.eng[0] = spky::ENGINE_SYNTH; r.k[ENGINE_A] = 0.f; r.tick();
    r.law.on_restore();
    r.inst.eng[0] = spky::ENGINE_BBD; r.k[ENGINE_A] = 5.f;
    CHECK_FALSE(r.tick().bbd_edge[0]);                // restore: adopts
}

TEST_CASE("law: REC starts only on a sampler deck and reports it once") {
    Rig r;
    r.k[REC_A] = 1.f; r.tick();
    CHECK(r.inst.count("sampler_record") == 0);       // synth deck: inert
    r.inst.eng[0] = spky::ENGINE_SAMPLER; r.k[ENGINE_A] = 6.f;
    CHECK(r.tick().rec_started[0]);
    CHECK_FALSE(r.tick().rec_started[0]);
}

TEST_CASE("law: autoload hook sits between excitation and sampler options") {
    struct H { int at = -1; int eng = -1; Rec* rec;
               void after_engine(int p, int e, Rec&) {
                   if (p == 0) { at = int(rec->calls.size()); eng = e; } } };
    control::ControlLawT<Rec, H> law; Rec inst; float k[NUM_PARAMS];
    for (int i = 0; i < NUM_PARAMS; ++i) k[i] = kInitParamDefaults[i];
    // Deck A on SAMPLER with REC up, so sampler_record logs and the whole
    // chain set_engine -> excitation -> hook -> sampler options -> REC is
    // visible in one tick.
    k[ENGINE_A] = 6.f; k[REC_A] = 1.f;
    law.on_restore();
    H h{-1, -1, &inst}; control::Options opt;
    law.tick(k, opt, inst, h);
    CHECK(inst.index("set_engine", 0) >= 0);
    CHECK(inst.index("set_engine", 0) < inst.index("set_excitation_sources", 0));
    CHECK(h.at == inst.index("set_excitation_sources", 0) + 1);
    CHECK(h.at == inst.index("sampler_speed_mode", 0));
    CHECK(inst.index("sampler_feedback", 0) >= 0);
    CHECK(inst.index("sampler_feedback", 0) < inst.index("sampler_record", 0));
    // the hook gets the ENGINE knob's slot (6 = Sampler), not the EngineId
    CHECK(h.eng == 6);
    CHECK(int(spky::ENGINE_SAMPLER) != 6);
}

TEST_CASE("law: deck B's appended ids land on part 1") {
    Rig r;
    r.k[FILT_B] = -0.4f; r.k[COLOR_B] = 0.6f; r.k[LINK_B] = 0.7f;
    r.k[FLUXRATE_B] = 3.f; r.k[REV_MIX_B] = 0.45f; r.k[DEPTH_B] = 0.2f;
    r.tick();
    CHECK(r.inst.last("set_voice_filt", 1) == doctest::Approx(-0.4f));
    CHECK(r.inst.last("set_color", 1) == doctest::Approx(0.6f));
    CHECK(r.inst.last("set_link", 1) == doctest::Approx(0.7f));
    CHECK(r.inst.last("set_flux_rate", 1) == 3.f);
    CHECK(r.inst.last("set_reverb_mix", 1) == doctest::Approx(0.45f));
    CHECK(r.inst.last("set_target_base/" + std::to_string(int(spky::LANE_MOTION)), 1)
          == doctest::Approx(0.2f));
    CHECK(r.inst.last("set_voice_filt", 0) != doctest::Approx(-0.4f));
}

TEST_CASE("law: deck B's FLUXFB, STAGES and REC land on part 1, not part 0") {
    const std::string fb = "set_fx_target_base/" + std::to_string(int(spky::FXT_FLUX_FB));
    const std::string pitch = "set_target_base/" + std::to_string(int(spky::LANE_PITCH));
    {   // FLUXFB: init A 0.427, B 0.791
        Rig r;
        r.k[FLUXFB_B] = 0.3f; r.tick();
        CHECK(r.inst.last(fb, 1) == doctest::Approx(0.3f));
        CHECK(r.inst.last(fb, 0) == doctest::Approx(kInitParamDefaults[FLUXFB_A]));
    }
    {   // STAGES is the LANE_PITCH base on a BBD deck; init A 1.0, B 0.0
        Rig r;
        r.k[ENGINE_A] = 5.f; r.k[ENGINE_B] = 5.f; r.k[STAGES_B] = 0.25f; r.tick();
        CHECK(r.inst.last(pitch, 1) == doctest::Approx(0.25f));
        CHECK(r.inst.last(pitch, 0) == doctest::Approx(1.f));
    }
    {   // REC: both decks SAMPLER, only deck B's latch up
        Rig r;
        r.k[ENGINE_A] = 6.f; r.k[ENGINE_B] = 6.f; r.k[REC_A] = 0.f; r.k[REC_B] = 1.f;
        const control::Events ev = r.tick();
        CHECK(r.inst.last("sampler_record", 1) == 1.f);
        CHECK(r.inst.index("sampler_record", 0) == -1);
        CHECK(ev.rec_started[1]);
        CHECK_FALSE(ev.rec_started[0]);
    }
}

// Spec 3.2 / 7.1: DeckOptions' defaults are pinned against the VCV host's own
// per-deck state, so the two cannot drift apart. sampler_ui.hpp is Rack-free.
TEST_CASE("law: DeckOptions{} is a fresh VCV deck") {
    control::DeckOptions d;
    const spkyvcv::SamplerPartState s;
    CHECK(d.tape_idx == s.tapeIdx);
    CHECK(d.reverse == s.reverse);
    CHECK(d.feedback == s.feedback);
    CHECK(d.test_tone == s.testTone);
    CHECK(d.excite_tape == s.exciteTape);
    CHECK(d.excite_other_deck == s.exciteOtherDeck);
    CHECK(d.excite_audio_in == s.exciteAudioIn);
}

// ---- the sent-value cache ---------------------------------------------------
namespace {
// "fn/p" for every call of the tick, in order: p = -1 for a global setter.
std::vector<std::string> names(const Rec& r) {
    std::vector<std::string> out;
    for (auto& c : r.calls) out.push_back(c.fn + "@" + std::to_string(c.p));
    return out;
}
std::vector<Rec::Call> deck_calls(const Rec& r, int p) {
    std::vector<Rec::Call> out;
    for (auto& c : r.calls) if (c.p == p) out.push_back(c);
    return out;
}
std::vector<std::string> deck_names(const Rec& r, int p) {
    std::vector<std::string> out;
    for (auto& c : r.calls) if (c.p == p) out.push_back(c.fn);
    return out;
}
// What an unchanged tick still sends: the setters the cache never skips.
const std::vector<std::string> kUncachedDeck = {"set_rate", "set_smooth", "set_step"};
const std::vector<std::string> kUncachedTick = {
    "set_rate@0", "set_smooth@0", "set_step@0",
    "set_rate@1", "set_smooth@1", "set_step@1",
    "set_sync@-1", "set_drift@-1", "set_tide@-1", "set_tempo_bpm@-1"};
// A law with its cache switched off: today's full push, the reference.
struct RefRig : Rig { RefRig() { law.set_cache_enabled_for_test(false); } };
} // namespace

TEST_CASE("law cache: a repeated tick sends only the uncached setters") {
    Rig r;
    r.tick();
    const size_t cold = r.inst.calls.size();
    CHECK(cold > 100);
    r.tick();
    CHECK(names(r.inst) == kUncachedTick);
    r.tick();
    CHECK(names(r.inst) == kUncachedTick);
}

TEST_CASE("law cache: a changed knob sends exactly its own setter") {
    Rig r;
    r.tick(); r.tick();
    r.k[SHAPE_A] = 0.4f; r.tick();
    std::vector<std::string> want = {"set_shape@0"};
    want.insert(want.end(), kUncachedTick.begin(), kUncachedTick.end());
    std::vector<std::string> got = names(r.inst);
    std::sort(want.begin(), want.end()); std::sort(got.begin(), got.end());
    CHECK(got == want);
    CHECK(r.inst.last("set_shape", 0) == doctest::Approx(0.4f));
    // an int setter on deck B, through its own rounding
    r.k[FLUXRATE_B] = 2.f; r.tick();
    want = {"set_flux_rate@1"};
    want.insert(want.end(), kUncachedTick.begin(), kUncachedTick.end());
    got = names(r.inst);
    std::sort(want.begin(), want.end()); std::sort(got.begin(), got.end());
    CHECK(got == want);
    // back to the value before: sent again, it is a change
    r.k[SHAPE_A] = kInitParamDefaults[SHAPE_A]; r.tick();
    CHECK(r.inst.index("set_shape", 0) >= 0);
}

TEST_CASE("law cache: a cold cache sends exactly the uncached push") {
    // The first tick after construction, on_restore(), on_reset() and
    // on_instrument_init() each sends exactly what the law without its cache
    // sends -- same setters, same order, same bits. Both rigs see the same
    // knobs and the same recorder state, tick for tick.
    Rig a; RefRig b;
    auto both = [&] { a.tick(); b.tick(); };
    auto knobs = [&](int id, float v) { a.k[id] = v; b.k[id] = v; };
    both();
    CHECK(a.inst.calls == b.inst.calls);
    knobs(ENGINE_A, 6.f); knobs(ENGINE_B, 5.f); knobs(REC_A, 1.f);   // SAMPLER, BBD
    knobs(COMP_B, 0.95f); knobs(GRIT_A, -0.4f); knobs(MORPH, 0.3f);
    both(); both();
    CHECK(a.inst.calls.size() < b.inst.calls.size());     // warm: it skips
    a.law.on_restore(); b.law.on_restore(); both();
    CHECK(a.inst.calls == b.inst.calls);
    both();
    a.law.on_reset(); b.law.on_reset(); both();
    CHECK(a.inst.calls == b.inst.calls);
    both();
    a.law.on_instrument_init(); b.law.on_instrument_init(); both();
    CHECK(a.inst.calls == b.inst.calls);
    both();
    CHECK(a.inst.calls.size() < b.inst.calls.size());
}

TEST_CASE("law cache: an engine change sends that deck again, also when the switch lands later") {
    // deferEngine: engine_id() keeps the old engine until land_engines(), as
    // spky::Instrument does until the swap inside a later process(). The
    // reference law has no cache, so its deck calls are the full deck push.
    Rig a; RefRig b;
    a.inst.deferEngine = b.inst.deferEngine = true;
    auto both = [&] { a.tick(); b.tick(); };
    auto full = [&](int p) { return deck_calls(a.inst, p) == deck_calls(b.inst, p); };
    auto idle = [&](int p) { return deck_names(a.inst, p) == kUncachedDeck; };
    both();                                   // cold: asks FEED / WAVE
    CHECK(full(0)); CHECK(full(1));
    both();                                   // nothing landed yet
    CHECK(idle(0)); CHECK(idle(1));
    a.inst.land_engines(); b.inst.land_engines();
    both();                                   // both decks now report the new engines
    CHECK(full(0)); CHECK(full(1));
    both();
    CHECK(idle(0)); CHECK(idle(1));
    // The knob asks deck A for SYNTH: deck A at once, deck B untouched ...
    a.k[ENGINE_A] = b.k[ENGINE_A] = 0.f;
    both();
    CHECK(full(0)); CHECK(idle(1));
    both();                                   // ... the switch has not landed ...
    CHECK(idle(0)); CHECK(idle(1));
    a.inst.land_engines(); b.inst.land_engines();
    both();                                   // ... and deck A again when it does
    CHECK(full(0)); CHECK(idle(1));
    both();
    CHECK(idle(0)); CHECK(idle(1));
    // Deck B, onto the BBD, with the switch landing at once.
    a.inst.deferEngine = b.inst.deferEngine = false;
    a.k[ENGINE_B] = b.k[ENGINE_B] = 5.f;
    both();
    CHECK(idle(0)); CHECK(full(1));
    both();
    CHECK(idle(0)); CHECK(idle(1));
    // The test tone is part of what the deck asks for.
    a.k[ENGINE_A] = b.k[ENGINE_A] = 6.f; both(); both();   // the Sampler slot
    a.opt.deck[0].test_tone = b.opt.deck[0].test_tone = true;
    both();
    CHECK(full(0)); CHECK(idle(1));
    CHECK(a.inst.last("set_engine", 0) == float(spky::ENGINE_TEST_TONE));
}

// ---- The MOD jacks (hard-wired 2026-12-12): FILT, TIMB, DEC, LVL ----------
namespace {
const std::string kSourceBase = "set_target_base/" + std::to_string(int(spky::LANE_SOURCE));
}

TEST_CASE("law cv: each MOD jack adds to its own knob, in knob travel") {
    Rig r;
    r.k[FILT_A] = -0.2f; r.k[SOURCE_A] = 0.3f; r.k[DECAY_A] = 0.4f; r.k[COMP_A] = 0.3f;
    r.tick();
    r.opt.cv[0][control::CV_FILT] = 0.25f;   // a quarter of FILT's -1..+1 travel
    r.opt.cv[0][control::CV_TIMB] = 0.5f;
    r.opt.cv[0][control::CV_DEC]  = -0.1f;
    r.opt.cv[0][control::CV_LVL]  = 0.15f;
    r.tick();
    CHECK(r.inst.last("set_voice_filt", 0) == doctest::Approx(0.3f));
    CHECK(r.inst.last(kSourceBase, 0) == doctest::Approx(0.8f));
    CHECK(r.inst.last("set_voice_decay", 0) == doctest::Approx(0.3f));
    // LVL is the whole face: 0.45 of the knob, below the compressor split
    CHECK(r.inst.last("set_part_level", 0) == doctest::Approx(0.45f / 0.6f));
    CHECK(r.inst.last("set_comp", 0) == 0.f);
}

TEST_CASE("law cv: the sum stops at the knob's own range") {
    Rig r;
    r.k[FILT_A] = 0.5f; r.k[SOURCE_A] = 0.9f; r.k[DECAY_A] = 0.2f; r.k[COMP_A] = 0.5f;
    r.opt.cv[0][control::CV_FILT] = 1.f;
    r.opt.cv[0][control::CV_TIMB] = 1.f;
    r.opt.cv[0][control::CV_DEC]  = -1.f;
    r.opt.cv[0][control::CV_LVL]  = 1.f;
    r.tick();
    CHECK(r.inst.last("set_voice_filt", 0) == 1.f);
    CHECK(r.inst.last(kSourceBase, 0) == 1.f);
    CHECK(r.inst.last("set_voice_decay", 0) == 0.f);
    CHECK(r.inst.last("set_part_level", 0) == 1.f);
    CHECK(r.inst.last("set_comp", 0) == doctest::Approx(0.7f));
    r.opt.cv[0][control::CV_FILT] = -1.f; r.tick();
    CHECK(r.inst.last("set_voice_filt", 0) == -1.f);
}

TEST_CASE("law cv: deck B's jacks move deck B and nothing else") {
    Rig r;
    r.k[FILT_B] = 0.f; r.k[SOURCE_A + PART_STRIDE] = 0.3f;
    r.k[DECAY_A + PART_STRIDE] = 0.5f; r.k[COMP_A + PART_STRIDE] = 0.5f;
    r.tick(); r.tick();
    r.opt.cv[1][control::CV_FILT] = 0.1f;
    r.opt.cv[1][control::CV_TIMB] = 0.1f;
    r.opt.cv[1][control::CV_DEC]  = 0.1f;
    r.opt.cv[1][control::CV_LVL]  = -0.1f;
    r.tick();
    // LVL stays below the compressor split, so set_comp keeps its 0.
    std::vector<std::string> want = {"set_voice_filt@1", kSourceBase + "@1",
                                     "set_voice_decay@1", "set_part_level@1"};
    want.insert(want.end(), kUncachedTick.begin(), kUncachedTick.end());
    std::vector<std::string> got = names(r.inst);
    std::sort(want.begin(), want.end()); std::sort(got.begin(), got.end());
    CHECK(got == want);
    CHECK(r.inst.last("set_voice_filt", 1) == doctest::Approx(0.2f));
    CHECK(r.inst.last(kSourceBase, 1) == doctest::Approx(0.4f));
    CHECK(r.inst.last("set_voice_decay", 1) == doctest::Approx(0.6f));
    CHECK(r.inst.last("set_part_level", 1) == doctest::Approx(0.4f / 0.6f));
}

TEST_CASE("law cv: jacks at 0 send what a law without jacks sends") {
    // Rig b never has its cv touched; rig a carries 0 after a visit. Same
    // calls, same bits -- an unpatched board is the board before the jacks.
    Rig a; Rig b;
    a.tick(); b.tick();
    for (int j = 0; j < control::CV_COUNT; ++j) a.opt.cv[0][j] = a.opt.cv[1][j] = 0.3f;
    a.tick(); b.tick();
    CHECK(a.inst.calls != b.inst.calls);
    for (int j = 0; j < control::CV_COUNT; ++j) a.opt.cv[0][j] = a.opt.cv[1][j] = 0.f;
    a.tick(); b.tick();
    a.law.on_restore(); b.law.on_restore();
    a.tick(); b.tick();
    CHECK(a.inst.calls == b.inst.calls);
}

// ---- REC on a ZAP deck: HOLD (spec 2026-12-23 zap-evolve) ----

TEST_CASE("law: REC holds the rhythm on a ZAP deck and nowhere else") {
    for (int p = 0; p < 2; ++p) {
        CAPTURE(p);
        const int rec = p ? REC_B : REC_A, eng = p ? ENGINE_B : ENGINE_A;
        Rig r;
        r.k[ENGINE_A] = r.k[ENGINE_B] = 0.f; r.tick();
        r.k[rec] = 1.f; r.tick();
        CHECK(r.inst.index("set_zap_hold", p) == -1);          // still off, so not sent
        r.k[rec] = 0.f; r.k[eng] = 4.f; r.tick(); r.tick();
        r.k[rec] = 1.f; r.tick();
        CHECK(r.inst.last("set_zap_hold", p) == 1.f);
        CHECK(r.inst.index("sampler_record", p) == -1);
        r.k[rec] = 0.f; r.tick();
        CHECK(r.inst.last("set_zap_hold", p) == 0.f);
    }
}

TEST_CASE("law: moving ENG into or out of ZAP opens the REC latch, nothing else does") {
    Rig r;
    r.k[ENGINE_A] = 6.f; r.k[REC_A] = 1.f; r.tick();
    CHECK_FALSE(r.tick().rec_release[0]);
    r.k[ENGINE_A] = 5.f; CHECK_FALSE(r.tick().rec_release[0]);
    r.k[ENGINE_A] = 4.f;
    { const auto ev = r.tick(); CHECK(ev.rec_release[0]); CHECK_FALSE(ev.rec_release[1]); }
    CHECK_FALSE(r.tick().rec_release[0]);
    r.k[ENGINE_A] = 6.f; CHECK(r.tick().rec_release[0]);
    // A restored patch keeps its latch: a held ZAP deck comes back held.
    Rig s;
    s.k[ENGINE_A] = 4.f; s.k[REC_A] = 1.f;
    float held = 0.f;
    for (int i = 0; i < 3; ++i) {
        CHECK_FALSE(s.tick().rec_release[0]);
        if (s.inst.index("set_zap_hold", 0) >= 0) held = s.inst.last("set_zap_hold", 0);
    }
    CHECK(held == 1.f);
}

TEST_CASE("law: a held ZAP deck turned to SAMPLER does not record") {
    auto in = std::make_unique<spky::Instrument>();
    std::vector<spky::SampleBuffer::Frame> buf(48000);
    spky::FxMem m; m.sampler_buf[0] = buf.data(); m.sampler_frames = buf.size();
    in->init(48000.f, m);
    control::ControlLawT<spky::Instrument> law; law.on_restore();
    float k[NUM_PARAMS]; for (int i = 0; i < NUM_PARAMS; ++i) k[i] = kInitParamDefaults[i];
    const control::Options opt;
    auto run = [&](float seconds) {
        for (int i = 0; i < int(seconds * 500.f); ++i) {
            if (law.tick(k, opt, *in).rec_release[0]) k[REC_A] = 0.f;      // what both hosts do
            float l, r; for (int n = 0; n < 96; ++n) in->process(nullptr, nullptr, &l, &r, 1);
        }
    };
    k[ENGINE_A] = 4.f; run(0.5f);
    k[REC_A] = 1.f; run(0.1f);
    REQUIRE(in->zap_held(0));
    k[ENGINE_A] = 6.f; run(0.5f);
    REQUIRE(in->engine_id(0) == spky::ENGINE_SAMPLER);
    CHECK_FALSE(in->sampler_is_recording(0));
    CHECK(in->sampler_empty(0));
    CHECK_FALSE(in->zap_held(0));
}
