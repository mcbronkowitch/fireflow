#include <doctest/doctest.h>
#include <cmath>
#include "parts/part.h"
#include "util/fast_tanh.h"
using namespace spky;

#include "instrument.h"
#include <vector>

// Deck A records deck B through the bus; deck B makes a signal. Deck A's
// record input at sample n must be the bound applied to deck B's output at
// n-1, for every CHOKE position -- that is the whole contract. Read on the
// record path (SamplerEngine::rec_in_l): the monitor plays the raw audio
// input since spec 2026-11-07-sampler-records-other-deck-on-the-bar §4.1, so
// it no longer carries the bus.
static void check_latency_one_sample(float choke, int src, int dst) {
    Instrument inst;
    inst.init(48000.f);                       // no FxMem: the FX chain stays off
    inst.set_engine(src, ENGINE_TEST_TONE);
    inst.set_engine(dst, ENGINE_SAMPLER);
    inst.set_excitation_sources(dst, true, /*other_deck=*/true, /*audio_in=*/false);
    inst.set_excitation_sources(src, true, /*other_deck=*/false, /*audio_in=*/false);
    inst.set_choke(choke);

    const int kN = 512;
    std::vector<float> tap_src(kN), tap_dst(kN);
    float outL[1], outR[1];
    for (int n = 0; n < kN; ++n) {
        inst.process(nullptr, nullptr, outL, outR, 1);
        tap_src[n] = inst.deck_tap(src, 0);
        tap_dst[n] = inst.part(dst).sampler().rec_in_l();
    }

    // Skip the engine-swap fade and the first control block. set_engine()
    // above moves each deck away from the boot default (ENGINE_SYNTH), which
    // is a full swap, not a one-way fade: SoftSwitch (fx_util.h) fades OUT
    // (192 samples) before the swap and fades back IN (192 more) afterwards,
    // so the transition is not idle again -- and outL/outR not scaled down by
    // a still-rising `fade` -- until sample ~384, not the ~192 a single 4 ms
    // Hann ramp would suggest. Measured directly (debug dump, since removed):
    // the diff between dst[n] and fast_tanh(src[n-1]) is a smooth, shrinking
    // residual through n ~ 383 and is exactly 0.0 from n = 384 on. 400 keeps
    // a margin over that measured boundary.
    // Non-vacuity: `checked` proves the source deck was above the noise
    // floor at some sample, which rules out a silent ENGINE_TEST_TONE making
    // the loop pass by never exercising the tap at all. It does NOT prove
    // the tap actually varied sample to sample -- a constant DC source would
    // satisfy `|tap_src[n-1]| > 1e-4f` at every n while making the
    // one-sample-shift comparison above vacuous (a stuck value trivially
    // equals its own shifted copy). ENGINE_TEST_TONE happens to emit a
    // >=110 Hz sine, so today's test does discriminate -- but that is a
    // property of the fixture, not of this guard, so it is pinned directly
    // below rather than left to happen to be true.
    int checked = 0;
    bool varied = false;
    for (int n = 400; n < kN; ++n) {
        CHECK(tap_dst[n] == doctest::Approx(fast_tanh(tap_src[n - 1])));
        if (std::fabs(tap_src[n - 1]) > 1e-4f) ++checked;
        if (tap_src[n] != tap_src[n - 1]) varied = true;
    }
    CHECK(checked > 0);        // the source must actually have been sounding
    CHECK(varied);             // and not merely sounding at a stuck DC value
}

TEST_CASE("deck bus: one sample of latency, both directions, at every CHOKE") {
    for (float choke : {-1.f, -0.5f, 0.f, 0.5f, 1.f}) {
        check_latency_one_sample(choke, PART_A, PART_B);
        check_latency_one_sample(choke, PART_B, PART_A);
    }
}

// Settle the 4 ms engine-swap fade (192 samples at 48 kHz) plus the control
// raster, so `fade` is exactly 1.0 and the engine is the one we asked for.
static void settle(Part& p) {
    float l, r, sl, sr;
    for (int i = 0; i < 1000; ++i) { p.set_deck_in(0.f, 0.f); p.process(0.f, 0.f, l, r, sl, sr); }
}

TEST_CASE("deck bus: with the source off the tap never reaches the engine") {
    Part p;
    p.init(48000.f, 5);
    p.set_engine(ENGINE_SAMPLER);
    p.sampler().set_monitor(true);
    p.set_excitation_sources(true, /*other_deck=*/false, /*audio_in=*/false);
    settle(p);

    float l, r, sl, sr;
    p.set_deck_in(10.f, -10.f);          // absurd on purpose
    p.process(0.f, 0.f, l, r, sl, sr);
    CHECK(l == 0.f);                     // exactly zero, not approximately
    CHECK(r == 0.f);
}

