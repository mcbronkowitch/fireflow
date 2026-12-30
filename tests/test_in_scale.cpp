// What a note deck SOUNDS is in the scale (2026-12-30).
//
// Bastian heard chord progressions out of tune with VARY up. The quantizer was
// right all along: the wrong notes were made after it, between the pitch and
// the voices. So these cases read the pitch the voices really have, not
// target_value(), which reported the right note throughout.
//
// The probe behind them measured, before the fixes: 7.7 % of struck chord
// notes off the scale in STEP, 11-12 % of chord voice time in FLOW with SMOOTH
// up, and 35 % of a PULL follower's strikes off the semitone grid.
#include <doctest/doctest.h>
#include <algorithm>
#include <cmath>
#include <memory>
#include "instrument.h"
using namespace spky;

namespace {

constexpr int kE = 7;                      // the ROOT knob's left stop, above A

std::unique_ptr<Instrument> make_deck(bool step, float smooth, EngineId eng = ENGINE_SYNTH) {
    auto in = std::make_unique<Instrument>();
    for (int d = 0; d < PART_COUNT; ++d) in->set_root(d, kE);   // before init: the offset latches
    in->init(48000.f);
    in->set_scale(SCALE_DORIAN);
    in->set_drift(0.f);
    for (int d = 0; d < PART_COUNT; ++d) {
        in->set_engine(d, eng);
        in->set_step(d, step, 8);
        in->set_rate(d, 0.75f);
        in->set_density(d, 1.f);
        in->set_smooth(d, smooth);
        in->set_range(d, 0.5f);
        in->set_color(d, 0.5f);            // three notes
        in->set_variation(d, 1.f);
    }
    return in;
}

void tick(Instrument& in) {
    float l, r;
    in.process(nullptr, nullptr, &l, &r, 1);
}

void run(Instrument& in, float s) {
    for (int i = 0; i < static_cast<int>(48000.f * s); ++i) tick(in);
}

template <typename Engine>
float semis_of(const Engine& e, int v) {
    return 12.f * std::log2(e.voice_hz_for_test(v) / 110.f);
}

// `foreign`: in the scale, but not a third, fifth, seventh or ninth of the note
// the chord was struck on.
struct Tally { int notes = 0, off_grid = 0, off_scale = 0, foreign = 0; };

bool chord_tone(int n, int ref, int root) {
    for (int k = 0; k <= 4; ++k)
        if ((ChordBuilder::stack_tone(ref, k, SCALE_MASKS[SCALE_DORIAN], root) - n) % 12 == 0)
            return true;
    return false;
}

void count(Tally& t, float semis, int root) {
    const int n = static_cast<int>(std::lround(semis));
    ++t.notes;
    if (std::fabs(semis - static_cast<float>(n)) > 0.02f) ++t.off_grid;
    else if (!ChordBuilder::allowed(n, SCALE_MASKS[SCALE_DORIAN], root)) ++t.off_scale;
}

// The chord a FLOW deck holds: every sustaining voice against its root voice.
void count_held(Tally& t, const SynthEngine& e, int root) {
    int ref = 0;
    bool have_ref = false;
    for (int v = 0; v < SynthEngine::kVoices; ++v)
        if (e.voice_sustains_for_test(v) && e.voice_slot_for_test(v) == 0) {
            ref = static_cast<int>(std::lround(semis_of(e, v)));
            have_ref = true;
        }
    for (int v = 0; v < SynthEngine::kVoices; ++v) {
        if (!e.voice_sustains_for_test(v)) continue;
        const float n = semis_of(e, v);
        count(t, n, root);
        if (have_ref && !chord_tone(static_cast<int>(std::lround(n)), ref, root)) ++t.foreign;
    }
}

// Every note struck on deck A over `s` seconds, read at its strike. A STEP
// voice keeps that pitch until it ends. `before` runs ahead of every sample.
template <typename Engine, typename Before>
Tally struck_on(const Engine& e, Instrument& in, float s, int root, Before before) {
    uint32_t seen[SynthEngine::kVoices];
    for (int v = 0; v < SynthEngine::kVoices; ++v) seen[v] = e.voice_order_for_test(v);
    Tally t;
    int ref = 0;
    bool have_ref = false;
    for (int i = 0; i < static_cast<int>(48000.f * s); ++i) {
        before(i);
        tick(in);
        // The melody note lands on the fire's own sample, ahead of its chord.
        if (in.part(PART_A).lane_fired(LANE_PITCH)) {
            int first = -1;
            for (int v = 0; v < SynthEngine::kVoices; ++v)
                if (e.voice_order_for_test(v) != seen[v]
                    && (first < 0 || e.voice_order_for_test(v) < e.voice_order_for_test(first)))
                    first = v;
            REQUIRE(first >= 0);
            ref = static_cast<int>(std::lround(semis_of(e, first)));
            have_ref = true;
        }
        for (int v = 0; v < SynthEngine::kVoices; ++v)
            if (e.voice_order_for_test(v) != seen[v]) {
                seen[v] = e.voice_order_for_test(v);
                const float n = semis_of(e, v);
                count(t, n, root);
                if (have_ref && !chord_tone(static_cast<int>(std::lround(n)), ref, root)) ++t.foreign;
            }
    }
    return t;
}

template <typename Before>
Tally struck(Instrument& in, float s, int root, Before before) {
    return struck_on(in.part(PART_A).synth(), in, s, root, before);
}

} // namespace

