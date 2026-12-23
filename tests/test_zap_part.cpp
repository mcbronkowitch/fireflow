#include <doctest/doctest.h>
#include "instrument.h"
#include <cmath>
#include <functional>
#include <memory>
#include <set>
#include <string>
#include <vector>

using namespace spky;

namespace {
struct Hit { int step, slot; };

// A ZAP deck in STEP on the instrument's own clock, a new phrase every round.
std::unique_ptr<Instrument> zap_deck(float range, float dens, float smooth) {
    auto in = std::make_unique<Instrument>();
    in->init(48000.f);
    in->set_engine(PART_A, ENGINE_ZAP);
    in->set_sync(true);
    in->set_step(PART_A, true, 16);
    in->set_variation(PART_A, 0.f);
    in->set_smooth(PART_A, smooth);
    in->set_range(PART_A, range);
    in->set_density(PART_A, dens);
    in->set_rate(PART_A, 1.f);
    in->new_phrase(PART_A);
    return in;
}
std::vector<Hit> play(float range, float dens, float smooth, int seconds) {
    auto in = zap_deck(range, dens, smooth);
    std::vector<Hit> out; float l, r;
    uint32_t seen = in->part(PART_A).mod().pitch_phrase_builds();
    for (long i = 0; i < 48000L * seconds; ++i) {
        in->process(nullptr, nullptr, &l, &r, 1);
        const auto& m = in->part(PART_A).mod();
        if (m.pitch_phrase_builds() != seen) { seen = m.pitch_phrase_builds(); in->new_phrase(PART_A); }
        if (in->lane_fired(PART_A, LANE_PITCH))
            out.push_back({ m.pitch_cur_step(), in->part(PART_A).zap().slot_for_test() });
    }
    return out;
}
double share(const std::vector<Hit>& h, int fam) {
    size_t n = 0; for (const Hit& x : h) n += x.slot / zap_cfg::kVariants == fam;
    return double(n) / double(h.size());
}
}

TEST_CASE("zap P1: the kick is on the one at every RANGE") {
    for (float range : { 0.f, 0.5f, 1.f }) {
        CAPTURE(range);
        const auto h = play(range, 0.7f, 0.f, 30);
        size_t ones = 0;
        for (const Hit& x : h) if (x.step == 0) { ++ones; CHECK(x.slot / 3 == ZF_KICK); }
        REQUIRE(ones >= 5);
    }
}

TEST_CASE("zap P2: SMOOTH does not change which sound plays") {
    const auto ref = play(1.f, 0.8f, 0.f, 30);
    REQUIRE(ref.size() > 50);
    for (float smooth : { 0.3f, 0.6f, 0.97f }) {
        CAPTURE(smooth);
        const auto h = play(1.f, 0.8f, smooth, 30);
        REQUIRE(h.size() == ref.size());
        size_t wrong = 0;
        for (size_t i = 0; i < h.size(); ++i) wrong += h[i].slot != ref[i].slot;
        CHECK(wrong == 0);
    }
}

TEST_CASE("zap P3: RANGE brings families in, DENS down leaves the kick") {
    const auto wide = play(1.f, 0.7f, 0.f, 60), flat = play(0.f, 0.7f, 0.f, 60);
    CHECK(share(wide, ZF_SNARE) > share(flat, ZF_SNARE));
    CHECK(share(flat, ZF_BLIP) > share(wide, ZF_BLIP));
    CHECK(share(play(0.5f, 0.10f, 0.f, 60), ZF_KICK) > 0.8);
}

TEST_CASE("zap P4: a ZAP deck offers PULL no harmony") {
    auto in = zap_deck(1.f, 1.f, 0.f);
    float l, r; for (int i = 0; i < 48000; ++i) in->process(nullptr, nullptr, &l, &r, 1);
    REQUIRE(in->part(PART_A).engine_id() == ENGINE_ZAP);
    CHECK(in->part(PART_A).chord_pc_mask() == 0u);
}