TEST_CASE("deck bus: with the source on the tap reaches the engine") {
    Part p;
    p.init(48000.f, 5);
    p.set_engine(ENGINE_SAMPLER);
    p.sampler().set_monitor(true);
    p.set_excitation_sources(true, /*other_deck=*/true, /*audio_in=*/false);
    settle(p);

    float l, r, sl, sr;
    p.set_deck_in(0.01f, -0.01f);
    p.process(0.f, 0.f, l, r, sl, sr);
    CHECK(p.sampler().rec_in_l() == doctest::Approx(fast_tanh(0.01f)));
    CHECK(p.sampler().rec_in_r() == doctest::Approx(fast_tanh(-0.01f)));
    // ...and the monitor plays the raw audio input (0 here), not the bus
    // (spec 2026-11-07-sampler-records-other-deck-on-the-bar §4.1).
    CHECK(l == 0.f);
    CHECK(r == 0.f);
}

TEST_CASE("deck bus: the engine input is bounded") {
    Part p;
    p.init(48000.f, 5);
    p.set_engine(ENGINE_SAMPLER);
    p.sampler().set_monitor(true);
    p.set_excitation_sources(true, /*other_deck=*/true, /*audio_in=*/false);
    settle(p);

    float l, r, sl, sr;
    for (float drive : {1.f, 10.f, 1000.f}) {
        p.set_deck_in(drive, -drive);
        p.process(0.f, 0.f, l, r, sl, sr);
        const float il = p.sampler().rec_in_l(), ir = p.sampler().rec_in_r();
        CHECK(std::fabs(il) <= 1.f);
        CHECK(std::fabs(ir) <= 1.f);
        CHECK(std::fabs(il) > 0.5f);     // the drive actually arrived
        CHECK(std::isfinite(il));
        CHECK(std::isfinite(ir));
    }
}

// TWO engines override IPartEngine::consumes_input() to return true:
// SamplerEngine (sampler_engine.h) and BbdEngine (bbd_engine.h). The other
// six -- TEST_TONE, SYNTH, WAVE, BODY, FEED, ZAP -- keep the base default of false
// (engine_iface.h), so Part::process's `if (_engine_wants_in)` guard -- the
// outer guard around the process_in() call site in part.h -- never even calls
// process_in() for them. The `if (_src_deck)` check nested inside that guard
// is therefore structurally unreachable for those six, not merely untested
// by them. (Line numbers deliberately not cited here: this comment already
// went stale once, within this same branch, when the SPKY_DECK_BUS guard was
// inserted above these two ifs and shifted them eight lines -- naming the
// symbols instead of the lines is what keeps this comment from rotting the
// same way again.) So for those six the bit-identity check below proves
// something narrower but still real: no *unconditional* side effect was
// introduced anywhere else in Part::process.
//
// ENGINE_FEED joined that set on 2026-08-19 and changed nothing about the
// argument: it overrides neither process_in nor consumes_input (the pairing
// engine_iface.h warns about, checked by the census below), and it needs no
// buffer to be audible here -- one free-running ring of operator pairs whose
// FLOW floor keeps it sounding without a trigger, which is what keeps it out
// of the sweep's vacuous half.
//
// What ENGINE_BBD changed, and what it did not. It did NOT change the
// membership of "the other four" -- BBD replaced SAMPLER's uniqueness, not
// any of those four engines' silence about the guard, and the same four were
// still structurally unreachable. What it DID falsify is the sentence that
// used to follow: "SAMPLER is the one engine today where the guard is
// reachable." There are now two such engines, and for a BBD deck the
// `if (_src_deck)` check is the ONLY thing standing between the hostile tap
// and a delay line that would then circulate it through its own feedback
// path. So BBD, like SAMPLER, is a case that can actually go RED here, and
// it is set up below to be one: both parts get real line memory, because
// BbdEngine::process returns silence with nullptr buffers (documented:
// "nullptr -> the deck is silent") and a silent engine absorbs a leaking tap
// instead of exposing it, which would make exactly the case this comment
// promises to prove the vacuous one.
//
// ENGINE_COUNT below is a build-time tripwire, not a runtime check: it fires
// at compile time the moment a new EngineId is added, forcing whoever adds
// the next engine to come back here, extend the list, and re-check both
// claims above -- "structurally unreachable for the other four" (which needs
// the new engine to leave consumes_input() at its default) and "reachable,
// and proven so, for SAMPLER and BBD" (which needs the new engine to be
// given whatever memory it takes to be audible here, or it joins the list
// vacuously). The consumes_input() census pinned directly below it is the
// runtime half of the same guard.
//
// ENGINE_ZAP (2026-12-22) answers the two questions like FEED: it overrides
// neither process_in nor consumes_input, and it is audible here without any
// memory -- its GLTCH ring is an effect behind a knob that stays at 0.
static_assert(ENGINE_COUNT == 8,
              "a new EngineId was added -- extend the engine list in the "
              "test below, and re-check both claims above: 'structurally "
              "unreachable for the other six' (does the new engine override "
              "consumes_input()?) and 'proven directly for SAMPLER and BBD' "
              "(is the new engine actually audible in the sweep, or does it "
              "join it vacuously?)");

