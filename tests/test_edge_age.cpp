// The CLOCK edge's own time, from the board's two timer captures
// (shell/edge_age.h) through the clock law to the transport.
#include <doctest/doctest.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include "../shell/edge_age.h"
#include "center/transport.h"
#include "control/clock_law.hpp"
#include "instrument.h"

using namespace shell;

namespace {

constexpr float    kSr    = 48000.f;
constexpr uint32_t kBlock = 96;

// What the two counters show at time t (ticks since they started together).
int32_t age_at(uint64_t edge, uint64_t now, uint32_t skew = 0) {
    return edge_age_ticks(uint32_t(edge % kEdgePeriodA), uint32_t(now % kEdgePeriodA),
                          uint32_t(edge % kEdgePeriodB), uint32_t((now + skew) % kEdgePeriodB));
}

struct Err { double mean, lo, hi; };

// The board's block loop: a steady source, each edge taken by the block that
// ends after it, with its age (as the board hands it over) or without. The
// error is the transport's beat against the source's own, in ms, at every
// block end once the tempo window has filled.
Err drive(double bpm, bool with_age, float pace) {
    control::ClockLaw law;
    law.init(kSr);
    spky::Transport tr;
    tr.init(kSr / kBlock);
    tr.set_bpm(100.f * pace);
    const double P = 60.0 * kSr / bpm;
    double next = 1000.3, off = 0.0, sum = 0.0;
    Err e{0.0, 1e9, -1e9};
    int n = 0, edges = 0;
    for (uint64_t t = kBlock; edges < 200; t += kBlock) {
        const bool edge = next <= double(t);
        uint32_t age = 0;
        if (edge) {
            if (with_age)
                age = edge_age_samples(int32_t((double(t) - next) / kSr * kEdgeTickHz), kSr, kBlock);
            next += P;
            ++edges;
        }
        const control::ClockOut o = law.step(kBlock, edge, false, 0.5f, tr.beat_phase(), age);
        if (o.pulse) tr.clock_pulse(pace, double(o.pulse_age) / kBlock);
        if (o.measured_bpm > 0.f) tr.set_bpm(o.measured_bpm * pace);
        if (edges > 20) {
            const double src = (double(t) - 1000.3) / P;              // real beats
            const double err = tr.beats() / pace - src;
            if (n == 0) off = std::round(err * pace) / pace;          // whole paced beats
            const double ms = (err - off) * 60000.0 / bpm;
            sum += ms; ++n;
            e.lo = std::min(e.lo, ms);
            e.hi = std::max(e.hi, ms);
        }
        tr.tick();
    }
    e.mean = sum / n;
    return e;
}

} // namespace

TEST_CASE("edge age: two short counters give one age up to 4 ms") {
    const uint64_t starts[] = {0, 59'999, 47'999, 239'990, 1'234'567};
    for (uint64_t edge : starts)
        for (uint32_t age = 0; age < 239'900; age += 337) {
            CAPTURE(edge);
            CAPTURE(age);
            REQUIRE(age_at(edge, edge + age) == int32_t(age));
            // The second counter is read a little later (up to 40 us here).
            REQUIRE(age_at(edge, edge + age, 2'400) == int32_t(age));
        }
    // Counters that fit no single age, as when an edge lands between the reads.
    CHECK(edge_age_ticks(0, 0, 0, kEdgePeriodB / 8) == -1);
}

TEST_CASE("edge age: samples, and what is not believed") {
    CHECK(edge_age_samples(0, kSr, kBlock) == 0u);
    CHECK(edge_age_samples(60'000, kSr, kBlock) == 48u);           // 1 ms
    CHECK(edge_age_samples(120'000, kSr, kBlock) == 96u);          // the whole block
    CHECK(edge_age_samples(-1, kSr, kBlock) == 0u);                // unknown
    CHECK(edge_age_samples(238'000, kSr, kBlock) == 0u);           // a stale capture
}

TEST_CASE("edge age: the beat sits on the edge, not on the block after it") {
    for (double bpm : {113.138, 130.0, 174.0})
        for (float pace : {1.f, 0.0625f}) {
            CAPTURE(bpm);
            CAPTURE(pace);
            const Err with = drive(bpm, true, pace), without = drive(bpm, false, pace);
            std::printf("[edge age] %.3f BPM pace %.4f: beat error %+.3f ms (%+.3f..%+.3f), "
                        "by block %+.3f ms (%+.3f..%+.3f)\n", bpm, pace, with.mean, with.lo,
                        with.hi, without.mean, without.lo, without.hi);
            // Whole samples are 0.021 ms; the block is 2 ms.
            CHECK(with.lo > -0.06);
            CHECK(with.hi < 0.06);
            CHECK(without.mean < -0.5);       // the control: stamped by block it is late
        }
}

// The board writes a block's samples while the block before it plays, so sample
// i of the block called at t leaves at t + 96 + i. The control tick at the top
// of that block already moves the beat on by one block, which is exactly that
// buffer: a note leaves when the source's edge comes, and nothing is left to
// compensate but the codec. This pins the pair; if either side moves (block
// size, tick order), the notes shift by up to 2 ms and this goes red.
TEST_CASE("edge age: a STEP note leaves the audio buffer on the edge") {
    for (double bpm : {113.138, 120.0}) {
        CAPTURE(bpm);
        spky::Instrument inst;
        inst.init(kSr);
        inst.set_engine(spky::PART_A, spky::ENGINE_SYNTH);
        inst.set_sync(true);
        inst.set_step(spky::PART_A, true, 8);
        inst.set_rate(spky::PART_A, 0.5f);
        inst.set_density(spky::PART_A, 1.f);
        control::ClockLaw law;
        law.init(kSr);
        const double P = 60.0 * kSr / bpm;
        double next = 1000.3, worst = 0.0;
        int edges = 0, notes = 0;
        bool was = false;
        for (uint64_t t = kBlock; edges < 60; t += kBlock) {
            const bool edge = next <= double(t);
            uint32_t age = 0;
            if (edge) { age = uint32_t(double(t) - next + 0.5); next += P; ++edges; }
            const auto o = law.step(kBlock, edge, edge && edges == 3, 0.5f, inst.beat_phase(), age);
            if (o.pulse) o.counted ? inst.clock_pulse_counted(o.pulse_age) : inst.clock_pulse(o.pulse_age);
            if (o.restart) inst.restart(o.restart_age);
            if (o.measured_bpm > 0.f) inst.set_tempo_bpm(o.measured_bpm);
            for (uint32_t i = 0; i < kBlock; ++i) {
                float l, r;
                inst.process(nullptr, nullptr, &l, &r, 1);
                const bool fired = inst.lane_fired(spky::PART_A, spky::LANE_PITCH);
                if (fired && !was && edges > 20) {
                    const double x = (double(t + kBlock + i) - 1000.3) / P;   // source beats
                    worst = std::max(worst, std::fabs(x - std::round(x)) * P / kSr * 1e3);
                    ++notes;
                }
                was = fired;
            }
        }
        std::printf("[edge age] %.3f BPM: %d notes, worst %.3f ms off the edge at the output\n",
                    bpm, notes, worst);
        CHECK(notes > 30);
        CHECK(worst < 0.1);
    }
}
