// The tuning aid and ROOT's note names.
// Spec: docs/superpowers/specs/2026-12-23-shift-turn-and-root-tuning-design.md
#include <doctest/doctest.h>
#include <cmath>
#include <memory>
#include <vector>
#include "control/root_law.hpp"
#include "instrument.h"
using namespace spky;

namespace {

constexpr int kBlock = 96;
constexpr EngineId kNoteEngines[] = {ENGINE_SYNTH, ENGINE_WAVE, ENGINE_BODY, ENGINE_FEED};

std::unique_ptr<Instrument> rig(EngineId e, bool step, int root) {
    auto in = std::make_unique<Instrument>();
    in->set_root(PART_A, root);
    in->init(48000.f);
    in->set_target_base(PART_B, LANE_LEVEL, 0.f);
    in->set_engine(PART_A, e);
    in->set_sync(true);
    in->set_step(PART_A, step, 8);
    in->set_density(PART_A, 1.f);
    in->set_range(PART_A, 1.f);
    in->set_rate(PART_A, 0.7f);
    return in;
}

// Renders, pushing STEP every block as the hosts do; every block's quantized pitch (semitones above 110 Hz) goes to `st`.
std::vector<float> render(Instrument& in, float s, std::vector<float>* st = nullptr) {
    std::vector<float> out;
    float l[kBlock], r[kBlock];
    for (int b = 0; b < static_cast<int>(s * 500.f); ++b) {
        in.set_step(PART_A, !in.part(PART_A).flow(), 8);
        in.process(nullptr, nullptr, l, r, kBlock);
        for (int i = 0; i < kBlock; ++i) out.push_back(l[i] + r[i]);
        if (st) st->push_back(in.target_value(PART_A, LANE_PITCH) * 36.f);
    }
    return out;
}

double level_at(const std::vector<float>& x, double hz) {
    double a = 0, b = 0;
    const size_t n = x.size();
    for (size_t i = 0; i < n; ++i) {
        const double w = 0.5 - 0.5 * std::cos(6.283185307179586 * double(i) / double(n));
        const double ph = 6.283185307179586 * hz * double(i) / 48000.0;
        a += w * x[i] * std::cos(ph);
        b += w * x[i] * std::sin(ph);
    }
    return std::hypot(a, b) / double(n);
}

int distinct(const std::vector<float>& v) {
    std::vector<int> seen;
    for (float f : v) {
        const int n = static_cast<int>(std::lround(f));
        bool have = false;
        for (int s : seen) have = have || s == n;
        if (!have) seen.push_back(n);
    }
    return static_cast<int>(seen.size());
}

} // namespace

TEST_CASE("root: ROOT at the left stop sounds as an E, down to the guitar's low string") {
    // The low E string is 82.41 Hz. TUNE at its lowest root puts the deck there.
    auto in = rig(ENGINE_SYNTH, false, control::root_from_knob(0.f));
    in->set_voice_sub(PART_A, 0.f);
    in->set_voice_detune(PART_A, 0.f);
    in->set_tune(PART_A, in->root_tune_at(PART_A, 0.f));
    in->set_tuning(PART_A, true);
    render(*in, 1.f);
    const auto x = render(*in, 1.f);
    double best = 0, hz = 0;
    for (int c = -500; c <= 500; c += 5) {
        const double f = 82.4069 * std::pow(2.0, c / 1200.0);
        const double m = level_at(x, f);
        if (m > best) { best = m; hz = f; }
    }
    CHECK(std::fabs(1200.0 * std::log2(hz / 82.4069)) <= 15.0);
    CHECK(control::root_from_knob(5.f) == 0);    // A, the engine's 0
    CHECK(control::root_from_knob(8.f) == 3);    // C
    CHECK(control::root_from_knob(10.6f) == 6);  // D#, rounded
}

