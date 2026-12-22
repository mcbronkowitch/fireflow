#pragma once
#include <cmath>
#include <cstdint>
#include "mod/rng.h"
#include "util/math.h"
#include "zap/zap_config.h"
#include "zap/zap_law.h"

namespace spky {

enum ZapParam {
    ZP_F0 = 0,    // Hz the pitch envelope lands on. BLIP: Hz at a 311.13 Hz note
    ZP_SWEEP,     // pitch envelope depth, semitones above F0 at the strike
    ZP_SWEEP_T,   // its time constant, s
    ZP_RATIO,     // osc 2 : osc 1
    ZP_FM,        // phase modulation index, cycles
    ZP_FM_T,      // its decay time constant, s
    ZP_AM,        // 0 dry .. 1 ring modulation by osc 2
    ZP_SHAPE,     // 0 sine .. 1 soft square
    ZP_NOISE,     // 0 tone .. 1 noise
    ZP_CLICK,     // transient level
    ZP_HPF,       // Hz, one pole, on the whole hit
    ZP_ATT,       // s
    ZP_HOLD,      // s
    ZP_DEC,       // s to -60 dB (curve 1) or to zero (curve 0)
    ZP_CURVE,     // 0 linear .. 1 exponential decay
    ZP_BURST_T,   // s between burst strikes
    ZP_LEVEL,
    ZP_PAN,       // -1..1
    ZP_COUNT
};

struct ZapSound {
    float   p[ZP_COUNT];
    uint8_t burst;        // extra strikes after the first (0..3)
};

// How each parameter moves, for banks, mutation and morph alike. Log
// parameters move in octaves, linear ones in their own unit.
struct ZapParamLaw { bool log; float mut; };
constexpr ZapParamLaw kZapLaw[ZP_COUNT] = {
    {true,  0.08f},   // F0       +-1 semitone at full mutation
    {false, 6.f},     // SWEEP
    {true,  0.7f},    // SWEEP_T
    {true,  0.25f},   // RATIO
    {false, 0.20f},   // FM
    {true,  0.7f},    // FM_T
    {false, 0.20f},   // AM
    {false, 0.20f},   // SHAPE
    {false, 0.12f},   // NOISE
    {false, 0.30f},   // CLICK
    {true,  0.4f},    // HPF
    {true,  0.5f},    // ATT
    {true,  0.4f},    // HOLD
    {true,  0.8f},    // DEC
    {false, 0.15f},   // CURVE
    {true,  0.3f},    // BURST_T
    {true,  0.15f},   // LEVEL
    {false, 0.25f},   // PAN
};

// The category's fence, applied after bank and mutation. Lo/hi per family for
// the parameters that decide what a hit IS. Widened 2026-12-22 for the themed
// banks; zapkit refuses a kit with a sound outside.
struct ZapFence { float f0_lo, f0_hi, noise_hi, hpf_lo, hpf_hi, sweep_hi, sweep_t_hi, ratio_hi, fm_hi; };
constexpr ZapFence kZapFence[zap_cfg::kFamilies] = {
    {  34.f,  100.f, .10f,   20.f,    40.f, 48.f, .080f, 3.0f, 0.60f},
    { 140.f, 2400.f, .95f,  120.f,  3000.f, 36.f, .080f, 5.0f, 1.20f},
    {3000.f, 9500.f, .90f, 3000.f,  8000.f, 24.f, .050f, 5.0f, 1.60f},
    { 155.f, 3800.f, .20f,   60.f,   600.f, 60.f, .100f, 8.0f, 1.20f},
};

inline float zap_move(int i, float base, float d) {
    return kZapLaw[i].log ? base * std::pow(2.f, d) : base + d;
}

// Cold and out of line: once or twice per hit, and compiled for size.
__attribute__((noinline, cold)) inline void zap_fence(int family, ZapSound& s) {
    const ZapFence& f = kZapFence[family];
    s.p[ZP_F0]      = clampf(s.p[ZP_F0], f.f0_lo, f.f0_hi);
    s.p[ZP_NOISE]   = clampf(s.p[ZP_NOISE], 0.f, f.noise_hi);
    s.p[ZP_HPF]     = clampf(s.p[ZP_HPF], f.hpf_lo, f.hpf_hi);
    s.p[ZP_SWEEP]   = clampf(s.p[ZP_SWEEP], -24.f, f.sweep_hi);
    s.p[ZP_SWEEP_T] = clampf(s.p[ZP_SWEEP_T], .001f, f.sweep_t_hi);
    s.p[ZP_RATIO]   = clampf(s.p[ZP_RATIO], .25f, f.ratio_hi);
    s.p[ZP_FM]      = clampf(s.p[ZP_FM], 0.f, f.fm_hi);
    s.p[ZP_FM_T]    = clampf(s.p[ZP_FM_T], .001f, .3f);
    s.p[ZP_AM]      = clampf(s.p[ZP_AM], 0.f, 1.f);
    s.p[ZP_SHAPE]   = clampf(s.p[ZP_SHAPE], 0.f, 1.f);
    s.p[ZP_CLICK]   = clampf(s.p[ZP_CLICK], 0.f, 1.f);
    s.p[ZP_ATT]     = clampf(s.p[ZP_ATT], .0001f, .1f);
    s.p[ZP_HOLD]    = clampf(s.p[ZP_HOLD], 0.f, .2f);
    s.p[ZP_DEC]     = clampf(s.p[ZP_DEC], .004f, 3.f);
    s.p[ZP_CURVE]   = clampf(s.p[ZP_CURVE], 0.f, 1.f);
    s.p[ZP_BURST_T] = clampf(s.p[ZP_BURST_T], .004f, .08f);
    s.p[ZP_LEVEL]   = clampf(s.p[ZP_LEVEL], 0.f, 1.2f);
    s.p[ZP_PAN]     = clampf(s.p[ZP_PAN], -1.f, 1.f);
}

// COLOR's morph: each slot leans towards a partner. The fence is applied
// afterwards with the slot's own family, so a morphed kick is still a kick.
constexpr uint8_t kZapPartner[zap_cfg::kSlots] = { 2, 5, 10,  4, 7, 9,  5, 8, 11,  10, 2, 8 };

inline void zap_morph(ZapSound& a, const ZapSound& b, float t) {
    if (t <= 0.f) return;
    for (int i = 0; i < ZP_COUNT; ++i) {
        if (kZapLaw[i].log && a.p[i] > 0.f && b.p[i] > 0.f)
            a.p[i] *= std::pow(b.p[i] / a.p[i], t);
        else
            a.p[i] += t * (b.p[i] - a.p[i]);
    }
}

// Per-trigger mutation: every parameter redrawn around the stored sound.
// STATELESS -- nothing accumulates, amount 0 is the stored sound to the bit.
inline void zap_mutate(ZapSound& s, int family, float amount, Rng& r) {
    if (amount <= 0.f) return;
    for (int i = 0; i < ZP_COUNT; ++i)
        s.p[i] = zap_move(i, s.p[i], r.next_bipolar() * kZapLaw[i].mut * amount);
    zap_fence(family, s);
}

// The eight banks, family * 3 + variant inside each. Written as kits in
// host/zapkit/zap_gen.h, emitted by zapkit, never edited by hand (zap_banks.cpp).
extern const ZapSound kZapBanks[zap_cfg::kBanks][zap_cfg::kSlots];

// Where the engine reads the banks from. A strike runs in the audio interrupt,
// and on the board kZapBanks lies in QSPI, which is unreadable while the panel
// state is being saved -- so the firmware copies the table to RAM at boot and
// points here at the copy (shell/zap_banks_d2.cpp), as the wavetable bank does
// (synth/wt_bank.h). The desktop and VCV never move it. nullptr goes back to
// kZapBanks. Call before anything plays.
using ZapBankTable = const ZapSound (*)[zap_cfg::kSlots];
namespace zap_detail { inline ZapBankTable bank_ptr = kZapBanks; }
inline void zap_set_banks(ZapBankTable t) { zap_detail::bank_ptr = t ? t : kZapBanks; }
inline const ZapSound& zap_sound(int bank, int slot) { return zap_detail::bank_ptr[bank][slot]; }

}  // namespace spky
