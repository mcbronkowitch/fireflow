# ZAP — clicks-and-blips rhythm engine: implementation plan

> **For agentic workers:** work task by task, in order. Every step is a
> checkbox. A task is finished when its tests are green, its REDs were seen red
> once, and its commit exists. Tasks marked **NEEDS BASTIAN** stop until he
> answers.

**Goal:** `ENGINE_ZAP`, a part engine that plays drums: one mono voice, twelve
sounds per kit, eight kits, a sound choice made by beat and phrase, a mutation
per hit, a glitch buffer and a squash compressor in front of the deck's echo.

**Architecture:** a new directory `engine/zap/` with small header-only parts
(law, kit, voice, glitch, squash) and one `ZapEngine` behind `IPartEngine`.
`Part` pushes the step and the phrase value in front of every fire. The control
law re-points two knobs on a ZAP deck. The banks are a generated table, copied
from QSPI to RAM at boot; the generator is a desktop tool.

**Tech stack:** C++17, doctest, clang + Ninja (desktop), ARM GCC (Daisy), the
VCV toolchain behind `host/vcv/build-local.sh`, Python for the panel.

**Spec:** [`../specs/2026-12-22-zap-rhythm-engine-design.md`](../specs/2026-12-22-zap-rhythm-engine-design.md)

**Where the code below comes from.** It ran in a scratch copy of `engine/` and
`control/` at `81b835a3`: all 32 ZAP cases and the two new control-law cases
are green there, and each went red once under the sabotage listed with its
task. The repo's own build, its full `ctest`, Rack and the board have **not**
seen it.

## Global constraints

- Release build is mandatory (`-DCMAKE_BUILD_TYPE=Release`). `ctest` does not
  build: always `cmake --build build` first.
- Never `source env.sh` in a shell that builds `shell/` or `bench/`.
- No shell command starts with `cd`. Repo files change through Edit and Write,
  not through `sed -i` or redirection; tools that write their own output
  (`gen_panel.py`, `zapkit emit`) are fine.
- No hardware type in `engine/`. No allocation in `engine/`. No libm per sample.
- No bit-exactness gate for ZAP. The two existing hashes, `ctrl_identity` and
  `wave_formant_sweep`, must not move: if one does, something outside a ZAP
  deck changed, and that is a bug.
- A gate never asserts a by-ear literal, only something derived from the
  constant in `zap_config.h`.
- Probe and test seeds are mixed (`0x1234abcd + k * 2654435761`), never small.
- Commit trailer:
  `Co-Authored-By: HAL 9000 <293417720+bea-ton-k@users.noreply.github.com>`.
- Every task that touches `host/vcv/` ends with
  `host/vcv/build-local.sh install` and "restart Rack".

**Build and test, desktop:**

```bash
source env.sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure -E "^reva_"
```

(`reva_*` are the PCB guards; they take minutes and nothing here touches
`hardware/`.)

## Control map

| Param | ZAP caption | Engine call | Law |
|---|---|---|---|
| SOURCE | CLANG | `LANE_SOURCE` target | unchanged |
| FILT | FILT | `set_filt`, `LANE_SIZE` around 0.5 | unchanged |
| ATTACK / DECAY / RES / SUB | ATK / DEC / SWEEP / NOISE | `set_attack` / `set_decay` / `set_resonance` / `set_sub` | unchanged |
| DETUNE | BANK | `set_detune` | squared by the law; the engine takes the root |
| DEPTH | RAND | `LANE_MOTION` target | unchanged |
| COLOR | COLOR | `set_width` | unchanged |
| LINK | GLTCH | `set_zap_glitch` | **re-pointed on a ZAP deck** |
| COMP (LVL) | LVL | upper zone → `set_zap_squash` | **re-pointed on a ZAP deck** |
| ENGINE | – | slot 4 = ZAP, 5 = BBD, 6 = Sampler | **new slot** |

## File structure

| File | Content |
|---|---|
| `engine/zap/zap_config.h` | every constant |
| `engine/zap/zap_law.h` | step + phrase value → slot |
| `engine/zap/zap_kit.h` | `ZapSound`, parameter laws, fence, morph, mutation |
| `engine/zap/zap_banks.cpp` | generated table, 7296 B |
| `engine/zap/zap_voice.h` | the mono voice |
| `engine/zap/zap_glitch.h`, `zap_squash.h` | GLTCH, SQSH |
| `engine/zap/zap_engine.h`, `.cpp` | `ZapEngine : IPartEngine` |
| `host/zapkit/zap_gen.h`, `main.cpp` | bank generator, desktop only |
| `tests/test_zap_{law,voice,fx,engine,part}.cpp` | the gates |

## Order and stop gates

Tasks 1–4 lead to a playable Rack build. **Task 5 is a stop gate:** Bastian
plays it for at least ten minutes before anything else is built. AIR passed its
thirty-second renders and failed exactly this. Tasks 6 and 7 are the listening
work. Tasks 8 and 9 are the board. Task 10, the second voice, is optional and
is decided by Task 9's numbers and his ear.

---

### Task 0: Preconditions

- [ ] `git status --short` and `git worktree list`: the tree is clean and no
other agent works on `engine/`, `control/` or `host/vcv/`. Otherwise ask.
- [ ] `git switch -c feat/zap-engine`
- [ ] Build and test. Write the pass count into the report; it is the baseline.

---

### Task 1: The law, the kit, the voice, the bank tool

Self-contained: nothing outside `engine/zap/`, `host/zapkit/`, `tests/` and
`CMakeLists.txt` changes.

- [ ] **Step 1: tests first.** Create `tests/test_zap_law.cpp`:

```cpp
#include <doctest/doctest.h>
#include "zap/zap_law.h"
#include <cmath>

using namespace spky;

namespace {
int fam(int slot) { return slot / zap_cfg::kVariants; }
}

TEST_CASE("zap Z1: a flat phrase plays the beat's own family") {
    // K . . . S . . . with hats on the even steps and blips on the odd ones.
    const int want[8] = { ZF_KICK, ZF_BLIP, ZF_HAT, ZF_BLIP, ZF_SNARE, ZF_BLIP, ZF_HAT, ZF_BLIP };
    for (int s = 0; s < 32; ++s) {
        CAPTURE(s);
        CHECK(zap_slot(s, 0.f) == want[s & 7] * zap_cfg::kVariants);
    }
}

TEST_CASE("zap Z2: the one is a kick whatever the phrase says") {
    for (int i = -100; i <= 100; ++i) CHECK(fam(zap_slot(0, i * 0.01f)) == ZF_KICK);
}

TEST_CASE("zap Z3: past the threshold the phrase swaps the family, up is lighter, down is heavier") {
    const float in = zap_cfg::kOverrideAt * 0.99f, out = zap_cfg::kOverrideAt * 1.01f;
    for (int s = 1; s < 16; ++s) {
        CAPTURE(s);
        const int home = zap_home_family(s);
        CHECK(fam(zap_slot(s,  in)) == home);
        CHECK(fam(zap_slot(s, -in)) == home);
        const int up = fam(zap_slot(s, out)), down = fam(zap_slot(s, -out));
        CHECK(up != home);
        CHECK(down != home);
        CHECK((up == ZF_HAT || up == ZF_BLIP));
        CHECK((down == ZF_KICK || down == ZF_SNARE));
    }
}

TEST_CASE("zap Z4: all twelve slots are reachable") {
    bool seen[zap_cfg::kSlots] = {};
    for (int s = 0; s < 16; ++s)
        for (int i = -100; i <= 100; ++i) {
            const int k = zap_slot(s, i * 0.01f);
            REQUIRE(k >= 0);
            REQUIRE(k < zap_cfg::kSlots);
            seen[k] = true;
        }
    for (int k = 0; k < zap_cfg::kSlots; ++k) { CAPTURE(k); CHECK(seen[k]); }
}
```

Create `tests/test_zap_voice.cpp`:

```cpp
#include <doctest/doctest.h>
#include "zap/zap_voice.h"
#include <algorithm>
#include <cmath>
#include <vector>

using namespace spky;

namespace {
constexpr float kSr = 48000.f;

std::vector<float> hit(const ZapSound& s, int n, bool sustain = false) {
    ZapVoice v; v.init(kSr, 0x4E4F4953u);
    v.strike(s, 1.f, sustain);
    std::vector<float> x(static_cast<size_t>(n));
    for (float& y : x) y = v.process();
    return x;
}

double energy(const std::vector<float>& x) {
    double e = 0; for (float y : x) e += double(y) * y; return e;
}

// Share of the energy under hz: four cascaded one-poles (24 dB/oct).
double share_below(const std::vector<float>& x, float hz) {
    const double k = 1.0 - std::exp(-6.283185307 * hz / kSr);
    double z[4] = {}, e = 0;
    for (float y : x) {
        double in = y;
        for (double& s : z) { s += k * (in - s); in = s; }
        e += in * in;
    }
    return e / energy(x);
}
}

TEST_CASE("zap V1: every stored sound is heard and ends by itself") {
    for (int b = 0; b < zap_cfg::kBanks; ++b)
        for (int s = 0; s < zap_cfg::kSlots; ++s) {
            CAPTURE(b); CAPTURE(s);
            ZapVoice v; v.init(kSr, 1234567u);
            v.strike(kZapBanks[b][s], 1.f, false);
            float pk = 0.f; int n = 0;
            while (v.active() && n < 48000 * 3) { pk = std::max(pk, std::fabs(v.process())); ++n; }
            CHECK(pk > 0.05f);
            CHECK_FALSE(v.active());
        }
}

TEST_CASE("zap V2: the families stay what they are, in every bank") {
    // Most of a kick lies under 1 kHz, nothing of a hat does.
    for (int b = 0; b < zap_cfg::kBanks; ++b)
        for (int k = 0; k < zap_cfg::kVariants; ++k) {
            CAPTURE(b); CAPTURE(k);
            const double kick = share_below(hit(kZapBanks[b][ZF_KICK * 3 + k], 24000), 1000.f);
            const double hat  = share_below(hit(kZapBanks[b][ZF_HAT  * 3 + k], 24000), 1000.f);
            MESSAGE("bank ", b, " kick ", kick, " hat ", hat);
            CHECK(kick > 0.5);
            CHECK(hat < 0.01);
        }
}

TEST_CASE("zap V3: a strike into a ringing kick does not click") {
    ZapVoice v; v.init(kSr, 1234567u);
    v.strike(kZapBanks[0][0], 1.f, true);           // held, so it is loud at the cut
    float last = 0.f, own = 0.f;
    for (int i = 0; i < 4800; ++i) {
        const float y = v.process();
        if (i > 2400) own = std::max(own, std::fabs(y - last));
        last = y;
    }
    // Cut at a crest, the worst place.
    for (int i = 0; i < 9600 && std::fabs(last) < 0.8f; ++i) last = v.process();
    REQUIRE(std::fabs(last) >= 0.8f);
    ZapSound silent = kZapBanks[0][0];
    silent.p[ZP_LEVEL] = 0.f;                       // only the seam is left to hear
    v.strike(silent, 1.f, false);
    float worst = 0.f;
    for (int i = 0; i < 480; ++i) { const float y = v.process(); worst = std::max(worst, std::fabs(y - last)); last = y; }
    MESSAGE("largest step at the seam ", worst, ", in the held kick ", own);
    CHECK(worst < 0.05f);
}

TEST_CASE("zap V4: a sustained hit waits for release") {
    ZapVoice v; v.init(kSr, 1234567u);
    v.strike(kZapBanks[0][0], 1.f, true);
    for (int i = 0; i < 96000; ++i) v.process();
    CHECK(v.env() == doctest::Approx(1.f));
    v.release();
    for (int i = 0; i < 96000; ++i) v.process();
    CHECK_FALSE(v.active());
}

TEST_CASE("zap V5: random sounds at the fence stay finite and bounded") {
    Rng r; r.seed(0x1234abcdu + 5u * 2654435761u);
    ZapVoice v; v.init(kSr, 1234567u);
    float pk = 0.f; bool finite = true;
    for (int k = 0; k < 2000; ++k) {
        ZapSound s = kZapBanks[k % zap_cfg::kBanks][k % zap_cfg::kSlots];
        const int fam = (k % zap_cfg::kSlots) / zap_cfg::kVariants;
        for (int i = 0; i < ZP_COUNT; ++i) s.p[i] = zap_move(i, s.p[i], 4.f * r.next_bipolar());
        zap_fence(fam, s);
        v.strike(s, 1.f, (k & 3) == 0);
        for (int i = 0; i < 600; ++i) { const float y = v.process(); pk = std::max(pk, std::fabs(y)); finite = finite && std::isfinite(y); }
    }
    MESSAGE("peak ", pk);
    CHECK(finite);
    CHECK(pk < 4.f);
}
```