TEST_CASE("root tune: every position puts the melody's centre on the root") {
    for (int root = 0; root < 12; ++root) {
        const int off = song_offset_for_root(root);
        int last = -100;
        for (int k = 0; k < root_tune_count(off); ++k) {
            CAPTURE(root); CAPTURE(k);
            const int st = root_tune_semis(off, k);
            CHECK(st >= -12);
            CHECK(st <= 36);
            CHECK(((st - root) % 12 + 12) % 12 == 0);
            CHECK(st > last);
            last = st;
            const float knob = root_tune_knob(off, k);
            CHECK(knob >= 0.f);
            CHECK(knob <= 1.f);
            // Through the part, with the melody's lane at rest.
            auto in = rig(ENGINE_SYNTH, true, root);
            in->set_target_active(PART_A, LANE_PITCH, false);
            in->set_tune(PART_A, knob);
            render(*in, 0.1f);
            CHECK(std::fabs(in->part(PART_A).pitch_pre_quant() * 36.f - float(st)) < 1e-3f);
        }
        // The whole travel is used, lowest root at the left stop.
        CHECK(root_tune_pick(off, 0.f) == 0);
        CHECK(root_tune_pick(off, 1.f) == root_tune_count(off) - 1);
    }
}

TEST_CASE("tuning aid: one steady root on every engine that plays notes") {
    for (EngineId e : kNoteEngines)
        for (bool step : {true, false}) {
            CAPTURE(int(e)); CAPTURE(step);
            auto in = rig(e, step, 5);
            in->set_color(PART_A, 1.f);          // a chord, which must go
            in->set_depth(PART_A, 1.f);
            in->set_voice_decay(PART_A, 1.f);    // notes that would ring on
            in->set_tune(PART_A, in->root_tune_at(PART_A, 0.5f));
            std::vector<float> melody;
            const auto played = render(*in, 4.f, &melody);
            REQUIRE(distinct(melody) > 2);
            const uint32_t epoch = in->engine_epoch(PART_A);

            in->set_tuning(PART_A, true);
            render(*in, 0.5f);                   // the fade, the 40 ms slew, the attack
            std::vector<float> held;
            render(*in, 2.f);
            const auto tone = render(*in, 2.f, &held);
            CHECK(distinct(held) == 1);
            CHECK(((int(std::lround(held[0])) - 5) % 12 + 12) % 12 == 0);
            // One note: neither the chord nor the melody's last notes ring on.
            if (e != ENGINE_FEED) CHECK(in->part(PART_A).active_voices() == 1);
            CHECK(in->engine_epoch(PART_A) == epoch);   // the SHIFT lamp stays quiet
            // It sounds, in every tenth of a second, and not far below the melody.
            double pp = 0;
            for (float v : played) pp += double(v) * v;
            pp = std::sqrt(pp / double(played.size()));
            for (size_t at = 0; at + 4800 <= tone.size(); at += 4800) {
                double p = 0;
                for (size_t i = at; i < at + 4800; ++i) p += double(tone[i]) * tone[i];
                CHECK(std::sqrt(p / 4800.0) > 0.1 * pp);
            }

            in->set_tuning(PART_A, false);
            if (e == ENGINE_SYNTH) CHECK(in->part(PART_A).synth().sustain_count() == (step ? 0 : 1));
            std::vector<float> after;
            render(*in, 4.f, &after);
            CHECK(distinct(after) > 2);
        }
}

TEST_CASE("tuning aid: the sequencer runs on under it") {
    auto a = rig(ENGINE_SYNTH, true, 0);
    auto b = rig(ENGINE_SYNTH, true, 0);
    render(*a, 1.f); render(*b, 1.f);
    a->set_tuning(PART_A, true);
    render(*a, 1.5f); render(*b, 1.5f);
    CHECK_FALSE(a->gate(PART_A));
    a->set_tuning(PART_A, false);
    std::vector<float> sa, sb;
    render(*a, 1.f); render(*b, 1.f);            // the slew back is over
    render(*a, 3.f, &sa); render(*b, 3.f, &sb);
    CHECK(a->part(PART_A).mod().pitch_cur_step() == b->part(PART_A).mod().pitch_cur_step());
    REQUIRE(sa.size() == sb.size());
    int off = 0;
    for (size_t i = 0; i < sa.size(); ++i) off += std::fabs(sa[i] - sb[i]) > 1e-3f;
    CHECK(off == 0);
}

TEST_CASE("tuning aid: a song latched in another key follows the root") {
    // ROOT turned after the phrase was made: the offset is still the old key's,
    // and TUNE's root positions would miss by the difference.
    auto in = rig(ENGINE_SYNTH, true, 0);
    render(*in, 0.2f);
    in->set_root(PART_A, 10);
    render(*in, 0.2f);
    REQUIRE(in->song_offset_for_test(PART_A) == 0);
    in->set_tune(PART_A, in->root_tune_at(PART_A, 0.5f));
    in->set_tuning(PART_A, true);
    render(*in, 0.5f);
    in->set_tuning(PART_A, false);
    CHECK(in->song_offset_for_test(PART_A) == song_offset_for_root(10));
    in->set_target_active(PART_A, LANE_PITCH, false);
    render(*in, 0.2f);
    const int st = static_cast<int>(std::lround(in->part(PART_A).pitch_pre_quant() * 36.f));
    CHECK(((st - 10) % 12 + 12) % 12 == 0);
}

