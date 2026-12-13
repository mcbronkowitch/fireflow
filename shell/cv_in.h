#pragma once
// The eight MOD jacks of the Rev A board, from raw ADC words to what the
// control law takes (control::Options::cv): knob travel per deck and jack,
// +-1 = +-5 V = the knob's whole range. No hardware type in here, so
// tests/test_cv_in.cpp runs it on the desktop.
//
// Hard-wired since 2026-12-12: MOD1..MOD4 = FILT, TIMB, DEC, LVL per deck
// (control::CvJack, control/control_law.h).
//
// NOT measured on a board yet: the sign, the open-jack offset and the noise
// are libDaisy's and the datasheet's word, not a capture. The three constants
// below are sized from that word. Bring-up owes a reading of an open jack and
// of +5 V / -5 V on each of the eight (docs/hardware/reva-bring-up.md 7.9).
#include <cmath>
#include <cstdint>
#include "control/control_law.h"

namespace shell {

inline constexpr int kCvChannels = 8;

// DMA index -> jack. The ADC order is the pin list main.cpp re-initialises
// (adc_use_measured_sampling_time(): C5 C4 C3 C2 C9 C8 C6 C7, repeated from
// daisy_patch_sm.cpp:303-311 -- NOT CV_1..CV_8 in enum order from index 4
// on); the nets are Rev A's (hardware/reva/blocks.py: C5..C2 = MOD1..4_A,
// C6..C9 = MOD1..4_B).
struct CvSlot { uint8_t deck, jack; };
inline constexpr CvSlot kCvSlot[kCvChannels] = {
    {0, 0}, {0, 1}, {0, 2}, {0, 3},     // C5 MOD1_A  C4 MOD2_A  C3 MOD3_A  C2 MOD4_A
    {1, 3}, {1, 2}, {1, 0}, {1, 1},     // C9 MOD4_B  C8 MOD3_B  C6 MOD1_B  C7 MOD2_B
};

// One raw word as volts over 5: the Patch Submodule's CV stage is bipolar and
// inverting, mid scale is 0 V (AnalogControl::InitBipolarCv, hid/ctrl.cpp --
// the same arithmetic, without its filter, which nothing in shell/ runs).
inline float cv_from_raw(uint16_t raw)
{
    return (0.5f - static_cast<float>(raw) / 65536.0f) * 2.0f;
}

// Per block, towards the new reading. 0.5 at the board's 500 Hz block rate is
// a time constant of about 3 ms.
inline constexpr float kCvSmooth = 0.5f;
// An open jack must be exactly 0: the law then sends what it sent before the
// jacks existed, and its sent-value cache stays quiet. 0.02 = 100 mV of
// offset and noise allowed around 0 V; the travel is rescaled off the zone's
// edge, so a CV enters from 0 and +-5 V still reaches +-1.
inline constexpr float kCvDead = 0.02f;
// A value is handed on only once it has moved this far from the one last
// handed on. A patched but still voltage then costs no setter calls; 1/512 of
// the travel is about 20 mV.
inline constexpr float kCvStep = 1.0f / 512.0f;

inline float cv_dead_zone(float v)
{
    const float m = std::fabs(v);
    if(m <= kCvDead) return 0.0f;
    const float out = (m - kCvDead) / (1.0f - kCvDead);
    return v < 0.0f ? -(out > 1.0f ? 1.0f : out) : (out > 1.0f ? 1.0f : out);
}

struct CvIn
{
    float smooth[kCvChannels] = {};
    float held[kCvChannels]   = {};

    // raw: the eight DMA words in ADC order. out: this block's values in the
    // law's layout. Zero is handed on at once (a pulled cable, a CV crossing
    // 0 V); everything else waits for kCvStep.
    void step(const uint16_t raw[kCvChannels], float out[2][control::CV_COUNT])
    {
        for(int i = 0; i < kCvChannels; ++i)
        {
            smooth[i] += kCvSmooth * (cv_from_raw(raw[i]) - smooth[i]);
            const float v = cv_dead_zone(smooth[i]);
            if(v == 0.0f || std::fabs(v - held[i]) >= kCvStep) held[i] = v;
            out[kCvSlot[i].deck][kCvSlot[i].jack] = held[i];
        }
    }
};

} // namespace shell