- [ ] **Step 2: the constants.** Create `engine/zap/zap_config.h` (the GLTCH
and SQSH block is used from Task 2 on):

```cpp
#pragma once
#include <cstddef>

// Every ZAP constant (spec 2026-12-22 zap-rhythm-engine). Nothing else in
// engine/zap/ may hold a tuning literal except the kit tables in zap_kit.h.
// "BY EAR, first try" marks a value that is Bastian's to confirm; no gate may
// assert such a literal, only an expectation derived from the constant.
namespace spky { namespace zap_cfg {

constexpr int kCtrlInterval = 96;
constexpr int kFamilies = 4;                 // KICK SNARE HAT BLIP
constexpr int kVariants = 3;
constexpr int kSlots    = kFamilies * kVariants;
constexpr int kBanks    = 8;                 // bank 0 = the hand-tuned kit

// --- the slot law (zap_law.h). BY EAR, first try. ---
constexpr float kOverrideAt  = 0.25f;        // |v| past which the phrase swaps the family
constexpr float kVariantStep = 1.f / 6.f;    // |v| per variant

// --- the voice (zap_voice.h) ---
constexpr float kIncMax     = 0.45f;         // phase increment ceiling, cycles/sample
constexpr float kDeclickS   = 0.0012f;       // time constant of the cut hit's residue
constexpr float kShapeGain  = 4.f;           // drive into the soft square
constexpr float kClickTauS  = 0.0001f;       // the click's decay time constant
constexpr float kSilence    = 1e-4f;

// --- the knobs (zap_engine.cpp). BY EAR, first try. ---
constexpr float kNoteRefHz  = 311.127f;      // the note a BLIP's F0 is written at
constexpr float kDecOct     = 2.5f;          // DEC: +-octaves around the stored length
constexpr float kAttMaxS    = 0.040f;        // ATK full right adds this
constexpr float kSweepMax   = 2.f;           // SWEEP full right: times the stored depth
constexpr float kClangFmMax = 3.f;           // CLANG full right: times the stored FM ...
constexpr float kClangFmAdd = 0.35f;         // ... plus this
constexpr float kClangAmAdd = 0.6f;          // ... and this much ring modulation
// NOISE full right, per family. Wider than the fence on purpose: the machine may
// not make a noisy kick, the player may.
constexpr float kNoiseMax[kFamilies] = { 0.30f, 0.95f, 0.90f, 0.35f };
constexpr float kTuneSemis  = 24.f;          // TUNE's whole travel, on KICK SNARE HAT
constexpr float kMorphMax   = 0.5f;          // COLOR full right: halfway to the partner
constexpr float kAccentVel  = 0.7f;          // the weakest step loses this share of level
constexpr float kAccentDec  = 0.5f;          // ... and this share of its length
constexpr float kDeckGain   = 0.30f;         // first try; the plan's level task measures it
constexpr float kLevelTauS  = 0.010f;
constexpr float kBankHyst   = 0.012f;        // BANK zone hysteresis, knob travel

// --- GLTCH (zap_glitch.h) and SQSH (zap_squash.h). BY EAR, first try. ---
constexpr float kGlitchChance = 0.7f;        // chance per hit at full knob
// Knob position from which each kind joins, indexed by ZapGlitch::Kind:
// Off, Stutter, Skip, Reverse, Octave, Stop, Gate, Buzz.
constexpr float kGlitchAt[8] = { 0.f, 0.f, 0.15f, 0.30f, 0.45f, 0.60f, 0.72f, 0.86f };
constexpr size_t kGlitchCells = 65536;       // per deck, floats, power of two (1.37 s)
constexpr float kSquashDb     = 24.f;        // threshold at full knob, dB below 1.0
constexpr float kSquashGain   = 1.6f;        // out of the clip at full knob: about
                                             // as loud as SYNTH at the top of LVL
constexpr float kSquashDrive  = 1.5f;        // how far the levelled body sits into the clip
constexpr float kSquashAttS   = 0.0004f;
constexpr float kSquashRelS0  = 0.15f;
constexpr float kSquashRelS1  = 0.05f;

// --- FILT, the DJ filter, taken over from AIR (tag attic/air-2026-12-10) ---
constexpr float kDjDead    = 0.05f;
constexpr float kDjBlend   = 0.10f;
constexpr float kDjLpTopHz = 16000.f;
constexpr float kDjLpSpan  = 100.f;
constexpr float kDjHpBotHz = 40.f;
constexpr float kDjHpSpan  = 150.f;
constexpr float kDjK       = 1.0f;
constexpr float kDjSmoothS = 0.015f;

} }  // namespace spky::zap_cfg
```

- [ ] **Step 3: the slot law.** Create `engine/zap/zap_law.h`:

```cpp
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
```

- [ ] **Step 4: the kit's types and moves.** Create `engine/zap/zap_kit.h`:

```cpp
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
// the parameters that decide what a hit IS.
struct ZapFence { float f0_lo, f0_hi, noise_hi, hpf_lo, hpf_hi, sweep_hi, sweep_t_hi, ratio_hi, fm_hi; };
constexpr ZapFence kZapFence[zap_cfg::kFamilies] = {
    {  34.f,   80.f, .06f,   20.f,    40.f, 40.f, .030f, 2.0f, 0.30f},
    { 160.f, 1600.f, .95f,  200.f,  1500.f, 24.f, .030f, 4.0f, 0.90f},
    {3400.f, 9500.f, .90f, 3000.f,  8000.f, 12.f, .030f, 3.0f, 1.20f},
    { 311.f, 2500.f, .06f,   60.f,   600.f, 48.f, .060f, 5.0f, 0.70f},
};

inline float zap_move(int i, float base, float d) {
    return kZapLaw[i].log ? base * std::pow(2.f, d) : base + d;
}

inline void zap_fence(int family, ZapSound& s) {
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
    s.p[ZP_BURST_T] = clampf(s.p[ZP_BURST_T], .004f, .04f);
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

// The eight banks, family * 3 + variant inside each. Generated by host/zapkit,
// frozen, never edited by hand (zap_banks.cpp).
extern const ZapSound kZapBanks[zap_cfg::kBanks][zap_cfg::kSlots];

}  // namespace spky
```

- [ ] **Step 5: the voice.** Create `engine/zap/zap_voice.h`:

```cpp
#pragma once
#include <cmath>
#include "mod/rng.h"
#include "util/fast_sin.h"
#include "util/fast_tanh.h"
#include "util/math.h"
#include "zap/zap_config.h"
#include "zap/zap_kit.h"

namespace spky {

// One mono percussion voice. strike() latches a ZapSound (libm allowed: it
// runs once per hit); process() is arithmetic only.
class ZapVoice {
public:
    void init(float sr, uint32_t noise_seed) {
        _sr = sr; _rng.seed(noise_seed);
        _res_c = std::exp(-1.f / (zap_cfg::kDeclickS * sr));
        _click_c = std::exp(-1.f / (zap_cfg::kClickTauS * sr));
        kill();
    }
    void kill() { _stage = Idle; _env = 0.f; _res = 0.f; _y = 0.f; _hp = 0.f; _click = 0.f; _hold_on = false; }

    // sustain: FLOW's held hit -- the hold stage waits for release().
    void strike(const ZapSound& s, float vel, bool sustain) {
        const float* p = s.p;
        // Hard cut, click-free and without latency: what the old hit was
        // putting out decays under the new one, which starts from zero.
        _res = _y;
        _ph1 = _ph2 = 0.f; _hp = 0.f; _nlp = 0.f;
        _inc     = clampf(p[ZP_F0] / _sr, 0.f, zap_cfg::kIncMax);
        _sweep   = std::pow(2.f, p[ZP_SWEEP] * (1.f / 12.f)) - 1.f;
        _pe      = 1.f;  _pe_c = std::exp(-1.f / (p[ZP_SWEEP_T] * _sr));
        _ratio   = p[ZP_RATIO];
        _fm      = p[ZP_FM];
        _fe      = 1.f;  _fe_c = std::exp(-1.f / (p[ZP_FM_T] * _sr));
        _am      = p[ZP_AM];
        _shape   = p[ZP_SHAPE];
        _noise   = p[ZP_NOISE];
        _tone    = 1.f - p[ZP_NOISE];
        _click_l = p[ZP_CLICK];
        _hp_k    = 1.f - std::exp(-6.2831853f * p[ZP_HPF] / _sr);
        _curve   = p[ZP_CURVE];
        _att_i   = 1.f / (p[ZP_ATT] * _sr);
        _hold_n  = static_cast<int>(p[ZP_HOLD] * _sr);
        _dec_c   = std::exp(-6.9078f / (p[ZP_DEC] * _sr));
        _dec_i   = 1.f / (p[ZP_DEC] * _sr);
        _burst   = s.burst;
        _burst_n = static_cast<int>(p[ZP_BURST_T] * _sr);
        _vel     = vel * p[ZP_LEVEL];
        _hold_on = sustain;
        _start();
    }
    void release() { _hold_on = false; }
    void set_inc(float hz) { _inc = clampf(hz / _sr, 0.f, zap_cfg::kIncMax); }   // a held blip follows its note

    bool  active() const { return _stage != Idle || _res > 1e-6f || _res < -1e-6f; }
    float env()    const { return _env; }

    float process() {
        float y = 0.f;
        if (_stage != Idle) {
            float inc = _inc * (1.f + _sweep * _pe);
            if (inc > zap_cfg::kIncMax) inc = zap_cfg::kIncMax;
            _pe *= _pe_c; _fe *= _fe_c;
            float inc2 = inc * _ratio;
            if (inc2 > zap_cfg::kIncMax) inc2 = zap_cfg::kIncMax;
            const float m = fast_sin_wrapped(_ph2);
            float x = fast_sin(_ph1 + _fm * _fe * m);
            _ph1 += inc;  if (_ph1 >= 1.f) _ph1 -= 1.f;
            _ph2 += inc2; if (_ph2 >= 1.f) _ph2 -= 1.f;
            x *= 1.f + _am * (m - 1.f);
            if (_shape > 0.f) x += _shape * (fast_tanh(zap_cfg::kShapeGain * x) - x);
            float n = _rng.next_bipolar();
            _nlp += 0.5f * (n - _nlp);  n -= _nlp;           // bright noise, no rumble
            y = x * _tone + 1.4f * n * _noise + _click;
            _click *= _click_c;
            _advance();
            y *= _env * _vel;
            _hp += _hp_k * (y - _hp);
            y -= _hp;
        }
        y += _res; _res *= _res_c;
        _y = y;
        return y;
    }

private:
    enum Stage { Idle, Attack, Hold, Decay };
    void _start() {
        _stage = Attack; _env = 0.f; _lin = 1.f; _exp = 1.f;
        _click = _click_l; _hold_ctr = _hold_n; _burst_ctr = _burst_n;
    }
    void _advance() {
        if (_burst > 0 && --_burst_ctr <= 0) {
            --_burst;
            const float e = _env;
            _start(); _env = e;                               // re-attack from the current level
            return;
        }
        switch (_stage) {
        case Attack: _env += _att_i; if (_env >= 1.f) { _env = 1.f; _stage = Hold; } break;
        case Hold:   if (!_hold_on && --_hold_ctr <= 0) _stage = Decay; break;
        case Decay:
            _exp *= _dec_c; _lin -= _dec_i; if (_lin < 0.f) _lin = 0.f;
            _env = _lin + _curve * (_exp - _lin);
            if (_env < zap_cfg::kSilence) { _env = 0.f; _stage = Idle; }
            break;
        default: break;
        }
    }

    Rng   _rng;
    Stage _stage = Idle;
    float _sr = 48000.f, _res_c = 0.f, _res = 0.f, _y = 0.f;
    float _ph1 = 0.f, _ph2 = 0.f, _inc = 0.f, _ratio = 1.f;
    float _sweep = 0.f, _pe = 0.f, _pe_c = 0.f, _fm = 0.f, _fe = 0.f, _fe_c = 0.f;
    float _am = 0.f, _shape = 0.f, _noise = 0.f, _tone = 1.f, _nlp = 0.f;
    float _click = 0.f, _click_l = 0.f, _click_c = 0.f, _hp = 0.f, _hp_k = 0.f;
    float _env = 0.f, _lin = 0.f, _exp = 0.f, _curve = 1.f;
    float _att_i = 1.f, _dec_c = 0.f, _dec_i = 0.f, _vel = 1.f;
    int   _hold_n = 0, _hold_ctr = 0, _burst = 0, _burst_n = 0, _burst_ctr = 0;
    bool  _hold_on = false;
};

}  // namespace spky
```

- [ ] **Step 6: the bank tool.** Create `host/zapkit/zap_gen.h`:

```cpp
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
```

Create `host/zapkit/main.cpp`:

```cpp
// zapkit: makes ZAP's sound banks.
//
//   zapkit audition <first> <count> <out.wav>   one 4-bar loop per candidate
//   zapkit emit <out.cpp> <candidate> x 7       writes engine/zap/zap_banks.cpp
//
// A candidate is a small number; the generator mixes it into a full seed
// (xorshift32 is biased on small seeds).
#include "zap_gen.h"
#include "zap/zap_voice.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
using namespace spky;

static uint32_t mixed(uint32_t candidate) {
    return candidate == 0u ? 0u : 0x5A415021u + candidate * 2654435761u;
}

// Loudness of one hit: its loudest 10 ms RMS.
static float loudness(const ZapSound& s) {
    float best = 0.f;
    for (uint32_t k = 0; k < 4; ++k) {              // four noise seeds, the mean
        ZapVoice v; v.init(48000.f, 0x9E3779B9u * (k + 1u));
        v.strike(s, 1.f, false);
        float m = 0.f;
        for (int w = 0; w < 60; ++w) {
            float e = 0.f;
            for (int i = 0; i < 480; ++i) { const float y = v.process(); e += y * y; }
            m = std::max(m, std::sqrt(e / 480.f));
        }
        best += 0.25f * m;
    }
    return best;
}

// Every slot of a generated bank is trimmed to the loudness its hand-tuned
// archetype has, at most +-12 dB.
static ZapSound leveled(uint32_t seed, int slot) {
    ZapSound s = zapgen::make_sound(seed, slot);
    if (seed == 0u) return s;
    const float g = loudness(zapgen::kKit[slot]) / std::max(1e-6f, loudness(s));
    s.p[ZP_LEVEL] = clampf(s.p[ZP_LEVEL] * clampf(g, 0.25f, 4.f), 0.f, 1.2f);
    return s;
}

// A generated kick must be a kick: most of its energy under 1 kHz (four
// cascaded one-poles). The same limit is a gate in tests/test_zap_voice.cpp.
static bool kicks_ok(uint32_t seed) {
    for (int k = 0; k < zap_cfg::kVariants; ++k) {
        ZapVoice v; v.init(48000.f, 0x4E4F4953u);
        v.strike(leveled(seed, k), 1.f, false);
        const double c = 1.0 - std::exp(-6.283185307 * 1000.0 / 48000.0);
        double z[4] = {}, low = 0, all = 0;
        for (int i = 0; i < 24000; ++i) {
            const double y = v.process(); double in = y;
            for (double& s : z) { s += c * (in - s); in = s; }
            low += in * in; all += y * y;
        }
        if (low < 0.55 * all) return false;
    }
    return true;
}

static int emit(int argc, char** argv) {
    if (argc != 3 + zap_cfg::kBanks - 1) { std::fprintf(stderr, "emit wants <out.cpp> and 7 candidates\n"); return 2; }
    for (int i = 3; i < argc; ++i)
        if (!kicks_ok(mixed(uint32_t(std::strtoul(argv[i], nullptr, 0))))) {
            std::fprintf(stderr, "candidate %s has a kick that is not a kick\n", argv[i]);
            return 1;
        }
    FILE* f = std::fopen(argv[2], "wb");
    if (!f) { std::fprintf(stderr, "cannot write %s\n", argv[2]); return 1; }
    std::fprintf(f, "// GENERATED by host/zapkit, candidates");
    for (int i = 3; i < argc; ++i) std::fprintf(f, " %s", argv[i]);
    std::fprintf(f, "\n// Do not edit by hand: change host/zapkit/zap_gen.h and emit again.\n"
                "#include \"zap/zap_kit.h\"\n\n"
                "#if defined(__ARM_EABI__)\n#define ZAP_BANK_QSPI __attribute__((section(\".qspiflash_data\")))\n"
                "#else\n#define ZAP_BANK_QSPI\n#endif\n\nnamespace spky {\n\n"
                "ZAP_BANK_QSPI const ZapSound kZapBanks[zap_cfg::kBanks][zap_cfg::kSlots] = {\n");
    for (int b = 0; b < zap_cfg::kBanks; ++b) {
        const uint32_t seed = b == 0 ? 0u : mixed(uint32_t(std::strtoul(argv[2 + b], nullptr, 0)));
        std::fprintf(f, "  {  // bank %d%s\n", b + 1, b == 0 ? ", hand-tuned" : "");
        for (int s = 0; s < zap_cfg::kSlots; ++s) {
            const ZapSound z = leveled(seed, s);
            std::fprintf(f, "    {{");
            for (int i = 0; i < ZP_COUNT; ++i) std::fprintf(f, "%s%.8ef", i ? ", " : " ", double(z.p[i]));
            std::fprintf(f, " }, %d},\n", int(z.burst));
        }
        std::fprintf(f, "  },\n");
    }
    std::fprintf(f, "};\n\n}  // namespace spky\n");
    std::fclose(f);
    return 0;
}

static int audition(int argc, char** argv) {
    if (argc != 5) { std::fprintf(stderr, "audition <first> <count> <out.wav>\n"); return 2; }
    const uint32_t first = uint32_t(std::strtoul(argv[2], nullptr, 0));
    const int count = std::atoi(argv[3]);
    // Four bars that show all twelve slots, 120 BPM sixteenths. '.' rests.
    static const char* kLoop = "0.6.3.6.0.693.7." "0.690.6.4.6.9.a." "1.6.3.8.0.6b5.7." "2.690.6a3.7.5ab9";
    std::vector<int16_t> pcm;
    double at = 0.0;
    for (int c = 0; c < count; ++c) {
        const uint32_t seed = mixed(first + uint32_t(c));
        if (!kicks_ok(seed)) { std::printf("candidate %u skipped: its kick is not a kick\n", first + uint32_t(c)); continue; }
        ZapVoice v; v.init(48000.f, 0x4E4F4953u);
        for (const char* k = kLoop; *k; ++k) {
            const int slot = *k == '.' ? -1 : (*k >= 'a' ? *k - 'a' + 10 : *k - '0');
            if (slot >= 0) v.strike(leveled(seed, slot), 1.f, false);
            for (int i = 0; i < 6000; ++i)
                pcm.push_back(int16_t(clampf(v.process() * 0.6f, -1.f, 1.f) * 32767.f));
        }
        for (int i = 0; i < 24000; ++i) pcm.push_back(int16_t(clampf(v.process() * 0.6f, -1.f, 1.f) * 32767.f));
        std::printf("candidate %u at %.1f s\n", first + uint32_t(c), at);
        at += 8.5;
    }
    FILE* f = std::fopen(argv[4], "wb");
    if (!f) { std::fprintf(stderr, "cannot write %s\n", argv[4]); return 1; }
    const uint32_t bytes = uint32_t(pcm.size() * 2), riff = 36 + bytes, fmt = 16, sr = 48000, rate = 96000;
    const uint16_t tag[2] = {1, 1}, al[2] = {2, 16};
    std::fwrite("RIFF", 1, 4, f); std::fwrite(&riff, 4, 1, f); std::fwrite("WAVEfmt ", 1, 8, f);
    std::fwrite(&fmt, 4, 1, f); std::fwrite(tag, 2, 2, f); std::fwrite(&sr, 4, 1, f);
    std::fwrite(&rate, 4, 1, f); std::fwrite(al, 2, 2, f); std::fwrite("data", 1, 4, f);
    std::fwrite(&bytes, 4, 1, f); std::fwrite(pcm.data(), 2, pcm.size(), f);
    std::fclose(f);
    return 0;
}

int main(int argc, char** argv) {
    if (argc > 1 && !std::strcmp(argv[1], "emit"))     return emit(argc, argv);
    if (argc > 1 && !std::strcmp(argv[1], "audition")) return audition(argc, argv);
    std::fprintf(stderr, "usage: zapkit emit <out.cpp> <7 candidates> | audition <first> <count> <out.wav>\n");
    return 2;
}
```

- [ ] **Step 7: `CMakeLists.txt`.** The tool, beside the `render` target:

```cmake
# --- zapkit: makes ZAP's banks (spec 2026-12-22 section 5). Desktop only. ---
add_executable(zapkit host/zapkit/main.cpp)
target_link_libraries(zapkit PRIVATE spky_engine)
```

Build `zapkit` first, then emit the placeholder banks (Task 6 replaces them):

```bash
cmake --build build --target zapkit
build/zapkit emit engine/zap/zap_banks.cpp 1 2 4 5 6 7 9
```

Then add `engine/zap/zap_banks.cpp`, `tests/test_zap_law.cpp` and
`tests/test_zap_voice.cpp` to `spky_tests`.

- [ ] **Step 8: green.** Z1–Z4 and V1–V5 pass.

- [ ] **Step 9: RED once each**, with Edit, reverted with Edit (never
`git checkout`):

| Gate | Sabotage |
|---|---|
| Z1 | `zap_law.h`: `(step & 7) == 4` → `== 6` |
| Z2 | `zap_law.h`: `if (step > 0)` → `if (step >= 0)` |
| Z3 | `zap_law.h`: `f = kDown[f]` → `f = kUp[f]` |
| Z4 | `zap_config.h`: `kVariantStep` → `0.6f` |
| V1 | `zap_voice.h`: drop `_exp *= _dec_c; _lin -= _dec_i;` |
| V2 | `zap_voice.h`: `_inc` from `16.f * p[ZP_F0]` |
| V3 | `zap_voice.h`: `_res = _y;` → `_res = 0.f;` |
| V4 | `zap_voice.h`: `if (!_hold_on && --_hold_ctr <= 0)` → `if (--_hold_ctr <= 0)` |
| V5 | `zap_config.h`: `kDeclickS` → `-0.0012f` |

- [ ] **Step 10: commit** `feat(zap): the slot law, the kit, the voice and the bank tool`

---

### Task 2: GLTCH and SQSH

- [ ] **Step 1: tests first.** Create `tests/test_zap_fx.cpp`:

```cpp
#include <doctest/doctest.h>
#include "zap/zap_glitch.h"
#include "zap/zap_squash.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

using namespace spky;

namespace {
constexpr int kStep = 6000;

// A ring full of NaN: the stage may only ever read what it wrote.
std::vector<float> poisoned() {
    return std::vector<float>(zap_cfg::kGlitchCells, std::numeric_limits<float>::quiet_NaN());
}
struct Deck {
    std::vector<float> mem = poisoned();
    ZapGlitch g;
    double phase = 0.0;
    explicit Deck(float amount, uint32_t seed = 0x1234abcdu) {
        g.init_buffer(mem.data(), mem.size()); g.init(48000.f, seed);
        g.set_amount(amount); g.set_step_samples(static_cast<float>(kStep));
    }
    float tone() { phase += 220.0 / 48000.0; phase -= std::floor(phase); return 0.5f * std::sin(6.2831853f * static_cast<float>(phase)); }
};
}

TEST_CASE("zap G1: GLTCH at 0, or without memory, is a wire") {
    Deck d(0.f);
    ZapGlitch bare; bare.init(48000.f, 1234567u); bare.set_amount(1.f); bare.set_step_samples(kStep);
    for (int i = 0; i < 16 * kStep; ++i) {
        if (i % kStep == 0) { d.g.hit(i / kStep); bare.hit(i / kStep); }
        const float x = d.tone();
        REQUIRE(d.g.process(x) == x);
        REQUIRE(bare.process(x) == x);
    }
}

TEST_CASE("zap G2: the one always gives the dry deck back") {
    Deck d(1.f);
    int taken = 0;
    for (int s = 0; s < 1600; ++s) {
        const int step = s % 16;
        d.g.hit(step);
        if (step == 0) CHECK(d.g.kind() == ZapGlitch::Off);
        else taken += d.g.kind() != ZapGlitch::Off;
        for (int i = 0; i < 600; ++i) d.g.process(d.tone());
    }
    CHECK(taken > 400);
}

TEST_CASE("zap G3: every kind has its place on the knob and no kind comes early") {
    for (int k = ZapGlitch::Stutter; k <= ZapGlitch::Buzz; ++k) {
        CAPTURE(k);
        auto seen = [&](float amount) {
            Deck d(amount, 0x1234abcdu + static_cast<uint32_t>(k) * 2654435761u);
            for (int i = 0; i < 9000; ++i) d.g.process(d.tone());
            for (int s = 0; s < 4000; ++s) {
                d.g.hit(0); d.g.hit(1);
                if (d.g.kind() == k) return true;
            }
            return false;
        };
        CHECK(seen(std::min(1.f, zap_cfg::kGlitchAt[k] + 0.02f)));
        if (zap_cfg::kGlitchAt[k] > 0.f) CHECK_FALSE(seen(zap_cfg::kGlitchAt[k]));
    }
}

TEST_CASE("zap G4: GLTCH is finite, bounded, click-free, at any step length") {
    for (float step : { 700.f, 6000.f, 24000.f, 96000.f }) {
        CAPTURE(step);
        Deck d(1.f);
        d.g.set_step_samples(step);
        float pk = 0.f, jump = 0.f, last = 0.f; bool finite = true; int busy = 0;
        long next = 0; int s = 0;
        for (long i = 0; i < 48000L * 60; ++i) {
            if (i == next) { d.g.hit(s++ % 16); next += static_cast<long>(step); }
            const float y = d.g.process(d.tone());
            busy += d.g.kind() != ZapGlitch::Off;
            finite = finite && std::isfinite(y);
            pk = std::max(pk, std::fabs(y)); jump = std::max(jump, std::fabs(y - last)); last = y;
        }
        MESSAGE("step ", step, ": peak ", pk, ", largest sample step ", jump);
        CHECK(finite);
        CHECK(busy > 48000);
        CHECK(pk < 2.f);
        // The tone's own largest step is 0.0144, twice that an octave up.
        CHECK(jump < 0.06f);
    }
}

TEST_CASE("zap S1: SQSH at 0 is a wire") {
    ZapSquash s; s.init(48000.f);
    for (int i = 0; i < 4800; ++i) { const float x = std::sin(0.05f * i); REQUIRE(s.process(x) == x); }
}

TEST_CASE("zap S2: SQSH brings a quiet hit up to a loud one") {
    // Two decaying hits 20 dB apart; the squash must close most of the gap.
    auto level = [](float amount, float amp) {
        ZapSquash s; s.init(48000.f); s.set_amount(amount);
        double e = 0;
        for (int i = 0; i < 9600; ++i) {
            const float x = amp * std::exp(-i / 2400.f) * std::sin(0.03f * i);
            const float y = s.process(x); e += double(y) * y;
        }
        return 10.0 * std::log10(e);
    };
    const double dry = level(0.f, 1.f) - level(0.f, 0.1f);
    const double wet = level(1.f, 1.f) - level(1.f, 0.1f);
    MESSAGE("gap dry ", dry, " dB, squashed ", wet, " dB");
    CHECK(dry == doctest::Approx(20.0).epsilon(0.01));
    CHECK(wet < 0.5 * dry);
}

TEST_CASE("zap S3: SQSH never exceeds the clip, and silence stays silence") {
    ZapSquash s; s.init(48000.f); s.set_amount(1.f);
    float pk = 0.f;
    for (int i = 0; i < 48000; ++i) pk = std::max(pk, std::fabs(s.process(3.f * std::sin(0.3f * i))));
    CHECK(pk <= zap_cfg::kSquashGain);
    for (int i = 0; i < 48000; ++i) s.process(0.f);
    CHECK(s.process(0.f) == 0.f);
}
```

- [ ] **Step 2: the glitch.** Create `engine/zap/zap_glitch.h`:

```cpp
#pragma once
#include <cstddef>
#include <cstdint>
#include <cmath>
#include "mod/rng.h"
#include "util/math.h"
#include "zap/zap_config.h"

namespace spky {

// GLTCH: ZAP's own circuit-bent buffer, one knob (spec 2026-12-22 section 7).
// The deck's hits run into a ring; on a hit the stage may take over for a few
// steps and play the ring back wrongly. Going up the knob, each kind of
// failure is ADDED to the ones below it, and both the chance and the length
// grow. Everything is cut to the running step, and step 0 always hands back
// the dry signal: the one stays the one.
class ZapGlitch {
public:
    enum Kind { Off, Stutter, Skip, Reverse, Octave, Stop, Gate, Buzz };

    // Host memory, a power of two of floats. nullptr -> the stage is a wire.
    void init_buffer(float* mem, size_t cells) {
        _mem = mem; _cells = mem ? static_cast<uint32_t>(cells) : 0u; _mask = _cells ? _cells - 1u : 0u;
    }
    // Runs on every engine switch, inside the audio callback: the ring is NOT
    // cleared (256 KB of SDRAM), _have remembers how much of it is ours.
    void init(float sr, uint32_t seed) {
        _sr = sr; _rng.seed(seed); _w = _have = 0;
        _res_c = std::exp(-1.f / (zap_cfg::kDeclickS * sr));
        kill();
    }
    void kill() { _left = 0; _res = _y = 0.f; _seam = _seam_next = false; }
    void set_amount(float a) { _a = clampf(a, 0.f, 1.f); }
    void set_step_samples(float n) { _step = n; }
    Kind kind() const { return _left > 0 ? _kind : Off; }

    // Called for every hit, before the voice is struck.
    __attribute__((noinline, cold)) void hit(int step) {
        if (step == 0) { _end(); return; }
        if (_left > 0) return;                       // a failure runs its course
        if (_a <= 0.f || !_mem || _step < 64.f) return;
        if (_rng.next_unipolar() >= _a * zap_cfg::kGlitchChance) return;

        // The ring must reach 4 units back and hold 4 more. A slow RATE halves
        // the unit, so the cut stays on the grid.
        float unit = _step;
        while (unit * 8.f > static_cast<float>(_cells)) unit *= 0.5f;

        int top = 1;
        while (top < Buzz && _a > zap_cfg::kGlitchAt[top + 1]) ++top;
        _kind = static_cast<Kind>(1 + pick(top));
        const int steps = 1 + pick(1 + static_cast<int>(_a * 3.f));
        _left = static_cast<int>(unit * static_cast<float>(steps));
        static constexpr int kDiv[5] = { 2, 3, 4, 6, 8 };
        _len = unit / static_cast<float>(kDiv[pick(_a > 0.5f ? 5 : 3)]);
        _speed = 1.f; _slew = 1.f; _open = 1.f;
        _from = _w;                                  // the hit about to be written
        _wait = static_cast<int>(_len);              // hear it once, then repeat it
        switch (_kind) {
        case Skip: {
            const uint32_t back = static_cast<uint32_t>(unit * static_cast<float>(1 + pick(4)));
            if (back <= _have) { _from = _w - back; _wait = 0; }   // else a plain stutter
            break;
        }
        case Reverse: _speed = -1.f; break;
        case Octave:  _speed = pick(2) ? 2.f : 0.5f; break;
        case Stop:    if (_have == 0u) { _left = 0; return; }
                      _from = _w - 1u; _len = static_cast<float>(_left); _wait = 0;
                      _slew = 1.f - 3.f / static_cast<float>(_left); break;
        case Gate:    _open = 0.25f + 0.5f * _rng.next_unipolar(); break;
        case Buzz:    _len = _sr * (0.002f + 0.006f * _rng.next_unipolar());
                      _wait = static_cast<int>(_len); break;
        default: break;
        }
        _pos = _speed < 0.f ? _len - 1.f : 0.f;
        _was_open = true;
        _seam = true;
    }

    float process(float x) {
        if (!_mem) return x;
        _mem[_w & _mask] = x;
        ++_w;
        if (_have < _cells) ++_have;
        float y = x;
        if (_left > 0) {
            if (_wait > 0) {
                if (--_wait == 0) _seam_next = true;
            } else {
                const float f = _pos < 0.f ? 0.f : _pos;
                const uint32_t i = static_cast<uint32_t>(f);
                const float a = _mem[(_from + i) & _mask], b = _mem[(_from + i + 1u) & _mask];
                y = a + (f - static_cast<float>(i)) * (b - a);
                const float at = _speed < 0.f ? _len - f : f;
                const bool open = at < _open * _len;
                if (!open) y = 0.f;
                if (open != _was_open) { _was_open = open; _seam = true; }
                _pos += _speed;
                _speed *= _slew;
                if (_pos >= _len || _pos < 0.f) {            // next repeat
                    _pos = _speed < 0.f ? _len - 1.f : 0.f;
                    _seam_next = true;
                }
            }
            if (--_left == 0) _seam_next = true;
        }
        if (_seam) { _res = _y - y; _seam = false; }
        if (_seam_next) { _seam = true; _seam_next = false; }
        y += _res; _res *= _res_c;
        _y = y;
        return y;
    }

private:
    int pick(int n) { const int i = static_cast<int>(_rng.next_unipolar() * static_cast<float>(n)); return i >= n ? n - 1 : i; }
    void _end() { if (_left > 0) { _left = 0; _seam = true; } }

    Rng _rng;
    float* _mem = nullptr;
    uint32_t _cells = 0, _mask = 0, _w = 0, _from = 0, _have = 0;
    Kind  _kind = Off;
    int   _left = 0, _wait = 0;
    float _sr = 48000.f, _step = 0.f, _a = 0.f;
    float _pos = 0.f, _len = 1.f, _speed = 1.f, _slew = 1.f, _open = 1.f;
    float _res = 0.f, _res_c = 0.f, _y = 0.f;
    bool  _seam = false, _seam_next = false, _was_open = true;
};

}  // namespace spky
```

- [ ] **Step 3: the squash.** Create `engine/zap/zap_squash.h`:

```cpp
#pragma once
#include <cmath>
#include "util/fast_tanh.h"
#include "util/math.h"
#include "zap/zap_config.h"

namespace spky {

// SQSH: a hard, fast levelling compressor into a soft clip. Not Comp
// (fx/comp.h), which is glue after the echo; this one sits before GRIT and
// FLUX and flattens. Arithmetic only per sample; the law runs when the knob
// moves.
class ZapSquash {
public:
    void init(float sr) {
        _sr = sr; _env = 0.f;
        _att = 1.f - std::exp(-1.f / (zap_cfg::kSquashAttS * sr));
        const float keep = _amt; _amt = -1.f;
        set_amount(keep);
    }
    void set_amount(float a) {
        a = clampf(a, 0.f, 1.f);
        if (a == _amt) return;
        _amt = a;
        _thr = std::pow(10.f, -zap_cfg::kSquashDb * a / 20.f);
        _in  = zap_cfg::kSquashDrive / _thr;
        _out = 1.f + (zap_cfg::kSquashGain - 1.f) * a;
        const float rel = zap_cfg::kSquashRelS0 + a * (zap_cfg::kSquashRelS1 - zap_cfg::kSquashRelS0);
        _rel = std::exp(-1.f / (rel * _sr));
        _mix = a < 0.1f ? a * 10.f : 1.f;            // 0 is a wire
    }
    float process(float x) {
        if (_mix <= 0.f) return x;
        const float p = x < 0.f ? -x : x;
        if (p > _env) _env += _att * (p - _env); else _env *= _rel;
        if (_env < 1e-9f) _env = 0.f;
        const float g = _env > _thr ? _thr / _env : 1.f;   // infinity : 1
        const float y = fast_tanh(x * g * _in) * _out;
        return x + _mix * (y - x);
    }
private:
    float _sr = 48000.f, _env = 0.f, _amt = 0.f, _mix = 0.f;
    float _att = 0.f, _rel = 0.f, _thr = 1.f, _in = 1.f, _out = 1.f;
};

}  // namespace spky
```

- [ ] **Step 4: green.** Add the test to `spky_tests`. G1–G4 and S1–S3 pass.

- [ ] **Step 5: RED once each:**

| Gate | Sabotage |
|---|---|
| G1 | `zap_glitch.h`: `float y = x;` → `float y = x * 0.999f;` |
| G2 | `zap_glitch.h`: step 0 returns without `_end()` |
| G3 | `zap_glitch.h`: `kGlitchAt[top + 1]` → `kGlitchAt[top]` |
| G4 clicks | `zap_glitch.h`: `if (--_wait == 0) _seam_next = true;` → `--_wait;` |
| G4 memory | `zap_glitch.h`: `if (back <= _have)` → `if (true)` (reads the NaN) |
| S1 | `zap_squash.h`: `_mix = 1.f` always |
| S2 | `zap_config.h`: `kSquashDb` → `2.f` |
| S3 | `zap_squash.h`: `fast_tanh(x * g * _in)` → `(x * g * _in)` |

- [ ] **Step 6: commit** `feat(zap): GLTCH and SQSH`

---

### Task 3: The engine, the id, the Part, the memory

- [ ] **Step 1: tests first.** Create `tests/test_zap_engine.cpp`:

```cpp
#include <doctest/doctest.h>
#include "zap/zap_engine.h"
#include <algorithm>
#include <cmath>
#include <vector>

using namespace spky;

namespace {
// A ZapEngine with every knob at "as stored".
struct Rig {
    ZapEngine e;
    float tg[LANE_COUNT] = {};
    float tune = 0.5f;
    explicit Rig(float rand = 0.f) {
        tg[LANE_PITCH] = 0.5f; tg[LANE_SOURCE] = 0.5f; tg[LANE_SIZE] = 0.5f;
        tg[LANE_MOTION] = rand; tg[LANE_LEVEL] = 1.f;
        e.set_seed(0x1234abcdu); e.init(48000.f);
        e.set_attack(0.f); e.set_decay(0.5f); e.set_resonance(0.5f); e.set_sub(0.5f);
        e.set_detune(0.f); e.set_filt(0.f);
        push();
    }
    void push() { e.set_targets(tg, tune); }
    void strike(int step, float v, float accent = 0.f) {
        e.set_step(step, v); e.set_accent(accent); e.trigger(tg[LANE_PITCH]);
    }
    std::vector<float> run(int n) {
        std::vector<float> x(static_cast<size_t>(n)); float l, r;
        for (float& y : x) { e.process(l, r); y = l + r; }
        return x;
    }
};
double rms(const std::vector<float>& x) {
    double e = 0; for (float y : x) e += double(y) * y; return std::sqrt(e / double(x.size()));
}
// steps and phrase values that reach family f, variant k
const int   kStepOf[4] = { 0, 4, 2, 1 };
const float kVarOf[3]  = { 0.f, 0.2f, 0.f };
bool same_sound(const ZapSound& a, const ZapSound& b, bool f0) {
    for (int i = f0 ? 0 : 1; i < ZP_COUNT; ++i) if (a.p[i] != b.p[i]) return false;
    return a.burst == b.burst;
}
}

TEST_CASE("zap E1: the engine id is appended, never renumbered") {
    CHECK(ENGINE_FEED == 6);
    CHECK(ENGINE_ZAP == 7);
}

TEST_CASE("zap E2: RAND 0 plays the stored sound, to the bit") {
    Rig g;
    for (int pass = 0; pass < 3; ++pass)
        for (int f = 0; f < 4; ++f)
            for (int k = 0; k < 2; ++k) {
                CAPTURE(f); CAPTURE(k);
                g.strike(kStepOf[f], kVarOf[k]);
                REQUIRE(g.e.slot_for_test() == f * 3 + k);
                CHECK(same_sound(g.e.sound_for_test(), kZapBanks[0][f * 3 + k], f != ZF_BLIP));
            }
}

TEST_CASE("zap E3: RAND redraws every hit and leaves nothing behind") {
    Rig g(1.f);
    g.strike(0, 0.f); const ZapSound a = g.e.sound_for_test();
    g.strike(0, 0.f); const ZapSound b = g.e.sound_for_test();
    CHECK_FALSE(same_sound(a, b, true));
    for (int i = 0; i < 500; ++i) g.strike(i % 16, 0.f);
    g.tg[LANE_MOTION] = 0.f; g.push();
    g.strike(0, 0.f);
    CHECK(same_sound(g.e.sound_for_test(), kZapBanks[0][0], true));
}

TEST_CASE("zap E4: mutation and morph never leave the family") {
    Rig g(1.f);
    g.e.set_width(1.f);
    for (int b = 0; b < zap_cfg::kBanks; ++b) {
        const float knob = (b + 0.5f) / zap_cfg::kBanks;
        g.e.set_detune(knob * knob);
        for (int i = 0; i < 400; ++i) {
            g.strike(0, 0.f);
            const ZapSound& s = g.e.sound_for_test();
            REQUIRE(s.p[ZP_F0] >= kZapFence[ZF_KICK].f0_lo * 0.999f);
            REQUIRE(s.p[ZP_F0] <= kZapFence[ZF_KICK].f0_hi * 1.001f);
            g.strike(2, 0.f);
            const ZapSound& h = g.e.sound_for_test();
            REQUIRE(h.p[ZP_HPF] >= kZapFence[ZF_HAT].hpf_lo * 0.999f);
        }
    }
}

TEST_CASE("zap E5: BANK is eight equal zones of the knob, with hysteresis") {
    Rig g;
    auto turn = [&](float knob) { g.e.set_detune(knob * knob); return g.e.bank_for_test(); };
    for (int b = 0; b < zap_cfg::kBanks; ++b) CHECK(turn((b + 0.5f) / zap_cfg::kBanks) == b);
    CHECK(turn(1.f) == zap_cfg::kBanks - 1);
    CHECK(turn(0.f) == 0);
    // +-0.4 % of travel on a zone's edge, a restless pot: one move at most.
    const float edge = 4.f / zap_cfg::kBanks;
    turn(edge - 0.05f);
    int moves = 0, last = g.e.bank_for_test();
    for (int i = 0; i < 100; ++i) {
        const int b = turn(edge + ((i & 1) ? 0.004f : -0.004f));
        moves += b != last; last = b;
    }
    CHECK(moves <= 1);
}

TEST_CASE("zap E6: FLOW holds a kick and a blip, a snare and a hat stay hits") {
    for (int f = 0; f < 4; ++f) {
        CAPTURE(f);
        Rig g;
        g.e.set_flow(true); g.run(96);
        g.strike(kStepOf[f], 0.f);
        g.run(96000);
        const bool held = f == ZF_KICK || f == ZF_BLIP;
        CHECK((g.e.voice_env(0) > 0.5f) == held);
        if (held) {
            CHECK(g.e.sound_for_test().p[ZP_NOISE] == 0.f);     // noise never drones
            g.e.set_hold(true);                                 // CHOKE lets go
            g.run(96000);
            CHECK(g.e.active_voices() == 0);
        }
    }
}

TEST_CASE("zap E7: an accented step is louder and longer than a weak one") {
    Rig a, b;
    a.strike(0, 0.f, 0.f); b.strike(0, 0.f, 1.f);
    const double loud = rms(a.run(2400)), soft = rms(b.run(2400));
    CHECK(soft < 0.5 * loud);
    CHECK(soft > 0.02 * loud);
    CHECK(b.e.sound_for_test().p[ZP_DEC] < a.e.sound_for_test().p[ZP_DEC]);
}

TEST_CASE("zap E8: FILT closes to near silence on the left and thins the kick on the right") {
    auto level = [](float filt, int step) {
        Rig g; g.e.set_filt(filt); g.run(24000);
        g.strike(step, 0.f); return rms(g.run(9600));
    };
    CHECK(level(-1.f, 2) < 0.05 * level(0.f, 2));      // a hat is gone
    CHECK(level( 1.f, 0) < 0.10 * level(0.f, 0));      // a kick is gone
    CHECK(level(-1.f, 0) > 0.20 * level(0.f, 0));      // the kick stays on the left
}

TEST_CASE("zap E9: BLIP plays the note, the drums play TUNE") {
    Rig g;
    auto f0 = [&](int step, float pitch, float tune) {
        g.tg[LANE_PITCH] = pitch; g.tune = tune; g.push();
        g.strike(step, 0.f); return g.e.sound_for_test().p[ZP_F0];
    };
    // 1/3 of the pitch range is an octave (110 Hz .. 880 Hz over 0 .. 1).
    CHECK(f0(1, 0.6f, 0.5f) / f0(1, 0.6f - 1.f / 3.f, 0.5f) == doctest::Approx(2.0).epsilon(0.001));
    CHECK(f0(1, 0.6f, 1.0f) == doctest::Approx(f0(1, 0.6f, 0.5f)));
    CHECK(f0(0, 0.6f, 0.5f) == doctest::Approx(f0(0, 0.2f, 0.5f)));
    CHECK(f0(0, 0.6f, 1.0f) / f0(0, 0.6f, 0.5f) == doctest::Approx(2.0).epsilon(0.001));
}

TEST_CASE("zap E10: any knobs, any trigger storm: finite and bounded") {
    Rig g(1.f);
    Rng r; r.seed(0x1234abcdu + 9u * 2654435761u);
    float pk = 0.f; bool finite = true;
    for (int k = 0; k < 3000; ++k) {
        for (float& t : g.tg) t = r.next_unipolar();
        g.tune = r.next_unipolar(); g.push();
        g.e.set_attack(r.next_unipolar()); g.e.set_decay(r.next_unipolar());
        g.e.set_resonance(r.next_unipolar()); g.e.set_sub(r.next_unipolar());
        g.e.set_detune(r.next_unipolar()); g.e.set_filt(r.next_bipolar());
        g.e.set_width(r.next_unipolar()); g.e.set_flow(r.next_unipolar() < 0.3f);
        g.strike(int(r.next_unipolar() * 16.f), r.next_bipolar(), r.next_unipolar());
        for (float y : g.run(int(r.next_unipolar() * 800.f) + 1)) { pk = std::max(pk, std::fabs(y)); finite = finite && std::isfinite(y); }
    }
    MESSAGE("peak ", pk);
    CHECK(finite);
    CHECK(pk < 2.f);
}
```

Create `tests/test_zap_part.cpp`:

```cpp
#include <doctest/doctest.h>
#include "instrument.h"
#include <cmath>
#include <functional>
#include <memory>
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
```

- [ ] **Step 2: the engine.** Create `engine/zap/zap_engine.h`:

```cpp
#pragma once
#include <cstdint>
#include "mod/rng.h"
#include "parts/engine_iface.h"
#include "util/math.h"
#include "zap/zap_config.h"
#include "zap/zap_glitch.h"
#include "zap/zap_kit.h"
#include "zap/zap_law.h"
#include "zap/zap_squash.h"
#include "zap/zap_voice.h"

namespace spky {

// ZAP: one mono percussion voice that becomes a different stored sound on
// every step (spec 2026-12-22 zap-rhythm-engine). The slot comes from
// zap_law.h, the sound from zap_kit.h, the audio from zap_voice.h; this class
// owns the knobs, the bank, the filter and the level.
class ZapEngine : public IPartEngine {
public:
    static constexpr int kCtrlInterval = zap_cfg::kCtrlInterval;

    void set_seed(uint32_t seed) { _seed = seed; }   // call BEFORE init

    // GLTCH's ring, host memory; call before init. Without it GLTCH does nothing.
    void init_buffers(float* mem, size_t cells) { _glitch.init_buffer(mem, cells); }
    void init(float sample_rate) override;
    void set_targets(const float* t, float tune) override;
    void trigger(float pitch_norm) override;
    void trigger_chord(const float* pitches_norm, int n) override;
    void set_chord(const float* pitches_norm, int n) override;
    void process(float& outL, float& outR) override;
    void set_flow(bool flow) override;
    void set_hold(bool on) override;
    void set_width(float n) override { _color = clampf(n, 0.f, 1.f); }
    void set_accent(float a) override { _accent = clampf(a, 0.f, 1.f); }
    // The filter's two states count as sound: a kick frozen in them would ring
    // out when the deck comes back.
    void silence() override { _voice.kill(); _glitch.kill(); _dj1 = _dj2 = 0.f; _auto_pending = false; }

    // Part pushes this in front of every fire: the running step and the phrase
    // value it holds (times RANGE, before SMOOTH).
    void set_step(int step, float v) { _step = step; _slot = zap_slot(step, v); }
    void set_step_clock(float samples) { _glitch.set_step_samples(samples); }

    // VOICE row, under the ZAP captions.
    void set_attack(float n)    { _att_n = clampf(n, 0.f, 1.f); }     // ATK
    void set_decay(float n)     { _dec_n = clampf(n, 0.f, 1.f); }     // DEC
    void set_resonance(float n) { _sweep_n = clampf(n, 0.f, 1.f); }   // SWEEP
    void set_sub(float n)       { _noise_n = clampf(n, 0.f, 1.f); }   // NOISE
    void set_detune(float n);                                          // BANK
    void set_filt(float t)      { _filt = clampf(t, -1.f, 1.f); }     // FILT

    // LINK and the upper zone of LVL, re-pointed by the control law.
    void set_glitch(float n) { _glitch.set_amount(n); }                // GLTCH
    void set_squash(float n) { _squash.set_amount(n); }                // SQSH

    int   active_voices() const { return _voice.active() || _glitch.kind() != ZapGlitch::Off ? 1 : 0; }
    float voice_env(int v) const { return v == 0 ? _voice.env() : 0.f; }

    // --- observation (tests). Not used on the audio path. ---
    int  slot_for_test() const { return _slot; }
    int  bank_for_test() const { return _bank; }
    ZapGlitch::Kind glitch_for_test() const { return _glitch.kind(); }
    const ZapSound& sound_for_test() const { return _last; }   // as struck

private:
    void _strike(float pitch_norm);
    void _control_tick();
    void _dj_update();
    float _note_hz(float pitch_norm) const;

    ZapVoice  _voice;
    ZapGlitch _glitch;
    ZapSquash _squash;
    Rng      _mut;
    ZapSound _last = {};

    uint32_t _seed = 0x5A415021u;   // "ZAP!"
    float _sr = 48000.f;
    int   _ctrl_ctr = 0;
    int   _slot = 0, _step = 0;
    int   _bank = 0;
    float _bank_n = 0.f;

    float _clang = 0.5f, _size = 0.5f, _rand = 0.f, _level = 1.f, _tune = 0.5f;
    float _att_n = 0.f, _dec_n = 0.5f, _sweep_n = 0.5f, _noise_n = 0.5f, _filt = 0.f;
    float _color = 0.f, _accent = 0.f, _pitch = 0.5f;
    float _blip_f0 = 0.f;           // > 0 while a held BLIP follows its note
    bool  _flow = false, _hold = false, _auto_pending = false;

    float _gain = 0.f, _gain_k = 1.f, _gl = 0.7071f, _gr = 0.7071f;
    float _dj_smooth = 1.f, _filt_s = 0.f;
    float _dj_a1 = 1.f, _dj_a2 = 0.f, _dj_a3 = 0.f, _cx = 1.f, _c1 = 0.f, _c2 = 0.f;
    float _dj1 = 0.f, _dj2 = 0.f;
};

}  // namespace spky
```

