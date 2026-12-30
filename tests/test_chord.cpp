#include <doctest/doctest.h>
#include <algorithm>
#include <cmath>
#include <initializer_list>
#include "pitch/chord.h"
using namespace spky;

namespace {
constexpr uint16_t DORIAN  = SCALE_MASKS[SCALE_DORIAN];
constexpr uint16_t MINPENT = SCALE_MASKS[SCALE_MIN_PENT];
// collect built semis, sorted ascending
static int semis(const float* out, int n, float* dst) {
    for (int i = 0; i < n; ++i) dst[i] = out[i] * 36.f;
    for (int i = 0; i < n; ++i)
        for (int j = i + 1; j < n; ++j)
            if (dst[j] < dst[i]) { float t = dst[i]; dst[i] = dst[j]; dst[j] = t; }
    return n;
}
} // namespace

TEST_CASE("chord: COLOR 0 is a single, bit-exact root passthrough") {
    ChordBuilder cb; cb.init();
    cb.set_color(0.f);
    float out[ChordBuilder::kMaxNotes];
    CHECK(cb.build(0.31f, DORIAN, 0, out) == 1);
    CHECK(out[0] == 0.31f);                       // exact, not Approx (invariant)
    CHECK(cb.apply(0.77f, DORIAN, 0, out) == 1);
    CHECK(out[0] == 0.77f);
}

TEST_CASE("chord: COLOR zones give 1/2/3/4 notes") {
    ChordBuilder cb; cb.init();
    float out[ChordBuilder::kMaxNotes];
    cb.set_color(0.f);    CHECK(cb.note_count() == 1);
    cb.set_color(0.25f);  CHECK(cb.note_count() == 2);
    cb.set_color(0.5f);   CHECK(cb.note_count() == 3);
    cb.set_color(0.75f);  CHECK(cb.note_count() == 4);
    cb.set_color(0.95f);  CHECK(cb.note_count() == 4);
    (void)out;
}

TEST_CASE("chord: zone edges carry hysteresis") {
    ChordBuilder cb; cb.init();
    cb.set_color(0.124f); CHECK(cb.note_count() == 1);
    cb.set_color(0.130f); CHECK(cb.note_count() == 1);   // below edge + kHyst
    cb.set_color(0.150f); CHECK(cb.note_count() == 2);   // committed
    cb.set_color(0.110f); CHECK(cb.note_count() == 2);   // above edge - kHyst: holds
    cb.set_color(0.100f); CHECK(cb.note_count() == 1);   // released
}

TEST_CASE("chord: dorian quality is emergent — minor tonic, major IV") {
    ChordBuilder cb; cb.init();
    cb.set_color(0.5f);                                   // triad zone
    float out[ChordBuilder::kMaxNotes], s[ChordBuilder::kMaxNotes];
    // tonic: root at semi 12 (degree 0). Ladder: fifth an octave down, root, third.
    int n = cb.build(12.f / 36.f, DORIAN, 0, out);
    REQUIRE(n == 3);
    semis(out, n, s);
    CHECK(s[0] == doctest::Approx(7.f));                  // fifth below (12+7-12)
    CHECK(s[1] == doctest::Approx(12.f));
    CHECK(s[2] == doctest::Approx(15.f));                 // MINOR third (+3)
    // IV: root at semi 17 (degree 5) -> major third (+4), perfect fifth (+7)
    ChordBuilder cb2; cb2.init(); cb2.set_color(0.5f);
    n = cb2.build(17.f / 36.f, DORIAN, 0, out);
    REQUIRE(n == 3);
    semis(out, n, s);
    CHECK(s[0] == doctest::Approx(12.f));                 // 17+7-12
    CHECK(s[1] == doctest::Approx(17.f));
    CHECK(s[2] == doctest::Approx(21.f));                 // MAJOR third (+4)
}

