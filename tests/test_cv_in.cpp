// shell/cv_in.h: the Rev A MOD jacks from raw ADC words to the control law's
// knob travel. Host-side; the board's own readings are bring-up's.
#include <doctest/doctest.h>
#include <cmath>
#include <cstdint>
#include "../shell/cv_in.h"

using namespace shell;

namespace {
constexpr uint16_t kMid = 32768;
// The raw word for v volts-over-5 through the inverting stage.
uint16_t raw_of(float v) { return static_cast<uint16_t>(std::lround((0.5f - v * 0.5f) * 65536.0f)); }

struct Rig {
    CvIn cv; uint16_t raw[kCvChannels]; float out[2][control::CV_COUNT] = {};
    Rig() { for (auto& r : raw) r = kMid; }
    void settle(int blocks = 64) { for (int i = 0; i < blocks; ++i) cv.step(raw, out); }
};
}

TEST_CASE("cv_in: the stage inverts, mid scale is 0 V, the rails are +-5 V") {
    CHECK(cv_from_raw(kMid) == 0.f);
    CHECK(cv_from_raw(0) == 1.f);                       // +5 V
    CHECK(std::fabs(cv_from_raw(65535) + 1.f) < 1e-4f);
}

TEST_CASE("cv_in: every ADC index lands on its own deck and jack") {
    // Pin order C5 C4 C3 C2 C9 C8 C6 C7 against Rev A's nets.
    const int want[kCvChannels][2] = {
        {0, control::CV_FILT}, {0, control::CV_TIMB}, {0, control::CV_DEC}, {0, control::CV_LVL},
        {1, control::CV_LVL},  {1, control::CV_DEC},  {1, control::CV_FILT}, {1, control::CV_TIMB}};
    for (int i = 0; i < kCvChannels; ++i) {
        Rig r;
        r.raw[i] = raw_of(0.5f);
        r.settle();
        for (int p = 0; p < 2; ++p)
            for (int j = 0; j < control::CV_COUNT; ++j) {
                const bool hit = p == want[i][0] && j == want[i][1];
                CAPTURE(i); CAPTURE(p); CAPTURE(j);
                if (hit) CHECK(r.out[p][j] > 0.4f);
                else     CHECK(r.out[p][j] == 0.f);
            }
    }
}

TEST_CASE("cv_in: an open jack is exactly 0, offset and noise included") {
    Rig r;
    // 60 mV of offset and +-20 mV of noise: inside the 100 mV zone.
    for (int b = 0; b < 200; ++b) {
        for (int i = 0; i < kCvChannels; ++i)
            r.raw[i] = raw_of(0.012f + ((b + i) % 2 ? 0.004f : -0.004f));
        r.cv.step(r.raw, r.out);
        for (int p = 0; p < 2; ++p)
            for (int j = 0; j < control::CV_COUNT; ++j) CHECK(r.out[p][j] == 0.f);
    }
}

TEST_CASE("cv_in: the travel starts at the zone's edge and reaches both stops") {
    Rig r;
    r.raw[0] = raw_of(kCvDead + 0.01f); r.settle();
    // absolute bounds: the hand-on step leaves up to kCvStep
    CHECK(std::fabs(r.out[0][control::CV_FILT] - 0.01f / (1.f - kCvDead)) < kCvStep * 1.1f);
    CHECK(r.out[0][control::CV_FILT] > 0.f);
    r.raw[0] = 0; r.settle();                                   // +5 V
    CHECK(std::fabs(r.out[0][control::CV_FILT] - 1.f) < kCvStep * 1.1f);
    r.raw[0] = 65535; r.settle();                               // -5 V
    CHECK(std::fabs(r.out[0][control::CV_FILT] + 1.f) < kCvStep * 1.1f);
}

TEST_CASE("cv_in: a still voltage hands on one value, a pulled cable hands on 0") {
    Rig r;
    r.raw[2] = raw_of(0.4f); r.settle();
    const float held = r.out[0][control::CV_DEC];
    CHECK(std::fabs(held - 0.38f / (1.f - kCvDead)) < kCvStep * 1.1f);
    // +-3 mV of noise around it: nothing new is handed on.
    for (int b = 0; b < 200; ++b) {
        r.raw[2] = raw_of(0.4f + (b % 2 ? 0.0006f : -0.0006f));
        r.cv.step(r.raw, r.out);
        CHECK(r.out[0][control::CV_DEC] == held);
    }
    // A real move is followed.
    r.raw[2] = raw_of(0.45f); r.settle();
    CHECK(r.out[0][control::CV_DEC] > held + 0.04f);
    // The cable comes out: exactly 0, not the last step short of it.
    r.raw[2] = kMid; r.settle();
    CHECK(r.out[0][control::CV_DEC] == 0.f);
}
