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

TEST_CASE("zap G5: a figure comes back on the next pass, but not forever") {
    Deck d(0.6f);
    std::vector<int> last(16, -1);
    int same = 0, taken = 0, drawn = 0; std::vector<int> first;
    for (int pass = 0; pass < 400; ++pass) {
        std::vector<int> now(16, 0);
        for (int step = 0; step < 16; ++step) {
            const bool idle = d.g.kind() == ZapGlitch::Off;
            d.g.hit(step);
            if (idle && d.g.kind() != ZapGlitch::Off) now[step] = d.g.kind() * 100 + d.g.cells_for_test();
            for (int i = 0; i < 700; ++i) d.g.process(d.tone());
        }
        taken += std::count_if(now.begin(), now.end(), [](int k) { return k != 0; });
        same += now == last; drawn += now != last;
        last = now;
    }
    MESSAGE("passes that repeat the one before: ", same, " of 400, figures ", taken);
    CHECK(taken > 400);
    CHECK(same > 200);          // kGlitchFresh 0.3: about 280
    CHECK(drawn > 60);          // and about 120 new ones
}

TEST_CASE("zap G6: every figure is a whole number of half units, and its cells fill it") {
    for (int k = ZapGlitch::Stutter; k <= ZapGlitch::Buzz; ++k) {
        CAPTURE(k);
        Deck d(1.f, 0x1234abcdu + static_cast<uint32_t>(k) * 2654435761u);
        int seen = 0;
        for (int s = 0; s < 3000; ++s) {
            d.g.hit(s % 16);
            for (int i = 0; i < 200; ++i) d.g.process(d.tone());
            if (d.g.kind() != k) { d.g.kill(); continue; }
            ++seen;
            long sum = 0;
            for (int c = 0; c < d.g.cells_for_test(); ++c) sum += d.g.cell_for_test(c).dur;
            // A cascade that is not said twice ends where its last hit ends.
            const long grid = k == ZapGlitch::Strum ? kStep / 12 : kStep / 2;
            const long off = (sum + grid / 2) % grid - grid / 2;
            REQUIRE(std::labs(off) <= 2);
            REQUIRE(sum >= grid);
            d.g.kill();
        }
        CHECK(seen > 20);
    }
}

TEST_CASE("zap G7: a figure plays real hits, from their first sample") {
    Deck d(1.f);
    std::vector<uint32_t> hits; uint32_t now = 0; int played = 0, older = 0;
    for (int s = 0; s < 1600; ++s) {
        const bool idle = d.g.kind() == ZapGlitch::Off;
        hits.push_back(now);
        d.g.hit(s % 16);
        if (idle && d.g.kind() != ZapGlitch::Off && d.g.kind() != ZapGlitch::Stop)
            for (int c = 0; c < d.g.cells_for_test(); ++c) {
                const auto& cell = d.g.cell_for_test(c);
                if (cell.live) continue;
                ++played; older += cell.from != now;
                REQUIRE(std::find(hits.end() - std::min<size_t>(8, hits.size()), hits.end(), cell.from) != hits.end());
            }
        for (int i = 0; i < kStep; ++i, ++now) d.g.process(d.tone());
    }
    CHECK(played > 1000);
    CHECK(older > 100);
}

TEST_CASE("zap G8: a figure never reads past the write head, at either end of the ring") {
    constexpr uint32_t kSmall = 16384;     // so small that old hits fall out all the time
    for (int step : { 900, 2000, 6000, 20000 }) {
        CAPTURE(step);
        Deck d(1.f);
        d.g.init_buffer(d.mem.data(), kSmall);
        d.g.set_step_samples(static_cast<float>(step));
        uint32_t w = 0; bool finite = true; int busy = 0;
        for (int s = 0; s < 4000000 / step; ++s) {
            const bool idle = d.g.kind() == ZapGlitch::Off;
            d.g.hit(s % 16);
            if (idle && d.g.kind() != ZapGlitch::Off) {
                uint32_t t = 0;            // and nothing it wants is overwritten by then
                for (int c = 0; c < d.g.cells_for_test(); ++c) {
                    const auto& cell = d.g.cell_for_test(c);
                    if (!cell.live && cell.slew == 1.f && cell.len >= static_cast<float>(cell.dur) * 0.5f)
                        REQUIRE(w - cell.from + t <= kSmall);
                    t += static_cast<uint32_t>(cell.dur);
                }
            }
            for (int i = 0; i < step; ++i, ++w) {
                // The next sample to be written is poison, on every lap.
                d.mem[(w + 1) % kSmall] = std::numeric_limits<float>::quiet_NaN();
                finite = finite && std::isfinite(d.g.process(d.tone()));
                busy += d.g.kind() != ZapGlitch::Off;
            }
        }
        CHECK(finite);
        CHECK(busy > 100000);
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
