#include <doctest/doctest.h>
#include "zap/zap_evolve.h"
#include <set>
#include <utility>
#include <vector>

using namespace spky;

namespace {
// Two patterns of `len` steps with a shuffled rank order, step 0 on rank 0.
struct Rig {
    MelodyPattern two[2];
    ZapEvolve evo;
    int len;
    Rig(uint32_t k, int n = 16) : len(n) {
        Rng r;
        r.seed(0x1234abcdu + k * 2654435761u);
        for (auto& p : two) {
            p.pattern_groove.len = static_cast<uint8_t>(n);
            for (int i = 0; i < 32; ++i) {
                p.pattern_groove.rank_of_slot[i] = static_cast<uint8_t>(i);
                p.pitch[i] = 0.5f * r.next_bipolar();
            }
            for (int i = n - 1; i > 1; --i) {
                const int j = 1 + static_cast<int>(r.next_unipolar() * 0.999f * static_cast<float>(i));
                std::swap(p.pattern_groove.rank_of_slot[i], p.pattern_groove.rank_of_slot[j]);
            }
        }
        evo.init(r.next_u32());
        evo.attach(two);
    }
    uint32_t mask(int w, int hits) const {
        uint32_t m = 0;
        for (int i = 0; i < len; ++i) m |= uint32_t(two[w].pattern_groove.rank_of_slot[i] < hits) << i;
        return m;
    }
    // Everything the deck can hear of a pattern.
    std::vector<float> all(int w) const {
        std::vector<float> v;
        for (int i = 0; i < 32; ++i) {
            v.push_back(two[w].pitch[i]);
            v.push_back(two[w].pattern_groove.rank_of_slot[i]);
            v.push_back(static_cast<float>(evo.roll(w, i)));
        }
        return v;
    }
};
int bits(uint32_t m) { int n = 0; for (; m; m &= m - 1) ++n; return n; }
}

TEST_CASE("zap V1: VARY at noon, or no deck, changes nothing") {
    Rig r(0);
    const auto a = r.all(0), b = r.all(1);
    for (int i = 0; i < 64; ++i) { r.evo.wrap(i & 1, 10, 0.f); r.evo.wrap(i & 1, 10, 0.9f * zap_cfg::kEvoDead); }
    CHECK(r.all(0) == a);
    CHECK(r.all(1) == b);
    CHECK(r.evo.changes() == 0u);
    r.evo.attach(nullptr);
    r.evo.wrap(0, 10, 1.f);
    r.evo.back();
    r.evo.wrap(0, 10, 1.f);
    CHECK(r.all(0) == a);
}

TEST_CASE("zap V2: the number of hits stays with DENS, the one stays put, the ranks stay a permutation") {
    for (uint32_t k = 0; k < 20; ++k)
        for (int hits : { 1, 2, 7, 10, 15, 16 }) {
            Rig r(k);
            const float first = r.two[0].pitch[0];
            for (int i = 0; i < 200; ++i) {
                r.evo.wrap(0, hits, 1.f);
                const uint32_t m = r.mask(0, hits);
                REQUIRE(bits(m) == hits);
                REQUIRE((m & 1u) == 1u);
                std::set<int> seen;
                for (int s = 0; s < 16; ++s) seen.insert(r.two[0].pattern_groove.rank_of_slot[s]);
                REQUIRE(seen.size() == 16u);
            }
            CHECK(r.two[0].pitch[0] == first);
            CHECK(r.evo.roll(0, 0) == 1);
        }
}

TEST_CASE("zap V3: VARY right walks on, faster further right, a little at a time") {
    double different[3] = {}, step = 0.0;
    const float vary[3] = { 0.3f, 0.6f, 1.f };
    for (int v = 0; v < 3; ++v)
        for (uint32_t k = 0; k < 20; ++k) {
            Rig r(k);
            std::set<uint32_t> seen;
            uint32_t last = r.mask(0, 10);
            for (int i = 0; i < 64; ++i) {
                r.evo.wrap(0, 10, vary[v]);
                const uint32_t m = r.mask(0, 10);
                seen.insert(m);
                if (v == 1) step += bits(m ^ last);
                last = m;
            }
            different[v] += static_cast<double>(seen.size()) / 20.0;
        }
    // VARY's old law gave 1.0, 1.3 and 2.5 (docs/engine-map.md section 12).
    CAPTURE(different[0]); CAPTURE(different[1]); CAPTURE(different[2]);
    CHECK(different[0] > 4.0);
    CHECK(different[1] > 2.0 * different[0]);
    CHECK(different[2] > different[1]);
    // Two of sixteen steps is one moved hit: at 0.6 less than one per pass.
    CHECK(step / (20.0 * 64.0) < 2.0);
}

