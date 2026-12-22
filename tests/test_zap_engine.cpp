#include <doctest/doctest.h>
#include "zap/zap_engine.h"
#include <algorithm>
#include <cmath>
#include <vector>

using namespace spky;

namespace {
// A ZapEngine with every knob at "as stored".
struct Rig {
    ZapEngine e;
    float tg[LANE_COUNT] = {};
    float tune = 0.5f;
    explicit Rig(float rand = 0.f) {
        tg[LANE_PITCH] = 0.5f; tg[LANE_SOURCE] = 0.5f; tg[LANE_SIZE] = 0.5f;
        tg[LANE_MOTION] = rand; tg[LANE_LEVEL] = 1.f;
        e.set_seed(0x1234abcdu); e.init(48000.f);
        e.set_attack(0.f); e.set_decay(0.5f); e.set_resonance(0.5f); e.set_sub(0.5f);
        e.set_detune(0.f); e.set_filt(0.f);
        push();
    }
    void push() { e.set_targets(tg, tune); }
    void strike(int step, float v, float accent = 0.f) {
        e.set_step(step, v); e.set_accent(accent); e.trigger(tg[LANE_PITCH]);
    }
    std::vector<float> run(int n) {
        std::vector<float> x(static_cast<size_t>(n)); float l, r;
        for (float& y : x) { e.process(l, r); y = l + r; }
        return x;
    }
};
double rms(const std::vector<float>& x) {
    double e = 0; for (float y : x) e += double(y) * y; return std::sqrt(e / double(x.size()));
}
// steps and phrase values that reach family f, variant k
const int   kStepOf[4] = { 0, 4, 2, 1 };
const float kVarOf[3]  = { 0.f, 0.2f, 0.f };
bool same_sound(const ZapSound& a, const ZapSound& b, bool f0) {
    for (int i = f0 ? 0 : 1; i < ZP_COUNT; ++i) if (a.p[i] != b.p[i]) return false;
    return a.burst == b.burst;
}
}

TEST_CASE("zap E1: the engine id is appended, never renumbered") {
    CHECK(ENGINE_FEED == 6);
    CHECK(ENGINE_ZAP == 7);
}

TEST_CASE("zap E2: RAND 0 plays the stored sound, to the bit") {
    Rig g;
    for (int pass = 0; pass < 3; ++pass)
        for (int f = 0; f < 4; ++f)
            for (int k = 0; k < 2; ++k) {
                CAPTURE(f); CAPTURE(k);
                g.strike(kStepOf[f], kVarOf[k]);
                REQUIRE(g.e.slot_for_test() == f * 3 + k);
                CHECK(same_sound(g.e.sound_for_test(), kZapBanks[0][f * 3 + k], f != ZF_BLIP));
            }
}

TEST_CASE("zap E3: RAND redraws every hit and leaves nothing behind") {
    Rig g(1.f);
    g.strike(0, 0.f); const ZapSound a = g.e.sound_for_test();
    g.strike(0, 0.f); const ZapSound b = g.e.sound_for_test();
    CHECK_FALSE(same_sound(a, b, true));
    for (int i = 0; i < 500; ++i) g.strike(i % 16, 0.f);
    g.tg[LANE_MOTION] = 0.f; g.push();
    g.strike(0, 0.f);
    CHECK(same_sound(g.e.sound_for_test(), kZapBanks[0][0], true));
}

TEST_CASE("zap E4: mutation and morph never leave the family") {
    Rig g(1.f);
    g.e.set_width(1.f);
    for (int b = 0; b < zap_cfg::kBanks; ++b) {
        const float knob = (b + 0.5f) / zap_cfg::kBanks;
        g.e.set_detune(knob * knob);
        for (int i = 0; i < 400; ++i) {
            g.strike(0, 0.f);
            const ZapSound& s = g.e.sound_for_test();
            REQUIRE(s.p[ZP_F0] >= kZapFence[ZF_KICK].f0_lo * 0.999f);
            REQUIRE(s.p[ZP_F0] <= kZapFence[ZF_KICK].f0_hi * 1.001f);
            g.strike(2, 0.f);
            const ZapSound& h = g.e.sound_for_test();
            REQUIRE(h.p[ZP_HPF] >= kZapFence[ZF_HAT].hpf_lo * 0.999f);
        }
    }
}

