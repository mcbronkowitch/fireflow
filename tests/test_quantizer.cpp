#include <doctest/doctest.h>
#include <cmath>
#include <initializer_list>
#include <string>
#include <vector>
#include "pitch/quantizer.h"
using namespace spky;

TEST_CASE("quantizer: FREE is a bit-identical passthrough") {
    Quantizer q;
    q.init(48000.f);
    q.set_mode(QuantMode::Free);
    for (float v : {0.f, 0.123456f, 0.5f, 0.987654f, 1.f})
        CHECK(q.process(v) == v);   // exact, not Approx
}

TEST_CASE("quantizer: CHROM snaps to the nearest semitone (36-semi contract)") {
    Quantizer q;
    q.init(48000.f);
    q.set_mode(QuantMode::Chrom);
    CHECK(q.process(17.4f / 36.f) == doctest::Approx(17.f / 36.f));
    Quantizer q2;
    q2.init(48000.f);
    q2.set_mode(QuantMode::Chrom);
    CHECK(q2.process(17.6f / 36.f) == doctest::Approx(18.f / 36.f));
}

TEST_CASE("quantizer: SCALE default is dorian, ties resolve to the lower note") {
    Quantizer q;
    q.init(48000.f);
    // 18 semis: degree 6 is not in dorian; 17 and 19 are equidistant -> 17
    CHECK(q.process(0.5f) == doctest::Approx(17.f / 36.f));
}

TEST_CASE("quantizer: root shifts the allowed degrees") {
    Quantizer q;
    q.init(48000.f);
    q.set_root(1);   // dorian on root 1: degree (18-1)%12 = 5 is allowed
    CHECK(q.process(0.5f) == doctest::Approx(18.f / 36.f));
}

TEST_CASE("quantizer: every scale mask maps output onto its own degrees") {
    for (int s = 0; s < SCALE_LIST_COUNT; ++s) {
        for (float v : {0.f, 0.2f, 0.4f, 0.6f, 0.8f, 1.f}) {
            Quantizer fresh;                       // fresh per value: no hysteresis/slew carry-over
            fresh.init(48000.f);
            fresh.set_scale(SCALE_MASKS[s]);
            float semis = fresh.process(v) * 36.f;
            int k = static_cast<int>(semis + 0.5f);
            CHECK(std::fabs(semis - k) < 1e-4f);
            CHECK(((SCALE_MASKS[s] >> (k % 12)) & 1) == 1);
        }
    }
}

TEST_CASE("quantizer: hysteresis holds the note ~15 cents past the midpoint") {
    Quantizer q;
    q.init(48000.f);
    q.set_mode(QuantMode::Chrom);
    CHECK(q.process(17.0f / 36.f) == doctest::Approx(17.f / 36.f));
    // 17.55 is past the 17.5 midpoint but inside the hysteresis band -> hold
    CHECK(q.process(17.55f / 36.f) == doctest::Approx(17.f / 36.f));
    // 17.7 is clearly past -> switch
    CHECK(q.process(17.7f / 36.f) == doctest::Approx(18.f / 36.f));
    // coming back: 17.55 from above stays on 18 (symmetric band)
    CHECK(q.process(17.55f / 36.f) == doctest::Approx(18.f / 36.f));
}

TEST_CASE("quantizer: config change slews ~40 ms instead of clicking") {
    Quantizer q;
    q.init(48000.f);
    for (int i = 0; i < 100; ++i) q.process(0.5f);          // settled on 17/36
    q.set_root(1);                                          // target becomes 18/36
    float first = q.process(0.5f);
    CHECK(first > 17.f / 36.f);
    CHECK(first < 18.f / 36.f);                             // mid-slew, no jump
    float prev = first, last = first;
    for (int i = 0; i < 1920; ++i) {                        // 40 ms @ 48k
        last = q.process(0.5f);
        CHECK(last >= prev - 1e-6f);                        // monotonic ramp up
        prev = last;
    }
    CHECK(last == doctest::Approx(18.f / 36.f));
}

TEST_CASE("quantizer: switching to FREE is an instant passthrough") {
    Quantizer q;
    q.init(48000.f);
    for (int i = 0; i < 100; ++i) q.process(0.5f);
    q.set_mode(QuantMode::Free);
    CHECK(q.process(0.512345f) == 0.512345f);               // exact, no slew
}

TEST_CASE("quantizer: leaving FREE slews from the last raw output") {
    Quantizer q;
    q.init(48000.f);
    q.set_mode(QuantMode::Free);
    for (int i = 0; i < 100; ++i) q.process(0.5f);
    q.set_mode(QuantMode::Scale);                           // dorian -> 17/36
    float first = q.process(0.5f);
    CHECK(first < 0.5f);
    CHECK(first > 17.f / 36.f);                             // gliding down
    for (int i = 0; i < 1920; ++i) q.process(0.5f);
    CHECK(q.process(0.5f) == doctest::Approx(17.f / 36.f));
}