TEST_CASE("zap V4: VARY left leaves and is exactly home again after every fourth pass") {
    for (uint32_t k = 0; k < 20; ++k)
        for (int song = 0; song < 2; ++song) {          // A A A A, or A B A B
            Rig r(k);
            const auto a = r.all(0), b = r.all(1);
            for (int trip = 0; trip < 16; ++trip) {
                bool away = false;
                for (int i = 1; i <= zap_cfg::kEvoCycle; ++i) {
                    const int played = song ? (i - 1) & 1 : 0;
                    if (r.all(played) != (played ? b : a)) away = true;   // heard, not only drawn
                    r.evo.wrap(played, 10, -0.2f);
                }
                CHECK(away);
                REQUIRE(r.all(0) == a);
                REQUIRE(r.all(1) == b);
            }
        }
}

TEST_CASE("zap V5: hold keeps what plays, and it becomes home") {
    Rig r(3);
    for (int i = 0; i < 20; ++i) r.evo.wrap(i & 1, 10, 0.8f);
    r.evo.set_hold(true);
    const auto a = r.all(0), b = r.all(1);
    const uint32_t c = r.evo.changes();
    for (int i = 0; i < 64; ++i) { r.evo.set_hold(true); r.evo.wrap(i & 1, 10, i & 2 ? 1.f : -1.f); }
    CHECK(r.all(0) == a);
    CHECK(r.all(1) == b);
    CHECK(r.evo.changes() == c);
    r.evo.set_hold(false);
    for (int i = 0; i < 12; ++i) r.evo.wrap(i & 1, 10, 1.f);
    CHECK(r.all(0) != a);
    // Held before, so that is where back leads, at the end of the running pass.
    r.evo.back();
    CHECK(r.all(0) != a);
    r.evo.wrap(0, 10, 1.f);
    CHECK(r.all(0) == a);
    CHECK(r.all(1) == b);
}

TEST_CASE("zap V6: back works with VARY at noon and while held, and only once") {
    Rig r(5);
    const auto a = r.all(0);
    for (int i = 0; i < 12; ++i) r.evo.wrap(0, 10, 1.f);
    REQUIRE(r.all(0) != a);
    r.evo.back();
    r.evo.wrap(0, 10, 0.f);
    CHECK(r.all(0) == a);
    for (int i = 0; i < 12; ++i) r.evo.wrap(0, 10, 1.f);
    CHECK(r.all(0) != a);
    // A new phrase is home, whatever was held before.
    r.two[0].pitch[3] = 0.77f;
    r.evo.attach(r.two);
    const auto n = r.all(0);
    for (int i = 0; i < 12; ++i) r.evo.wrap(0, 10, 1.f);
    r.evo.back();
    r.evo.wrap(0, 10, 1.f);
    CHECK(r.all(0) == n);
}

TEST_CASE("zap V7: rolls come and go, never more than kEvoRolls, never outside 1..4") {
    long ended = 0;
    int most = 0;
    std::set<int> kinds;
    for (uint32_t k = 0; k < 20; ++k) {
        Rig r(k);
        int last = 0;
        for (int i = 0; i < 200; ++i) {
            r.evo.wrap(0, 10, 0.7f);
            int n = 0;
            for (int s = 0; s < 16; ++s) {
                const int x = r.evo.roll(0, s);
                REQUIRE(x >= 1);
                REQUIRE(x <= 4);
                kinds.insert(x);
                n += x > 1;
            }
            most = n > most ? n : most;
            ended += n < last;
            last = n;
        }
    }
    CHECK(most == zap_cfg::kEvoRolls);
    CHECK(kinds.size() == 4u);
    CHECK(ended > 20 * 10);                              // and they end again
}

TEST_CASE("zap V8: any STEPS count and any DENS is safe") {
    for (int len = 1; len <= 32; ++len)
        for (int hits = 1; hits <= len; ++hits) {
            Rig r(static_cast<uint32_t>(len), len);
            MelodyPattern before = r.two[0];
            for (int i = 0; i < 40; ++i) r.evo.wrap(0, hits, 1.f);
            REQUIRE(bits(r.mask(0, hits)) == hits);
            for (int s = len; s < 32; ++s) {
                REQUIRE(r.two[0].pitch[s] == before.pitch[s]);
                REQUIRE(r.two[0].pattern_groove.rank_of_slot[s] == before.pattern_groove.rank_of_slot[s]);
            }
        }
}

TEST_CASE("zap V9: the beat holds on longer than the rest") {
    // With ten hits of sixteen, how often each step has lost its hit after 8 passes.
    double beat = 0.0, other = 0.0;
    int nb = 0, no = 0;
    for (uint32_t k = 0; k < 400; ++k) {
        Rig r(k);
        const uint32_t m = r.mask(0, 10);
        for (int i = 0; i < 8; ++i) r.evo.wrap(0, 10, 0.5f);
        const uint32_t lost = m & ~r.mask(0, 10);
        for (int s = 1; s < 16; ++s) {
            if (!(m >> s & 1u)) continue;
            if (s & 3) { other += lost >> s & 1u; ++no; } else { beat += lost >> s & 1u; ++nb; }
        }
    }
    CAPTURE(beat / nb); CAPTURE(other / no);
    CHECK(beat / nb < 0.6 * other / no);
}