TEST_CASE("in scale: STEP strikes a low chord in the scale") {
    // TUNE left with ROOT at E puts the melody around the old floor at 110 Hz.
    // This is the Part-level half of the chord-floor case in test_chord.cpp: a
    // caller that forgets the floor argument shows here and not there.
    for (EngineId eng : { ENGINE_SYNTH, ENGINE_WAVE }) {
        CAPTURE(eng);
        auto in = make_deck(true, 0.f, eng);
        in->set_tune(PART_A, 0.25f);
        run(*in, 1.f);
        const Tally t = eng == ENGINE_WAVE
            ? struck_on(in->part(PART_A).wave(), *in, 12.f, kE, [](int) {})
            : struck(*in, 12.f, kE, [](int) {});
        REQUIRE(t.notes > 100);
        CHECK(t.off_grid == 0);
        CHECK(t.off_scale == 0);
        CHECK(t.foreign == 0);
    }
}

TEST_CASE("in scale: a FLOW chord stays in the scale while SMOOTH moves its root") {
    // At a FLOW fire the lane has only begun to move, so the chord is built on
    // the previous note. Its intervals used to ride along to the new one.
    for (float smooth : { 0.1f, 0.5f }) {
        CAPTURE(smooth);
        auto in = make_deck(false, smooth);
        run(*in, 1.f);
        const SynthEngine& e = in->part(PART_A).synth();
        Tally t;
        for (int i = 0; i < 48000 * 12; ++i) {
            tick(*in);
            if (i % 480 == 0) count_held(t, e, kE);
        }
        REQUIRE(t.notes > 2000);
        CHECK(t.off_grid == 0);
        CHECK(t.off_scale == 0);
        CHECK(t.foreign == 0);
    }
}

TEST_CASE("in scale: a FLOW chord glides through a ROOT turn and lands in the new scale") {
    // A held chord follows ROOT over 40 ms. Every voice glides, the upper ones
    // included, although each of them heads for a tone of its own.
    auto in = make_deck(false, 0.f);
    in->set_rate(PART_A, 0.2f);
    run(*in, 2.f);
    const SynthEngine& e = in->part(PART_A).synth();
    int root = kE, moved = 0, under_way = 0;
    Tally landed;
    for (int turn = 0; turn < 60; ++turn) {
        float was[SynthEngine::kVoices], from[SynthEngine::kVoices];
        uint32_t order[SynthEngine::kVoices];
        for (int v = 0; v < SynthEngine::kVoices; ++v) {
            was[v] = from[v] = semis_of(e, v);
            order[v] = e.voice_order_for_test(v);
        }
        in->set_root(PART_A, root = (root + 5) % 12);
        bool struck_again = false;
        int published_off = 0;
        float worst = 0.f;
        for (int i = 0; i < 48 * 60; ++i) {                  // 60 ms
            tick(*in);
            struck_again |= in->part(PART_A).lane_fired(LANE_PITCH);
            if (i % 96 != 0 || struck_again) continue;
            // What a PULL follower gets is the chord A is heading for, not the
            // classes it passes on the way.
            for (int pc = 0; pc < 12; ++pc)
                if (i > 0 && (in->part(PART_A).chord_pc_mask() >> pc) & 1)
                    published_off += !ChordBuilder::allowed(pc, SCALE_MASKS[SCALE_DORIAN], root);
            for (int v = 0; v < SynthEngine::kVoices; ++v) {
                if (!e.voice_sustains_for_test(v) || e.voice_order_for_test(v) != order[v]) continue;
                const float n = semis_of(e, v);
                worst = std::max(worst, std::fabs(n - was[v]));
                if (i == 960) under_way += std::fabs(n - std::round(n)) > 0.02f;   // 20 ms in
                was[v] = n;
            }
        }
        if (!struck_again) {
            for (int v = 0; v < SynthEngine::kVoices; ++v)
                if (e.voice_sustains_for_test(v)) moved += std::fabs(was[v] - from[v]) > 0.9f;
            CAPTURE(turn);
            CHECK(published_off == 0);
            CHECK(worst < 0.6f);           // 20 steps of 2 ms: no voice covers its way in one
            count_held(landed, e, root);
        }
        run(*in, 0.15f);
    }
    REQUIRE(moved > 20);
    CHECK(under_way > 20);
    REQUIRE(landed.notes > 60);
    CHECK(landed.off_grid == 0);
    CHECK(landed.off_scale == 0);
    CHECK(landed.foreign == 0);
}

