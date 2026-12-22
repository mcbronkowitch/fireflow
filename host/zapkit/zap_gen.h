#pragma once
#include "mod/rng.h"
#include "zap/zap_kit.h"

// Where ZAP's banks come from. HOST ONLY: the firmware carries the finished
// table (engine/zap/zap_banks.cpp), never this generator.
namespace spky { namespace zapgen {

// The hand-tuned kit, bank 0. Order: family * 3 + variant.
//        F0    SWP  SWP_T  RATIO FM   FM_T  AM   SHP  NOIS CLK  HPF    ATT     HOLD   DEC   CRV BRST_T LVL  PAN   burst
inline constexpr ZapSound kKit[zap_cfg::kSlots] = {
  {{  48.f, 30.f, .018f, 1.00f,.00f,.020f,.00f,.10f,.00f,.35f,  20.f,.0005f,.030f,.260f,.8f,.010f,1.00f, .00f}, 0},  // KICK  sub
  {{  62.f, 40.f, .007f, 1.00f,.00f,.020f,.00f,.35f,.02f,.80f,  30.f,.0003f,.010f,.110f,.8f,.010f,1.00f, .00f}, 0},  // KICK  click
  {{  70.f, 36.f, .028f, 1.50f,.15f,.030f,.00f,.20f,.00f,.20f,  30.f,.0005f,.010f,.200f,.7f,.010f,0.90f, .00f}, 0},  // KICK  low zap
  {{ 190.f, 12.f, .010f, 1.47f,.30f,.015f,.00f,.00f,.55f,.45f, 300.f,.0003f,.004f,.090f,.9f,.010f,0.90f, .05f}, 0},  // SNARE snap
  {{ 900.f,  0.f, .010f, 1.31f,.40f,.020f,.00f,.00f,.85f,.20f, 700.f,.0005f,.002f,.070f,.9f,.011f,0.85f,-.10f}, 2},  // SNARE clap burst
  {{ 480.f,  7.f, .004f, 2.76f,.35f,.008f,.00f,.00f,.05f,.60f, 250.f,.0002f,.002f,.030f,.9f,.010f,0.90f, .15f}, 0},  // SNARE rim
  {{6200.f,  0.f, .010f, 1.41f,.40f,.010f,.00f,.00f,.35f,.30f,4000.f,.0002f,.001f,.018f,.9f,.010f,0.60f, .20f}, 0},  // HAT   tick
  {{5200.f,  0.f, .010f, 1.34f,.80f,.080f,.00f,.00f,.50f,.15f,5000.f,.0004f,.008f,.120f,.8f,.010f,0.55f, .20f}, 0},  // HAT   open, short
  {{3400.f,  0.f, .010f, 1.83f,.50f,.040f,.80f,.00f,.05f,.20f,3000.f,.0002f,.002f,.070f,.9f,.010f,0.60f,-.20f}, 0},  // HAT   metal
  {{1244.f,  0.f, .010f, 1.00f,.00f,.010f,.00f,.00f,.00f,.10f, 100.f,.0005f,.010f,.050f,.6f,.010f,0.60f,-.15f}, 0},  // BLIP  blip
  {{1244.f, 36.f, .012f, 1.00f,.00f,.010f,.00f,.15f,.00f,.10f, 100.f,.0003f,.004f,.070f,.8f,.010f,0.60f, .25f}, 0},  // BLIP  high zap
  {{1244.f,  0.f, .010f, 3.53f,.35f,.040f,.00f,.00f,.00f,.10f, 100.f,.0003f,.004f,.180f,.9f,.010f,0.50f,-.25f}, 0},  // BLIP  FM glass
};

// How far a generated bank may leave the hand-tuned sound, per family
// (octaves for log parameters, own unit for linear ones) -- Zaps' "randomize
// templates": a generated kick stays a kick.
inline constexpr float kSpread[zap_cfg::kFamilies][ZP_COUNT] = {
  // F0   SWP SWPT RATIO FM  FMT  AM   SHP  NOIS CLK  HPF  ATT  HOLD DEC  CRV  BT   LVL PAN
  { .35f, 14.f,1.2f,1.0f,.25f,1.0f,.00f,.35f,.04f,.40f,.00f,1.0f,1.0f,1.0f,.20f,.0f,.0f,.05f},  // KICK
  { .80f, 14.f,1.2f,1.0f,.45f,1.2f,.40f,.30f,.25f,.35f,.70f,1.0f,1.2f,1.0f,.15f,.7f,.0f,.25f},  // SNARE
  { .50f,  6.f,1.0f,0.6f,.50f,1.5f,.60f,.30f,.35f,.30f,.40f,1.0f,1.5f,1.3f,.15f,.7f,.0f,.40f},  // HAT
  {1.00f, 30.f,1.5f,1.5f,.45f,1.5f,.50f,.50f,.05f,.40f,.50f,1.0f,1.5f,1.4f,.30f,.7f,.0f,.50f},  // BLIP
};

// One slot of a generated bank. seed 0 is the hand-tuned kit itself.
inline ZapSound make_sound(uint32_t seed, int slot) {
    ZapSound s = kKit[slot];
    if (seed == 0) return s;
    const int fam = slot / zap_cfg::kVariants;
    Rng r;
    r.seed(seed + static_cast<uint32_t>(slot + 1) * 2654435761u);   // Part-style: mixed, never small
    for (int i = 0; i < ZP_COUNT; ++i)
        s.p[i] = zap_move(i, s.p[i], r.next_bipolar() * kSpread[fam][i]);
    // A burst belongs to the clap; one generated snare or hat in four gets one.
    const float u = r.next_unipolar();
    if (fam == ZF_SNARE || fam == ZF_HAT) { if (u < 0.25f) s.burst = static_cast<uint8_t>(1 + int(u * 12.f)); }
    zap_fence(fam, s);
    return s;
}

} }  // namespace spky::zapgen