TEST_CASE("chord: pentatonic stacks go quartal") {
    ChordBuilder cb; cb.init();
    cb.set_color(0.5f);
    float out[ChordBuilder::kMaxNotes], s[ChordBuilder::kMaxNotes];
    // min pent {0,3,5,7,10}: "third" (2 walk steps up from 12) = 17 -> a FOURTH
    int n = cb.build(12.f / 36.f, MINPENT, 0, out);
    REQUIRE(n == 3);
    semis(out, n, s);
    CHECK(s[2] == doctest::Approx(17.f));                 // +5, quartal color
}

TEST_CASE("chord: ninth zone swaps the fifth slot for the ninth") {
    float out[ChordBuilder::kMaxNotes], s[ChordBuilder::kMaxNotes];
    ChordBuilder cb; cb.init();
    cb.set_color(0.75f);                                  // 7th zone: has fifth-down
    int n = cb.build(12.f / 36.f, DORIAN, 0, out);
    REQUIRE(n == 4);
    semis(out, n, s);
    CHECK(s[0] == doctest::Approx(7.f));                  // fifth an octave down
    ChordBuilder cb2; cb2.init();
    cb2.set_color(0.95f);                                 // ninth zone
    n = cb2.build(12.f / 36.f, DORIAN, 0, out);
    REQUIRE(n == 4);
    semis(out, n, s);
    // no fifth-down anymore; ninth (+14 over the root) is in the set
    CHECK(s[0] == doctest::Approx(12.f));
    bool has_ninth = false;
    for (int i = 0; i < n; ++i) if (std::fabs(s[i] - 26.f) < 0.01f) has_ninth = true;
    CHECK(has_ninth);
}

TEST_CASE("chord: voice-leading minimizes movement on a root change") {
    ChordBuilder cb; cb.init();
    cb.set_color(0.5f);
    float out[ChordBuilder::kMaxNotes], s[ChordBuilder::kMaxNotes];
    cb.build(12.f / 36.f, DORIAN, 0, out);        // tonic lay: {7,12,15}
    int n = cb.build(17.f / 36.f, DORIAN, 0, out); // IV — nominal would be {12,17,21}
    REQUIRE(n == 3);
    semis(out, n, s);
    // minimal-movement lay pulls the third down an octave: {9,12,17}
    // (cost 4 vs nominal's 8; 12 is a held common tone)
    CHECK(s[0] == doctest::Approx(9.f));
    CHECK(s[1] == doctest::Approx(12.f));
    CHECK(s[2] == doctest::Approx(17.f));
}

TEST_CASE("chord: the root slot is never octave-displaced") {
    ChordBuilder cb; cb.init();
    cb.set_color(0.95f);
    float out[ChordBuilder::kMaxNotes];
    for (float r : { 4.f, 12.f, 19.f, 30.f }) {
        int n = cb.build(r / 36.f, DORIAN, 0, out);
        CHECK(out[0] == doctest::Approx(r / 36.f));   // slot 0 == root, always
        (void)n;
    }
}

TEST_CASE("chord: apply follows the root without re-laying") {
    ChordBuilder cb; cb.init();
    cb.set_color(0.5f);
    float out[ChordBuilder::kMaxNotes], s[ChordBuilder::kMaxNotes];
    cb.build(12.f / 36.f, DORIAN, 0, out);        // latches {-5, 0, +3}
    int n = cb.apply(13.f / 36.f, DORIAN, 0, out);
    REQUIRE(n == 3);
    semis(out, n, s);
    CHECK(s[0] == doctest::Approx(8.f));
    CHECK(s[1] == doctest::Approx(13.f));
    CHECK(s[2] == doctest::Approx(16.f));
}