TEST_CASE("in scale: a chord under PULL glides, and lands in the scale") {
    // The long PULL glide was accepted by ear on 2026-11-10 (docs/by-ear-
    // decisions.md, PULL) for bending without a jerk. It has to bend a chord as
    // smoothly as a single note, and still leave every voice on its own tone.
    auto in = make_deck(false, 0.f);
    in->set_step(PART_A, true, 8);         // A leads with chords, B follows in FLOW
    in->set_rate(PART_A, 0.35f);
    in->set_rate(PART_B, 0.08f);
    for (int d = 0; d < PART_COUNT; ++d) { in->set_range(d, 0.9f); in->set_depth(d, 0.f); }
    in->set_pull(-1.f);
    run(*in, 1.f);
    const SynthEngine& e = in->part(PART_B).synth();
    float was[SynthEngine::kVoices] = {};
    uint32_t order[SynthEngine::kVoices] = {};
    float worst = 0.f, way = 0.f;
    int still = 0, since_fire = 0;
    Tally landed;
    for (int i = 0; i < 48000 * 60; ++i) {
        tick(*in);
        since_fire = in->part(PART_B).lane_fired(LANE_PITCH) ? 0 : since_fire + 1;
        if (i % 96 != 0) continue;
        bool moving = false;
        for (int v = 0; v < SynthEngine::kVoices; ++v) {
            const float n = semis_of(e, v);
            if (e.voice_sustains_for_test(v) && e.voice_order_for_test(v) == order[v]) {
                const float d = std::fabs(n - was[v]);
                // A note of B's own arrives over 40 ms; only the bend under
                // the leader's chord is the long glide.
                if (since_fire > 48 * 50) {
                    worst = std::max(worst, d);
                    if (e.voice_slot_for_test(v) > 0) way += d;
                }
                moving |= d > 1e-5f;
            } else if (e.voice_order_for_test(v) != order[v]) {
                moving = true;
            }
            was[v] = n;
            order[v] = e.voice_order_for_test(v);
        }
        still = moving ? 0 : still + 1;
        if (still == 25) count_held(landed, e, kE);          // at rest for 50 ms
    }
    REQUIRE(way > 20.f);                   // the upper voices were bent, a lot
    CHECK(worst < 0.3f);                   // semitones in 2 ms
    REQUIRE(landed.notes > 30);
    CHECK(landed.off_grid == 0);
    CHECK(landed.off_scale == 0);
    CHECK(landed.foreign == 0);
}

TEST_CASE("in scale: a STEP note under PULL is struck on its own pitch") {
    // Binding or freeing a note arms the quantizer's 40 ms change slew on the
    // very tick that strikes it: the voice latched the previous note plus 5 %
    // of the way.
    auto in = make_deck(true, 0.f);
    in->set_rate(PART_B, 0.62f);           // the leader changes chord off A's grid
    in->set_pull(0.5f);                    // B leads, half of A's notes bind
    run(*in, 1.f);
    const Tally t = struck(*in, 12.f, kE, [](int) {});
    REQUIRE(t.notes > 100);
    CHECK(t.off_grid == 0);
    CHECK(t.off_scale == 0);
    CHECK(t.foreign == 0);
}