TEST_CASE("tuning aid: CHOKE and PULL let it through, other engines ignore it") {
    // Deck B has priority and leads: A may not start a note, and every note of
    // A's is bound to B's chord, which has no root of A's key in it.
    for (bool choke_first : {true, false}) {
        CAPTURE(choke_first);
        auto in = rig(ENGINE_SYNTH, false, 0);
        in->set_root(PART_B, 4);
        in->set_step(PART_B, false, 8);
        in->set_pull(1.f);
        if (choke_first) in->set_choke(1.f);
        render(*in, 4.f);
        if (choke_first) REQUIRE(in->part(PART_A).max_voice_env() < 0.05f);
        REQUIRE(in->part(PART_A).gravity_bound());
        in->set_tuning(PART_A, true);
        render(*in, 0.5f);
        in->set_choke(1.f);
        std::vector<float> st;
        render(*in, 3.f, &st);
        CHECK(distinct(st) == 1);
        CHECK(static_cast<int>(std::lround(st.back())) % 12 == 0);
        CHECK(in->part(PART_A).max_voice_env() > 0.05f);
        in->set_tuning(PART_A, false);
        render(*in, 4.f);
        CHECK(in->part(PART_A).max_voice_env() < 0.05f);
    }

    for (EngineId e : {ENGINE_SAMPLER, ENGINE_BBD, ENGINE_ZAP}) {
        CAPTURE(int(e));
        auto z = rig(e, true, 0);
        render(*z, 0.5f);
        CHECK_FALSE(z->can_tune(PART_A));
        z->set_tuning(PART_A, true);
        CHECK_FALSE(z->tuning(PART_A));
        std::vector<float> m;
        render(*z, 4.f, &m);
        if (e == ENGINE_ZAP) CHECK(distinct(m) > 2);
    }
}

TEST_CASE("tuning aid: ENG turned under it") {
    auto in = rig(ENGINE_SYNTH, true, 0);
    render(*in, 1.f);
    in->set_tuning(PART_A, true);
    render(*in, 0.5f);
    REQUIRE(in->tuning(PART_A));
    // ZAP has no root to hold: its rhythm plays on with SHIFT still down.
    in->set_engine(PART_A, ENGINE_ZAP);
    std::vector<float> m;
    render(*in, 4.f, &m);
    CHECK_FALSE(in->tuning(PART_A));
    CHECK(distinct(m) > 2);
    // And back on a deck that has one, it holds it again.
    in->set_engine(PART_A, ENGINE_FEED);
    render(*in, 0.5f);
    CHECK(in->tuning(PART_A));
    std::vector<float> st;
    render(*in, 3.f, &st);
    CHECK(distinct(st) == 1);
    CHECK(in->part(PART_A).max_voice_env() > 0.05f);
}

TEST_CASE("tuning aid: ROOT turned under it sounds every new root") {
    for (float tune : {0.5f, 0.4f, 0.55f}) {
        CAPTURE(tune);
        auto in = rig(ENGINE_SYNTH, true, 0);
        in->set_tune(PART_A, tune);
        render(*in, 1.f);
        in->set_tuning(PART_A, true);
        render(*in, 0.5f);
        int last = 0;
        for (int knob = 0; knob < 12; ++knob) {
            CAPTURE(knob);
            const int root = control::root_from_knob(static_cast<float>(knob));
            in->set_root(PART_A, root);
            render(*in, 0.2f);
            std::vector<float> st;
            render(*in, 0.3f, &st);
            CHECK(distinct(st) == 1);
            const int semi = static_cast<int>(std::lround(st.back()));
            CHECK(((semi - root) % 12 + 12) % 12 == 0);
            // One semitone up per zone over the whole travel, no octave jump.
            if (knob > 0) CHECK(semi == last + 1);
            last = semi;
            CHECK(in->part(PART_A).max_voice_env() > 0.05f);
        }
    }
}