Create `engine/zap/zap_engine.cpp`:

```cpp
#include "zap/zap_engine.h"
#include "pitch/quantizer.h"
#include "synth/synth_engine.h"
#include <cmath>

namespace spky {

static_assert(ZapEngine::kCtrlInterval == SynthEngine::kCtrlInterval,
              "ZAP's control raster must be the instrument's");

namespace {
// tan(x), x up to 1.3: Pade [3/2], as AIR's air_tan_wide (tag
// attic/air-2026-12-10, 1.2 % low at worst).
inline float tan_wide(float x) {
    if (x > 1.3f) x = 1.3f;
    const float x2 = x * x;
    return x * (15.f - x2) / (15.f - 6.f * x2);
}
}  // namespace

void ZapEngine::init(float sample_rate) {
    _sr = sample_rate > 1.f ? sample_rate : 48000.f;
    _voice.init(_sr, _seed ^ 0x4E4F4953u);      // "NOIS"
    _mut.seed(_seed);
    _glitch.init(_sr, _seed ^ 0x474C5443u);     // "GLTC"
    _squash.init(_sr);
    _gain_k = 1.f - std::exp(-1.f / (zap_cfg::kLevelTauS * _sr));
    _dj_smooth = 1.f - std::exp(-static_cast<float>(kCtrlInterval) / (_sr * zap_cfg::kDjSmoothS));
    _gain = 0.f;
    _dj1 = _dj2 = 0.f;
    _filt_s = _filt;
    _ctrl_ctr = 0;
    _blip_f0 = 0.f;
    _auto_pending = false;
    _dj_update();
}

void ZapEngine::set_targets(const float* t, float tune) {
    _clang = clampf(t[LANE_SOURCE], 0.f, 1.f);
    _size  = clampf(t[LANE_SIZE],   0.f, 1.f);
    _rand  = clampf(t[LANE_MOTION], 0.f, 1.f);
    _level = clampf(t[LANE_LEVEL],  0.f, 1.f);
    _pitch = t[LANE_PITCH];
    _tune  = clampf(tune, 0.f, 1.f);
}

// The control law hands DETUNE over SQUARED (every engine but FEED), so the
// root undoes it and the eight zones are equal in knob travel. The bank moves
// only when the knob clears a zone edge by kBankHyst.
void ZapEngine::set_detune(float n) {
    if (n == _bank_n) return;
    _bank_n = n;
    const float x = std::sqrt(clampf(n, 0.f, 1.f)) * static_cast<float>(zap_cfg::kBanks);
    const float h = zap_cfg::kBankHyst * static_cast<float>(zap_cfg::kBanks);
    if (x < static_cast<float>(_bank) - h || x >= static_cast<float>(_bank + 1) + h) {
        int b = static_cast<int>(x);
        _bank = b < 0 ? 0 : (b > zap_cfg::kBanks - 1 ? zap_cfg::kBanks - 1 : b);
    }
}

float ZapEngine::_note_hz(float p) const {
    return 110.f * std::pow(8.f, clampf(p, Quantizer::NOTE_FLOOR_NORM, 1.f));
}

void ZapEngine::trigger(float pitch_norm) {
    _glitch.hit(_step);
    _strike(pitch_norm);
}

void ZapEngine::trigger_chord(const float* pitches_norm, int n) {
    if (n > 0) trigger(pitches_norm[0]);
}

// Cold: it runs once per hit, and compiled for size it is a third of the -O3
// code (the firmware's SD images have little SRAM_EXEC left).
// stored sound -> COLOR's morph -> RAND's mutation -> the family fence -> the
// knobs. The knobs come after the fence: what the player turns may leave the
// category, what the machine draws may not.
__attribute__((noinline, cold))
void ZapEngine::_strike(float pitch_norm) {
    const int fam = _slot / zap_cfg::kVariants;
    ZapSound s = kZapBanks[_bank][_slot];
    if (_color > 0.f) {
        zap_morph(s, kZapBanks[_bank][kZapPartner[_slot]], _color * zap_cfg::kMorphMax);
        zap_fence(fam, s);
    }
    zap_mutate(s, fam, _rand, _mut);
    float* p = s.p;

    // CLANG: 0 clean, 0.5 as stored, 1 metal.
    if (_clang < 0.5f) {
        p[ZP_FM] *= 2.f * _clang;
        p[ZP_AM] *= 2.f * _clang;
    } else {
        const float u = 2.f * _clang - 1.f;
        p[ZP_FM]  = p[ZP_FM] * (1.f + u * (zap_cfg::kClangFmMax - 1.f)) + u * zap_cfg::kClangFmAdd;
        p[ZP_AM] += (1.f - p[ZP_AM]) * u * zap_cfg::kClangAmAdd;
    }
    p[ZP_SWEEP] *= zap_cfg::kSweepMax * _sweep_n;
    // NOISE: 0 tone only, 0.5 as stored, 1 the family's kNoiseMax.
    p[ZP_NOISE] = _noise_n < 0.5f
        ? p[ZP_NOISE] * 2.f * _noise_n
        : p[ZP_NOISE] + (zap_cfg::kNoiseMax[fam] - p[ZP_NOISE]) * (2.f * _noise_n - 1.f);
    const float len = std::pow(2.f, (2.f * _dec_n - 1.f) * zap_cfg::kDecOct)
                    * (1.f - zap_cfg::kAccentDec * _accent);
    p[ZP_DEC]  *= len;
    p[ZP_HOLD] *= len;
    p[ZP_ATT]  += zap_cfg::kAttMaxS * _att_n * _att_n * _att_n;

    // BLIP plays the phrase's quantized note, so it is in key with the other
    // deck. The drums only follow TUNE.
    _blip_f0 = 0.f;
    if (fam == ZF_BLIP) {
        _blip_f0 = p[ZP_F0] / zap_cfg::kNoteRefHz;
        p[ZP_F0] = _blip_f0 * _note_hz(pitch_norm);
    } else {
        p[ZP_F0] *= std::pow(2.f, (_tune - 0.5f) * zap_cfg::kTuneSemis * (1.f / 12.f));
    }

    const float pan = p[ZP_PAN];
    _gl = std::sqrt(0.5f * (1.f - pan));
    _gr = std::sqrt(0.5f * (1.f + pan));

    // FLOW holds a kick or a blip until the next step; a snare or a hat stays
    // a hit. A held hat is a whistle and held noise is what ended AIR.
    const bool sustain = _flow && !_hold && (fam == ZF_KICK || fam == ZF_BLIP);
    if (sustain) p[ZP_NOISE] = 0.f;
    else         _blip_f0 = 0.f;
    _last = s;
    _voice.strike(s, 1.f - zap_cfg::kAccentVel * _accent, sustain);
}

void ZapEngine::set_chord(const float* pitches_norm, int n) {
    if (n > 0 && _blip_f0 > 0.f && _voice.active())
        _voice.set_inc(_blip_f0 * _note_hz(pitches_norm[0]));
}

void ZapEngine::set_flow(bool flow) {
    if (flow == _flow) return;
    _flow = flow;
    if (_flow) _auto_pending = true;
    else       _voice.release();
}

void ZapEngine::set_hold(bool on) {
    if (on == _hold) return;
    _hold = on;
    if (_hold)      { _voice.release(); _auto_pending = false; }
    else if (_flow) _auto_pending = true;
}

void ZapEngine::_control_tick() {
    // FILT: the knob, with LANE_SIZE as its modulation around the centre.
    const float want = clampf(_filt + 2.f * (_size - 0.5f), -1.f, 1.f);
    if (_filt_s != want) {
        const float d = want - _filt_s;
        _filt_s = (d < 1e-4f && d > -1e-4f) ? want : _filt_s + d * _dj_smooth;
        _dj_update();
    }
}

__attribute__((noinline, cold))
void ZapEngine::_dj_update() {
    const float a = _filt_s < 0.f ? -_filt_s : _filt_s;
    const float u = clampf((a - zap_cfg::kDjDead) / (1.f - zap_cfg::kDjDead), 0.f, 1.f);
    const float b = clampf(u / zap_cfg::kDjBlend, 0.f, 1.f);
    const float hz = _filt_s < 0.f
        ? zap_cfg::kDjLpTopHz * std::pow(zap_cfg::kDjLpSpan, -u)
        : zap_cfg::kDjHpBotHz * std::pow(zap_cfg::kDjHpSpan,  u);
    const float g = tan_wide(3.14159265f * hz / _sr);
    _dj_a1 = 1.f / (1.f + g * (g + zap_cfg::kDjK));
    _dj_a2 = g * _dj_a1;
    _dj_a3 = g * _dj_a2;
    if (_filt_s < 0.f) { _cx = 1.f - b; _c1 = 0.f;                _c2 = b;  }
    else               { _cx = 1.f;     _c1 = -b * zap_cfg::kDjK; _c2 = -b; }
}

void ZapEngine::process(float& outL, float& outR) {
    if (_auto_pending) { _auto_pending = false; _strike(_pitch); }
    if (--_ctrl_ctr <= 0) { _ctrl_ctr = kCtrlInterval; _control_tick(); }
    const float x = _squash.process(_glitch.process(_voice.process()));
    const float v3 = x - _dj2;
    const float v1 = _dj_a1 * _dj1 + _dj_a2 * v3;
    const float v2 = _dj2 + _dj_a2 * _dj1 + _dj_a3 * v3;
    _dj1 = 2.f * v1 - _dj1;
    _dj2 = 2.f * v2 - _dj2;
    _gain += _gain_k * (_level * zap_cfg::kDeckGain - _gain);
    const float y = (_cx * x + _c1 * v1 + _c2 * v2) * _gain;
    outL = y * _gl;
    outR = y * _gr;
}

}  // namespace spky
```

- [ ] **Step 3: the seams in the engine core.**

`engine/parts/engine_iface.h`, before `ENGINE_COUNT`:

```cpp
    ENGINE_ZAP = 7,
```

`engine/mod/lane.h`, beside the lane's other observers:

```cpp
    // The held phrase value times RANGE, BEFORE SMOOTH. ZAP picks its sound
    // from it: at the fire the slew has not arrived yet, and the smoothed
    // output names the wrong slot on 44-45 % of the hits (measured
    // 2026-12-22 at SMOOTH 0.3, 0.6 and 0.97).
    float ranged_target() const { return _ranged(_target); }
```

`engine/mod/super_modulator.h`:

```cpp
    float pitch_phrase_value() const { return _lanes[LANE_PITCH].ranged_target(); }
```

`engine/parts/part.h`: include `"zap/zap_engine.h"`; a member `ZapEngine _zap;`
beside `_feed`; accessors `zap()` in both constnesses; `case ENGINE_ZAP:
return static_cast<IPartEngine*>(&_zap);` in `_engine_for`; the ZAP line in
`active_voices()` and `voice_env()`; `_zap.` in **all six** `set_voice_*`
forwards (a missing one is a dead knob, and P5 catches it); and two new
defaults at the end of `init`'s parameter list:

```cpp
              float* bbd_l = nullptr, float* bbd_r = nullptr,
              float* zap_mem = nullptr, size_t zap_cells = 0);
```

`engine/parts/part.cpp`, in `init`, beside FEED's lines:

```cpp
    _zap.set_seed(seed_base ^ 0x5A415021u);     // "ZAP!"
    _zap.init_buffers(zap_mem, zap_cells);      // before init
    _zap.init(sample_rate);
```

in `_fire_trigger`, before the engine is triggered:

```cpp
    if (_engine_id == ENGINE_ZAP) {
        _zap.set_step(_mod.pitch_cur_step(), _mod.pitch_phrase_value());
        _zap.set_step_clock(_mod.pitch_step_samples());
    }
```

and where the chord mask is published:

```cpp
    // A drum deck offers PULL no harmony: most of its notes are not heard as
    // notes.
    _chord_pc = (_note_deck() && _engine_id != ENGINE_ZAP) ? pc_mask12(chord, nch) : 0;
```

`engine/instrument.h`, in `FxMem` and beside `set_link`:

```cpp
    // The ZAP part engine's GLTCH ring, one block of zap_cells floats per deck,
    // a power of two (zap_cfg::kGlitchCells is what the hosts pass). SDRAM on
    // the Seed. nullptr -> GLTCH does nothing on that deck; ZAP itself plays.
    float* zap[PART_COUNT] = {};
    size_t zap_cells = 0;
```

```cpp
    // ZAP's own two stages (spec 2026-12-22 section 7). The control law
    // re-points LINK and LVL's upper zone at them on a ZAP deck.
    void set_zap_glitch(int p, float n)            { _parts[p].zap().set_glitch(n); }
    void set_zap_squash(int p, float n)            { _parts[p].zap().set_squash(n); }
```

`engine/instrument.cpp`: `mem.zap[PART_A], mem.zap_cells` and
`mem.zap[PART_B], mem.zap_cells` at the end of the two `init` calls.

- [ ] **Step 4: `Part`'s constructor.** A new engine member grows the inlined
constructor. Commit `c8c3a9c8` (reachable from tag `attic/air-2026-12-10`) moves
it out of line and marks it cold; it measured 9220 → 3776 B there. Take the
same ten lines.

- [ ] **Step 5: the build sites.** `engine/zap/zap_engine.cpp` and
`engine/zap/zap_banks.cpp` go beside `engine/feed/feed_engine.cpp` in
`CMakeLists.txt` (`spky_tests`, `render`, `sweep`, `spky_probe_tests`),
`bench/Makefile`, `bench/audition/Makefile`, `host/vcv/Makefile` and
`shell/Makefile`.

- [ ] **Step 6: the memory.** `PART_COUNT * zap_cfg::kGlitchCells` floats, the
`bbd` idiom one line above: `host/render/main.cpp`, `host/sweep/main.cpp`,
`host/vcv/src/Fireflow.cpp`, and in `DSY_SDRAM_BSS` `shell/sdram_mem.cpp`,
`bench/mem.cpp`, `bench/audition/memory.cpp` (its size sum too). Then
`m.zap[p] = ...; m.zap_cells = zap_cfg::kGlitchCells;`. Commit `74dc5025` is the
same work for AIR and shows every place.

- [ ] **Step 7: the names and the tripwires.** `engine/param_table.h`
(`P_ENGINE_A/B` 0..7, 8 steps, and the comment), `host/render/scenario.cpp`
(`"zap"`), `host/sweep/main.cpp` (`engine_name`). These fail by design; teach
each one ZAP, do not only raise the number:

- `tests/test_deck_bus.cpp`: the `static_assert(ENGINE_COUNT == 7)`, its
  comment's two questions, and ZAP in the engine list of the sweep.
- `tests/test_bbd_engine.cpp:22`, `tests/test_feed_engine.cpp:229`: the count.
- `tests/test_param_table.cpp`: hi = 7, `ENGINE_ZAP`.
- `tests/test_part.cpp`: both name tables and the id pin.
- `tests/test_scenario.cpp`: `"zap"` parses.
- `tests/test_pitch_range_law.cpp`, `tests/test_pull.cpp`: read them; the first
  list is about melodic engines, the second needs ZAP as "offers no chord".

Then `Grep "ENGINE_FEED"` over `tests host bench shell control tools` and
account for every hit in the report. The control-law and panel hits belong to
Task 4.

- [ ] **Step 8: green.** E1–E10, P1–P6 and the baseline. Both render hashes
unchanged.

- [ ] **Step 9: RED once each:**

| Gate | Sabotage |
|---|---|
| E1 | `ENGINE_ZAP = 8` |
| E2 | `zap_kit.h`: `if (amount <= 0.f) return;` → `amount += .01f;` |
| E3 | `zap_engine.cpp`: start from `_last` instead of the stored sound |
| E4 | `zap_kit.h`: drop `zap_fence` in `zap_mutate` |
| E5 zones | `zap_engine.cpp`: drop the `std::sqrt` |
| E5 hysteresis | `zap_config.h`: `kBankHyst` → `0.f` |
| E6 | `zap_engine.cpp`: `sustain` for every family |
| E7 | `zap_config.h`: `kAccentVel` → `0.f` |
| E8 | `zap_engine.cpp`: left side `_cx = 1.f; _c2 = 0.f` |
| E9 | `zap_engine.cpp`: `fam == ZF_BLIP` → `ZF_KICK` in the pitch branch |
| E10 | `zap_config.h`: `kDeckGain` → `3.f` |
| P1 | Z2's sabotage |
| P2 | `part.cpp`: `_mod.lane_output(LANE_PITCH)` instead of the phrase value |
| P3 | `part.cpp`: `0.f` instead of the phrase value |
| P4 | `part.cpp`: `_note_deck()` alone |
| P5 | `part.h`: drop one forward, for example `_zap.set_sub(n);` |
| P6 | `instrument.cpp`: `nullptr, 0` for deck A; then `set_zap_squash` empty |

- [ ] **Step 10: commit** `feat(zap): engine id 7, the engine, the Part and the memory`

---

### Task 4: The seventh ENG slot, in the law, the panels, VCV and the shell

Order: 0 Synth, 1 Wave, 2 Body, 3 Feed, **4 Zap**, 5 BBD, 6 Sampler. Commit
`48c09566` did this for AIR; read it first, it names every file.

- [ ] **Step 1: law tests.** In `tests/control_recorder.h` add
`REC_P(set_zap_glitch) REC_P(set_zap_squash)` beside `REC_P(set_comp)`. Append
to `tests/test_control_law.cpp`:

```cpp
TEST_CASE("law: on a ZAP deck LINK is GLTCH and LVL's upper zone is SQSH") {
    for (int d = 0; d < 2; ++d) {
        CAPTURE(d);
        Rig r;
        r.k[d ? ENGINE_B : ENGINE_A] = 4.f; r.tick();
        CHECK(r.inst.last("set_engine", d) == float(spky::ENGINE_ZAP));
        REQUIRE(r.inst.engine_id(d) == spky::ENGINE_ZAP);
        r.k[d ? LINK_B : LINK_A] = 0.7f; r.k[d ? COMP_B : COMP_A] = 0.8f; r.tick();
        CHECK(r.inst.last("set_zap_glitch", d) == doctest::Approx(0.7f));
        CHECK(r.inst.last("set_link", d) == 0.f);
        CHECK(r.inst.last("set_zap_squash", d) == doctest::Approx(0.5f));
        CHECK(r.inst.last("set_comp", d) == 0.f);
        CHECK(r.inst.last("set_part_level", d) == 1.f);
        r.k[d ? COMP_B : COMP_A] = 0.3f; r.tick();
        CHECK(r.inst.last("set_zap_squash", d) == 0.f);
        CHECK(r.inst.last("set_part_level", d) == doctest::Approx(0.5f));
        // Leaving ZAP gives both knobs their normal job back.
        r.k[d ? COMP_B : COMP_A] = 0.8f; r.k[d ? ENGINE_B : ENGINE_A] = 0.f;
        r.tick(); r.tick();
        CHECK(r.inst.last("set_link", d) == doctest::Approx(0.7f));
        CHECK(r.inst.last("set_zap_glitch", d) == 0.f);
        CHECK(r.inst.last("set_comp", d) == doctest::Approx(0.7f * std::pow(0.5f, 0.6f)));
        CHECK(r.inst.last("set_zap_squash", d) == 0.f);
    }
}

TEST_CASE("law: ZAP re-points no lane base and takes the squared DETUNE") {
    auto base = [](int lane) { return "set_target_base/" + std::to_string(lane); };
    for (int d = 0; d < 2; ++d) {
        CAPTURE(d);
        Rig r;
        r.k[d ? ENGINE_B : ENGINE_A] = 4.f; r.tick();
        REQUIRE(r.inst.engine_id(d) == spky::ENGINE_ZAP);
        r.k[d ? DETUNE_B : DETUNE_A] = 0.6f; r.k[d ? SUB_B : SUB_A] = 0.3f;
        r.k[d ? SOURCE_B : SOURCE_A] = 0.8f; r.k[d ? DEPTH_B : DEPTH_A] = 0.2f;
        r.k[d ? STAGES_B : STAGES_A] = 0.9f;
        r.tick();
        CHECK(r.inst.last(base(spky::LANE_SIZE), d) == 0.5f);
        CHECK(r.inst.last(base(spky::LANE_SOURCE), d) == doctest::Approx(0.8f));
        CHECK(r.inst.last(base(spky::LANE_MOTION), d) == doctest::Approx(0.2f));
        CHECK(r.inst.last(base(spky::LANE_PITCH), d) == 0.5f);
        CHECK(r.inst.last("set_voice_detune", d) == doctest::Approx(0.36f));
    }
}
```

- [ ] **Step 2: the law**, `control/control_law.h`. Two ids after `D_PAN`:
`D_ZAP_GLITCH, D_ZAP_SQUASH,`. Two cached setters beside `set_comp`:

```cpp
        void set_zap_glitch(int p, float v)      { if (law.deck(p, D_ZAP_GLITCH, v)) to.set_zap_glitch(p, v); }
        void set_zap_squash(int p, float v)      { if (law.deck(p, D_ZAP_SQUASH, v)) to.set_zap_squash(p, v); }
```

The `set_link` line becomes:

```cpp
            // GLTCH: on a ZAP deck the LINK knob drives the engine's own glitch
            // stage and the echo's thinning is off (spec 2026-12-22 section 7).
            const bool  zapDeck  = inst.engine_id(p) == spky::ENGINE_ZAP;
            const float linkKnob = mv(p ? LINK_B : LINK_A);
            inst.set_link(p, zapDeck ? 0.f : linkKnob);
            inst.set_zap_glitch(p, zapDeck ? linkKnob : 0.f);
```

The `set_comp` call becomes:

```cpp
            // SQSH: a ZAP deck's upper zone is the engine's squash, linear over
            // the zone, and the glue compressor after the echo is off.
            const float zone = lvlKnob <= kLvlCompSplit ? 0.f
                             : (lvlKnob - kLvlCompSplit) / (1.f - kLvlCompSplit);
            inst.set_comp(p, zapDeck || zone <= 0.f ? 0.f
                             : kCompTop * std::pow(zone, kCompShape));
            inst.set_zap_squash(p, zapDeck ? zone : 0.f);
```

The dispatch gains `eng == 4 ? spky::ENGINE_ZAP :` and BBD moves to 5. Rewrite
the comment above it (order, date) and add one ledger line: ZAP re-points no
lane base; its two re-pointed knobs are LINK and LVL's upper zone.

- [ ] **Step 3: the old slot numbers.** Exactly eight existing cases in
`tests/test_control_law.cpp` go red now, and only because of slot literals:
BBD 4 → 5, Sampler 5 → 6, the remap table 6 → 7 entries, the hook's slot 5 → 6.
Tried in the scratch copy: with only those edits all 31 cases are green. If a
ninth case goes red, stop: that is a real regression. The other files with slot
literals are in `48c09566`: `test_boot_patch`, `test_control_params`,
`test_controls_map`, `test_law_cache`, `test_pitch_range_law`,
`test_rec_snap_instrument`, `test_seed_audition_init`,
`bench/audition/init_patch.cpp`.

- [ ] **Step 4: RED:** `set_zap_glitch(p, linkKnob)`; `set_link(p, linkKnob)`;
`set_comp` without `zapDeck ||`; `set_voice_detune` skipped on ZAP. The first
three turn the first case red, the last one the second.

- [ ] **Step 5: the panel**, `host/vcv/res/gen_panel.py`. ENGINE range 0..6;
`DYN_WORDS_MAX = 7`, used by the header struct and the padding; one new row and
a fifth column:

| Row | words |
|---|---|
| MELODY | VARY VARY VARY VARY **VARY** VARY SCAN |
| ATTACK | ATK ATK HIT RISE **ATK** ATK ATK |
| DECAY | DEC DEC DAMP FALL **DEC** TAIL DEC |
| RES | RES RES CHAR RATIO **SWEEP** TILT RES |
| SUB | SUB SUB EXCIT SUB **NOISE** INPUT LEN |
| FILT | FILT FILT BRITE FILT **FILT** LOSS FILT |
| SOURCE | TIMB FRAME MATL BOND **CLANG** DRIVE ORG |
| DETUNE | DTUN DTUN DTUN SPRD **BANK** DTUN DTUN |
| DEPTH | DPTH DPTH SWAY DPTH **RAND** RPTS SCAT |
| LINK (new) | LINK LINK LINK LINK **GLTCH** LINK LINK |