// The runtime half of the tripwire. Everything the comment above argues rests
// on WHICH engines override consumes_input(), and that is not observable from
// an EngineId: an engine that implements process_in and forgets this override
// (the pairing engine_iface.h warns about, which nothing enforces) would
// silently drop out of the "reachable" set and back into the "structurally
// unreachable" one, taking the sweep below with it and changing nothing that
// any assertion could see. Pinned by construction, on the engine objects
// themselves rather than through Part, because Part exposes no accessor for
// its test tone.
TEST_CASE("deck bus: exactly two engines consume their input, and it is "
          "SAMPLER and BBD") {
    TestToneEngine tone;
    SynthEngine    synth;
    WaveEngine     wave;
    BodyEngine     body;
    SamplerEngine  sampler;
    BbdEngine      bbd;
    FeedEngine     feed;
    ZapEngine      zap;
    CHECK_FALSE(zap.consumes_input());
    CHECK_FALSE(tone.consumes_input());
    CHECK_FALSE(synth.consumes_input());
    CHECK_FALSE(wave.consumes_input());
    CHECK_FALSE(body.consumes_input());
    CHECK_FALSE(feed.consumes_input());
    CHECK(sampler.consumes_input());
    CHECK(bbd.consumes_input());
}

// Line memory for the two BBD decks in the sweep below. Static, the idiom
// every other test in this tree uses for a buffer the engine's no-heap
// contract makes the caller own.
static float s_dbus_bbd[2][2][BbdEngine::kCells];

TEST_CASE("deck bus: with the source off, a hostile tap changes nothing -- "
          "proven directly for SAMPLER and BBD, structurally for the rest") {
    for (EngineId e : {ENGINE_TEST_TONE, ENGINE_SYNTH, ENGINE_SAMPLER,
                       ENGINE_WAVE, ENGINE_BODY, ENGINE_BBD, ENGINE_FEED,
                       ENGINE_ZAP}) {
        // Eight engines share one loop body, so a bit-identity failure that did
        // not name the engine would send the next reader through all eight.
        INFO("engine ", static_cast<int>(e));
        Part a, b;
        a.init(48000.f, 7, nullptr, nullptr, nullptr, 0, s_dbus_bbd[0][0], s_dbus_bbd[0][1]);
        b.init(48000.f, 7, nullptr, nullptr, nullptr, 0, s_dbus_bbd[1][0], s_dbus_bbd[1][1]);
        a.set_engine(e);     b.set_engine(e);
        // Give the engines something to play, or a silent engine makes this
        // pass vacuously -- see the non-silence guard below.
        for (Part* p : {&a, &b}) {
            // LEVEL is pinned to a constant 0.5 with its lane switched OFF, and
            // that is what makes the BBD case discriminating instead of vacuous:
            // LANE_LEVEL *is* the BBD's MIX (bbd_engine.cpp), and at MIX exactly
            // 1.0 the engine's own dry term cancels -- in + 1*(wet - in) == wet --
            // so a tap that leaked into process_in would stay invisible here until
            // one whole delay period later, far outside this 4000-sample window at
            // any musical division. Measured with the _src_deck guard forced open:
            // at LEVEL 1.0 all six engines PASS (the leak is real and undetected),
            // at LEVEL 0.5 engine 5 fails within ~190 samples. The lane is switched
            // off as well so that 0.5 is exact rather than a value a live lane can
            // momentarily clamp back up to 1.0.
            p->set_target_active(LANE_LEVEL, false);
            p->set_target_base(LANE_LEVEL, 0.5f);
            p->mod().set_rate(0.5f);
            // Only matters when e == ENGINE_SAMPLER (a harmless dead flag on
            // the other four's inactive SamplerEngine instance): with the
            // monitor on, SamplerEngine mixes its dry input straight into
            // the output (sampler_engine.cpp:955), so a hostile tap that
            // leaked past a broken _src_deck guard would be audible here,
            // not silently absorbed by _monitor's default-off state.
            p->sampler().set_monitor(true);
        }
        // b is handed a hostile tap it must ignore; a is never told anything.
        float al, ar, asl, asr, bl, br, bsl, bsr;
        float peak = 0.f;
        for (int i = 0; i < 4000; ++i) {
            a.process(0.f, 0.f, al, ar, asl, asr);
            b.set_deck_in(3.f, -3.f);
            b.process(0.f, 0.f, bl, br, bsl, bsr);
            REQUIRE(bl == al);          // bit-identical, not Approx
            REQUIRE(br == ar);
            peak = std::max(peak, std::fabs(al));
        }
        // The sampler runs silent with no buffer (documented: "nullptr ->
        // runs silent"), so it is exempt -- it is covered by Tasks 1 and 4,
        // which drive it through the monitor path. Every other engine must
        // actually have sounded, or the identity above proved nothing. BBD is
        // NOT exempt: it is handed line memory above precisely so it is not,
        // and it clears this floor on its dither alone (BbdLine::SetDither),
        // with no input and no note -- which is also the proof its process()
        // ran at all rather than taking the silent no-buffer path.
        if (e != ENGINE_SAMPLER) {
            INFO("engine ", static_cast<int>(e), " produced silence");
            CHECK(peak > 1e-6f);
        }
    }
}