TEST_CASE("quantizer: slew length scales with the caller's interval") {
    // Called once per 96 samples, a 40 ms slew must still be 40 ms of audio
    // -- 1920 samples -- which is 20 calls, not 1920.
    //
    // Settling is detected by convergence, not by comparing against a fixed
    // value: the slewed output rises monotonically and then holds, so the
    // first post-change sample is a transient the output never revisits.
    // At root 0 and input 0.5 (= 18 semitones) the scale change moves the
    // nearest allowed note from 17 (dorian) to 18 (whole tone), so there is
    // a real distance to slew across.
    auto calls_to_settle = [](int interval) {
        Quantizer q;
        q.init(48000.f, interval);
        q.set_root(0);
        q.process(0.5f);                          // establish _last_out
        q.set_scale(SCALE_MASKS[SCALE_WHOLE]);    // on_change() arms the slew
        int calls = 0;
        float prev = q.process(0.5f);
        for (; calls < 5000; ++calls) {
            const float cur = q.process(0.5f);
            if (cur == prev) break;               // slew done, output holds
            prev = cur;
        }
        return calls;
    };

    CHECK(calls_to_settle(96) <= 25);    // ~20 control ticks, not ~1920
    CHECK(calls_to_settle(1)  > 100);    // default: still a sample-rate slew
}

// The masks are hand-written hex. A mistyped digit otherwise surfaces only as
// a melody that sounds slightly wrong, so state the semitones independently
// and rebuild the mask from them.
TEST_CASE("quantizer: masks match their documented semitones and names") {
    struct Row { int id; const char* name; int n; int semis[7]; };
    static const Row kRows[] = {
        { SCALE_AEOLIAN,   "Aeolian",        7, {0,2,3,5,7,8,10} },
        { SCALE_DORIAN,    "Dorian",         7, {0,2,3,5,7,9,10} },
        { SCALE_MIXO,      "Mixolydian",     7, {0,2,4,5,7,9,10} },
        { SCALE_LYDIAN,    "Lydian",         7, {0,2,4,6,7,9,11} },
        { SCALE_HIRAJOSHI, "Hirajoshi",      5, {0,2,3,7,8} },
        { SCALE_PYGMY,     "Pygmy",          5, {0,2,3,7,10} },
        { SCALE_MIN_PENT,  "Minor pent",     5, {0,3,5,7,10} },
        { SCALE_KUMOI,     "Kumoi",          5, {0,2,3,7,9} },
        { SCALE_MAJ_PENT,  "Major pent",     5, {0,2,4,7,9} },
        { SCALE_PHRYGIAN,  "Phrygian",       7, {0,1,3,5,7,8,10} },
        { SCALE_HIJAZ,     "Hijaz",          7, {0,1,4,5,7,8,10} },
        { SCALE_HARM_MIN,  "Harmonic minor", 7, {0,2,3,5,7,8,11} },
        { SCALE_WHOLE,     "Whole tone",     6, {0,2,4,6,8,10} },
    };
    CHECK(sizeof(kRows) / sizeof(kRows[0]) == static_cast<size_t>(SCALE_LIST_COUNT));

    for (const auto& r : kRows) {
        CAPTURE(r.name);
        uint16_t want = 0;
        for (int i = 0; i < r.n; ++i) want |= static_cast<uint16_t>(1u << r.semis[i]);
        CHECK(SCALE_MASKS[r.id] == want);
        CHECK((SCALE_MASKS[r.id] & 1u) == 1u);            // root always allowed
        CHECK((SCALE_MASKS[r.id] & ~0x0FFFu) == 0u);      // fits in 12 bits
        CHECK(std::string(SCALE_NAMES[r.id]) == std::string(r.name));
    }
}

// --- PULL, spec 2026-07-19 pull-chord-gravity ---

TEST_CASE("gravity: off is the old quantizer, value for value") {
    // The identity that ctrl_identity and wave_formant_sweep enforce at the
    // render level, asserted here where a failure names the input.
    Quantizer a, b;
    a.init(48000.f, 96); b.init(48000.f, 96);
    a.set_scale(SCALE_MASKS[SCALE_DORIAN]); b.set_scale(SCALE_MASKS[SCALE_DORIAN]);
    a.set_root(3);                          b.set_root(3);
    b.set_gravity(0x0000, true);            // a zero mask is not gravity
    for (int i = 0; i <= 100; ++i) {
        const float x = i / 100.f;
        CHECK(a.process(x) == b.process(x));   // exact, not Approx
    }
    CHECK_FALSE(b.gravity_on());
}