TEST_CASE("chord: COLOR growth/shrink is incremental — old slots keep their lay") {
    ChordBuilder cb; cb.init();
    cb.set_color(0.5f);
    float out[ChordBuilder::kMaxNotes];
    cb.build(12.f / 36.f, DORIAN, 0, out);
    const float slot1 = out[1], slot2 = out[2];
    cb.set_color(0.75f);                           // grow to 4 without a trigger
    int n = cb.apply(12.f / 36.f, DORIAN, 0, out);
    REQUIRE(n == 4);
    CHECK(out[1] == doctest::Approx(slot1));       // surviving slots untouched
    CHECK(out[2] == doctest::Approx(slot2));
    cb.set_color(0.2f);                            // shrink to 2
    n = cb.apply(12.f / 36.f, DORIAN, 0, out);
    REQUIRE(n == 2);
    CHECK(out[1] == doctest::Approx(slot1));
}

TEST_CASE("chord: every tone stays inside the 36-semi contract") {
    ChordBuilder cb; cb.init();
    cb.set_color(0.95f);
    float out[ChordBuilder::kMaxNotes];
    for (float r : { 0.f, 1.f, 34.f, 36.f }) {
        int n = cb.build(r / 36.f, DORIAN, 0, out);
        for (int i = 0; i < n; ++i) {
            CHECK(out[i] >= 0.f);
            CHECK(out[i] <= 1.f);
        }
    }
}

TEST_CASE("chord: fully deterministic — same input sequence, same output") {
    ChordBuilder a, b; a.init(); b.init();
    float oa[ChordBuilder::kMaxNotes], ob[ChordBuilder::kMaxNotes];
    const float roots[] = { 12.f, 17.f, 14.f, 22.f, 9.f };
    const float colors[] = { 0.3f, 0.55f, 0.8f, 0.95f, 0.6f };
    for (int k = 0; k < 5; ++k) {
        a.set_color(colors[k]); b.set_color(colors[k]);
        int na = a.build(roots[k] / 36.f, DORIAN, 0, oa);
        int nb = b.build(roots[k] / 36.f, DORIAN, 0, ob);
        REQUIRE(na == nb);
        for (int i = 0; i < na; ++i) CHECK(oa[i] == ob[i]);   // exact
    }
}

TEST_CASE("chord: FREE-style off-grid root keeps its detune character") {
    ChordBuilder cb; cb.init();
    cb.set_color(0.5f);
    float out[ChordBuilder::kMaxNotes], s[ChordBuilder::kMaxNotes];
    // root 12.4 semis is off-grid; intervals come from the nearest on-grid
    // reference (12) but ride on the REAL root (spec §3 FREE rule)
    int n = cb.build(12.4f / 36.f, DORIAN, 0, out);
    REQUIRE(n == 3);
    CHECK(out[0] == doctest::Approx(12.4f / 36.f));
    semis(out, n, s);
    CHECK(s[2] == doctest::Approx(15.4f));         // third rides the offset
}

TEST_CASE("chord: a root below 0 is struck with its own chord, not with the chord on 0") {
    // A note deck's melody reaches NOTE_FLOOR_SEMIS. build() laid the chord
    // with that floor but handed out the tones without it: the upper tones sat
    // on 0 while the root stayed where it was, up to an octave below. A STEP
    // voice latches what build() hands out, so the wrong chord rang for the
    // whole note (2026-12-30).
    const int kFloor = Quantizer::NOTE_FLOOR_SEMIS;
    const int kRoot  = 7;                          // E, the ROOT knob's left stop
    for (float color : { 0.25f, 0.5f, 0.75f, 0.95f })
        for (int r = kFloor; r <= 0; ++r) {
            if (!ChordBuilder::allowed(r, DORIAN, kRoot)) continue;
            ChordBuilder cb; cb.init();
            cb.set_color(color);
            float struck[ChordBuilder::kMaxNotes], held[ChordBuilder::kMaxNotes];
            const float root = static_cast<float>(r) / 36.f;
            const int n = cb.build(root, DORIAN, kRoot, struck, kFloor);
            REQUIRE(cb.apply(root, DORIAN, kRoot, held, kFloor) == n);
            for (int i = 0; i < n; ++i) {
                CAPTURE(r); CAPTURE(color); CAPTURE(i);
                const int s = static_cast<int>(std::lround(struck[i] * 36.f));
                CHECK(ChordBuilder::allowed(s, DORIAN, kRoot));
                CHECK(struck[i] == held[i]);       // the strike is what the surface holds
            }
        }
}

