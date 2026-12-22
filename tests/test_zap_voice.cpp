#include <doctest/doctest.h>
#include "zap/zap_voice.h"
#include "zapkit/zap_distance.h"
#include "zapkit/zap_gen.h"
#include <algorithm>
#include <cmath>
#include <vector>

using namespace spky;

namespace {
constexpr float kSr = 48000.f;

std::vector<float> hit(const ZapSound& s, int n, bool sustain = false) {
    ZapVoice v; v.init(kSr, 0x4E4F4953u);
    v.strike(s, 1.f, sustain);
    std::vector<float> x(static_cast<size_t>(n));
    for (float& y : x) y = v.process();
    return x;
}

double energy(const std::vector<float>& x) {
    double e = 0; for (float y : x) e += double(y) * y; return e;
}

// Share of the energy under hz: four cascaded one-poles (24 dB/oct).
double share_below(const std::vector<float>& x, float hz) {
    const double k = 1.0 - std::exp(-6.283185307 * hz / kSr);
    double z[4] = {}, e = 0;
    for (float y : x) {
        double in = y;
        for (double& s : z) { s += k * (in - s); in = s; }
        e += in * in;
    }
    return e / energy(x);
}
}

TEST_CASE("zap V1: every stored sound is heard and ends by itself") {
    for (int b = 0; b < zap_cfg::kBanks; ++b)
        for (int s = 0; s < zap_cfg::kSlots; ++s) {
            CAPTURE(b); CAPTURE(s);
            ZapVoice v; v.init(kSr, 1234567u);
            v.strike(kZapBanks[b][s], 1.f, false);
            float pk = 0.f; int n = 0;
            while (v.active() && n < 48000 * 3) { pk = std::max(pk, std::fabs(v.process())); ++n; }
            CHECK(pk > 0.05f);
            CHECK_FALSE(v.active());
        }
}

TEST_CASE("zap V2: the families stay what they are, in every bank") {
    // Most of a kick lies under 1 kHz, nothing of a hat does.
    for (int b = 0; b < zap_cfg::kBanks; ++b)
        for (int k = 0; k < zap_cfg::kVariants; ++k) {
            CAPTURE(b); CAPTURE(k);
            const double kick = share_below(hit(kZapBanks[b][ZF_KICK * 3 + k], 24000), 1000.f);
            const double hat  = share_below(hit(kZapBanks[b][ZF_HAT  * 3 + k], 24000), 1000.f);
            MESSAGE("bank ", b, " kick ", kick, " hat ", hat);
            CHECK(kick > 0.5);
            CHECK(hat < 0.01);
        }
}

TEST_CASE("zap V3: a strike into a ringing kick does not click") {
    ZapVoice v; v.init(kSr, 1234567u);
    v.strike(kZapBanks[0][0], 1.f, true);           // held, so it is loud at the cut
    float last = 0.f, own = 0.f;
    for (int i = 0; i < 4800; ++i) {
        const float y = v.process();
        if (i > 2400) own = std::max(own, std::fabs(y - last));
        last = y;
    }
    // Cut at a crest, the worst place.
    for (int i = 0; i < 9600 && std::fabs(last) < 0.8f; ++i) last = v.process();
    REQUIRE(std::fabs(last) >= 0.8f);
    ZapSound silent = kZapBanks[0][0];
    silent.p[ZP_LEVEL] = 0.f;                       // only the seam is left to hear
    v.strike(silent, 1.f, false);
    float worst = 0.f;
    for (int i = 0; i < 480; ++i) { const float y = v.process(); worst = std::max(worst, std::fabs(y - last)); last = y; }
    MESSAGE("largest step at the seam ", worst, ", in the held kick ", own);
    CHECK(worst < 0.05f);
}

TEST_CASE("zap V4: a sustained hit waits for release") {
    ZapVoice v; v.init(kSr, 1234567u);
    v.strike(kZapBanks[0][0], 1.f, true);
    for (int i = 0; i < 96000; ++i) v.process();
    CHECK(v.env() == doctest::Approx(1.f));
    v.release();
    for (int i = 0; i < 96000; ++i) v.process();
    CHECK_FALSE(v.active());
}

TEST_CASE("zap V5: random sounds at the fence stay finite and bounded") {
    Rng r; r.seed(0x1234abcdu + 5u * 2654435761u);
    ZapVoice v; v.init(kSr, 1234567u);
    float pk = 0.f; bool finite = true;
    for (int k = 0; k < 2000; ++k) {
        ZapSound s = kZapBanks[k % zap_cfg::kBanks][k % zap_cfg::kSlots];
        const int fam = (k % zap_cfg::kSlots) / zap_cfg::kVariants;
        for (int i = 0; i < ZP_COUNT; ++i) s.p[i] = zap_move(i, s.p[i], 4.f * r.next_bipolar());
        zap_fence(fam, s);
        v.strike(s, 1.f, (k & 3) == 0);
        for (int i = 0; i < 600; ++i) { const float y = v.process(); pk = std::max(pk, std::fabs(y)); finite = finite && std::isfinite(y); }
    }
    MESSAGE("peak ", pk);
    CHECK(finite);
    CHECK(pk < 4.f);
}

TEST_CASE("zap V6: no two banks sound alike") {
    // The first banks were random steps around bank 1 and Bastian heard one kit
    // eight times: their closest pair was 4.9 dB apart, the mean 6.6 dB.
    static zapgen::HitPicture pic[zap_cfg::kBanks][zap_cfg::kSlots];
    for (int b = 0; b < zap_cfg::kBanks; ++b)
        for (int s = 0; s < zap_cfg::kSlots; ++s)
            pic[b][s] = zapgen::hit_picture(hit(kZapBanks[b][s], zapgen::kDistLen));
    double closest = 1e9;
    for (int a = 0; a < zap_cfg::kBanks; ++a)
        for (int b = a + 1; b < zap_cfg::kBanks; ++b) {
            CAPTURE(a); CAPTURE(b);
            double d = 0;
            for (int s = 0; s < zap_cfg::kSlots; ++s) d += zapgen::hit_distance(pic[a][s], pic[b][s]) / zap_cfg::kSlots;
            closest = std::min(closest, d);
            CHECK(d > 7.0);
        }
    MESSAGE("closest pair ", closest, " dB");
}

TEST_CASE("zap V7: the table is the kits as written, inside the fence") {
    // A kit changed in zap_gen.h without a fresh `zapkit emit` fails here. LEVEL
    // is the tool's own: it trims every slot to bank 1's loudness.
    for (int b = 0; b < zap_cfg::kBanks; ++b)
        for (int s = 0; s < zap_cfg::kSlots; ++s) {
            CAPTURE(b); CAPTURE(s);
            const ZapSound& z = kZapBanks[b][s];
            ZapSound f = z; zap_fence(s / zap_cfg::kVariants, f);
            CHECK(z.burst == zapgen::kKits[b][s].burst);
            for (int i = 0; i < ZP_COUNT; ++i) {
                CAPTURE(i);
                if (i != ZP_LEVEL) CHECK(z.p[i] == zapgen::kKits[b][s].p[i]);
                CHECK(f.p[i] == z.p[i]);
            }
        }
}
