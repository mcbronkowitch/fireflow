#pragma once

// How long ago the CLOCK edge came, from two timer captures (gate_latch.cpp).
//
// The HRTIM counters are 16 bits wide and at their slowest clock, 60 MHz, one
// wraps every 1.09 ms: shorter than the 2 ms block. So two of them run with
// different periods and both are captured by the same edge. One gives the age
// modulo 1 ms, the other modulo 0.8 ms, and together they are unique up to
// 4 ms. The four candidates sit 0.2 ms apart on the second counter, far above
// the time between reading the two.
//
// No hardware type in here: tests/test_edge_age.cpp runs it on the desktop.
#include <cstdint>

namespace shell {

inline constexpr uint32_t kEdgeTickHz  = 60'000'000;
inline constexpr uint32_t kEdgePeriodA = 60'000;    // 1 ms
inline constexpr uint32_t kEdgePeriodB = 48'000;    // 0.8 ms
inline constexpr uint32_t kEdgeSlack   = 3'000;     // 50 us, a quarter of the gap

// Ticks between the capture and now, 0..4 ms; -1 when the two counters
// disagree (an edge arrived between the reads, or none was captured).
constexpr int32_t edge_age_ticks(uint32_t cap_a, uint32_t now_a, uint32_t cap_b, uint32_t now_b)
{
    const uint32_t da = (now_a + kEdgePeriodA - cap_a % kEdgePeriodA) % kEdgePeriodA;
    const uint32_t db = (now_b + kEdgePeriodB - cap_b % kEdgePeriodB) % kEdgePeriodB;
    for(uint32_t k = 0; k < 4; ++k)
    {
        const uint32_t age  = da + k * kEdgePeriodA;
        const uint32_t diff = (age + kEdgePeriodB - db) % kEdgePeriodB;
        if(diff <= kEdgeSlack || diff >= kEdgePeriodB - kEdgeSlack)
            return static_cast<int32_t>(age);
    }
    return -1;
}

// The age the clock law takes, in samples. An edge the block saw cannot be
// older than the block plus the take's own lateness; anything beyond a block
// and a half is a stale capture and reads as 0, which stamps the edge with
// its block as before.
constexpr uint32_t edge_age_samples(int32_t ticks, float sample_rate, uint32_t block)
{
    if(ticks < 0) return 0;
    const uint32_t s = static_cast<uint32_t>(
        static_cast<float>(ticks) * sample_rate / static_cast<float>(kEdgeTickHz) + 0.5f);
    return s <= block + block / 2u ? s : 0u;
}

} // namespace shell