TEST_CASE("zap P5: the VOICE row reaches a ZAP deck") {
    using Set = std::function<void(Instrument&)>;
    auto render = [](const Set& set) {
        auto in = zap_deck(0.5f, 1.f, 0.f);
        Instrument& i = *in;
        // Let the engine crossfade finish first: the outgoing SYNTH hears the
        // same row, and its tail alone would make every row pass.
        { float l, r; for (int n = 0; n < 9600; ++n) in->process(nullptr, nullptr, &l, &r, 1); }
        i.set_voice_attack(PART_A, 0.f); i.set_voice_decay(PART_A, 0.5f);
        i.set_voice_resonance(PART_A, 0.5f); i.set_voice_sub(PART_A, 0.5f);
        i.set_voice_detune(PART_A, 0.f); i.set_voice_filt(PART_A, 0.f);
        set(i);
        std::vector<float> x; float l, r;
        for (int n = 0; n < 96000; ++n) { in->process(nullptr, nullptr, &l, &r, 1); x.push_back(l); }
        REQUIRE(in->part(PART_A).engine_id() == ENGINE_ZAP);
        return x;
    };
    const auto ref = render([](Instrument&) {});
    double e = 0; for (float y : ref) e += double(y) * y;
    REQUIRE(e > 0.01);
    const std::vector<std::pair<const char*, Set>> rows = {
        { "ATTACK", [](Instrument& i) { i.set_voice_attack(PART_A, 1.f); } },
        { "DECAY",  [](Instrument& i) { i.set_voice_decay(PART_A, 1.f); } },
        { "RES",    [](Instrument& i) { i.set_voice_resonance(PART_A, 0.f); } },
        { "SUB",    [](Instrument& i) { i.set_voice_sub(PART_A, 1.f); } },
        { "DETUNE", [](Instrument& i) { i.set_voice_detune(PART_A, 1.f); } },
        { "FILT",   [](Instrument& i) { i.set_voice_filt(PART_A, -1.f); } },
    };
    for (const auto& row : rows) {
        const auto x = render(row.second);
        double d = 0; for (size_t i = 0; i < x.size(); ++i) { const double q = x[i] - ref[i]; d += q * q; }
        MESSAGE(std::string(row.first), ": moves the render by ", 10.0 * std::log10(d / e + 1e-12), " dB");
        CHECK(d > 1e-4 * e);
    }
}

TEST_CASE("zap P6: GLTCH and SQSH reach the deck, GLTCH only with its memory") {
    std::vector<float> ring(zap_cfg::kGlitchCells, 0.f);
    auto render = [&](bool memory, float glitch, float squash) {
        auto in = std::make_unique<Instrument>();
        FxMem m;
        if (memory) { m.zap[PART_A] = ring.data(); m.zap_cells = ring.size(); }
        in->init(48000.f, m);
        in->set_engine(PART_A, ENGINE_ZAP);
        in->set_sync(true); in->set_step(PART_A, true, 16);
        in->set_variation(PART_A, 0.f); in->set_density(PART_A, 1.f); in->set_rate(PART_A, 1.f);
        in->set_zap_glitch(PART_A, glitch); in->set_zap_squash(PART_A, squash);
        std::vector<float> x; float l, r;
        for (int n = 0; n < 48000 * 4; ++n) { in->process(nullptr, nullptr, &l, &r, 1); x.push_back(l); }
        return x;
    };
    const auto dry = render(true, 0.f, 0.f);
    double e = 0; for (float y : dry) e += double(y) * y;
    REQUIRE(e > 0.01);
    CHECK(render(false, 0.f, 0.f) == dry);
    CHECK(render(false, 1.f, 0.f) == dry);
    CHECK(render(true, 1.f, 0.f) != dry);
    CHECK(render(true, 0.f, 1.f) != dry);
}

// ---- the developing rhythm on the deck (spec 2026-12-23 zap-evolve) ----

