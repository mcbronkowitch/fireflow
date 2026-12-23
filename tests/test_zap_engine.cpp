#include <doctest/doctest.h>
#include "zap/zap_engine.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <functional>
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

namespace {
// Strikes the deck with a roll of `n` and returns the samples at which the
// voice is struck again. RAND redraws every strike, so the sound tells.
std::vector<int> strikes(Rig& g, int n, float step_len, int run, const std::function<void(int)>& at = nullptr) {
    g.e.set_step(2, 0.f, n);
    g.e.set_step_clock(step_len);
    g.e.set_accent(0.f);
    g.e.trigger(0.5f);
    std::vector<int> out;
    ZapSound last = g.e.sound_for_test();
    float l, r;
    for (int i = 0; i < run; ++i) {
        if (at) at(i);
        g.e.process(l, r);
        if (!same_sound(g.e.sound_for_test(), last, true)) { out.push_back(i); last = g.e.sound_for_test(); }
    }
    return out;
}
}

TEST_CASE("zap E14: Ping reaches the two channels, left plus right stays the mono figure") {
    std::vector<float> ring(zap_cfg::kGlitchCells, 0.f);
    // The same hits with and without the stage's ring; the drums sit in the middle.
    Rig g;
    g.e.init_buffers(ring.data(), ring.size()); g.e.set_glitch(1.f); g.e.set_step_clock(6000.f);
    g.run(9600);
    double lr = 0, diff = 0; float w = 0.f;
    for (int s = 0; s < 640; ++s) {
        g.strike(s % 16, 0.f);
        const float centre = g.e.sound_for_test().p[ZP_PAN];
        for (int i = 0; i < 6000; ++i) {
            float l, r; g.e.process(l, r);
            if (centre != 0.f) continue;
            w = g.e.glitch_pan_for_test();
            const float y = 0.5f * (l + r);
            REQUIRE(std::fabs(l - y * (1.f - w)) < 1e-5f);
            REQUIRE(std::fabs(r - y * (1.f + w)) < 1e-5f);
            lr += double(y) * y; diff += double(l - r) * (l - r);
        }
    }
    REQUIRE(lr > 0.1);
    CHECK(diff > 0.05 * lr);
}

TEST_CASE("zap E11: a roll strikes n times in even distances, the first on the step") {
    for (int n = 1; n <= 4; ++n) {
        CAPTURE(n);
        Rig g(1.f);
        const auto s = strikes(g, n, 6000.f, 12000);
        REQUIRE(static_cast<int>(s.size()) == n - 1);
        for (int i = 0; i < n - 1; ++i) CHECK(std::abs(s[size_t(i)] - (i + 1) * 6000 / n) <= 4);
        CHECK(g.e.glitch_hits_for_test() == 1u);        // one hit, however often it strikes
    }
}

TEST_CASE("zap E12: a roll never gets closer than kRollMinS, and ends with its step") {
    Rig a(1.f);
    const float shortest = zap_cfg::kRollMinS * 48000.f;
    CHECK(strikes(a, 4, 2.5f * shortest, 6000).size() == 1u);      // two fit
    Rig b(1.f);
    CHECK(strikes(b, 4, 0.9f * shortest, 6000).empty());
    // The next step, CHOKE and an engine change each end a running roll.
    const std::function<void(Rig&)> ends[3] = {
        [](Rig& g) { g.e.set_step(3, 0.f); g.e.trigger(0.5f); },
        [](Rig& g) { g.e.set_hold(true); },
        [](Rig& g) { g.e.silence(); } };
    for (const auto& end : ends) {
        Rig g(1.f);
        const auto s = strikes(g, 4, 24000.f, 48000, [&](int i) { if (i == 7000) end(g); });
        size_t late = 0;
        for (int t : s) late += t > 7001;
        CHECK(late == 0u);
        CHECK(s.size() >= 1u);
    }
}

TEST_CASE("zap E13: the strikes of a roll fall away in level") {
    Rig g;
    g.run(9600);                                         // the level smoother has arrived
    g.e.set_step(4, 0.f, 4);
    g.e.set_step_clock(24000.f);
    g.e.set_accent(0.f);
    g.e.trigger(0.5f);
    double level[4];
    for (double& x : level) x = rms(g.run(6000));
    CAPTURE(level[0]); CAPTURE(level[1]); CAPTURE(level[3]);
    CHECK(level[1] < level[0]);
    CHECK(level[3] < level[1]);
    CHECK(level[3] > 0.05 * level[0]);
}
