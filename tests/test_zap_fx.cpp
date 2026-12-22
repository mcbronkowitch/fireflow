#include <doctest/doctest.h>
#include "zap/zap_glitch.h"
#include "zap/zap_squash.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

using namespace spky;

namespace {
constexpr int kStep = 6000;

// A ring full of NaN: the stage may only ever read what it wrote.
std::vector<float> poisoned() {
    return std::vector<float>(zap_cfg::kGlitchCells, std::numeric_limits<float>::quiet_NaN());
}
struct Deck {
    std::vector<float> mem = poisoned();
    ZapGlitch g;
    double phase = 0.0;
    explicit Deck(float amount, uint32_t seed = 0x1234abcdu) {
        g.init_buffer(mem.data(), mem.size()); g.init(48000.f, seed);
        g.set_amount(amount); g.set_step_samples(static_cast<float>(kStep));
    }
    float tone() { phase += 220.0 / 48000.0; phase -= std::floor(phase); return 0.5f * std::sin(6.2831853f * static_cast<float>(phase)); }
};
}

TEST_CASE("zap G1: GLTCH at 0, or without memory, is a wire") {
    Deck d(0.f);
    ZapGlitch bare; bare.init(48000.f, 1234567u); bare.set_amount(1.f); bare.set_step_samples(kStep);
    for (int i = 0; i < 16 * kStep; ++i) {
        if (i % kStep == 0) { d.g.hit(i / kStep); bare.hit(i / kStep); }
        const float x = d.tone();
        REQUIRE(d.g.process(x) == x);
        REQUIRE(bare.process(x) == x);
    }
}

TEST_CASE("zap G2: the one always gives the dry deck back") {
    Deck d(1.f);
    int taken = 0;
    for (int s = 0; s < 1600; ++s) {
        const int step = s % 16;
        d.g.hit(step);
        if (step == 0) CHECK(d.g.kind() == ZapGlitch::Off);
        else taken += d.g.kind() != ZapGlitch::Off;
        for (int i = 0; i < 600; ++i) d.g.process(d.tone());
    }
    CHECK(taken > 400);
}

TEST_CASE("zap G3: every kind has its place on the knob and no kind comes early") {
    for (int k = ZapGlitch::Stutter; k <= ZapGlitch::Buzz; ++k) {
        CAPTURE(k);
        auto seen = [&](float amount) {
            Deck d(amount, 0x1234abcdu + static_cast<uint32_t>(k) * 2654435761u);
            for (int i = 0; i < 9000; ++i) d.g.process(d.tone());
            for (int s = 0; s < 4000; ++s) {
                d.g.hit(0); d.g.hit(1);
                if (d.g.kind() == k) return true;
            }
            return false;
        };
        CHECK(seen(std::min(1.f, zap_cfg::kGlitchAt[k] + 0.02f)));
        if (zap_cfg::kGlitchAt[k] > 0.f) CHECK_FALSE(seen(zap_cfg::kGlitchAt[k]));
    }
}

TEST_CASE("zap G4: GLTCH is finite, bounded, click-free, at any step length") {
    for (float step : { 700.f, 6000.f, 24000.f, 96000.f }) {
        CAPTURE(step);
        Deck d(1.f);
        d.g.set_step_samples(step);
        float pk = 0.f, jump = 0.f, last = 0.f; bool finite = true; int busy = 0;
        long next = 0; int s = 0;
        for (long i = 0; i < 48000L * 60; ++i) {
            if (i == next) { d.g.hit(s++ % 16); next += static_cast<long>(step); }
            const float y = d.g.process(d.tone());
            busy += d.g.kind() != ZapGlitch::Off;
            finite = finite && std::isfinite(y);
            pk = std::max(pk, std::fabs(y)); jump = std::max(jump, std::fabs(y - last)); last = y;
        }
        MESSAGE("step ", step, ": peak ", pk, ", largest sample step ", jump);
        CHECK(finite);
        CHECK(busy > 48000);
        CHECK(pk < 2.f);
        // The tone's own largest step is 0.0144, twice that an octave up.
        CHECK(jump < 0.06f);
    }
}

TEST_CASE("zap S1: SQSH at 0 is a wire") {
    ZapSquash s; s.init(48000.f);
    for (int i = 0; i < 4800; ++i) { const float x = std::sin(0.05f * i); REQUIRE(s.process(x) == x); }
}

TEST_CASE("zap S2: SQSH brings a quiet hit up to a loud one") {
    // Two decaying hits 20 dB apart; the squash must close most of the gap.
    auto level = [](float amount, float amp) {
        ZapSquash s; s.init(48000.f); s.set_amount(amount);
        double e = 0;
        for (int i = 0; i < 9600; ++i) {
            const float x = amp * std::exp(-i / 2400.f) * std::sin(0.03f * i);
            const float y = s.process(x); e += double(y) * y;
        }
        return 10.0 * std::log10(e);
    };
    const double dry = level(0.f, 1.f) - level(0.f, 0.1f);
    const double wet = level(1.f, 1.f) - level(1.f, 0.1f);
    MESSAGE("gap dry ", dry, " dB, squashed ", wet, " dB");
    CHECK(dry == doctest::Approx(20.0).epsilon(0.01));
    CHECK(wet < 0.5 * dry);
}

TEST_CASE("zap S3: SQSH never exceeds the clip, and silence stays silence") {
    ZapSquash s; s.init(48000.f); s.set_amount(1.f);
    float pk = 0.f;
    for (int i = 0; i < 48000; ++i) pk = std::max(pk, std::fabs(s.process(3.f * std::sin(0.3f * i))));
    CHECK(pk <= zap_cfg::kSquashGain);
    for (int i = 0; i < 48000; ++i) s.process(0.f);
    CHECK(s.process(0.f) == 0.f);
}