namespace {
// One pass: which steps fired and with which sound, -1 = rest.
using Pass = std::vector<int>;
// Runs until `n` more passes have ended; `at` is called at the start of each.
std::vector<Pass> passes(Instrument& in, int n, const std::function<void(int)>& at = nullptr) {
    std::vector<Pass> out;
    Pass now(16, -1);
    float l, r;
    int last = in.part(PART_A).mod().pitch_cur_step();
    bool whole = false;
    for (long i = 0; i < 48000L * 600 && static_cast<int>(out.size()) < n; ++i) {
        in.process(nullptr, nullptr, &l, &r, 1);
        const int s = in.part(PART_A).mod().pitch_cur_step();
        if (s < last) {
            if (whole) out.push_back(now);
            whole = true;
            now.assign(16, -1);
            if (at) at(static_cast<int>(out.size()));
        }
        last = s;
        if (in.lane_fired(PART_A, LANE_PITCH)) now[static_cast<size_t>(s)] = in.part(PART_A).zap().slot_for_test();
    }
    REQUIRE(static_cast<int>(out.size()) == n);
    return out;
}
std::unique_ptr<Instrument> evolving(float vary, SongMode song = SongMode::Off) {
    auto in = zap_deck(0.5f, 0.65f, 0.f);
    in->set_rate(PART_A, 1.f);
    in->set_song(PART_A, static_cast<int>(song));
    in->set_variation(PART_A, vary);
    passes(*in, 2);                              // the engine and the phrase have landed
    REQUIRE(in->engine_id(PART_A) == ENGINE_ZAP);
    return in;
}
int rhythms(const std::vector<Pass>& p) {
    std::set<std::vector<bool>> s;
    for (const Pass& x : p) { std::vector<bool> b; for (int k : x) b.push_back(k >= 0); s.insert(b); }
    return static_cast<int>(s.size());
}
}

TEST_CASE("zap P7: VARY develops a ZAP deck's rhythm, and only a ZAP deck's") {
    CHECK(rhythms(passes(*evolving(0.f), 12)) == 1);
    CHECK(rhythms(passes(*evolving(0.8f), 24)) > 8);
    // The same knob on SYNTH moves the melody, not the rhythm.
    auto synth = zap_deck(0.5f, 0.65f, 0.f);
    synth->set_engine(PART_A, ENGINE_SYNTH);
    synth->set_song(PART_A, static_cast<int>(SongMode::Off));
    synth->set_variation(PART_A, 0.8f);
    passes(*synth, 2);
    CHECK(rhythms(passes(*synth, 24)) < 6);
}

TEST_CASE("zap P8: HOLD repeats what plays, song included, and back returns to it") {
    for (SongMode song : { SongMode::Off, SongMode::ABAB }) {
        auto in = evolving(0.8f, song);
        std::vector<Pass> held;
        const auto p = passes(*in, 24, [&](int n) {
            if (n == 6)  in->set_zap_hold(PART_A, true);
            if (n == 14) in->set_zap_hold(PART_A, false);
            if (n == 20) in->zap_back(PART_A);
        });
        // Pass 6 is the one that plays when the button goes down.
        for (int i = 7; i <= 14; ++i) { CAPTURE(i); CHECK(p[i] == p[6]); }
        CHECK(p[20] != p[6]);
        // Back at the end of pass 20. With a song the held pattern is one of two.
        CHECK((p[21] == p[6] || p[22] == p[6]));
    }
}

TEST_CASE("zap P9: a new phrase is a new home, a changed STEPS count too") {
    auto in = evolving(0.8f);
    in->set_zap_hold(PART_A, true);
    passes(*in, 1);
    in->set_zap_hold(PART_A, false);
    in->set_variation(PART_A, 0.f);
    in->new_phrase(PART_A);
    const Pass fresh = passes(*in, 3).back();
    in->set_variation(PART_A, 1.f);
    REQUIRE(passes(*in, 8).back() != fresh);
    in->zap_back(PART_A);
    in->set_variation(PART_A, 0.f);
    CHECK(passes(*in, 3).back() == fresh);
}

TEST_CASE("zap P10: leaving ZAP takes the law off the lane") {
    auto in = evolving(0.8f);
    in->set_engine(PART_A, ENGINE_SYNTH);
    passes(*in, 2);
    const uint32_t c = in->zap_changes(PART_A);
    passes(*in, 12);
    CHECK(in->zap_changes(PART_A) == c);
    in->set_engine(PART_A, ENGINE_ZAP);
    passes(*in, 12);
    CHECK(in->zap_changes(PART_A) > c);
}
