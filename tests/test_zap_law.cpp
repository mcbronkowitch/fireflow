#include <doctest/doctest.h>
#include "zap/zap_law.h"
#include <cmath>

using namespace spky;

namespace {
int fam(int slot) { return slot / zap_cfg::kVariants; }
}

TEST_CASE("zap Z1: a flat phrase plays the beat's own family") {
    // K . . . S . . . with hats on the even steps and blips on the odd ones.
    const int want[8] = { ZF_KICK, ZF_BLIP, ZF_HAT, ZF_BLIP, ZF_SNARE, ZF_BLIP, ZF_HAT, ZF_BLIP };
    for (int s = 0; s < 32; ++s) {
        CAPTURE(s);
        CHECK(zap_slot(s, 0.f) == want[s & 7] * zap_cfg::kVariants);
    }
}

TEST_CASE("zap Z2: the one is a kick whatever the phrase says") {
    for (int i = -100; i <= 100; ++i) CHECK(fam(zap_slot(0, i * 0.01f)) == ZF_KICK);
}

TEST_CASE("zap Z3: past the threshold the phrase swaps the family, up is lighter, down is heavier") {
    const float in = zap_cfg::kOverrideAt * 0.99f, out = zap_cfg::kOverrideAt * 1.01f;
    for (int s = 1; s < 16; ++s) {
        CAPTURE(s);
        const int home = zap_home_family(s);
        CHECK(fam(zap_slot(s,  in)) == home);
        CHECK(fam(zap_slot(s, -in)) == home);
        const int up = fam(zap_slot(s, out)), down = fam(zap_slot(s, -out));
        CHECK(up != home);
        CHECK(down != home);
        CHECK((up == ZF_HAT || up == ZF_BLIP));
        CHECK((down == ZF_KICK || down == ZF_SNARE));
    }
}

TEST_CASE("zap Z4: all twelve slots are reachable") {
    bool seen[zap_cfg::kSlots] = {};
    for (int s = 0; s < 16; ++s)
        for (int i = -100; i <= 100; ++i) {
            const int k = zap_slot(s, i * 0.01f);
            REQUIRE(k >= 0);
            REQUIRE(k < zap_cfg::kSlots);
            seen[k] = true;
        }
    for (int k = 0; k < zap_cfg::kSlots; ++k) { CAPTURE(k); CHECK(seen[k]); }
}