TEST_CASE("chord: a held chord takes the quality of the degree its root moves to") {
    ChordBuilder cb; cb.init();
    cb.set_color(0.5f);
    float out[ChordBuilder::kMaxNotes], s[ChordBuilder::kMaxNotes];
    cb.build(12.f / 36.f, DORIAN, 0, out);         // C minor, laid {7, 12, 15}
    int n = cb.apply(17.f / 36.f, DORIAN, 0, out); // the IV: major, same lay
    REQUIRE(n == 3);
    semis(out, n, s);
    CHECK(s[0] == doctest::Approx(12.f));
    CHECK(s[1] == doctest::Approx(17.f));
    CHECK(s[2] == doctest::Approx(21.f));          // A; the old intervals gave Ab
    for (float color : { 0.25f, 0.5f, 0.75f, 0.95f })
        for (int r = 0; r <= 36; ++r) {
            if (!ChordBuilder::allowed(r, DORIAN, 0)) continue;
            ChordBuilder c2; c2.init();
            c2.set_color(color);
            c2.build(12.f / 36.f, DORIAN, 0, out);
            n = c2.apply(static_cast<float>(r) / 36.f, DORIAN, 0, out);
            for (int i = 0; i < n; ++i) {
                CAPTURE(r); CAPTURE(color); CAPTURE(i);
                CHECK(ChordBuilder::allowed(static_cast<int>(std::lround(out[i] * 36.f)), DORIAN, 0));
            }
        }
}

TEST_CASE("chord: a slot that left and came back does not keep its old octave") {
    ChordBuilder cb; cb.init();
    float out[ChordBuilder::kMaxNotes];
    // Two chords, so that the lay search has moved a slot off its nominal octave.
    cb.set_color(0.75f);
    cb.build(12.f / 36.f, DORIAN, 0, out);
    cb.build(21.f / 36.f, DORIAN, 0, out);
    const float laid = out[3];
    cb.set_color(0.5f);  cb.apply(21.f / 36.f, DORIAN, 0, out);
    cb.set_color(0.75f); cb.apply(21.f / 36.f, DORIAN, 0, out);
    const float regrown = out[3];
    REQUIRE(std::fabs(laid - regrown) * 36.f == doctest::Approx(12.f));   // the setup bites
    REQUIRE(cb.apply(22.f / 36.f, DORIAN, 0, out) == 4);
    // One degree up is one or two semitones, never an octave.
    CHECK(std::fabs(out[3] - regrown) * 36.f < 3.f);
}

TEST_CASE("chord: a held chord is respelled when only the scale or the root turns") {
    ChordBuilder cb; cb.init();
    cb.set_color(0.5f);
    float out[ChordBuilder::kMaxNotes], s[ChordBuilder::kMaxNotes];
    cb.build(12.f / 36.f, DORIAN, 0, out);         // C minor {7, 12, 15}
    int n = cb.apply(12.f / 36.f, SCALE_MASKS[SCALE_LYDIAN], 0, out);
    REQUIRE(n == 3);
    semis(out, n, s);
    CHECK(s[2] == doctest::Approx(16.f));          // the scale turned: a major third
    cb.build(12.f / 36.f, DORIAN, 0, out);
    n = cb.apply(12.f / 36.f, DORIAN, 10, out);    // C is the second degree of Bb Dorian
    REQUIRE(n == 3);
    semis(out, n, s);
    CHECK(s[2] == doctest::Approx(15.f));
    n = cb.apply(12.f / 36.f, DORIAN, 7, out);     // ... and the fourth of G Dorian: major
    semis(out, n, s);
    CHECK(s[2] == doctest::Approx(16.f));
}