// Runs the sampler<->sampler scenario for 10 s at 48 kHz with a hot,
// constant, asymmetric input, and reports the output peak plus each deck's
// final tap and record input. `routed` selects whether other_deck is
// actually wired in -- false reproduces the "routing never established" case
// in-tree, so the dead-routing baseline below is measured fresh on every run
// rather than hardcoded from a one-off exploration.
static float run_mutual_scenario(bool routed, float* tapA_out = nullptr,
                                  float* tapB_out = nullptr,
                                  float* recA_out = nullptr,
                                  float* recB_out = nullptr) {
    Instrument inst;
    inst.init(48000.f);
    for (int p = 0; p < PART_COUNT; ++p) {
        inst.set_engine(p, ENGINE_SAMPLER);
        inst.sampler_monitor(p, true);
        inst.set_excitation_sources(p, true, /*other_deck=*/routed, /*audio_in=*/true);
    }

    const int kBlock = 96;
    std::vector<float> inl(kBlock, 0.5f), inr(kBlock, -0.5f);
    std::vector<float> outL(kBlock), outR(kBlock);
    float peak = 0.f;
    for (int b = 0; b < 48000 * 10 / kBlock; ++b) {
        inst.process(inl.data(), inr.data(), outL.data(), outR.data(), kBlock);
        for (int i = 0; i < kBlock; ++i) {
            REQUIRE(std::isfinite(outL[i]));
            REQUIRE(std::isfinite(outR[i]));
            peak = std::max({peak, std::fabs(outL[i]), std::fabs(outR[i])});
        }
    }
    if (tapA_out) *tapA_out = inst.deck_tap(PART_A, 0);
    if (tapB_out) *tapB_out = inst.deck_tap(PART_B, 0);
    if (recA_out) *recA_out = inst.part(PART_A).sampler().rec_in_l();
    if (recB_out) *recB_out = inst.part(PART_B).sampler().rec_in_l();
    return peak;
}

TEST_CASE("deck bus: sampler <-> sampler mutual routing stays finite") {
    // Since spec 2026-11-07-sampler-records-other-deck-on-the-bar §4.1 the
    // monitor plays the raw audio input, not the record input, so two
    // monitoring SAMPLER decks no longer form the one-sample loop this test
    // used to bound: each deck's output (no buffer, FX off) is exactly the
    // +-0.5 input, and each deck RECORDS tanh(0.5 + 0.5). Asserted on both
    // sides: the record input proves the route is live, the taps prove the
    // loop through the monitor is gone. The old fixed point (deck_tap ~0.881,
    // x = tanh(0.5 + x)) is what a monitor that carried the sum again would
    // read.
    float base_recA = 0.f;
    run_mutual_scenario(/*routed=*/false, nullptr, nullptr, &base_recA);
    CHECK(base_recA == 0.5f);            // unrouted: the record input is the input

    float tapA = 0.f, tapB = 0.f, recA = 0.f, recB = 0.f;
    const float mutual_peak = run_mutual_scenario(/*routed=*/true, &tapA, &tapB, &recA, &recB);
    MESSAGE("mutual_peak=", mutual_peak, " tapA=", tapA, " tapB=", tapB,
            " recA=", recA, " recB=", recB);

    // Liveness: the route reaches the record input of both decks.
    CHECK(recA == doctest::Approx(fast_tanh(1.0f)));
    CHECK(recB == doctest::Approx(fast_tanh(1.0f)));
    // No loop: each deck's output is its raw input, nothing more.
    CHECK(tapA == 0.5f);
    CHECK(tapB == 0.5f);

    // The bound sits on the sum: fast_tanh(0.5 + 0.5) = 0.76 above. A bound
    // on the wrong side (0.5 + fast_tanh(0.5) = 0.96) or none (1.0) fails the
    // Approx checks, and fast_tanh's hard clamp keeps any sum inside 1.0.
    CHECK(std::fabs(recA) <= 1.0f);
    CHECK(std::fabs(recB) <= 1.0f);
    CHECK(mutual_peak <= 1.0f);
}

