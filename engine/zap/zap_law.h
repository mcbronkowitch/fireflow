#pragma once
#include "zap/zap_config.h"

namespace spky {

enum ZapFamily { ZF_KICK = 0, ZF_SNARE, ZF_HAT, ZF_BLIP };

// The beat's proposal: the binary weight of the step index, so it holds for
// any STEPS count and any RATE. Step 0 kick, 4 snare, other even steps hat,
// odd steps blip; repeats every 8.
inline int zap_home_family(int step) {
    if (step < 0) step = 0;
    if ((step & 7) == 0) return ZF_KICK;
    if ((step & 7) == 4) return ZF_SNARE;
    return (step & 1) ? ZF_BLIP : ZF_HAT;
}

// v = the phrase value of this step times RANGE, -1..1, BEFORE SMOOTH.
// Inside +-kOverrideAt the beat's family stands. Past it the phrase swaps the
// family: upwards to the lighter pair (hat, blip), downwards to the heavier
// (kick, snare). Step 0 never swaps: the kick is on the one, always.
// Returns family * kVariants + variant.
inline int zap_slot(int step, float v) {
    static constexpr int kUp[4]   = { ZF_HAT,   ZF_BLIP, ZF_BLIP, ZF_HAT };
    static constexpr int kDown[4] = { ZF_SNARE, ZF_KICK, ZF_KICK, ZF_SNARE };
    int f = zap_home_family(step);
    if (step > 0) {
        if (v >  zap_cfg::kOverrideAt) f = kUp[f];
        if (v < -zap_cfg::kOverrideAt) f = kDown[f];
    }
    const float a = v < 0.f ? -v : v;
    int var = static_cast<int>(a / zap_cfg::kVariantStep);
    if (var > zap_cfg::kVariants - 1) var = zap_cfg::kVariants - 1;
    return f * zap_cfg::kVariants + var;
}

}  // namespace spky