LVL keeps its word: it is still a level knob. Run the generator from
`host/vcv/`, then `res/test_panel.py` and `res/test_hw_panel.py` as plain
scripts (pytest is not installed). `kParamLayoutHash` changes on purpose; the
board forgets its stored panel state once.

- [ ] **Step 6: VCV and the shell.** `host/vcv/src/Fireflow.cpp`: every slot
literal (`bbd_deck`, `MelodyQuantity`, the factory-sample autoload,
`isBbdSelected`, `samplerDeck`), the switch labels, one `kEngineShades` entry,
the tooltip names of LINK on a ZAP deck. `shell/controls.h`:
`kEngineSlotBbd = 5`.

- [ ] **Step 7: the stored workloads.** `shell/workloads.json` holds ENGINE rows
as pot positions for six slots. Take `tools/remap_engine_slots.py` and its test
from the tag (`git show attic/air-2026-12-10:tools/remap_engine_slots.py`),
run it once, regenerate with `shell/gen_workloads.py`, and check in the diff
that only ENGINE rows moved. `tools/pick_workloads.py`: the `bbd_swap_*`
gestures. Register the test in `CMakeLists.txt`.

- [ ] **Step 8: a scenario.** `host/render/scenarios/zap_rhythm.json`: deck A on
`zap`, STEP 16, RANGE 0.5, DENS swept 0.1 → 1 over 16 s, then RANGE 0 → 1, then
the bank through its eight zones, then FLOW. Check: not silent, no NaN, peak
under 1. No hash.

- [ ] **Step 9: everything.** Full desktop build and `ctest`, then
`host/vcv/build-local.sh install`, then a headless screenshot of both panels
with a ZAP deck. Tell Bastian to restart Rack.

- [ ] **Step 10: commit** `feat(zap): ENG slot 4 in the law, the panels, VCV and the shell`

---

### Task 5: STOP GATE — ten minutes in Rack

**NEEDS BASTIAN.** Nothing after this task starts before his answer.

**Answered 2026-12-22: keep it.** His words are in `docs/by-ear-decisions.md`.
He did not answer questions 2 to 4 one by one. Out of the session came three
changes: banks with a character of their own, a stronger SQSH, and SQSH printed
on the LVL knob of a ZAP deck.

- [x] Hand over the installed module with three starting points: a dry kit
(RAND 0, GLTCH 0, LVL 0.6), a moving one (RAND 0.5, RANGE 0.5, GLTCH 0.3), a
wrecked one (GLTCH 1, LVL full, reverb send open).
- [ ] He plays at least ten minutes against a melodic deck. Ask:
  1. Is this an instrument you want to keep playing?
  2. Is the kick strong enough, are the hats too much?
  3. GLTCH on LINK and SQSH at the top of LVL: right places?
  4. Does the hard cut of the kick bother you? (The input for Task 10.)
- [x] Write his words into `docs/by-ear-decisions.md`. A "no" to question 1 ends
the plan here, the way AIR ended: tag, attic note, no merge.

---

### Task 6: The banks

Rewritten 2026-12-22. The first version drew banks 2–8 around bank 1 and let
Bastian pick; he found the drawn banks too alike, so they are written now (spec
section 5).

- [x] Eight kits, one idea each, in `host/zapkit/zap_gen.h`; `zapkit emit
engine/zap/zap_banks.cpp`, V6 (no two banks alike) and V7 (table = kits, inside
the fence) added and proven red.
- [x] He plays the eight banks: *"ne passt alles"*, 2026-12-22, no notes. For later
changes:
`build/zapkit audition <out.wav>` renders one loop per bank, `build/zapkit
distance` prints how far they are apart.
- [x] Record the outcome in `docs/by-ear-decisions.md`. A change to the fence or
to `kZapLaw` after that needs another look at every bank.
- [x] No sound changed, so only the documents are committed.

---

### Task 7: The by-ear constants and the level

**NEEDS BASTIAN** for the listening half.

- [ ] One constant at a time, in this order: `kOverrideAt` (how soon the phrase
takes over), the mutation widths in `kZapLaw`, `kGlitchChance` and the zones in
`kGlitchAt`, `kSquashDb` / `kSquashDrive` / the releases, `kAccentVel`,
`kDecOct`, `kNoiseMax`, `kMorphMax`.
- [ ] Every confirmed value loses its "BY EAR, first try" tag and gets a dated
line in `docs/by-ear-decisions.md`.
- [x] (2026-12-23, after the last kit change: peaks 0.16-0.19 plain against
SYNTH's 0.21, 0.146-0.185 at the top of LVL against 0.172. Gains unchanged. The
95th percentile does not suit short banks: bank 2 reads 0.003.)
Level probe through the real `Instrument` (STEP 16, DENS 0.7, 95th
percentile of 10 ms windows). First numbers: ZAP 0.0876 against SYNTH 0.0856
plain, 0.1592 against 0.1757 at the top of LVL. Repeat after the last change and
set `kDeckGain` and `kSquashGain` so both pairs stay within 1.5 dB.
- [ ] Suite green, commit `feat(zap): by-ear pass`

---

### Task 8: Firmware — memory, placement, images

In an ARM shell, never `source env.sh`.

- [x] Clean play image: `make -C shell clean`, then
`make -C shell -j8 images SHELL_PANEL_SCAN=1 SHELL_KEYS_NC=1`; the same with
`SHELL_SD=1`.
- [x] From the map, before and after: `ZapEngine::process` (2180 B in the
prototype build), `_strike` (1248 B), `ZapGlitch::hit` (924 B), free bytes in
`SRAM_EXEC`, `ITCM_HOT` and AXI `.bss`. The banks must lie in QSPI with their
copy in D2 SRAM, and the two rings, 512 KB, in SDRAM.
- [x] `ZapEngine::process` into `shell/itcm_hot.ld`: done in Task 3, see the
execution record.
- [x] `cmp` against the previous image before anything is flashed (the
stale-object trap).
- [x] Commit `feat(zap): firmware memory and placement`

---

### Task 9: The board

**NEEDS BASTIAN'S GO.** Ask before flashing and quote his answer. The method is
`docs/hardware/cpu-hunt-measured.md` §4 and §7. The desktop does not rank the
board, so no desktop number may stand in for a missing one.

- [x] Workloads: ZAP on one deck (the other on SYNTH) with GLTCH/SQSH at 0/0,
1/0, 0/1, 1/1; a held FLOW kick; ZAP on both decks; ZAP against each other
engine; the hunt's twenty hardest patches again.
- [x] Record the engine section's mean cycles for the ZAP deck and for a SYNTH
deck in the same image, and the cost of one strike (a block with a hit minus a
block without).
- [x] **Gates:** no workload over 945 000 cycles; ZAP's engine section no higher
than SYNTH's in the same image. The old twenty may not have moved by more than
the run-to-run spread.
- [x] (Not needed: worst ZAP block 848 k.) If a ZAP pairing is over the line, the levers in this order: `process`
into ITCM, a smaller ring in faster memory, SQSH's division through a table.
Lowering the control rate is not a lever.
- [x] Results into `docs/bench/` and `docs/engine-map.md`. Leave the board on the
play image and check that his stored patch survived.
- [x] Commit `docs(zap): measured on Rev A`

---

### Task 10 (optional): A second voice for the kick

**Skipped, 2026-12-22.** The hard cut does not bother him.

Built only if Task 9 leaves room **and** Bastian answered question 4 of Task 5
with yes. Otherwise write one line into the roadmap and skip it.

**What it is:** the kick gets its own `ZapVoice`. Snare, hat and blip share the
other one and keep cutting each other. A kick rings under them and is cut only
by the next kick.

**What it costs:** by instruction count about 275 on top of 601 per sample.
That is an estimate; the gate is the board.

- [ ] Test first, `zap E11`: strike the sub kick, 6000 samples later a hat; the
energy under 200 Hz in the following 6000 samples is at least half of what the
kick alone has there. Red with one voice.
- [ ] `ZapVoice _kick;` beside `_voice`; `_strike` picks by family; pan gains per
voice, latched at the strike; `process` sums both before GLTCH; `silence`,
`set_hold` and `set_flow` reach both; `active_voices()` counts both,
`voice_env(1)` shows the kick. In FLOW a new blip releases a held kick, so two
drones never stack.
- [ ] V3's click check for both voices, E10's bound again, the level probe of
Task 7 again.
- [ ] A/B in Rack through a menu entry, one voice against two. He decides; the
loser and the menu entry are removed.
- [ ] Task 9's measurement again, same gates.

---

### Task 11: Documents and closing

- [ ] `docs/engine-map.md`: ZAP's fan-in, the slot shares, the SMOOTH trap, the
levels, the board numbers.
- [ ] `docs/gotchas.md`: a host that forgets `FxMem::zap` gets ZAP without
GLTCH, silently; the slot must be read before SMOOTH; LINK and LVL's top mean
something else on a ZAP deck.
- [ ] `docs/roadmap.md` (M5k), `README.md`, the spec's status line,
`host/vcv/README.md`.
- [ ] Full build, full `ctest`, `host/vcv/build-local.sh install`.
- [ ] Merge only on Bastian's go.

---

## Execution record

Where the built code differs from the listings above, the code is right.

- **Task 3, `silence()`.** The first version left the DJ filter's states alone.
  A STEP deck switched away from ZAP and back rang out the frozen kick (0.000534
  against the test's limit of 2.7e-05). The existing swap test in
  `tests/test_part.cpp` found it.
- **Task 3, the banks' memory.** The plan read them from QSPI in the audio
  interrupt. Saving the panel state unmaps the QSPI while the audio runs, so a
  hit during a save would have read an unmapped address. The engine now reads
  through `zap_sound()`, and `shell/zap_banks_d2.cpp` copies the table to D2
  SRAM at boot. The table itself lies in `.qspi_rodata`: `.qspiflash_data` ends
  512 B behind the wavetable bank and the link failed.
- **Task 3, room in the firmware.** 23 of the 32 images did not link; the worst,
  `reva_play_takes_stress`, was 6440 B over. ZAP's hot set went into ITCM
  (`process`, `_strike`, `ZapGlitch::hit`, `zap_fence`, `_dj_update`,
  `set_targets`, `set_chord`; 5970 B), and `FeedEngine::init`,
  `BbdEngine::init` and `init_buffers`, which run once at boot, are compiled for
  size. Marking the constructors of `SynthEngineT` and `PartFx` cold saved 80 B
  and was taken back.
- **Task 4, the law.** `set_comp` keeps its old expression behind `zapDeck ?`:
  `res/test_panel.py` compares that formula with the bench's copy, and the
  rewrite in Step 2 would have broken the comparison for nothing.
- **Task 4, the tooltips.** DETUNE reads `bank 1` to `bank 8` on a ZAP deck,
  LINK `glitch N %`. The bank number is what Task 6 needs to name a bank.
- **Task 4, the REDs.** Each of the four sabotages of Step 4, and one more
  (`set_zap_squash` without its gate), turned exactly the expected case red. Run
  in a copy of `control/`, not in the tree.
- **Open for Task 8: 32 B.** That is what `reva_play_takes_stress` has left of
  `SRAM_EXEC` after Task 4 (the play image 36 072 B, ITCM 6688 B; the tightest
  ITCM is `reva_remote_measure_dispatch` with 1600 B). The next engine code will
  overflow it. First lever: `Part::_fire_trigger` (580 B) into ITCM.

---

## Self-review

- **Spec coverage:** §4 slot law → T1, T3 (P1–P3); §5 sounds, fence, banks → T1,
  T6; §6 controls → T3, T4; §7 GLTCH and SQSH → T2, T4; §8 integration → T3, T4,
  T8; §9 cost and second voice → T9, T10; §11 by ear → T5–T7.
- **Not verified yet, on purpose visible:** the repo's own CMake build with
  these files, the whole `ctest`, both panels, Rack, the ARM link, every cycle
  count on the board. T3 Step 5–7 and T4 Step 5–7 are described, not tried.
- **Weakest spot:** P2 and P3 measure the first seed's phrases; the shares in
  the spec come from 100 phrases in a probe, not from a gate.
- **Decisions Bastian can still overturn cheaply:** GLTCH on LINK, SQSH on LVL,
  slot 4 for ZAP. All three sit in T4 and in no engine file.
- **After Task 5, the listings above are history** for `zap_gen.h`, `main.cpp`,
  the fence in `zap_kit.h` and the SQSH constants. `kSilence` went from 1e-4 to
  1e-5: the stronger SQSH lifts a hit's end by up to 48 dB, and the cut at the old
  value was a step of 0.03, now 0.002.
- **`kLvlCompSplit`** moved to file scope in `control/control_law.h`, because the
  tooltip needs it and the panel guard allows only one declaration.