TEST_CASE("chord: a held chord keeps its lay when its root moves a step") {
    // Each slot stays in the octave the lay search gave it, so one degree up is
    // one or two semitones in every voice and never an octave.
    int displaced = 0;
    for (int from = 0; from <= 24; ++from)
        for (int to = 0; to <= 24; ++to) {
            if (!ChordBuilder::allowed(from, DORIAN, 0) || !ChordBuilder::allowed(to, DORIAN, 0))
                continue;
            ChordBuilder cb; cb.init();
            cb.set_color(0.75f);
            float a[ChordBuilder::kMaxNotes], b[ChordBuilder::kMaxNotes];
            cb.build(static_cast<float>(from) / 36.f, DORIAN, 0, a);
            const int n = cb.build(static_cast<float>(to) / 36.f, DORIAN, 0, a);
            for (int i = 1; i < n; ++i)
                displaced += std::fabs(a[i] - a[0]) * 36.f > 12.f;
            const int up = ChordBuilder::up(to, DORIAN, 0);
            if (std::max({ a[1], a[2], a[3] }) * 36.f > 33.f) continue;   // would fold at the top
            REQUIRE(cb.apply(static_cast<float>(up) / 36.f, DORIAN, 0, b) == n);
            for (int i = 0; i < n; ++i) {
                CAPTURE(from); CAPTURE(to); CAPTURE(i);
                CHECK(std::fabs(b[i] - a[i]) * 36.f < 3.f);
            }
        }
    REQUIRE(displaced > 0);                        // the lay did displace slots
}

TEST_CASE("chord: the slot that turns from fifth to ninth starts in its own octave") {
    // The octave belonged to the fifth. The ninth is laid where it is spelled,
    // above the root, whatever the lay had done to the fifth before.
    int moved_fifths = 0;
    for (int from = 0; from <= 20; ++from)
        for (int to = 0; to <= 20; ++to) {
            if (!ChordBuilder::allowed(from, DORIAN, 0) || !ChordBuilder::allowed(to, DORIAN, 0))
                continue;
            ChordBuilder cb; cb.init();
            cb.set_color(0.75f);
            float out[ChordBuilder::kMaxNotes];
            cb.build(static_cast<float>(from) / 36.f, DORIAN, 0, out);
            cb.build(static_cast<float>(to) / 36.f, DORIAN, 0, out);
            moved_fifths += out[1] > out[0];       // nominal: below the root
            cb.set_color(1.f);
            cb.apply(static_cast<float>(to) / 36.f, DORIAN, 0, out);
            const int ninth = ChordBuilder::stack_tone(to, 4, DORIAN, 0);
            CAPTURE(from); CAPTURE(to);
            CHECK(std::lround(out[1] * 36.f) == ninth);
        }
    REQUIRE(moved_fifths > 0);
}

TEST_CASE("chord: a sliding root does not flicker between two spellings") {
    ChordBuilder cb; cb.init();
    cb.set_color(0.5f);
    float out[ChordBuilder::kMaxNotes];
    cb.build(12.f / 36.f, DORIAN, 0, out);
    int flips = 0;
    float third = (out[2] - out[0]) * 36.f;
    for (int i = 0; i < 200; ++i) {                // around the 14 | 15 midpoint
        const float root = 14.5f + 0.1f * std::sin(static_cast<float>(i) * 0.7f);
        cb.apply(root / 36.f, DORIAN, 0, out);
        const float now = (out[2] - out[0]) * 36.f;
        flips += std::fabs(now - third) > 0.5f;
        third = now;
    }
    CHECK(flips <= 1);
    cb.apply(15.f / 36.f, DORIAN, 0, out);         // on the note it is that note's chord
    CHECK((out[2] - out[0]) * 36.f == doctest::Approx(4.f));
}