TEST_CASE("gravity: a bound note lands on a pitch class of the mask") {
    Quantizer q; q.init(48000.f, 96);
    q.set_scale(SCALE_MASKS[SCALE_DORIAN]);
    q.set_root(0);
    q.set_gravity(0x0044, true);            // pitch classes 2 and 6 only
    float v = 0.f;
    for (int i = 0; i < 200; ++i) v = q.process(0.5f);   // ride the slew out
    const int semis = static_cast<int>(v * Quantizer::SPAN_SEMIS + 0.5f);
    CHECK(((1u << (semis % 12)) & 0x0044u) != 0u);
}

TEST_CASE("gravity: the mask is absolute -- the root does not shift it") {
    // The scale mask is root-relative; this one is not, because it comes from
    // the sibling deck's sounding chord, which is already absolute.
    Quantizer a, b;
    a.init(48000.f, 96); b.init(48000.f, 96);
    a.set_root(0);  b.set_root(5);
    a.set_gravity(0x0044, true); b.set_gravity(0x0044, true);
    float va = 0.f, vb = 0.f;
    for (int i = 0; i < 200; ++i) { va = a.process(0.5f); vb = b.process(0.5f); }
    CHECK(va == vb);
}

TEST_CASE("gravity: FREE is not exempt while bound, and passthrough returns") {
    Quantizer q; q.init(48000.f, 96);
    q.set_mode(QuantMode::Free);
    q.set_scale(SCALE_MASKS[SCALE_DORIAN]);
    CHECK(q.process(0.3141f) == 0.3141f);         // free: raw
    q.set_gravity(0x0044, true);
    float v = 0.f;
    for (int i = 0; i < 200; ++i) v = q.process(0.3141f);
    CHECK(v != 0.3141f);                          // bound: quantized anyway
    const int semis = static_cast<int>(v * Quantizer::SPAN_SEMIS + 0.5f);
    CHECK(((1u << (semis % 12)) & 0x0044u) != 0u);
    q.set_gravity(0x0044, false);
    CHECK(q.process(0.3141f) == 0.3141f);         // released: raw again
}

TEST_CASE("gravity: a mask change slews over 20 calls (40 ms at 48k/96)") {
    // Measured 2026-08-22: the existing scale-change slew is exactly 20 calls
    // at kCtrlInterval 96. Gravity rides the same on_change() path.
    Quantizer q; q.init(48000.f, 96);
    q.set_root(0);
    q.set_gravity(0x0044, true);                  // classes 2, 6
    float v = 0.f;
    for (int i = 0; i < 200; ++i) v = q.process(0.5f);
    q.set_gravity(0x0088, true);                  // classes 3, 7
    int last_move = 0; float prev = v;
    for (int i = 1; i <= 200; ++i) {
        const float x = q.process(0.5f);
        if (x != prev) last_move = i;
        prev = x;
    }
    CHECK(last_move == 20);
}

TEST_CASE("gravity: a live retarget with glide_calls takes that long, on an S-curve") {
    // PULL glide (2026-11-10): a mask change under a note that stays bound
    // runs over glide_calls instead of the 20-call change slew, eased in and
    // out. 18 st sits between 2/6 and 3/7, so the bound note moves 1 st.
    Quantizer q; q.init(48000.f, 96);
    q.set_gravity(0x0044, true);                  // classes 2, 6
    float v = 0.f;
    for (int i = 0; i < 200; ++i) v = q.process(0.5f);
    q.set_gravity(0x0088, true, 200);             // classes 3, 7, 200-call glide
    std::vector<float> out;
    for (int i = 0; i < 300; ++i) out.push_back(q.process(0.5f));
    const float target = out.back();
    REQUIRE(target != v);
    int last_move = 0;
    for (int i = 1; i < 300; ++i) if (out[i] != out[i - 1]) last_move = i + 1;
    CHECK(last_move == 200);                      // not the 20-call slew
    // Eased: the first step is far smaller than a straight line's 1/200.
    const float span = std::fabs(target - v);
    CHECK(std::fabs(out[0] - v) < 0.1f * span / 200.f);
    // Halfway in, exactly half way (smoothstep is symmetric).
    CHECK(std::fabs(out[99] - (v + 0.5f * (target - v))) < 1e-5f);
}

TEST_CASE("gravity: binding or releasing never takes the long glide") {
    // glide_calls only applies to a LIVE retarget (bound before and after).
    // Binding a free note is the change slew, whatever glide_calls says.
    Quantizer q; q.init(48000.f, 96);
    float prev = 0.f;
    for (int i = 0; i < 200; ++i) prev = q.process(0.45f);
    q.set_gravity(0x0088, true, 200);             // bind: off -> on
    int last_move = 0;
    for (int i = 1; i <= 300; ++i) {
        const float x = q.process(0.45f);
        if (x != prev) last_move = i;
        prev = x;
    }
    CHECK(last_move == 20);
    CHECK_FALSE(q.long_glide_active());
}