TEST_CASE("zap E5: BANK is eight equal zones of the knob, with hysteresis") {
    Rig g;
    auto turn = [&](float knob) { g.e.set_detune(knob * knob); return g.e.bank_for_test(); };
    for (int b = 0; b < zap_cfg::kBanks; ++b) CHECK(turn((b + 0.5f) / zap_cfg::kBanks) == b);
    CHECK(turn(1.f) == zap_cfg::kBanks - 1);
    CHECK(turn(0.f) == 0);
    // +-0.4 % of travel on a zone's edge, a restless pot: one move at most.
    const float edge = 4.f / zap_cfg::kBanks;
    turn(edge - 0.05f);
    int moves = 0, last = g.e.bank_for_test();
    for (int i = 0; i < 100; ++i) {
        const int b = turn(edge + ((i & 1) ? 0.004f : -0.004f));
        moves += b != last; last = b;
    }
    CHECK(moves <= 1);
}

TEST_CASE("zap E6: FLOW holds a kick and a blip, a snare and a hat stay hits") {
    for (int f = 0; f < 4; ++f) {
        CAPTURE(f);
        Rig g;
        g.e.set_flow(true); g.run(96);
        g.strike(kStepOf[f], 0.f);
        g.run(96000);
        const bool held = f == ZF_KICK || f == ZF_BLIP;
        CHECK((g.e.voice_env(0) > 0.5f) == held);
        if (held) {
            CHECK(g.e.sound_for_test().p[ZP_NOISE] == 0.f);     // noise never drones
            g.e.set_hold(true);                                 // CHOKE lets go
            g.run(96000);
            CHECK(g.e.active_voices() == 0);
        }
    }
}

TEST_CASE("zap E7: an accented step is louder and longer than a weak one") {
    Rig a, b;
    a.strike(0, 0.f, 0.f); b.strike(0, 0.f, 1.f);
    const double loud = rms(a.run(2400)), soft = rms(b.run(2400));
    CHECK(soft < 0.5 * loud);
    CHECK(soft > 0.02 * loud);
    CHECK(b.e.sound_for_test().p[ZP_DEC] < a.e.sound_for_test().p[ZP_DEC]);
}

TEST_CASE("zap E8: FILT closes to near silence on the left and thins the kick on the right") {
    auto level = [](float filt, int step) {
        Rig g; g.e.set_filt(filt); g.run(24000);
        g.strike(step, 0.f); return rms(g.run(9600));
    };
    CHECK(level(-1.f, 2) < 0.05 * level(0.f, 2));      // a hat is gone
    CHECK(level( 1.f, 0) < 0.10 * level(0.f, 0));      // a kick is gone
    CHECK(level(-1.f, 0) > 0.20 * level(0.f, 0));      // the kick stays on the left
}

TEST_CASE("zap E9: BLIP plays the note, the drums play TUNE") {
    Rig g;
    auto f0 = [&](int step, float pitch, float tune) {
        g.tg[LANE_PITCH] = pitch; g.tune = tune; g.push();
        g.strike(step, 0.f); return g.e.sound_for_test().p[ZP_F0];
    };
    // 1/3 of the pitch range is an octave (110 Hz .. 880 Hz over 0 .. 1).
    CHECK(f0(1, 0.6f, 0.5f) / f0(1, 0.6f - 1.f / 3.f, 0.5f) == doctest::Approx(2.0).epsilon(0.001));
    CHECK(f0(1, 0.6f, 1.0f) == doctest::Approx(f0(1, 0.6f, 0.5f)));
    CHECK(f0(0, 0.6f, 0.5f) == doctest::Approx(f0(0, 0.2f, 0.5f)));
    CHECK(f0(0, 0.6f, 1.0f) / f0(0, 0.6f, 0.5f) == doctest::Approx(2.0).epsilon(0.001));
}

TEST_CASE("zap E10: any knobs, any trigger storm: finite and bounded") {
    Rig g(1.f);
    Rng r; r.seed(0x1234abcdu + 9u * 2654435761u);
    float pk = 0.f; bool finite = true;
    for (int k = 0; k < 3000; ++k) {
        for (float& t : g.tg) t = r.next_unipolar();
        g.tune = r.next_unipolar(); g.push();
        g.e.set_attack(r.next_unipolar()); g.e.set_decay(r.next_unipolar());
        g.e.set_resonance(r.next_unipolar()); g.e.set_sub(r.next_unipolar());
        g.e.set_detune(r.next_unipolar()); g.e.set_filt(r.next_bipolar());
        g.e.set_width(r.next_unipolar()); g.e.set_flow(r.next_unipolar() < 0.3f);
        g.strike(int(r.next_unipolar() * 16.f), r.next_bipolar(), r.next_unipolar());
        for (float y : g.run(int(r.next_unipolar() * 800.f) + 1)) { pk = std::max(pk, std::fabs(y)); finite = finite && std::isfinite(y); }
    }
    MESSAGE("peak ", pk);
    CHECK(finite);
    CHECK(pk < 2.f);
}