TEST_CASE("in scale: a STEP note struck while ROOT turns is on the grid") {
    auto in = make_deck(true, 0.f);
    run(*in, 1.f);
    int root = kE;
    // A new root every 30 ms, so every strike falls into a running slew.
    const Tally t = struck(*in, 12.f, kE, [&](int i) {
        if (i % 1440 == 0) in->set_root(PART_A, root = (root + 5) % 12);
    });
    REQUIRE(t.notes > 100);
    CHECK(t.off_grid == 0);                // which scale is right changes under way
}

TEST_CASE("in scale: a manual STEP strike right after a ROOT turn is on the grid") {
    auto in = make_deck(true, 0.f);
    in->set_density(PART_A, 0.f);
    run(*in, 1.f);
    int root = kE;
    const Tally t = struck(*in, 6.f, kE, [&](int i) {
        if (i % 4800 == 0) in->set_root(PART_A, root = (root + 5) % 12);
        if (i % 4800 == 480) in->trigger_manual(PART_A);     // 10 ms into the slew
    });
    REQUIRE(t.notes > 100);
    CHECK(t.off_grid == 0);
}

TEST_CASE("in scale: a FLOW chord struck inside a ROOT turn runs beside its root") {
    // The turn arms a 40 ms glide, and a note struck meanwhile joins it. Its
    // chord is the one of the note it lands on, struck as far off as the root
    // is, so that all voices arrive together. By the sequencer and by hand.
    for (bool by_hand : { false, true }) {
        CAPTURE(by_hand);
        auto in = make_deck(false, 0.f);
        if (by_hand) in->set_rate(PART_A, 0.2f);
        run(*in, 2.f);
        const SynthEngine& e = in->part(PART_A).synth();
        int root = kE, chords = 0, voices = 0;
        float apart = 0.f;
        for (int turn = 0; turn < 200; ++turn) {
            in->set_root(PART_A, root = (root + 5) % 12);
            uint32_t order[SynthEngine::kVoices];
            float path[SynthEngine::kVoices][30];
            int from[SynthEngine::kVoices], fires = 0, fired_at = 0;
            for (int v = 0; v < SynthEngine::kVoices; ++v) {
                order[v] = e.voice_order_for_test(v);
                from[v] = -1;                                // on the path since its strike
            }
            for (int i = 0; i < 96 * 30; ++i) {              // 60 ms, the glide takes 40
                if (by_hand && i == 960) in->trigger_manual(PART_A);
                tick(*in);
                if ((by_hand && i == 960) || in->part(PART_A).lane_fired(LANE_PITCH)) {
                    ++fires;
                    fired_at = i;
                }
                if (i % 96 != 95) continue;
                for (int v = 0; v < SynthEngine::kVoices; ++v) {
                    path[v][i / 96] = semis_of(e, v);
                    if (e.voice_order_for_test(v) != order[v]) from[v] = i / 96 + 1;
                    order[v] = e.voice_order_for_test(v);
                }
            }
            int lead = -1;
            for (int v = 0; v < SynthEngine::kVoices; ++v)
                if (from[v] >= 0 && e.voice_slot_for_test(v) == 0) lead = v;
            // One strike, early in the glide, with some way left to go.
            if (fires == 1 && fired_at <= 960 && lead >= 0 && from[lead] < 20
                && std::fabs(path[lead][from[lead]] - path[lead][29]) > 0.3f) {
                ++chords;
                for (int v = 0; v < SynthEngine::kVoices; ++v) {
                    // Not a late note of the chord before, struck after the
                    // turn, and not one that would start outside the span.
                    if (!e.voice_sustains_for_test(v) || order[v] < order[lead]) continue;
                    const float start = path[v][29] + 1.2f * (path[lead][from[lead]] - path[lead][29]);
                    if (start < -12.f || start > 36.f) continue;
                    ++voices;
                    for (int k = from[v]; k < 30; ++k)
                        apart = std::max(apart, std::fabs((path[v][k] - path[v][29])
                                                          - (path[lead][k] - path[lead][29])));
                }
            }
            run(*in, by_hand ? 0.05f : 0.013f);
        }
        REQUIRE(chords > 10);
        REQUIRE(voices > 2 * chords);
        CHECK(apart < 0.05f);
    }
}