TEST_CASE("gravity: end_long_glide cuts a long glide down to the change slew") {
    // Part calls this on every PITCH fire, so a new note is not dragged
    // through the rest of a PULL glide.
    Quantizer q; q.init(48000.f, 96);
    q.set_gravity(0x0044, true);
    for (int i = 0; i < 200; ++i) q.process(0.5f);
    q.set_gravity(0x0088, true, 1000);
    for (int i = 0; i < 10; ++i) q.process(0.5f);
    REQUIRE(q.long_glide_active());
    q.end_long_glide();
    CHECK_FALSE(q.long_glide_active());
    float prev = q.process(0.5f);
    int last_move = 0;
    for (int i = 2; i <= 300; ++i) {
        const float x = q.process(0.5f);
        if (x != prev) last_move = i;
        prev = x;
    }
    CHECK(last_move == 20);                       // arrived after 20 calls, not 990
}

TEST_CASE("quantizer: end_slew lands on the target, landed() names it early") {
    Quantizer q; q.init(48000.f, 96);              // 20 calls of slew
    q.set_mode(QuantMode::Chrom);
    q.process(12.f / 36.f);
    CHECK(q.landed() == doctest::Approx(12.f / 36.f));
    q.set_mode(QuantMode::Scale);
    q.set_scale(1u << 5);                          // one pitch class: 17
    const float mid = q.process(15.f / 36.f);
    CHECK(mid * 36.f < 13.f);                      // still near the old note
    CHECK(q.landed() == 17.f / 36.f);
    q.end_slew();
    CHECK(q.process(15.f / 36.f) == 17.f / 36.f);
    CHECK(q.process(15.f / 36.f) == 17.f / 36.f);  // and it stays there
}

TEST_CASE("quantizer: slew_step draws the running curve to any other target") {
    // Part moves the upper voices of a chord with it (Part::_control_tick).
    for (int glide : { 0, 300 }) {                 // the 40 ms slew, a long PULL glide
        CAPTURE(glide);
        Quantizer q; q.init(48000.f, 96);
        q.set_mode(QuantMode::Chrom);
        q.set_gravity(1u << 0, true);
        q.process(12.f / 36.f);
        CHECK(q.slew_step() == 1.f);
        for (int i = 0; i < 40; ++i) q.process(12.f / 36.f);
        CHECK(q.slew_step() == 1.f);
        q.set_gravity(1u << 5, true, glide);       // 12 -> 17
        float voice = 100.f;                       // to 50, on the same curve
        int calls = 0;
        do {
            const float root = q.process(15.f / 36.f) * 36.f;
            voice += (50.f - voice) * q.slew_step();
            CHECK(voice == doctest::Approx(100.f - 10.f * (root - 12.f)).epsilon(0.001));
            ++calls;
        } while (q.slew_step() < 1.f && calls < 1000);
        CHECK(calls == (glide ? glide : 20));
        CHECK(voice == 50.f);
    }
    // A note of its own cuts a long glide short: the share starts over with it.
    Quantizer q; q.init(48000.f, 96);
    q.set_mode(QuantMode::Chrom);
    q.set_gravity(1u << 0, true);
    for (int i = 0; i < 40; ++i) q.process(12.f / 36.f);
    q.set_gravity(1u << 5, true, 300);
    for (int i = 0; i < 200; ++i) q.process(15.f / 36.f);
    q.end_long_glide();
    q.process(15.f / 36.f);
    CHECK(q.slew_step() == doctest::Approx(0.05f));    // 1 of 20 calls
}

TEST_CASE("quantizer: a slew lands on the note itself, to the bit") {
    // A chord tone exactly on the edge of the span folds by an octave as soon
    // as the root misses its note by a rounding error, on the landing call too.
    for (int from = -12; from <= 36; ++from)
        for (int to = -12; to <= 36; ++to) {
            Quantizer q; q.init(48000.f, 96);
            q.set_mode(QuantMode::Chrom);
            const int floor = Quantizer::NOTE_FLOOR_SEMIS;
            q.process(static_cast<float>(from) / 36.f, floor);
            q.set_mode(QuantMode::Scale);
            q.set_scale(0x0FFF);                   // every note, so only the slew acts
            float out = 0.f;
            for (int i = 0; i < 20; ++i) out = q.process(static_cast<float>(to) / 36.f, floor);
            CAPTURE(from); CAPTURE(to);
            CHECK(out == static_cast<float>(to) / 36.f);
        }
}
