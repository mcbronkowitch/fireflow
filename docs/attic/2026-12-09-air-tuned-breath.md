# AIR Tuned Breath and Vowel Engine Implementation Plan

> **Withdrawn 2026-12-10 by ear — do not execute.** Tasks 1–8 were built on
> `feat/air-engine`, which was never merged; the code is in the tag
> `attic/air-2026-12-10`. Why:
> [`2026-12-10-air-withdrawn.md`](2026-12-10-air-withdrawn.md). The file was
> moved here from `docs/superpowers/plans/`; its paths are as written at the
> time.

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** A seventh part engine, `ENGINE_AIR`, that plays notes like
SYNTH/WAVE/BODY/FEED but whose source is breath: K noise-driven feedback combs
tuned to the chord tones, followed by a four-band formant stage. One knob
(FOCUS) runs from coloured wind to a whistling tone, a second (VOWL) colours
it along u‑o‑a‑e‑i.

**Architecture:** Four files behind one `IPartEngine`. `air_config.h` holds
every constant. `air_laws.h` holds the pure control-rate laws as free inline
functions, so each is testable without an engine. `air_bank.h` (header-only)
owns the hot loop: `AirBankT<K>`, K combs on host-provided delay lines with a
4-point fractional read, a one-pole in the loop and per-sample slopes for
delay and pan; plus `AirFormants`, two channels of four band-passes.
`air_engine.{h,cpp}` owns everything at control rate: allocation over the
chord, the detune signature, the FOCUS laws, the vowel, the gust, one `Env`,
and the sleep gate.

**Tech Stack:** C++17, clang + Ninja, doctest. ARM GCC and
`tools/remote_run.py` for the two board measurements. No new dependency. One
new memory block per deck in `FxMem`.

**Spec:** `docs/superpowers/specs/2026-12-09-air-tuned-breath-design.md`

---

## Global Constraints

- **Build with `-DCMAKE_BUILD_TYPE=Release`.** A fresh configure defaults to
  Debug and the render-hash gates then fail with "SYNTH reference moved".
  `source env.sh` first (clang + Ninja, never MSVC), and **never** source
  `env.sh` in a shell used for `shell/` or `bench/` — those are ARM GCC.
- **`ctest` does not build.** Run `cmake --build build` before every `ctest`,
  or a green run is a stale binary. Use
  `ctest --test-dir build --output-on-failure -E "^reva_"` unless `hardware/`
  was touched: the `reva_*` guards run for minutes and orphan `kicad-cli`
  when killed.
- **Everything written into the repo is English.**
- Commit trailer is
  `Co-Authored-By: HAL 9000 <293417720+bea-ton-k@users.noreply.github.com>`.
- **Shell rules, all four** (memory `subagent-shell-auto-approval`): never
  modify a file through the shell; never prefix a command with `cd`; never
  chain a write behind `&&` or `;`; repo-relative paths in write calls. A
  compound that needs a directory goes into a script file in the scratchpad.
- **Scripted edits eat CRLF.** Use the Edit tool for existing files. Never
  `git checkout <file>` to undo a RED-proof mutation — revert it with Edit.
- **K — the comb count — is a MEASURED number and this plan does not contain
  it.** `air_cfg::kCombs` carries the auditioned 8 as a placeholder until
  Task 9 measures it on Rev A. No test, comment or commit message may quote
  the placeholder as a decision, and no gate may depend on its value: every
  test loops to `air_cfg::kCombs`. `air_cfg::kCombsDecided` says the board
  has spoken, and Task 9 exists to flip it.
- **By-ear constants ship flagged, not final.** Every value in
  `air_config.h` marked `BY EAR, first try` is Bastian's to confirm in
  Task 12. No gate may assert one of those literals; derive the expectation
  from the named constant.
- **A test that cannot go red gets fixed, even if this plan mandated it.**
  Each gate below names its RED mutation. Prove it once, revert with Edit.
- **The probe rule** (`docs/engine-map.md` §6). Where this plan needs a
  runtime number it does not have, it says "measure it with a probe and
  record what it printed". Recipe: `clang++ -O2 -std=c++17 -Iengine -o
  probe.exe probe.cpp <sources>`. Probes live in the scratchpad. Seeds are
  Part-style and mixed: `0x1234abcd + (k+2) * 2654435761`.
- **No render hash gates for AIR.** The two existing hashes
  (`ctrl_identity`, `wave_formant_sweep`) must stay unchanged through every
  task; if one moves, that is a finding to report, never a baseline to bump.
- **Subagent test claims are not evidence.** The controller re-runs the
  build and `ctest` at every task boundary.
- **Never write into the repo while another agent implements there** without
  asking first.

**Build and test commands used throughout:**

```bash
source env.sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure -E "^reva_"
./build/spky_tests -tc="air *"
```

**Board tasks (9 and 10) need Bastian's go and Rev A #1 on USB.** The
standing remote-flash approval of 2026-10-29 was given for the CPU hunt; ask
again. The persisted patch on the board must survive (it lives in the top two
QSPI sectors, which the link and DFU never touch — confirm the
`SHELL_PERSIST src=flash seq=` line after every flash).

---

## The control map

Resolved in the spec (§4). AIR needs no new control and no host re-point of
a lane base.

| Knob | AIR caption | Mechanism |
|---|---|---|
| SOURCE | **FOCUS** | `LANE_SOURCE` base, unchanged host path |
| FILT (bipolar) | **VOWL** | `Part::set_voice_filt`, three jobs, all dark to bright and neutral at the centre: `vowel = clamp(LANE_SIZE + kVowelTrim * filt)`; the loop cutoff ±`kBriteOct` octaves around FOCUS's own; a tilt on the unfiltered path |
| DPTH | **GUST** | `LANE_MOTION` base, unchanged host path |
| ATTACK | **RISE** | `Part::set_voice_attack` |
| DECAY | **FALL**, top quarter **FLOOR** | `Part::set_voice_decay` |
| RES | **VOCAL** | `Part::set_voice_resonance` |
| SUB | **HISS** | `Part::set_voice_sub` |
| DETUNE | **DTUN** | `Part::set_voice_detune` (the law passes the squared knob) |

| Lane | AIR meaning | Base comes from |
|---|---|---|
| `LANE_SOURCE` (×2) | FOCUS | the SOURCE knob |
| `LANE_SIZE` (×1/2) | VOWEL | pinned to 0.5 by the control law (the ledger in `control/control_law.h`); FILT trims it |
| `LANE_PITCH` (×1) | pitch | the modulation plane |
| `LANE_MOTION` (×3/4) | GUST | the DPTH knob |
| `LANE_LEVEL` (×3/2) | level, after the formant stage | `Part`'s default |

The control law's ledger comment grows no entry: AIR re-points nothing. Say
so in the comment, so the next reader does not look for one.

---

## File Structure

| File | Responsibility | Task |
|---|---|---|
| `engine/air/air_config.h` | Every AIR constant: K and its decided-flag, the by-ear block, the measured block. Nothing else in `engine/air/` may hold a tuning literal. | 1 |
| `engine/air/air_laws.h` | Header-only pure functions: the two FOCUS laws, the loop-delay series, the feedback law, the make-up, the vowel table with tracking, the polynomial `tan`. No state. | 2 |
| `engine/air/air_bank.h` | Header-only. `AirBankT<K>` (lines, hot loop, slopes) and `AirFormants`. No chord logic, no libm beyond `std::sqrt`. | 2 |
| `engine/air/air_engine.h` | The `IPartEngine` implementation: state, overrides, observers. | 1 |
| `engine/air/air_engine.cpp` | Control rate: allocation, detune, pan, the laws applied, envelope, gust, sleep. The only new `.cpp`, so the eight build sites are touched once. | 1 |
| `tests/test_air_bank.cpp` | The laws and the bank: tuning, ring time, slopes, memory safety, boundedness. | 2 |
| `tests/test_air_engine.cpp` | Everything else, shared helpers at the top. | 1, 3–5 |
| `host/render/scenarios/air_breath.json` | The listening render. Sanity only, no hash. | 7 |

**Eight build sites** carry `engine/air/air_engine.cpp`, all edited in
Task 1: `CMakeLists.txt` four times (where `engine/feed/feed_engine.cpp`
stands today: lines 95, 369, 407, 447 on `1a6418c8`), `bench/Makefile`,
`bench/audition/Makefile`, `host/vcv/Makefile`, `shell/Makefile`. A missing
one fails at link time in a host nobody built that day. Find them with
`Grep "feed/feed_engine.cpp"`; every hit gets an AIR line beside it.

**Seven hosts fill `FxMem`** and each must allocate the AIR lines in Task 1:
`host/render/main.cpp`, `host/sweep/main.cpp`, `host/vcv/src/Fireflow.cpp`,
`bench/mem.cpp`, `bench/audition/memory.cpp`, `shell/sdram_mem.cpp`, and the
tests that build an `Instrument` with memory. Find them with
`Grep "BbdEngine::kCells"`.

## Ordering and the board

Tasks 1–8 are desktop work and run in order. Tasks 9 and 10 need the board.
Task 11 red-proofs and documents. Task 12 is Bastian's listening session.

**If the board is not available when the queue reaches Task 9**, continue
with Task 11's desktop parts and stop before the merge. Nothing in Tasks 1–8
depends on K's value. **What may not be deferred:** `kCombsDecided`. Gate A2
stays red while it is false, and the branch does not merge red.

## Open points this plan carries

1. **The ENG slot order.** The plan implements spec §6: AIR at slot 4, BBD 5,
   Sampler 6. If Bastian prefers AIR appended as slot 6, Task 7 changes in
   one table and the re-map of Task 7 Step 6 uses the other target; nothing
   else moves. Ask before Task 7, not after.
2. **A FLOW swap-in.** `Part::set_engine`'s swap calls `silence()` only when
   `_step_on` (`engine/parts/part.cpp`, the `if (_step_on && changed)` line).
   Task 4 Step 7 probes what an AIR deck sounds like when it returns in FLOW
   and decides.
3. **VOCAL's law** and **the deck trim** are measured in Task 5, not chosen
   here.
4. **Where the lines live on the board** is measured in Task 9.
5. **"FILT is colour" is in** (spec §3.9), taken by Bastian on 2026-12-09
   from an A/B audition. Its reach, its two shelf corners and how far the
   left side fades are by-ear candidates for Task 12.
6. **K below 8 costs two controls.** With one comb per tone, DTUN and the
   stereo spread do nothing (spec §13). Task 9's rule decides K by CPU
   alone; put this next to the table when the decision is made, and if
   K = 4 wins, the single-comb candidate in the spec needs building and an
   audition first.

---

### Task 0: Preconditions

**Files:** none.

- [ ] **Step 1: Confirm the tree is clean and nobody else is implementing**

Run `git status --short` and `git worktree list`. Expected: no output from
the first. If another agent's worktree is active on `engine/` or
`control/`, stop and ask.

- [ ] **Step 2: Branch**

```bash
git switch -c feat/air-engine
```

- [ ] **Step 3: Baseline**

Build and run the test command block above. Record the pass count in the
task report; every later task compares against it.

- [ ] **Step 4: Ask Bastian the slot question** (open point 1) and record the
answer in the task report.

---

### Task 1: The engine id, a silent engine, the memory, and every tripwire

After this task `ENGINE_AIR` exists, compiles into every host, owns its
memory, and is exactly silent. No host control selects it yet (Task 7).

**Files:**
- Create: `engine/air/air_config.h`, `engine/air/air_engine.h`,
  `engine/air/air_engine.cpp`, `tests/test_air_engine.cpp`
- Modify: `engine/parts/engine_iface.h`, `engine/parts/part.h`,
  `engine/parts/part.cpp`, `engine/instrument.h`, `engine/instrument.cpp`,
  `engine/param_table.h`, `host/render/scenario.cpp`, `host/sweep/main.cpp`,
  the eight build sites, the seven `FxMem` hosts, and the tests named in
  Step 6

**Interfaces this task produces:**

```cpp
// engine/parts/engine_iface.h
ENGINE_AIR = 7,          // before ENGINE_COUNT

// engine/instrument.h, in FxMem
float* air[PART_COUNT] = {};   // AirEngine::kCombs * air_cells floats per deck
size_t air_cells = 0;          // cells per comb, a power of two; 0 -> silent

// engine/air/air_engine.h
class AirEngine : public IPartEngine {
public:
    static constexpr int kCombs = air_cfg::kCombs;
    static constexpr int kCtrlInterval = air_cfg::kCtrlInterval;
    void set_seed(uint32_t seed);                      // BEFORE init
    void init_buffers(float* mem, size_t cells_per_comb);   // BEFORE init
    void init(float sample_rate) override;
    // ... the IPartEngine overrides of spec section 6 ...
    void set_attack(float n); void set_decay(float n); void set_resonance(float n);
    void set_sub(float n);    void set_detune(float n); void set_filt(float t);
    void reseed(uint32_t s);
    int   active_voices() const;        // 1 while the breath is active
    float voice_env(int v) const;       // slot 0 carries the envelope
    bool  asleep_for_test() const;
};
```

- [ ] **Step 1: Write the failing census test**

Create `tests/test_air_engine.cpp`:

```cpp
// AIR -- tuned breath and vowel engine.
// Spec: docs/superpowers/specs/2026-12-09-air-tuned-breath-design.md
//
// K is air_cfg::kCombs and is a MEASURED number (spec section 8). Nothing in
// this file may assume its value.
#include <doctest/doctest.h>
#include "air/air_engine.h"
#include "parts/part.h"
#include "part_engine_contract.h"
#include <cmath>
#include <vector>

using namespace spky;

namespace {

constexpr size_t kTestCells = 4096;

// An AirEngine at a known state. set_seed and init_buffers BEFORE init.
struct Air {
    std::vector<float> mem;
    AirEngine e;
    explicit Air(uint32_t seed = 0x1234abcdu + 2u * 2654435761u)
        : mem(static_cast<size_t>(AirEngine::kCombs) * kTestCells, 0.f) {
        e.set_seed(seed);
        e.init_buffers(mem.data(), kTestCells);
        e.init(48000.f);
        e.set_cycle(1.f);
    }
};

// SOURCE, SIZE, PITCH, MOTION, LEVEL -- named for what AIR reads them as.
void air_lanes(AirEngine& e, float pitch, float focus = 0.5f, float vowel = 0.5f,
               float gust = 0.f, float level = 1.f) {
    const float t[LANE_COUNT] = { focus, vowel, pitch, gust, level };
    e.set_targets(t, 0.5f);
}

}  // namespace

TEST_CASE("air A1: the engine id is appended, never renumbered") {
    CHECK(ENGINE_AIR == 7);
    CHECK(ENGINE_FEED == 6);
    CHECK(ENGINE_COUNT == 8);
}

TEST_CASE("air A3: a fresh AirEngine is exactly silent and satisfies the contract") {
    Air a;
    air_lanes(a.e, 0.5f);
    float peak = 0.f;
    for (int i = 0; i < 48000; ++i) {
        float l = 1.f, r = 1.f;
        a.e.process(l, r);
        peak = std::max(peak, std::max(std::fabs(l), std::fabs(r)));
    }
    CHECK(peak == 0.f);                 // never triggered: no breath, no sound
    CHECK(a.e.active_voices() == 0);
    CHECK_FALSE(a.e.consumes_input());
    CHECK_FALSE(declares_process_in<AirEngine>);
}
```

Check `tests/part_engine_contract.h` for the helper FEED's G2 calls
(`tests/test_feed_engine.cpp`, "feed G2") and call the same one for
`AirEngine` in A3 instead of the two last lines if it covers more.

- [ ] **Step 2: Run it and see it fail to compile**

`cmake --build build` — expected: `air/air_engine.h` not found.

- [ ] **Step 3: Create `engine/air/air_config.h`**

```cpp
#pragma once
#include <cstddef>

namespace spky {
namespace air_cfg {

// --- measured decisions ------------------------------------------------------
// K, the comb count per deck. 8 is what the audition rendered; the decision is
// Rev A's (plan Task 9). Every loop runs to kCombs, never to a literal.
inline constexpr int  kCombs        = 8;
inline constexpr bool kCombsDecided = false;

inline constexpr int  kCtrlInterval = 96;     // the instrument's control raster
inline constexpr int  kFormants     = 4;

// Cells per comb a host must provide at 48 kHz. Measured 2026-12-09: 55 Hz at
// -25 ct needs 885.4 samples. A power of two; desktop hosts pass more.
inline constexpr std::size_t kLineCells48k = 1024;

// The equal-RMS make-up over FOCUS, makeup_dB = k * focus^3. Measured: without
// it a Dm7 chord falls 10.3 dB from FOCUS 0 to 1; with it, 0.16 dB.
// BY EAR, first try: equal RMS is not equal loudness.
inline constexpr float kFocusMakeupDb = 10.3f;

// --- FOCUS (BY EAR, first try: the auditioned values) -------------------------
inline constexpr float kT60MinS  = 0.015f;    // ring time at FOCUS 0
inline constexpr float kT60Span  = 500.f;     // ... times this at FOCUS 1 (7.5 s)
inline constexpr float kCutMaxHz = 9000.f;    // loop cutoff at FOCUS 0
inline constexpr float kCutSpan  = 0.35f;     // ... times this at FOCUS 1
inline constexpr float kFbMax    = 0.9995f;   // not by ear: the stability cap

// --- FILT is colour (taken by ear 2026-12-09 from an A/B audition) ------------
// Besides the vowel, FILT moves the loop cutoff around FOCUS's own and tilts
// the unfiltered path. All three run dark to bright and all three are exactly
// neutral at the knob's centre.
inline constexpr float kBriteOct = 1.5f;      // BY EAR, first try: the reach
// Not by ear: below 2 kHz the tuning series runs out. Measured at 880 Hz:
// -11.85 ct at a 1.2 kHz cutoff, -1.35 ct at 2 kHz, -0.25 ct at 3.15 kHz.
inline constexpr float kCutLoHz  = 2000.f;
inline constexpr float kCutHiHz  = 16000.f;
inline constexpr float kTiltDarkHz   = 500.f;   // BY EAR: high-shelf cut, left
inline constexpr float kTiltBrightHz = 1500.f;  // BY EAR: low-shelf cut, right

// --- allocation (BY EAR, first try) -------------------------------------------
inline constexpr float kDetuneMaxCt = 25.f;   // DTUN at the knob's top
inline constexpr float kPanSpread   = 0.75f;  // a group's half width at WIDTH 1
inline constexpr float kGlideS      = 0.06f;  // retune glide

// --- the formant stage (BY EAR, first try) ------------------------------------
// u o a e i -- F2 rises monotonically, so the axis is dark to bright.
inline constexpr int   kVowels = 5;
inline constexpr float kVowelHz[kVowels][3] = {
    {325.f, 700.f, 2700.f}, {450.f, 800.f, 2830.f}, {800.f, 1150.f, 2900.f},
    {400.f, 1700.f, 2600.f}, {280.f, 2250.f, 2900.f}};
inline constexpr float kF4Hz = 3500.f;
inline constexpr float kFormQ[kFormants]   = {5.f, 8.f, 9.f, 9.f};
inline constexpr float kFormAmp[kFormants] = {1.0f, 0.55f, 0.28f, 0.12f};
inline constexpr float kVowelTrim = 0.5f;     // FILT's reach around the lane
// VOCAL's top: the auditioned mix. Its law across the travel is Task 5's.
inline constexpr float kVocalDryTop = 0.10f;
inline constexpr float kVocalWetTop = 3.2f;

// --- the breath (BY EAR, first try) -------------------------------------------
inline constexpr float kGustHz    = 0.45f;    // the walk's corner
// walk -> +-1 before the clamp. Measured: at 45 the walk rests on the clamp
// 42 % of the time, so the gusts are plateaus with slopes between them.
inline constexpr float kGustGain  = 45.f;
inline constexpr float kGustDepth = 0.85f;
inline constexpr float kGustFloor = 0.08f;
inline constexpr float kHissMax   = 1.0f;

// --- envelope: FEED's rule, on purpose (spec section 4) -----------------------
// feed_cfg's values on 1a6418c8, copied: air_config.h must not include
// feed_config.h. Gate A20 keeps the four equal, so "one rule for FEED and
// AIR" is a test and not a comment.
inline constexpr float kFloorFoldStart = 0.75f;
inline constexpr float kFlowFloorMin   = 0.12f;
inline constexpr float kAccentVelFloor = 0.3f;
inline constexpr float kAccentDecFloor = 0.3f;

// --- CHOKE (BY EAR, first try) ------------------------------------------------
inline constexpr float kHoldT60S = 0.15f;

// --- sleep (measured: 0 subnormals with the gate, lines not cleared) ----------
inline constexpr float kSleepPeak = 1e-6f;

// --- the DC mode --------------------------------------------------------------
// A positive-feedback comb resonates at 0 Hz as well as at its pitch, and the
// loop low-pass does not damp that mode. Measured 2026-12-09 on the comb sum:
// 12.8 % of the power below 20 Hz at 220 Hz and FOCUS 1, 77 % at 880 Hz. Two
// one-pole high-passes on the comb SUM remove it; in the loop they would cost
// K times as much and detune the low notes.
inline constexpr float kDcHz = 12.f;

// --- output -------------------------------------------------------------------
// The deck trim comes BEFORE the ceiling, so the ceiling is reached by peaks.
// Placeholder until Task 5's parity probe against SYNTH.
inline constexpr float kDeckGain = 0.55f;
inline constexpr bool  kDeckGainMeasured = false;
inline constexpr float kSatCeil = 0.55f;      // FEED's ceiling; BY EAR
inline constexpr float kSatInv  = 1.f / kSatCeil;

}  // namespace air_cfg
}  // namespace spky
```

Before committing, re-read `kFloorFoldStart`, `kFlowFloorMin`,
`kAccentVelFloor`, `kAccentDecFloor` and `kSatCeil` in
`engine/feed/feed_config.h`: if one moved since `1a6418c8`, AIR takes the
new value.

- [ ] **Step 4: Create the silent engine**

`engine/air/air_engine.h` declares the class of "Interfaces" above, with
`FeedEngine` (`engine/feed/feed_engine.h`) as the model for layout, comment
density and the `*_for_test` observers. `engine/air/air_engine.cpp` gives
every override a body that stores its argument and nothing else;
`process()` writes `outL = outR = 0.f`. Carry the
`static_assert(AirEngine::kCtrlInterval == SynthEngine::kCtrlInterval, ...)`
that `feed_engine.cpp` opens with. `init_buffers` stores the pointer and the
cell count; `init` must work when they are `nullptr` and `0`.

- [ ] **Step 5: Wire the id, the Part and the memory**

In this order, each compiled before the next:

1. `engine/parts/engine_iface.h`: add `ENGINE_AIR = 7` before the sentinel,
   with a comment in the style of FEED's entry: melodic, not a
   `SynthEngineT`, host-provided lines, not input-consuming.
2. `engine/instrument.h`: the two `FxMem` members above, with a comment
   giving the size (`kCombs * kLineCells48k` floats = 32 KB per deck at
   K = 8) and "nullptr → that deck's AIR engine is silent".
3. `engine/parts/part.h`: include, the `AirEngine _air;` member beside
   `_feed`, `air()` accessors, `ENGINE_AIR` in `_engine_for`,
   `active_voices` and `voice_env`, and `_air.` in **all six**
   `set_voice_*` forwards — the comment above them explains why a missing
   one is a dead knob. Extend that comment with AIR's reading of the six.
   `Part::init` gains `float* air_mem = nullptr, size_t air_cells = 0` at
   the end of its parameter list.
4. `engine/parts/part.cpp`: `_air.set_seed(seed_base ^ 0x41495221u);`
   ("AIR!"), `_air.init_buffers(air_mem, air_cells);`, `_air.init(...)`,
   beside FEED's three lines; and `new_phrase()` reseeds an AIR deck the way
   it reseeds a FEED deck (`_air.reseed(_seed_base ^ (0x41495221u +
   (++_new_ctr)))`).
5. `engine/instrument.cpp`: pass `mem.air[p], mem.air_cells` in both
   `_parts[...].init` calls.
6. `engine/param_table.h`: `P_ENGINE_A`/`P_ENGINE_B` become `0.f, 7.f, 8`,
   and the comment's "ENGINE_FEED=6, ENGINE_COUNT=7 -- so 0..6, 7 steps"
   becomes the new numbers.
7. `host/render/scenario.cpp`: `"air"` → `ENGINE_AIR`.
   `host/sweep/main.cpp`: `case ENGINE_AIR: return "AIR";`.
8. The eight build sites and the seven `FxMem` hosts (File Structure).
   Desktop hosts allocate `AirEngine::kCombs * 4096` floats per deck and
   pass `air_cells = 4096`; `shell/sdram_mem.cpp` and `bench/mem.cpp`
   allocate `kCombs * air_cfg::kLineCells48k` in `DSY_SDRAM_BSS`, the
   `g_bbd` idiom two lines above.

- [ ] **Step 6: Trip every tripwire on purpose**

Build. The sentinel breaks these by design; fix each by teaching it AIR, not
by bumping a number:

- `tests/test_deck_bus.cpp`: the `static_assert(ENGINE_COUNT == 7, ...)`.
  Read its message, answer both questions it asks in the comment (AIR does
  not override `consumes_input`; is it audible in the sweep, or does it join
  vacuously? — it is silent until Task 3, so add it to the list **in Task 3**
  and leave a `// AIR joins in Task 3` beside the bumped assert now), and
  give the sweep an `AirEngine` with memory.
- `tests/test_part.cpp`: the two name tables near lines 374 and 434, and the
  id pin near 455.
- `tests/test_param_table.cpp`: the "hi=6 == ENGINE_FEED" block near
  line 200 becomes hi=7 and `ENGINE_AIR`.
- `tests/test_control_law.cpp`, `tests/test_pitch_range_law.cpp`,
  `tests/test_scenario.cpp`: read each `ENGINE_FEED` site and decide whether
  AIR belongs in the list beside it. The pitch-range law's melodic list
  does; a FEED-specific test does not.

Run `Grep "ENGINE_FEED"` over `tests/`, `host/`, `bench/`, `shell/`,
`control/` and `tools/` and account for **every** hit in the task report:
"AIR added", or "FEED-specific, no AIR entry" with one line of why. The
host-control hits (`control/control_law.h`, `host/vcv/`, `shell/controls.h`)
are Task 7's and are reported as such.

- [ ] **Step 7: Green**

Build, then the full `ctest` command. Expected: the baseline count plus A1
and A3, all passing, both render hashes unchanged.

- [ ] **Step 8: Prove A3 red once**

In `AirEngine::process`, write `outL = 1e-3f;`. A3 must fail on
`peak == 0.f`. Revert with Edit.

- [ ] **Step 9: Commit**

```bash
git add engine/air tests/test_air_engine.cpp
git add -u
git commit -m "feat(air): engine id 7, a silent engine, host-provided lines"
```

---

### Task 2: The laws and the bank — the hot loop

**Files:**
- Create: `engine/air/air_laws.h`, `engine/air/air_bank.h`,
  `tests/test_air_bank.cpp`
- Modify: `CMakeLists.txt` (`tests/test_air_bank.cpp` beside
  `tests/test_feed_pair.cpp`)

- [ ] **Step 1: Write the failing law and bank tests**

Create `tests/test_air_bank.cpp` with these gates. Helpers first:

```cpp
#include <doctest/doctest.h>
#include "air/air_bank.h"
#include "air/air_laws.h"
#include <cmath>
#include <vector>

using namespace spky;

namespace {

constexpr float kSr = 48000.f;

// |DTFT| of y at f, rotation recurrence in double. An FFT bin is too coarse
// for a cent at 55 Hz; this evaluates the spectrum at any frequency.
double dtft_mag(const std::vector<float>& y, double f) {
    const double w = 6.283185307179586 * f / kSr, cw = std::cos(w), sw = std::sin(w);
    double c = 1.0, s = 0.0, re = 0.0, im = 0.0;
    for (float v : y) {
        re += v * c; im -= v * s;
        const double c2 = c * cw - s * sw; s = s * cw + c * sw; c = c2;
    }
    return std::sqrt(re * re + im * im);
}

// The spectral peak within +-60 ct of f0: a 2 ct scan, then golden section.
double peak_hz(const std::vector<float>& y, double f0) {
    double best = 0.0, bf = f0;
    for (int ct = -60; ct <= 60; ct += 2) {
        const double f = f0 * std::pow(2.0, ct / 1200.0), m = dtft_mag(y, f);
        if (m > best) { best = m; bf = f; }
    }
    double lo = bf * std::pow(2.0, -2.0 / 1200.0), hi = bf * std::pow(2.0, 2.0 / 1200.0);
    const double g = 0.6180339887;
    double a = hi - g * (hi - lo), b = lo + g * (hi - lo);
    double fa = dtft_mag(y, a), fb = dtft_mag(y, b);
    for (int i = 0; i < 26; ++i) {
        if (fa < fb) { lo = a; a = b; fa = fb; b = lo + g * (hi - lo); fb = dtft_mag(y, b); }
        else         { hi = b; b = a; fb = fa; a = hi - g * (hi - lo); fa = dtft_mag(y, a); }
    }
    return 0.5 * (lo + hi);
}

// One comb's impulse response at (hz, focus): one sample of breath, then none.
// The bank's excitation is its own noise, so "one sample of breath" is one
// random-height impulse -- and the height does not matter to a frequency.
std::vector<float> impulse_response(float hz, float focus, int n) {
    static float line[4096];
    AirBankT<1> bank;
    bank.init(line, 4096, 0x1234abcdu + 2u * 2654435761u);
    const float a = air_loop_coef(air_cut_hz(focus), kSr);
    bank.set_damp(a);
    const float w = 6.2831853f * hz / kSr;
    bank.snap(0, kSr / hz - air_loop_delay(a, w), air_fb(hz, air_t60(focus)), 1.f, 0.f);
    std::vector<float> y(n);
    for (int i = 0; i < n; ++i) { float l, r; bank.process(i == 0 ? 1.f : 0.f, l, r); y[i] = l; }
    return y;
}

}  // namespace
```

The gates:

- **`air B1: a comb is in tune`** — for hz in {55, 220, 880} and FOCUS in
  {0.5, 1.0}: `|1200 * log2(peak_hz(y, hz) / hz)| < 0.5`, with
  `n = 1 << 19`. Measured 2026-12-09: 0.21 ct worst.
  RED: make `air_loop_delay` return `(1 - a) / a` (the DC term). 880 Hz at
  FOCUS 1.0 then reads +1.80 ct and fails.
- **`air B2: FOCUS sets the fundamental's ring time`** — drive one comb
  with a steady breath for 4 s, stop, and follow the **fundamental's**
  amplitude for 12 s: a Hann-windowed single-bin DFT at `hz` per block
  (2048 samples, hop 512; 8192 and 2048 at 55 Hz), regression of its dB
  between −6 and −46, × −60/slope. **Never the broadband block level** —
  that reads the comb's DC mode and returned 7.50 s at 880 Hz where the
  note rings 0.21 s (spec §3.2). Two claims:
  (a) at 110 Hz, FOCUS 0.5 / 0.75 / 1.0 is strictly increasing and each
  lies in `[0.90, 1.01] * air_t60(focus)` (measured 1.000, 0.991, 0.933);
  (b) at 55, 110, 220, 440, 880 Hz × the three FOCUS it equals
  `-60 / (hz * 20*log10(fb * lp))` within 3 %, with
  `lp = a / sqrt(1 + (1-a)^2 - 2*(1-a)*cos(w))` (measured: equal to three
  digits in all fifteen cells).
  RED for (a): `air_fb` ignoring its `t60` argument. RED for (b):
  `set_damp` storing 1.
- **`air B11: FILT moves the loop and the pitch stays`** —
  `air_cut_hz(f, 0) == air_cut_hz(f)` bit for bit at f = 0, 0.5, 1;
  `air_cut_hz(0.5, ±1)` is `2^(±kBriteOct)` times the centre within 1e-4
  relative; over FOCUS × FILT in 21 × 21 steps the result never leaves
  `[kCutLoHz, kCutHiHz]`. And the tuning of B1 repeated at the two clamp
  ends: at a 2 kHz and a 16 kHz cutoff the fundamental is within 0.5 ct
  from 55 to 440 Hz, and within 2 ct at 880 Hz (measured −1.35 ct at 2 kHz).
  RED: `kCutLoHz` at 1200 — 880 Hz then reads −11.85 ct.
- **`air B3: the laws' endpoints are the named constants`** —
  `air_t60(0) == kT60MinS` within 1e-6 relative, `air_t60(1)` within 1e-4 of
  `kT60MinS * kT60Span`, the same for `air_cut_hz`; `air_makeup(0) == 1`,
  `20*log10(air_makeup(1))` within 1e-3 of `kFocusMakeupDb`; `air_fb` never
  exceeds `kFbMax` over hz 55..880 × FOCUS 0..1.
- **`air B4: the polynomial tan is a tan`** — `air_tan(x)` against
  `std::tan(x)` over x in [0, 0.38]: relative error under 1e-4.
- **`air B5: the vowel table`** — at v = 0, 0.25, 0.5, 0.75, 1 with
  `f_low = 0` the four outputs equal the table rows and `kF4Hz` exactly;
  F2 is non-decreasing over 41 steps of v (the brightness claim); with
  `f_low = 880` both F1 and F2 are ≥ 880 at every v.
  RED for the last clause: remove the two `max` lines.
- **`air B6: a retarget lands exactly`** — after `set_target` and exactly
  `kCtrlInterval` calls of `process`, the bank's observed delay and pan
  gains equal the targets bit for bit (observers `delay_for_test(k)`,
  `gain_l_for_test(k)`), and halfway they lie strictly between start and
  target. RED: remove the landing step.
- **`air B7: memory`** — `init(nullptr, 0, seed)`: `alive()` is false and
  `process` yields exact zeros. `init(line, 1000, seed)` (not a power of
  two): the same. With 1024 cells, `snap` with a delay of 5000 is clamped to
  `max_delay()`; then run 4096 samples with a canary array on each side of
  the line and check the canaries are untouched.
- **`air B8: bounded`** — K = `air_cfg::kCombs`, every comb at `kFbMax`,
  delays spread over the range, breath 1.0, 20 s: no NaN, no inf, and the
  per-comb output stays under a bound derived from the law (a white input of
  ±1 through `sqrt(1 - fb^2)` and a loop gain of `fb`: peak below
  `1 / (1 - kFbMax)` is the trivial bound; assert the far tighter
  `|l| + |r| < 16 * kCombs`; measured at K = 8: 13.1).
- **`air B9: the formants are band-passes at their frequency`** —
  `AirFormants` with one band at 1150 Hz, Q 8, the others at amplitude 0:
  a 1150 Hz sine comes out at `amp` within 5 %, a 300 Hz sine at under a
  quarter of it.

- [ ] **Step 2: See them fail to compile**, then create the two headers.

- [ ] **Step 3: `engine/air/air_laws.h`**

```cpp
#pragma once
#include <cmath>
#include "air/air_config.h"

namespace spky {

// Ring time and loop cutoff. One std::exp each; called only on a tick where
// FOCUS or FILT moved (AirEngine guards it).
inline float air_t60(float focus) {
    return air_cfg::kT60MinS * std::exp(focus * std::log(air_cfg::kT60Span));
}
// FOCUS darkens the loop; FILT (-1..1) moves it kBriteOct octaves around that.
// The clamp's lower end is where the tuning series stops being a cent.
inline float air_cut_hz(float focus, float filt = 0.f) {
    const float c = air_cfg::kCutMaxHz
        * std::exp(focus * std::log(air_cfg::kCutSpan)
                   + filt * air_cfg::kBriteOct * 0.69314718f);
    return c < air_cfg::kCutLoHz ? air_cfg::kCutLoHz
         : (c > air_cfg::kCutHiHz ? air_cfg::kCutHiHz : c);
}
// The loop one-pole's coefficient for a cutoff.
inline float air_loop_coef(float cut_hz, float sr) {
    return 1.f - std::exp(-6.2831853f * cut_hz / sr);
}
// The one-pole's phase delay in samples at w rad/sample, second-order series.
// No libm. Measured against the played pitch: within 0.21 ct over 55..880 Hz
// (the DC term alone, r, is +1.80 ct sharp at 880 Hz and FOCUS 1).
inline float air_loop_delay(float a, float w) {
    const float r = (1.f - a) / a;
    return r * (1.f - w * w * (0.16666667f + 0.5f * r + 0.33333333f * r * r));
}
// Feedback for a ring time: -60 dB after t60 seconds of round trips.
inline float air_fb(float hz, float t60) {
    const float fb = std::exp(-6.9077553f / (hz * t60));
    return fb < air_cfg::kFbMax ? fb : air_cfg::kFbMax;
}
// Equal-RMS make-up over FOCUS, as a linear gain.
inline float air_makeup(float focus) {
    return std::exp(focus * focus * focus * air_cfg::kFocusMakeupDb * 0.11512925f);
}
// tan(x) for the formant coefficients, x = pi * hz / sr <= 0.38.
inline float air_tan(float x) {
    const float x2 = x * x;
    return x * (1.f + x2 * (0.33333333f + x2 * (0.13333333f + x2 * 0.05396825f)));
}
// The four formant frequencies at vowel v in [0,1] (u o a e i), linear in Hz
// between the table's rows. F1 and F2 never sit below f_low -- the singer's
// fix, spec section 3.5.
inline void air_vowel(float v, float f_low, float* f /*[kFormants]*/) {
    float x = (v < 0.f ? 0.f : (v > 1.f ? 1.f : v)) * (air_cfg::kVowels - 1);
    int i = static_cast<int>(x);
    if (i > air_cfg::kVowels - 2) i = air_cfg::kVowels - 2;
    const float t = x - static_cast<float>(i);
    for (int k = 0; k < 3; ++k)
        f[k] = air_cfg::kVowelHz[i][k]
             + (air_cfg::kVowelHz[i + 1][k] - air_cfg::kVowelHz[i][k]) * t;
    f[3] = air_cfg::kF4Hz;
    if (f[0] < f_low) f[0] = f_low;
    if (f[1] < f_low) f[1] = f_low;
}

}  // namespace spky
```

- [ ] **Step 4: `engine/air/air_bank.h`**

```cpp
#pragma once
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include "air/air_config.h"
#include "air/air_laws.h"
#include "mod/rng.h"

namespace spky {

// K noise-driven feedback combs on host-provided lines. Header-only so that
// process() inlines into AirEngine::process().
//
// Every comb draws its OWN noise: a shared stream would make a chord one
// filtered noise with a fixed spectrum (spec section 3.1).
template <int K>
class AirBankT {
public:
    static constexpr float kMinDelay = 4.f;   // the 4-point read needs di >= 2

    // mem: K * cells floats; cells a power of two, at least 64. Anything else
    // leaves the bank dead: alive() false, process() silent.
    void init(float* mem, std::size_t cells, uint32_t seed) {
        _alive = mem != nullptr && cells >= 64 && (cells & (cells - 1)) == 0;
        _cells = _alive ? cells : 0;
        _mask  = _alive ? static_cast<uint32_t>(cells - 1) : 0u;
        for (int k = 0; k < K; ++k) {
            _line[k] = _alive ? mem + static_cast<std::size_t>(k) * cells : nullptr;
            _delay[k] = _delay_t[k] = 64.f;
            _dslope[k] = 0.f;
            _fb[k] = 0.f; _in[k] = 1.f; _lp[k] = 0.f;
            _gl[k] = _gl_t[k] = _gr[k] = _gr_t[k] = 0.f;
            _gls[k] = _grs[k] = 0.f;
        }
        _wr = 0; _a = 1.f; _left = 0;
        reseed(seed);
        clear();
    }
    void reseed(uint32_t seed) {
        for (int k = 0; k < K; ++k)
            _noise[k].seed(seed + 0x9e3779b9u * static_cast<uint32_t>(k + 1));
    }
    bool  alive() const { return _alive; }
    float max_delay() const { return _alive ? static_cast<float>(_cells) - 4.f : kMinDelay; }

    // silence(): the one place the lines are cleared (spec section 3.8).
    void clear() {
        for (int k = 0; k < K; ++k) {
            if (_line[k]) std::memset(_line[k], 0, _cells * sizeof(float));
            _lp[k] = 0.f;
        }
    }

    void set_damp(float a) { _a = a; }

    // Arms a linear move over exactly kCtrlInterval samples; process() lands
    // on the target on the last of them. fb steps: it moves slowly and a step
    // in loop gain is not a step in the signal.
    void set_target(int k, float delay, float fb, float gl, float gr) {
        _delay_t[k] = clamp_delay(delay);
        _gl_t[k] = gl; _gr_t[k] = gr;
        _fb[k] = fb; _in[k] = std::sqrt(1.f - fb * fb);
        constexpr float inv = 1.f / air_cfg::kCtrlInterval;
        _dslope[k] = (_delay_t[k] - _delay[k]) * inv;
        _gls[k] = (_gl_t[k] - _gl[k]) * inv;
        _grs[k] = (_gr_t[k] - _gr[k]) * inv;
        _left = air_cfg::kCtrlInterval;
    }
    // No move: the state IS the target. For init, a wake from sleep, tests.
    void snap(int k, float delay, float fb, float gl, float gr) {
        _delay[k] = _delay_t[k] = clamp_delay(delay);
        _gl[k] = _gl_t[k] = gl; _gr[k] = _gr_t[k] = gr;
        _fb[k] = fb; _in[k] = std::sqrt(1.f - fb * fb);
        _dslope[k] = _gls[k] = _grs[k] = 0.f;
    }

    // e: the breath (envelope * gust * accent). l, r: the pan-weighted sum.
    inline void process(float e, float& l, float& r) {
        l = 0.f; r = 0.f;
        if (!_alive) return;
        const uint32_t wr = _wr, m = _mask;
        for (int k = 0; k < K; ++k) {
            float* b = _line[k];
            const float d = _delay[k];
            const int   di = static_cast<int>(d);
            const float fr = d - static_cast<float>(di);
            const uint32_t i0 = wr - static_cast<uint32_t>(di);
            // x0 is di samples old, x1 one older; xm one newer.
            const float xm = b[(i0 + 1u) & m], x0 = b[i0 & m];
            const float x1 = b[(i0 - 1u) & m], x2 = b[(i0 - 2u) & m];
            const float c  = (x1 - xm) * 0.5f;
            const float v  = x0 - x1;
            const float w  = c + v;
            const float a3 = w + v + (x2 - x0) * 0.5f;
            const float rd = (((a3 * fr) - (w + a3)) * fr + c) * fr + x0;
            _lp[k] += _a * (rd - _lp[k]);
            const float y = _noise[k].next_bipolar() * e * _in[k] + _fb[k] * _lp[k];
            b[wr & m] = y;
            l += _gl[k] * y;
            r += _gr[k] * y;
            _delay[k] = d + _dslope[k];
            _gl[k] += _gls[k];
            _gr[k] += _grs[k];
        }
        _wr = wr + 1u;
        if (_left > 0 && --_left == 0) land();
    }

    float delay_for_test(int k) const  { return _delay[k]; }
    float gain_l_for_test(int k) const { return _gl[k]; }
    float gain_r_for_test(int k) const { return _gr[k]; }
    float fb_for_test(int k) const     { return _fb[k]; }
    const float* line_for_test(int k) const { return _line[k]; }
    std::size_t  cells_for_test() const { return _cells; }
    float lp_for_test(int k) const     { return _lp[k]; }

private:
    float clamp_delay(float d) const {
        const float hi = max_delay();
        return d < kMinDelay ? kMinDelay : (d > hi ? hi : d);
    }
    // Arrive, do not converge: FEED's kArriveEps lesson (engine-map section 9).
    void land() {
        for (int k = 0; k < K; ++k) {
            _delay[k] = _delay_t[k]; _gl[k] = _gl_t[k]; _gr[k] = _gr_t[k];
            _dslope[k] = _gls[k] = _grs[k] = 0.f;
        }
    }

    float*      _line[K] = {};
    std::size_t _cells = 0;
    uint32_t    _mask = 0, _wr = 0;
    bool        _alive = false;
    int         _left = 0;
    float       _a = 1.f;
    float _delay[K], _delay_t[K], _dslope[K];
    float _fb[K], _in[K], _lp[K];
    float _gl[K], _gl_t[K], _gls[K], _gr[K], _gr_t[K], _grs[K];
    Rng   _noise[K];
};

using AirBank = AirBankT<air_cfg::kCombs>;

// Two channels of kFormants parallel band-passes (SvfBp's recurrence).
struct AirFormants {
    float g[air_cfg::kFormants] = {}, rg[air_cfg::kFormants] = {};
    float h[air_cfg::kFormants] = {}, amp[air_cfg::kFormants] = {};
    float s1[2][air_cfg::kFormants] = {}, s2[2][air_cfg::kFormants] = {};

    void clear() { std::memset(s1, 0, sizeof(s1)); std::memset(s2, 0, sizeof(s2)); }
    // amp is the band's peak gain: a band-pass peaks at Q, so the tap is amp/Q.
    void set(int k, float hz, float sr, float q, float a) {
        const float cap = 0.12f * sr;                 // keeps air_tan in range
        const float gg = air_tan(3.14159265f * (hz < cap ? hz : cap) / sr);
        g[k] = gg; rg[k] = 1.f / q + gg;
        h[k] = 1.f / (1.f + gg / q + gg * gg);
        amp[k] = a / q;
    }
    inline float process(int c, float in) {
        float acc = 0.f;
        for (int k = 0; k < air_cfg::kFormants; ++k) {
            const float hp = (in - rg[k] * s1[c][k] - s2[c][k]) * h[k];
            const float bp = g[k] * hp + s1[c][k];
            s1[c][k] = g[k] * hp + bp;
            const float lp = g[k] * bp + s2[c][k];
            s2[c][k] = g[k] * bp + lp;
            acc += amp[k] * bp;
        }
        return acc;
    }
};

}  // namespace spky
```

- [ ] **Step 5: Green**, then prove B1, B2, B5 and B6 red with the mutations
named in Step 1, one at a time, reverting each with Edit. Record the four
failing values in the task report (B1's must be near +1.80 ct).

- [ ] **Step 6: Commit**

```bash
git add engine/air/air_laws.h engine/air/air_bank.h tests/test_air_bank.cpp CMakeLists.txt
git commit -m "feat(air): the comb bank and its laws"
```

---

### Task 3: The engine sounds — allocation, the laws applied, vowel, level

The engine is written **once**, from the code below. It was compiled against
this tree and probed before this plan was written (the numbers quoted in the
gates are that probe's). Task 3 gates what it sounds like; Task 4 gates how
it behaves in time. Both prove their RED by mutating the finished code.

**Files:**
- Modify: `engine/air/air_engine.h`, `engine/air/air_engine.cpp`,
  `tests/test_air_engine.cpp`, `tests/test_deck_bus.cpp`

- [ ] **Step 1: Replace `engine/air/air_engine.h`**

```cpp
#pragma once
#include <cstddef>
#include <cstdint>
#include "air/air_bank.h"
#include "air/air_config.h"
#include "mod/rng.h"
#include "parts/engine_iface.h"
#include "pitch/chord.h"
#include "synth/env.h"
#include "util/math.h"

namespace spky {

// AIR: K noise-driven feedback combs tuned to the chord tones, then a
// four-band formant stage. The bank runs free; one Env gates the BREATH, not
// the output, so what rings after a note rings by FOCUS. See the spec for the
// topology; air_bank.h owns the hot loop, air_laws.h the laws, and this class
// everything at control rate.
class AirEngine : public IPartEngine {
public:
    static constexpr int kCombs        = air_cfg::kCombs;
    static constexpr int kCtrlInterval = air_cfg::kCtrlInterval;
    static constexpr int kMaxChord     = ChordBuilder::kMaxNotes;

    void set_seed(uint32_t seed) { _seed = seed; }                  // BEFORE init
    // K * cells floats, cells a power of two. nullptr or 0 -> a silent deck.
    void init_buffers(float* mem, std::size_t cells) { _mem = mem; _cells = cells; }

    void init(float sample_rate) override;
    void set_targets(const float* t, float tune) override;
    void trigger(float pitch_norm) override;
    void trigger_chord(const float* pitches_norm, int n) override;
    void set_chord(const float* pitches_norm, int n) override;
    void process(float& outL, float& outR) override;
    void set_cycle(float seconds) override;
    void set_flow(bool flow) override;
    void set_hold(bool on) override;
    void silence() override;
    void set_width(float n) override;
    void set_accent(float a) override;

    // VOICE edit layer. Part forwards all six to EVERY engine on every law
    // tick, selected or not -- so each returns early on an unchanged value.
    void set_attack(float n);      // RISE
    void set_decay(float n);       // FALL, and FLOOR in its top quarter
    void set_resonance(float n);   // VOCAL
    void set_sub(float n);         // HISS
    void set_detune(float n);      // DTUN; the law passes the squared knob
    void set_filt(float t);        // VOWL: vowel trim, loop cutoff and dry tilt

    void reseed(uint32_t s);       // NEW: the deck's weather

    int   active_voices() const { return _env.active() ? 1 : 0; }
    float voice_env(int v) const { return v == 0 ? _env.value() : 0.f; }

    // --- observation (tests). Not used on the audio path. ---
    bool  asleep_for_test() const      { return _asleep; }
    float comb_hz_for_test(int k) const { return _hz[k]; }
    float vowel_for_test() const       { return _vowel; }
    float loop_a_for_test() const      { return _loop_a; }
    float floor_for_test() const       { return _floor_n; }
    float gust_for_test() const        { return _gust; }
    long  gust_frozen_for_test() const { return _gust_frozen; }
    long  gust_clamped_for_test() const { return _gust_clamped; }
    long  ticks_for_test() const       { return _ticks; }
    const AirBank&     bank_for_test() const     { return _bank; }
    const AirFormants& formants_for_test() const { return _form; }

private:
    void _control_tick();
    void _set_chord_tones(const float* p, int n);
    void _hit();
    float _rise_s() const;
    float _fall_s() const;

    AirBank     _bank;
    AirFormants _form;
    Env         _env;
    Rng         _hiss_rng, _gust_rng;

    float*      _mem = nullptr;
    std::size_t _cells = 0;
    uint32_t    _seed = 0x41495221u;   // "AIR!"
    float       _sr = 48000.f;
    int         _ctrl_ctr = 0;
    float       _bank_scale = 1.f;     // 1/sqrt(K)
    float       _glide = 1.f;          // per-tick one-pole on the comb Hz
    float       _gust_a = 0.f;         // the gust walk's per-tick coefficient

    // lanes
    float _focus = 0.5f, _vowel_lane = 0.5f, _pitch_n = 0.5f;
    float _gust_n = 0.f, _level = 1.f;

    // voice row
    float _rise_n = -1.f, _fall_n = -1.f;        // -1: init() opens the guards
    float _rise_ratio = 0.002f, _fall_ratio = 0.1f;
    float _floor_n = 0.f;
    float _vocal_n = -1.f, _dry_t = 1.f, _wet_t = 0.f;
    float _hiss_gain = 0.f;
    float _detune_ct = 0.f;
    float _filt = 0.f;
    float _accent = 0.f, _hit_gain = 1.f, _width = 1.f;

    // derived at the tick, each guarded by what it was derived from
    float _focus_seen = -1.f;  bool _hold_seen = false;
    float _filt_seen = -9.f;
    float _t60 = 0.1f, _loop_a = 1.f, _makeup = 1.f;
    float _vowel = 0.5f, _vowel_seen = -1.f, _flow_hz_seen = -1.f;
    float _tone_seen[kMaxChord] = { -9.f, -9.f, -9.f, -9.f };
    float _tone_hz[kMaxChord] = {};
    float _hz[kCombs] = {};
    float _fb[kCombs] = {};
    float _pan_seen[kCombs];
    float _pgl[kCombs], _pgr[kCombs];

    // slopes: each ARRIVES at its target on the tick (FEED's lesson)
    float _gust = 1.f, _gust_t = 1.f, _gust_slope = 0.f;
    float _gz1 = 0.f, _gz2 = 0.f;
    float _lvl = 0.f, _lvl_t = 0.f, _lvl_slope = 0.f;
    float _dry = 1.f, _dry_slope = 0.f, _wet = 0.f, _wet_slope = 0.f;
    long  _gust_frozen = 0, _gust_clamped = 0, _ticks = 0;

    // the DC block on the comb sum, one per channel
    float _dc_r = 0.999f, _dcx[2] = {}, _dcy[2] = {};

    // FILT's tilt on the unfiltered path: two fixed one-poles per channel,
    // a high-shelf cut left of centre (_td) and a low-shelf cut right (_tb)
    float _tilt_a1 = 0.f, _tilt_a2 = 0.f;
    float _tz1[2] = {}, _tz2[2] = {};
    float _td = 0.f, _td_t = 0.f, _td_slope = 0.f;
    float _tb = 0.f, _tb_t = 0.f, _tb_slope = 0.f;

    // time
    float _cycle_s = 1.f;
    bool  _flow = false, _hold = false;
    bool  _auto_pending = false;
    bool  _asleep = true, _wake_pending = false, _snap = true;
    float _peak = 0.f;                 // the comb sum's peak since the last tick

    // chord surface
    float _chord[kMaxChord] = { 0.5f, 0.f, 0.f, 0.f };
    int   _chord_n = 1;
    bool  _pitch_named = false;
};

}  // namespace spky
```

- [ ] **Step 2: Replace `engine/air/air_engine.cpp`**

```cpp
#include "air/air_engine.h"
#include "air/air_laws.h"
#include "pitch/quantizer.h"
#include "synth/synth_engine.h"
#include "util/fast_exp2.h"
#include "util/fast_tanh.h"
#include <algorithm>
#include <cmath>

namespace spky {

static_assert(AirEngine::kCtrlInterval == SynthEngine::kCtrlInterval,
              "AIR's control raster must be the instrument's, or its slopes "
              "and Part::_control_tick's pushes fall off each other's grid");

namespace {

// The instrument's pitch contract, 110 * 8^p with the note floor at 55 Hz. A
// fourth copy (synth_engine.cpp, feed_engine.cpp, the tests' reference) for
// the reason feed_engine.cpp gives. std::pow, and only when a tone moved.
inline float pitch_to_hz(float p) {
    return 110.f * std::pow(8.f, clampf(p, Quantizer::NOTE_FLOOR_NORM, 1.f));
}

constexpr float kTwoPi = 6.2831853f;
constexpr float kInvTick = 1.f / static_cast<float>(air_cfg::kCtrlInterval);

}  // namespace

void AirEngine::init(float sample_rate) {
    _sr = sample_rate > 1.f ? sample_rate : 48000.f;
    _env.init(_sr);
    _bank.init(_mem, _cells, _seed);
    _form.clear();
    _hiss_rng.seed(_seed ^ 0x48495353u);     // "HISS"
    _gust_rng.seed(_seed ^ 0x47555354u);     // "GUST"
    _bank_scale = 1.f / std::sqrt(static_cast<float>(kCombs));
    _glide  = 1.f - std::exp(-static_cast<float>(kCtrlInterval) / (_sr * air_cfg::kGlideS));
    _gust_a = kTwoPi * air_cfg::kGustHz * static_cast<float>(kCtrlInterval) / _sr;
    _dc_r   = std::exp(-kTwoPi * air_cfg::kDcHz / _sr);
    _dcx[0] = _dcx[1] = _dcy[0] = _dcy[1] = 0.f;
    _tilt_a1 = 1.f - std::exp(-kTwoPi * air_cfg::kTiltDarkHz / _sr);
    _tilt_a2 = 1.f - std::exp(-kTwoPi * air_cfg::kTiltBrightHz / _sr);
    _tz1[0] = _tz1[1] = _tz2[0] = _tz2[1] = 0.f;
    _td = _td_t; _tb = _tb_t; _td_slope = _tb_slope = 0.f;
    _gz1 = _gz2 = 0.f;
    _gust = _gust_t = 1.f; _gust_slope = 0.f;
    _lvl = _lvl_t = 0.f; _lvl_slope = 0.f;
    _dry = 1.f; _wet = 0.f; _dry_slope = _wet_slope = 0.f;
    // Open every guard, so the cached mappings are derived from the knob
    // values they belong to rather than from member initialisers.
    const float rise = _rise_n < 0.f ? 0.5f : _rise_n;
    const float fall = _fall_n < 0.f ? 0.5f : _fall_n;
    const float vocal = _vocal_n < 0.f ? 1.f : _vocal_n;
    _rise_n = _fall_n = _vocal_n = -1.f;
    set_attack(rise); set_decay(fall); set_resonance(vocal);
    _focus_seen = -1.f; _vowel_seen = -1.f; _flow_hz_seen = -1.f;
    _filt_seen = -9.f;
    for (int t = 0; t < kMaxChord; ++t) _tone_seen[t] = -9.f;
    for (int k = 0; k < kCombs; ++k) {
        _hz[k] = 0.f; _fb[k] = 0.f; _pan_seen[k] = -9.f;
        _pgl[k] = _pgr[k] = 0.70710678f;
    }
    _ctrl_ctr = 0;
    _asleep = true; _wake_pending = false; _snap = true;
    _peak = 0.f;
    _gust_frozen = 0; _gust_clamped = 0; _ticks = 0;
}

void AirEngine::set_targets(const float* t, float /*tune*/) {
    _focus      = clampf(t[LANE_SOURCE], 0.f, 1.f);
    _vowel_lane = clampf(t[LANE_SIZE],   0.f, 1.f);
    _pitch_n    = clampf(t[LANE_PITCH],  Quantizer::NOTE_FLOOR_NORM, 1.f);
    _gust_n     = clampf(t[LANE_MOTION], 0.f, 1.f);
    _level      = clampf(t[LANE_LEVEL],  0.f, 1.f);
}

// The order is stated so a later edit cannot quietly reorder it: arrive, the
// sleep decision, the envelope, the gust, the FOCUS laws, the allocation
// (which reads all of them), the vowel, the level.
void AirEngine::_control_tick() {
    if (_asleep) {
        if (!_wake_pending) return;          // the cheapest state: one branch
        _asleep = false;
        _snap = true;                        // no glide out of a stale state
    }
    _wake_pending = false;
    ++_ticks;

    // Arrive: every slope lands exactly on the target it was armed for.
    _gust = _gust_t; _lvl = _lvl_t; _dry = _dry_t; _wet = _wet_t;
    _td = _td_t; _tb = _tb_t;

    // Sleep. The peak is the COMB SUM's, read before LEVEL: a deck turned
    // down by its LEVEL lane must not fall asleep with a loud line in it. The
    // lines are NOT cleared -- measured: 0 subnormals without it, because the
    // gate stops the decay thirty orders of magnitude above the subnormal
    // range (spec section 3.8).
    if (!_env.active() && !_snap && _peak < air_cfg::kSleepPeak) {
        _asleep = true;
        _peak = 0.f;
        _gust_slope = _lvl_slope = _dry_slope = _wet_slope = 0.f;
        _td_slope = _tb_slope = 0.f;
        return;
    }
    _peak = 0.f;

    // Until something names a pitch, the bank sits on the PITCH lane.
    if (!_pitch_named) _chord[0] = _pitch_n;

    // CHOKE shortens the breath's fall as well as the ring (below): measured
    // without it, a choke at FALL 1 took 6.9 s to reach -40 dB, because the
    // breath kept feeding the bank for FALL's eight seconds.
    const float fall = _fall_s();
    _env.set_times(_rise_s(), _hold && fall > air_cfg::kHoldT60S
                                  ? air_cfg::kHoldT60S : fall);
    // CHOKE wins over FLOOR and over FLOW's minimum; read fresh every tick.
    _env.set_sustain(_hold ? 0.f
                           : (_flow ? std::max(_floor_n, air_cfg::kFlowFloorMin)
                                    : _floor_n));

    // The gust: the walk always runs at full size, only its USE is scaled by
    // GUST -- which is why a low GUST cannot freeze it (SWARM's defect).
    _gz1 += _gust_a * (_gust_rng.next_bipolar() - _gz1);
    _gz2 += _gust_a * (_gz1 - _gz2);
    const float g = clampf(_gz2 * air_cfg::kGustGain, -1.f, 1.f);
    float gt = 1.f + _gust_n * air_cfg::kGustDepth * g;
    if (gt < air_cfg::kGustFloor) gt = air_cfg::kGustFloor;
    // Two different things, counted apart: a walk resting on its clamp is the
    // auditioned character; an unclamped walk that leaves the gust unchanged
    // is SWARM's freeze.
    if (g <= -1.f || g >= 1.f) ++_gust_clamped;
    else if (gt == _gust_t)    ++_gust_frozen;
    _gust_t = gt;

    // The FOCUS laws: std::exp, and only when FOCUS, CHOKE or FILT moved.
    // Two guards, because the ring time (and with it every comb's fb) does
    // not depend on FILT: a FILT move costs two exp, not K + 3.
    bool focus_moved = false;
    if (_focus != _focus_seen || _hold != _hold_seen) {
        _focus_seen = _focus; _hold_seen = _hold;
        focus_moved = true;
        _t60 = air_t60(_focus);
        // CHOKE collapses the ring, or a choke at high FOCUS takes seconds.
        if (_hold && _t60 > air_cfg::kHoldT60S) _t60 = air_cfg::kHoldT60S;
        _makeup = air_makeup(_focus);
    }
    // The loop's darkness: FOCUS sets it, FILT moves it around that. The
    // delays below follow _loop_a every tick, so the pitch stays put.
    if (focus_moved || _filt != _filt_seen) {
        _filt_seen = _filt;
        _loop_a = air_loop_coef(air_cut_hz(_focus, _filt), _sr);
        _bank.set_damp(_loop_a);
    }

    // Tone frequencies: std::pow only for a tone that moved.
    const int n = _chord_n;
    for (int t = 0; t < n; ++t) {
        if (_chord[t] != _tone_seen[t]) {
            _tone_seen[t] = _chord[t];
            _tone_hz[t] = pitch_to_hz(_chord[t]);
        }
    }

    // Combs onto tones. Strided: comb k sounds tone k % n, and the tones are
    // sorted ascending, so a chord that grows leaves comb 0 on the root.
    int cnt[kMaxChord] = {};
    for (int k = 0; k < kCombs; ++k) ++cnt[k % n];
    for (int k = 0; k < kCombs; ++k) {
        const int t = k % n, j = k / n, c = cnt[t];
        // Evenly spaced over [-1, 1], so zero-mean: the tone's centre does not
        // move with DTUN. A group of one gets exactly 0.
        const float sig = c > 1
            ? -1.f + 2.f * static_cast<float>(j) / static_cast<float>(c - 1) : 0.f;
        const float target =
            _tone_hz[t] * fast_exp2(sig * _detune_ct * (1.f / 1200.f));
        float hz = _hz[k];
        if (_snap || hz <= 0.f) hz = target;
        else                    hz += (target - hz) * _glide;
        const bool hz_moved = hz != _hz[k];
        _hz[k] = hz;
        if (hz_moved || focus_moved) _fb[k] = air_fb(hz, _t60);
        const float delay = _sr / hz - air_loop_delay(_loop_a, kTwoPi * hz / _sr);

        // Constant-power pan from two square roots (no sin/cos: WIDTH follows
        // COLOR and can move every tick).
        const float pan = sig * air_cfg::kPanSpread * _width;
        if (pan != _pan_seen[k]) {
            _pan_seen[k] = pan;
            _pgl[k] = std::sqrt(0.5f * (1.f - pan));
            _pgr[k] = std::sqrt(0.5f * (1.f + pan));
        }
        if (_snap) _bank.snap(k, delay, _fb[k], _pgl[k], _pgr[k]);
        else       _bank.set_target(k, delay, _fb[k], _pgl[k], _pgr[k]);
    }

    // The vowel: the SIZE lane plus FILT's trim -- SYNTH's "lane plus trim".
    // F1 and F2 track the lowest tone. Recomputed only when one of the two
    // inputs moved; no libm either way.
    _vowel = clampf(_vowel_lane + air_cfg::kVowelTrim * _filt, 0.f, 1.f);
    const float f_low = _tone_hz[0];
    if (_vowel != _vowel_seen || f_low != _flow_hz_seen) {
        _vowel_seen = _vowel; _flow_hz_seen = f_low;
        float f[air_cfg::kFormants];
        air_vowel(_vowel, f_low, f);
        for (int k = 0; k < air_cfg::kFormants; ++k)
            _form.set(k, f[k], _sr, air_cfg::kFormQ[k], air_cfg::kFormAmp[k]);
    }

    // LEVEL sits after the formant stage, with the make-up and the deck trim.
    _lvl_t = _level * _makeup * air_cfg::kDeckGain;
    if (_snap) {
        _gust = _gust_t; _lvl = _lvl_t; _dry = _dry_t; _wet = _wet_t;
        _td = _td_t; _tb = _tb_t;
        _gust_slope = _lvl_slope = _dry_slope = _wet_slope = 0.f;
        _td_slope = _tb_slope = 0.f;
        _snap = false;
    } else {
        _gust_slope = (_gust_t - _gust) * kInvTick;
        _lvl_slope  = (_lvl_t  - _lvl)  * kInvTick;
        _dry_slope  = (_dry_t  - _dry)  * kInvTick;
        _wet_slope  = (_wet_t  - _wet)  * kInvTick;
        _td_slope   = (_td_t   - _td)   * kInvTick;
        _tb_slope   = (_tb_t   - _tb)   * kInvTick;
    }
}

void AirEngine::process(float& outL, float& outR) {
    // FLOW's drone promise, deferred to here as SynthEngineT defers it.
    if (_auto_pending) { _auto_pending = false; _wake_pending = true; _env.trigger(); }
    if (--_ctrl_ctr <= 0) { _ctrl_ctr = kCtrlInterval; _control_tick(); }
    if (_asleep) { outL = 0.f; outR = 0.f; return; }

    const float e = _env.process() * _gust * _hit_gain;
    _gust += _gust_slope;

    float l, r;
    _bank.process(e, l, r);
    const float al = std::fabs(l), ar = std::fabs(r);
    const float m = al > ar ? al : ar;
    if (m > _peak) _peak = m;

    // The combs' DC mode stops here (air_config.h, kDcHz). The sleep gate
    // above reads the raw sum on purpose: it is what the lines still hold.
    const float hl = _dc_r * (_dcy[0] + l - _dcx[0]);
    const float hr = _dc_r * (_dcy[1] + r - _dcx[1]);
    _dcx[0] = l; _dcx[1] = r; _dcy[0] = hl; _dcy[1] = hr;
    l = hl; r = hr;

    // HISS: breath that bypasses the combs and enters the formant stage.
    const float h = _hiss_rng.next_bipolar() * e * _hiss_gain;
    l = l * _bank_scale + h;
    r = r * _bank_scale + h;

    const float fl = _form.process(0, l), fr = _form.process(1, r);

    // FILT's tilt on the unfiltered path. Left of centre it takes the highs
    // away (x minus the part above kTiltDarkHz), right of centre the lows
    // (x minus the part below kTiltBrightHz); at the centre both gains are 0
    // and this is exactly x. The comb's own noise enters the loop unfiltered,
    // so the loop cutoff alone cannot do this (measured, spec section 3.9).
    _tz1[0] += _tilt_a1 * (l - _tz1[0]); _tz1[1] += _tilt_a1 * (r - _tz1[1]);
    _tz2[0] += _tilt_a2 * (l - _tz2[0]); _tz2[1] += _tilt_a2 * (r - _tz2[1]);
    const float dl = l - _td * (l - _tz1[0]) - _tb * _tz2[0];
    const float dr = r - _td * (r - _tz1[1]) - _tb * _tz2[1];

    l = (_dry * dl + _wet * fl) * _lvl;
    r = (_dry * dr + _wet * fr) * _lvl;
    _dry += _dry_slope; _wet += _wet_slope; _lvl += _lvl_slope;
    _td += _td_slope; _tb += _tb_slope;

    // The ceiling, after the trim that is inside _lvl: reached by peaks only.
    outL = air_cfg::kSatCeil * fast_tanh(l * air_cfg::kSatInv);
    outR = air_cfg::kSatCeil * fast_tanh(r * air_cfg::kSatInv);
}

// One hit, whatever called it. The retune lands on the next control tick, at
// most kCtrlInterval samples later; the raster is not disturbed for it.
void AirEngine::_hit() {
    _hit_gain = 1.f - (1.f - air_cfg::kAccentVelFloor) * _accent;
    _wake_pending = true;
    _env.trigger();              // rises from the CURRENT level: click-free
    _auto_pending = false;
}

void AirEngine::trigger(float pitch_norm) {
    _chord[0] = clampf(pitch_norm, Quantizer::NOTE_FLOOR_NORM, 1.f);
    _chord_n = 1;
    _pitch_named = true;
    _hit();
}

void AirEngine::trigger_chord(const float* p, int n) {
    if (n < 1) return;
    if (n > kMaxChord) n = kMaxChord;
    _set_chord_tones(p, n);
    _hit();                      // ONE hit, whatever the chord holds
}

void AirEngine::set_chord(const float* p, int n) {
    // Once per control tick from Part: cheap, and it must NOT touch the
    // envelope -- a COLOR move re-voices the bank as a glide.
    if (n < 1) return;
    if (n > kMaxChord) n = kMaxChord;
    _set_chord_tones(p, n);
}

// Sorted ascending, so tone 0 is the root and the lowest (the vowel's f_low).
void AirEngine::_set_chord_tones(const float* p, int n) {
    for (int i = 0; i < n; ++i)
        _chord[i] = clampf(p[i], Quantizer::NOTE_FLOOR_NORM, 1.f);
    for (int i = 1; i < n; ++i) {          // insertion sort, n <= 4
        const float v = _chord[i];
        int j = i - 1;
        while (j >= 0 && _chord[j] > v) { _chord[j + 1] = _chord[j]; --j; }
        _chord[j + 1] = v;
    }
    _chord_n = n;
    _pitch_named = true;
}

void AirEngine::set_cycle(float seconds) {
    _cycle_s = seconds > 1e-4f ? seconds : 1e-4f;
}

void AirEngine::set_flow(bool flow) {
    if (flow == _flow) return;
    _flow = flow;
    _auto_pending = flow && !_hold && !_env.active();
}

void AirEngine::set_hold(bool on) {
    if (on == _hold) return;
    _hold = on;
    if (on) {
        _env.set_sustain(0.f);   // and the tick collapses the ring time
        _auto_pending = false;
    } else if (_flow) {
        _auto_pending = true;
    }
}

// The one place the lines are cleared: Part calls this on a STEP swap-in.
void AirEngine::silence() {
    _env.kill();
    _bank.clear();
    _form.clear();
    _dcx[0] = _dcx[1] = _dcy[0] = _dcy[1] = 0.f;
    _tz1[0] = _tz1[1] = _tz2[0] = _tz2[1] = 0.f;
    _asleep = true;
    _wake_pending = false;
    _auto_pending = false;
    _peak = 0.f;
}

void AirEngine::set_width(float n)  { _width = clampf(n, 0.f, 1.f); }
void AirEngine::set_accent(float a) { _accent = clampf(a, 0.f, 1.f); }

// RISE and FALL as ratios of the master cycle, SynthEngineT's law. Guarded:
// Part forwards these to every engine on every law tick.
void AirEngine::set_attack(float n) {
    n = clampf(n, 0.f, 1.f);
    if (n == _rise_n) return;
    _rise_n = n;
    _rise_ratio = 0.002f * std::pow(250.f, n);
}

void AirEngine::set_decay(float n) {
    n = clampf(n, 0.f, 1.f);
    if (n == _fall_n) return;
    _fall_n = n;
    _fall_ratio = 0.1f * std::pow(80.f, n);
    // FLOOR rides the top quarter -- FEED's fold, one rule for both engines.
    _floor_n = clampf((n - air_cfg::kFloorFoldStart) /
                      (1.f - air_cfg::kFloorFoldStart), 0.f, 1.f);
}

// VOCAL: 0 = the plain comb sum, 1 = the auditioned vowel mix. FIRST LAW, a
// straight crossfade; Task 5 measures the level across it and corrects it.
void AirEngine::set_resonance(float n) {
    n = clampf(n, 0.f, 1.f);
    if (n == _vocal_n) return;
    _vocal_n = n;
    _dry_t = 1.f - (1.f - air_cfg::kVocalDryTop) * n;
    _wet_t = air_cfg::kVocalWetTop * n;
}

void AirEngine::set_sub(float n)    { _hiss_gain = clampf(n, 0.f, 1.f) * air_cfg::kHissMax; }
void AirEngine::set_detune(float n) { _detune_ct = clampf(n, 0.f, 1.f) * air_cfg::kDetuneMaxCt; }

// VOWL. Three jobs, all dark to bright, all neutral at the centre: the vowel
// trim and the loop cutoff are read at the tick; the tilt's two gains are
// set here and reached along a slope.
void AirEngine::set_filt(float t) {
    _filt = clampf(t, -1.f, 1.f);
    _td_t = _filt < 0.f ? -_filt : 0.f;
    _tb_t = _filt > 0.f ?  _filt : 0.f;
}

void AirEngine::reseed(uint32_t s) {
    _bank.reseed(s);
    _hiss_rng.seed(s ^ 0x48495353u);
    _gust_rng.seed(s ^ 0x47555354u);
}

float AirEngine::_rise_s() const {
    return clampf(_rise_ratio * _cycle_s, SynthEngine::kAttackFloorS, 20.f);
}

float AirEngine::_fall_s() const {
    // The ring half of the STEP accent, gated by the DEC knob as everywhere.
    const float acc = 1.f - (1.f - air_cfg::kAccentDecFloor) * _accent * _fall_n;
    return clampf(_fall_ratio * _cycle_s * acc,
                  SynthEngine::kDecayMinS, SynthEngine::kDecayMaxS);
}

}  // namespace spky
```

- [ ] **Step 3: The sound gates**

Add to `tests/test_air_engine.cpp`. Shared helpers first (a stereo render,
RMS in dB, the `mag_spectrum` and `spectral_flatness` of
`tests/test_feed_engine.cpp` copied as that file copied them, and a
`pitch_to_hz_ref` of its own). A helper `hold_breath(Air&, pitch or chord)`
sets FLOOR to 1 (`set_decay(1.f)`), triggers, and runs 3 s so every slope
has landed and the bank is in steady state.

**Every level gate runs well below the ceiling** — FEED's third measurement
trap (`docs/engine-map.md` §9). Use LEVEL 0.25.

- **`air A4: the engine plays the pitch it was given`** — single tone at
  p = 0.25, 0.5, 0.75, FOCUS 1.0, VOCAL 0, DTUN 0, 16 s after the settle:
  the **power centroid** of the DTFT over ±30 ct around
  `pitch_to_hz_ref(p)` (0.25 ct steps; move `dtft_mag` into a shared
  `tests/air_test_util.h`) is within 1 ct (measured +0.02, +0.17, −0.04).
  **Not the spectral peak**: a noise-driven resonance is speckle, and its
  peak wandered ±9 ct between seeds at 880 Hz while the centroid held.
  This gate is the pitch law and the allocation; the cent-level tuning is
  B1's. RED: the delay computed as `_sr / hz` without the loop-delay term
  (22 ct at 311 Hz).
- **`air A5: FOCUS runs from wind to tone`** — Dm7-like four-tone chord
  (`trigger_chord` with four norms), spectral flatness of a 65536-sample
  window at FOCUS 0, 0.25, 0.5, 0.75, 1.0 is strictly decreasing.
  RED: `_t60 = air_t60(0.f)` regardless of FOCUS.
- **`air A6: FOCUS is not a volume knob`** — the same chord, RMS over 8 s
  at FOCUS 0, 0.25, 0.5, 0.75, 1.0, VOCAL 1: max − min under 1.5 dB
  (measured 0.16 dB on the chord). RED: `_makeup = 1.f` → 10.3 dB.
- **`air A7: the VOWL knob runs dark to bright`** — four-tone chord,
  FOCUS 0.75, VOCAL 1, the knob at filt −1, −0.5, 0, 0.5, 1 with the SIZE
  lane at 0.5: the power centroid is strictly increasing (measured 502,
  665, 1082, 1125, 1332 Hz) and so is the share of the power above 1.5 kHz
  (3.6, 4.3, 8.0, 34.9, 41.5 %). Also `vowel_for_test()` equals
  `clamp(0.5 + kVowelTrim * filt)` at each, so the knob's whole travel is
  the vowel's whole range. RED for the rise: the loop cutoff and the tilt
  taken off FILT (`air_cut_hz(_focus)`, both tilt targets 0) — the vowel
  alone reads 647, 733, 1082, 957, 810 Hz, because the centroid follows F1
  and peaks at "a". That RED is the reason the knob has three jobs. RED for
  the mapping: `kVowelTrim` ignored.
- **`air A8: a high note keeps its level through the vowels`** — single
  tone at 440 Hz and at 880 Hz (norms from the pitch law), FOCUS 0.75,
  VOCAL 1, FILT at 0 and the five vowels set **through the SIZE lane** (0,
  0.25, 0.5, 0.75, 1), so only the vowel moves: RMS spread under 7.5 dB
  (measured 5.73 and 3.55 dB). RED: `air_vowel(_vowel, 0.f, f)` — the spec
  measured 10.13 and 11.77 dB on the prototype; record what the engine
  reads.
- **`air A24: FILT is brightness without the vowel`** — four-tone chord,
  VOCAL 0, FOCUS 0.25 and 0.75: the share of the power above 1.5 kHz is
  strictly increasing over filt −1, −0.5, 0, 0.5, 1 (measured 17, 84, 92,
  96, 98 % and 3, 39, 57, 78, 91 %). RED: both tilt targets 0 — the loop
  cutoff alone reads 63.6, 60.9, 57.1, 60.3, 69.1 % at FOCUS 0.75, not
  monotone: the noise enters the comb unfiltered.
- **`air A25: FILT gives the top octave its ring`** — single tone at
  880 Hz, FOCUS 1.0, VOCAL 0, DTUN 0: breath for 3 s, then stop it
  (`set_decay(0.f)`), and follow the fundamental's amplitude as B2 does.
  The ring time at filt −1, 0, +1 is strictly increasing and the last is
  more than four times the middle (0.09, 0.21, 1.46 s — measured on one
  comb of the bank, not yet through the engine; record the engine's three).
  RED: `air_cut_hz(_focus)` in the tick.
- **`air A26: how much FILT moves the level`** — four-tone chord, level
  over the five filt positions. At VOCAL 1: spread under 7 dB (measured
  4.0 dB at FOCUS 0.25, 5.1 at 0.75). At VOCAL 0: the right stop within
  2 dB of the centre (0.8, 0.6), the left stop between 5 and 18 dB under
  it (14.1, 8.9). The left side fades, as FILT does on the other engines;
  the bounds are wide because how far is a by-ear candidate.
- **`air A21: no DC`** — single tone at 220 and at 880 Hz, FOCUS 1.0,
  VOCAL 0, steady breath, 16 s: the share of the output power below 20 Hz
  (two cascaded one-poles at 20 Hz as the band split) is under 5 %
  (measured 0.1 and 2.5 %). RED: the high-pass removed — the comb sum
  measured 12.8 and 77 %.
- **`air A9: allocation`** — for n = 1..4 and K = `kCombs`: every tone
  index `t < min(n, K)` has at least one comb whose `comb_hz_for_test`
  is within `kDetuneMaxCt` of that tone; with DTUN at 1 the cent offsets
  of each tone's combs sum to 0 within 0.01 ct; with DTUN at 0 every comb
  of a tone is exactly on it; and growing the chord from one tone to four
  leaves `comb_hz_for_test(0)` on the root. RED: `sig` computed as
  `j / (c - 1)` (not zero-mean).
- **`air A10: bounded`** — FOCUS {0, 0.5, 1} × vowel {0, 0.5, 1} × VOCAL
  {0, 1} × HISS {0, 1} × pitch {0, 0.5, 1}, LEVEL 1, GUST 1, 2 s each:
  never NaN, never inf, never above `kSatCeil`.
- **`air A13: no lines, no sound, no crash`** — an `AirEngine` with
  `init_buffers(nullptr, 0)`: triggered, 1 s, exact zeros. And with
  1024-cell lines at 96 kHz and the lowest note (p = −1, clamped to the
  note floor): nothing reads out of bounds (canaries), the output is
  finite, `comb_hz_for_test` reports the requested 55 Hz and the bank's
  delay sits at `max_delay()` — the pitch floor rises to 94 Hz, nothing
  breaks.

- [ ] **Step 4: Let AIR into the deck-bus sweep**

`tests/test_deck_bus.cpp`: AIR is audible now. Add it to the engine list
the `ENGINE_COUNT` assert guards, give that test's parts the AIR memory, and
remove the `// AIR joins in Task 3` marker.

- [ ] **Step 5: Green, then the nine REDs** named above (A4, A5, A6, A7,
A8, A9, A21, A24, A25), one at a time, each reverted with Edit. Record each failing
value. A6 and A21 must fail near the spec's unfixed numbers; if they do not,
the test is not measuring what the spec measured — stop and find out why.

- [ ] **Step 6: Commit**

```bash
git add -u
git add tests/air_test_util.h
git commit -m "feat(air): the engine sounds - allocation, FOCUS, vowel, level"
```

---

### Task 4: Behaviour in time — the breath, GUST, STEP/FLOW/CHOKE, sleep

The code is Task 3's. This task gates it and proves each gate red.

**Files:**
- Modify: `tests/test_air_engine.cpp`, `tests/test_part.cpp`

- [ ] **Step 1: The time gates**

- **`air A11: a STEP note ends, and sleeps`** — cycle 0.5 s, RISE 0,
  FALL 0.3, one `trigger`: at FOCUS 0 the deck is asleep within 0.5 s and
  its output is then exactly 0; at FOCUS 1 it is still awake and audible
  after 1 s (the ring) and asleep within 15 s (measured 0.2 s and 9.7 s).
  `active_voices()` is 0 once the envelope is idle, ring or not.
- **`air A12: FLOW keeps the wind`** — FLOW on, never triggered,
  FALL 0.2: after 6 s `voice_env(0)` equals `kFlowFloorMin` within 1 %,
  the deck is awake and its level is above −70 dB. RED: `_floor_n` used
  without the `max`. Then `set_hold(true)`: after 1 s the output is exactly
  0 and the deck asleep. Then `set_hold(false)`: after 4 s the level is
  back within 1 dB.
- **`air A14: CHOKE arrives`** — FOCUS 1.0, FALL at 1 (FLOOR 1), steady
  breath, then `set_hold(true)`: the 50 ms block level is 40 dB down
  within `3 * kHoldT60S` (measured 0.20 s). RED twice, both must fail:
  the `_t60` clamp removed, and the fall clamp removed (measured 6.9 s).
- **`air A15: one hit per chord, and COLOR does not retrigger`** —
  FALL 0.9 (FLOOR 0.6), `trigger_chord` with four tones, 8 s: then
  `set_chord` with the four tones moved, 960 samples: `voice_env(0)` is
  unchanged to 1e-6 and `active_voices()` is still 1. RED: `set_chord`
  calling `_hit()`.
- **`air A16: a retune is a glide`** — steady single tone at p = 0.4,
  then `set_chord` to p = 0.6: after the first control tick
  `comb_hz_for_test(0)` has moved by less than 5 % of the distance and
  more than 0; over the following second it moves monotonically; after
  1 s it is within 0.01 ct of the target; and at no sample did
  `bank_for_test().delay_for_test(0)` move by more than 0.05 samples.
  RED: `_glide = 1.f`. (No derivative gate on the output: measured, the
  steady signal's largest sample difference is 0.096 at a peak of 0.084.)
- **`air A17: GUST moves the level and does not freeze`** — 40 s, 0.25 s
  blocks, max − min: at GUST 1 above 15 dB, at GUST 0 under 6 dB
  (measured 24.2 and 3.3). At GUST 0.02 `gust_frozen_for_test()` grows by
  less than 1 % of the unclamped ticks (measured 5 of 11 542). RED for the
  freeze: the depth multiplied by `1e-7f`.
- **`air A18: deterministic, and NEW is weather`** — same seed and state:
  bit-identical output. A second seed: normalized correlation under 0.1.
  `reseed()` on the same engine: under 0.1 (measured −0.001, −0.012).
  RED: `reseed` doing nothing.
- **`air A19: sleep`** — cycle 0.5 s, FALL 0.3, FOCUS 0.6, one hit, 60 s,
  a second hit at 30 s: no output sample and no line cell
  (`bank_for_test().line_for_test(k)`) is subnormal; the deck is asleep
  for more than 50 of the 60 s; the second hit sounds. And: a deck with
  LEVEL 0 and a steady breath is **not** asleep. RED: the sleep branch
  removed — count the subnormal outputs and record the number.
- **`air A20: one envelope rule for FEED and AIR`** —
  `air_cfg::kFloorFoldStart`, `kFlowFloorMin`, `kAccentVelFloor` and
  `kAccentDecFloor` equal `feed_cfg`'s. And the accent lands on both
  halves: at accent 1 the peak of a hit is `kAccentVelFloor` times the
  accent-0 peak within 15 %, and `_fall_s()` is shorter (observe through
  the time to −20 dB at FOCUS 0).

- [ ] **Step 2: `Part` forwards everything**

In `tests/test_part.cpp`, beside FEED's forwarding test: a `Part` on
`ENGINE_AIR` with memory; each of the six `set_voice_*` changes the
rendered output (a level or spectrum difference against the same render
without the call). One vacuous shape to avoid: do not assert on a getter.
RED: remove one `_air.` forward from `part.h`.

- [ ] **Step 3: Green, then the REDs** named above (A12, A14 twice, A15,
A16, A17, A18, A19), one at a time, reverted with Edit.

- [ ] **Step 4: Probe a FLOW swap-in** (open point 2)

Probe, not test: a `Part` in FLOW on AIR at FOCUS 1 with a held chord;
`set_engine` to SYNTH for 5 s; change the chord; `set_engine` back. Print
the level of the first 200 ms and the comb frequencies at the swap-in. If
the old chord is audible above −40 dB re the steady level, make
`Part::set_engine` call `silence()` on an AIR swap-in in FLOW as well, add
a gate for it, and say so in the spec's open point. If not, write the
number into the spec's open point and close it.

- [ ] **Step 5: Commit**

```bash
git add -u
git commit -m "test(air): the breath in time - STEP, FLOW, CHOKE, GUST, sleep"
```

---

### Task 5: Two measured laws — VOCAL and the deck trim

**Files:**
- Modify: `engine/air/air_config.h`, `engine/air/air_engine.cpp`,
  `tests/test_air_engine.cpp`, `docs/engine-map.md`

- [ ] **Step 1: VOCAL**

The first law is a straight crossfade and it is known to be wrong.
*Measured* on the Dm7 chord at LEVEL 0.25: at VOCAL 0 the level reads
−25.1, −26.2, −28.9, −31.0, −30.7 dB over FOCUS 0, 0.25, 0.5, 0.75, 1; at
VOCAL 1 it reads −32.0 dB flat. So VOCAL 0 is 7 dB louder at the wind end,
and FOCUS **is** a volume knob there: the make-up was fitted through the
formants.

Probe the level over VOCAL 0, 0.25, 0.5, 0.75, 1 × FOCUS 0, 0.5, 1 on the
chord. Then fix both:

1. A VOCAL-dependent gain in `set_resonance`, so the level over VOCAL at
   FOCUS 0.5 is flat within 1 dB. Tabulate five gains in `air_config.h`
   (`kVocalTrim[5]`, linear interpolation) rather than fitting a curve.
2. The make-up's coefficient becomes a blend over VOCAL:
   `kFocusMakeupDb` at VOCAL 1 and a second measured constant
   `kFocusMakeupDryDb` at VOCAL 0 (from the five numbers above it is near
   5.6 dB; measure it after step 1).

Gate **`air A22: VOCAL is not a volume knob`**: level over the five VOCAL
positions at FOCUS 0.5 within 1.5 dB, and A6 repeated at VOCAL 0 within
2 dB. RED: `kVocalTrim` all ones.

- [ ] **Step 2: The deck trim**

Parity against SYNTH, the way FEED's trim was set (`feed_config.h`,
`kDeckGain`'s comment): two `Part`s through the same chain, one on SYNTH
at its init voice, one on AIR at FOCUS 0.5, VOCAL 1, the same four-tone
chord, FLOOR up, LEVEL lane at its default. Print both RMS levels over
8 s. Set `kDeckGain` so AIR reads within 1 dB of SYNTH, set
`kDeckGainMeasured = true`, and replace the placeholder comment with both
measured levels and the date.

Then re-run A10: with the trim final the ceiling must still be reached by
peaks only — print the share of samples above `0.9 * kSatCeil` at LEVEL 1
on the chord and record it. Above 5 % means the trim is too hot for the
ceiling; lower it and say so.

Gate **`air A2: the measured decisions are decisions`**:
`CHECK(air_cfg::kDeckGainMeasured)` and `CHECK(air_cfg::kCombsDecided)`.
The second half stays **red until Task 9**. That is intended: it is the
tripwire that keeps a placeholder K from merging.

- [ ] **Step 3: Record**

Add an AIR section to `docs/engine-map.md` in the style of §9 (FEED) with
every number this task printed, and the three measurement traps this plan
already paid for:

1. a broadband level regression on a feedback comb measures its **DC
   mode** (7.50 s read at 880 Hz where the note rings 0.21 s);
2. the spectral **peak** of a noise-driven resonance is speckle (±9 ct
   between seeds at 880 Hz); use the power centroid;
3. the power **centroid** of a vowel follows F1, not brightness.

- [ ] **Step 4: Commit**

```bash
git add -u
git commit -m "feat(air): VOCAL's level law and the deck trim, both measured"
```

---

### Task 6: The control tick stays lean

The CPU hunt's trap was libm in a control tick
(`docs/hardware/cpu-hunt-measured.md`). AIR's tick is written to avoid it;
this task proves it.

**Files:**
- Modify: `tests/test_air_engine.cpp`; possibly `engine/air/air_engine.cpp`

- [ ] **Step 1: Count the libm calls of a steady tick**

Run `tools/hotpath_libm.py` the way its header says, on the AIR object of
a firmware build (Task 8 produces it; if this task runs first, do it on
the desktop object and repeat after Task 8). Expected call sites in
`_control_tick` and below: `exp` (two behind the FOCUS guard, two behind
the FOCUS-or-FILT guard, one in `air_fb`), `pow` (`pitch_to_hz`), `sqrt`
(two for the pan, one in `set_target`). `set_filt` itself calls none. Every one of them sits behind a moved-guard except
`set_target`'s `sqrt`.

- [ ] **Step 2: Guard the last one**

`AirBankT::set_target` computes `sqrt(1 - fb*fb)` for every comb on every
tick. Give it the same guard the rest has: recompute `_in[k]` only when
`fb != _fb[k]`. Gate **`air B10`**: after `set_target` with an unchanged
`fb`, `_in` is bit-identical; with a changed one it is
`sqrt(1 - fb*fb)`.

- [ ] **Step 3: Gate the steady tick**

**`air A23: a steady tick calls no libm`** cannot count calls from a
doctest. Gate the guards instead, which is what keeps the calls away: run
a steady held chord for 1 s, snapshot `_fb`, `_hz`, the formant
coefficients and the pan gains through the observers, run another second:
all bit-identical. Then move FOCUS by 1e-3 and check `_fb` changed — the
guard opens when it must. RED: `focus_moved` forced true changes nothing
observable, so the RED here is the other direction: break a guard
(`_focus_seen` never written) and show the test still passes — then
**say so in the report**: this gate protects correctness, and the cost
claim rests on Step 1's listing, which goes into the report verbatim.

- [ ] **Step 4: Commit**

```bash
git add -u
git commit -m "perf(air): no libm in a steady control tick"
```

---

### Task 7: Hosts — the seventh ENG slot

The order is open point 1; this task is written for **AIR at slot 4**
(0 Synth, 1 Wave, 2 Body, 3 Feed, 4 Air, 5 BBD, 6 Sampler).

**Files:**
- Modify: `control/control_law.h`, `host/vcv/res/gen_panel.py` (and the
  files it generates: `control/params.hpp`,
  `host/vcv/src/generated_panel.hpp`, the panel SVGs),
  `host/vcv/src/Fireflow.cpp`, `host/vcv/res/test_panel.py`,
  `shell/controls.h`, `shell/workloads.json`, `tools/pick_workloads.py`,
  `host/sweep/main.cpp`, `tests/test_control_law.cpp`
- Create: `tools/remap_engine_slots.py`,
  `host/render/scenarios/air_breath.json`

- [ ] **Step 1: A failing law test**

In `tests/test_control_law.cpp`: ENG at 4 selects `ENGINE_AIR`, 5
`ENGINE_BBD`, 6 `ENGINE_SAMPLER`; on AIR the `LANE_SIZE` base is 0.5 (not
the DETUNE knob, not SUB), `set_voice_detune` receives the squared knob,
and `LANE_MOTION`'s base is the DPTH knob.

- [ ] **Step 2: The law**

`control/control_law.h`, the `eng == ...` chain: insert
`eng == 4 ? spky::ENGINE_AIR :` and move BBD to 5; rewrite the comment
above it (order, date, "anything that isn't 0..5 falls through to
Sampler"). Read every other `eng ==` and `ENGINE_FEED`/`ENGINE_BBD` test
in the file: the FEED-only branches (DETUNE on `LANE_SIZE`, the unsquared
detune) must **not** grow an AIR arm. Extend the ledger comment with one
line: AIR re-points nothing.

- [ ] **Step 3: The panel generator**

`host/vcv/res/gen_panel.py`: the ENGINE_A/B range becomes 0..6 (seven
snap positions); `DYNAMIC_CAPTIONS` gains a fifth column in every row, in
ENG order. AIR's words:

| Row | AIR |
|---|---|
| MELODY | as SYNTH's |
| ATTACK | RISE |
| DECAY | FALL |
| RES | VOCAL |
| SUB | HISS |
| FILT | VOWL |
| SOURCE | FOCUS |
| DETUNE | DTUN |
| DEPTH | GUST |

VOWL is a working title for a knob that now also carries brightness; FILT
would be legal there too (the table's own rule: the same meaning said
again in another engine state). Bastian picks the word in this round.

Check each against the panel's caption width with the generator's own
guard; VOCAL and FOCUS are the long ones. The engine's own name on the
ENG control is `AIR`. Regenerate (run from `host/vcv/`), then run
`res/test_panel.py` and `res/test_hw_panel.py` as plain scripts (pytest is
not installed) and fix every guard that pins six engines or a slot
number.

- [ ] **Step 4: The slot literals**

`Grep "eng == 5|== 4|kEngineSlotBbd|samplerDeck|isBbdSelected"` over
`host/vcv/src/` and `shell/`. Known sites: `Fireflow.cpp` (two `eng == 5`
Sampler tests, `samplerDeck`, `isBbdSelected`), `shell/controls.h`
(`kEngineSlotBbd = 4` → 5; its four users follow the constant). Add
`kEngineSlotSampler` beside it if any shell site still spells 5. Report
every hit and what it became.

- [ ] **Step 5: The hardware zones**

The ENG pot is read in zones and the zone count follows the parameter's
range. Confirm with a probe on the shell's pot-to-slot function that a
pot sweep 0..1 yields 0..6 with seven equal zones and that its hysteresis
band is still narrower than a zone. Record the zone width. How it
**feels** is the board's question (spec §13) and Task 12's.

- [ ] **Step 6: Re-map the stored workloads**

`shell/workloads.json` holds 326 workloads whose `ENGINE_A`/`ENGINE_B`
rows are pot positions × 1000 for six slots (BBD = 800). With seven
zones, 800 reads as slot 5 by luck and 600 (Feed) reads as slot 4 — AIR.
Every stored workload would silently measure a different engine pair.

Create `tools/remap_engine_slots.py`: for each ENGINE row value `x`,
`s = round(x / 1000 * 5)`, `s' = s if s < 4 else s + 1`,
`x' = round(s' * 1000 / 6)`; it rewrites `turn`/`set` gesture targets on
those rows the same way, refuses a file that already carries
`"engine_slots": 7`, and stamps that key. Add a ctest entry
`tools/test_remap_engine_slots.py` (the ten existing `tools/test_*.py`
entries are the model): six-slot fixture in, expected seven-slot values
out, idempotence refused. Run it on `shell/workloads.json`, then
`shell/gen_workloads.py`, and diff the generated header: only ENGINE rows
may differ.

`tools/pick_workloads.py`: the two `bbd_swap_*` gestures say 800; make
them `round(5 * 1000 / 6)` from a named constant and fix their
descriptions.

- [ ] **Step 7: The sweep and the scenario**

`host/sweep/main.cpp` writes ENGINE rows from `--pair` through
`ffctl::kParamRange`; confirm with one run that `--pair air,synth` lands
on slot 4. Create `host/render/scenarios/air_breath.json` after
`feed_drone.json`: `set_engine` air on deck A, a held Dm7-like chord,
FOCUS swept 0 → 1 over 20 s, then VOWL swept, then three STEP notes.
Render it and listen to nothing — check it is not silent, not clipped,
and has no NaN. No hash.

- [ ] **Step 8: Build, install, commit**

```bash
host/vcv/build-local.sh install
```

Then the full desktop build and `ctest`. Tell Bastian to restart Rack.

```bash
git add -u
git add tools/remap_engine_slots.py tools/test_remap_engine_slots.py host/render/scenarios/air_breath.json
git commit -m "feat(air): the seventh ENG slot in VCV, the shell and the workloads"
```

---

### Task 8: Firmware — memory, placement, a play image

**In an ARM shell. Never `source env.sh` here.**

**Files:**
- Modify: `shell/sdram_mem.cpp`, `shell/Makefile`, `shell/itcm_hot.ld`,
  `shell/test_qspi_placement.py`, `bench/mem.cpp`,
  `bench/audition/memory.cpp`

- [ ] **Step 1: Confirm the memory of Task 1 links**

The lines are `DSY_SDRAM_BSS` arrays (plain floats, no constructors),
`2 * kCombs * kLineCells48k` floats = 64 KB at K = 8. They must **not**
be engine members: the AXI `.bss` had 36 212 B free on the 2026-11-10
map, and one deck's lines are 32 KB.

- [ ] **Step 2: Build the play image, clean**

```bash
PATH="/c/Program Files/DaisyToolchain/bin:/c/Program Files/Git/usr/bin:$PATH"
make -C shell clean
make -C shell -j8 images SHELL_PANEL_SCAN=1 SHELL_KEYS_NC=1
```

From `shell/build/shell.map` record: the size of
`AirEngine::process` and `AirEngine::_control_tick`, the free bytes of
AXI `.bss`, `SRAM_EXEC` and `ITCM_HOT`, before and after. Compare against
`1a6418c8` built with the same flags — the 2026-11-10 numbers quoted in
the spec came from a map whose flags were not recorded.

- [ ] **Step 3: Placement**

`AirEngine::process` (with the bank inlined) and `_control_tick` go into
`shell/itcm_hot.ld` beside FEED's two symbols if they fit the free ITCM
bytes; if both do not fit, `process` wins. Update
`shell/test_qspi_placement.py`'s expectations. Run the shell's own guards
(`shell/README.md` lists them).

- [ ] **Step 4: `cmp` before anything is flashed**

Memory `fireflow-bench-stale-object-trap`: prove the image differs from
the pre-AIR image and that two builds of the same switches are identical.

- [ ] **Step 5: Commit**

```bash
git add -u
git commit -m "feat(air): firmware memory and placement"
```

---

### Task 9: K and the lines' home — measured on Rev A

**NEEDS BASTIAN'S GO AND THE BOARD.** Ask first; quote the request and the
answer in the report.

The method is the CPU hunt's (`docs/hardware/cpu-hunt-measured.md` §4,
§7): a measurement image (`SHELL_REMOTE=1 SHELL_REMOTE_MEASURE=1` on top
of the play flags), `tools/remote_run.py flash|boot|run --load N`,
`tools/section_means.py`. The desktop does not rank the board (Spearman
0.37 over 323 workloads): no desktop number decides K.

- [ ] **Step 1: Workloads**

Add to the sweep's pair list and pick with `tools/pick_workloads.py`: AIR
alone on one deck (the other on SYNTH at its init voice) at FOCUS 0, 0.5,
1 with a four-tone chord held in FLOW; AIR on both decks; AIR asleep (one
STEP note, then silence). Regenerate `shell/gen_workloads.py`'s output.

- [ ] **Step 2: Three images**

K = 8, 6, 4: one build each with `kCombs` changed and committed on a
scratch branch (the bench's clean-tree guard wants a commit per point).
`cmp` the three images against each other before flashing.

- [ ] **Step 3: Measure**

Per image, per workload: the engine section's mean cycles per block for
the AIR deck and for a SYNTH deck in the same image and workload set.
Table them. **The rule (spec §8): K is the largest of 8, 6, 4 whose
engine section is no higher than SYNTH's in the same image** (SYNTH read
164–187 k cycles in the hunt; re-measure, do not quote). If K = 4 fails
it too, stop and report: the engine does not fit as designed, and that is
a finding for Bastian, not a constant to lower.

- [ ] **Step 4: SDRAM or DTCM**

With the chosen K: the same measurement with the lines in `DSY_SDRAM_BSS`
and with them in DTCM (`K * 1024 * 4 * 2` bytes; check the free DTCM
bytes in the map first). The hunt priced an interpolated SDRAM read at
about 37 cycles; AIR does four reads per comb per sample. Take DTCM if it
fits and saves more than 5 % of the engine section; otherwise SDRAM.

- [ ] **Step 5: The sleeping row**

The asleep workload's engine section, in cycles. It should be near the
cost of an idle branch; record it.

- [ ] **Step 6: Decide and record**

Set `kCombs`, set `kCombsDecided = true`, replace the placeholder comment
with the table's deciding row and the date. Gate A2 goes green. Re-run the
whole desktop suite: every gate loops to `kCombs`, so none may move — if
one does, it depended on K and gets fixed, not re-based. Results go to
`docs/bench/` in the hunt's format and into `docs/engine-map.md`.

- [ ] **Step 7: Commit**

```bash
git add -u
git commit -m "feat(air): K and the line placement, measured on Rev A"
```

---

### Task 10: AIR under the click line

**NEEDS THE BOARD.** The listener image (`SHELL_PANEL_SCAN=1
SHELL_KEYS_NC=1 SHELL_REMOTE=1`), the hunt's twenty hardest listener
workloads re-mapped by Task 7, plus the AIR pairings: AIR with each of
the other six engines on the second deck, at FOCUS 1 with a four-tone
chord, the reverb and echo sends open.

- [ ] **Step 1: Run** every pairing with `tools/remote_run.py run --load N`
and record the worst block in cycles.

- [ ] **Step 2: The gate (spec §8):** no workload above 945 000 cycles
(the block is 960 000). The pre-AIR worst was 938 701, so the twenty old
workloads must not have moved by more than the run-to-run spread; if they
did, AIR's presence in the image cost something outside its own section
(placement, cache) — find it before deciding anything.

- [ ] **Step 3: If an AIR pairing is over the line**, the levers in
order: DTCM lines (Task 9 Step 4), K one step down, ITCM placement of
`_control_tick`. Not a lever: lowering the control rate, or putting the
sleep gate to work on a sounding deck.

- [ ] **Step 4: Confirm the persisted patch survived** (`SHELL_PERSIST
src=flash seq=`), leave the board on the play image, and commit the
results under `docs/bench/`.

---

### Task 11: Red-proof, document, close

**Files:**
- Modify: `docs/engine-map.md`, `docs/roadmap.md`,
  `docs/by-ear-decisions.md`, `docs/gotchas.md`, `THIRD_PARTY.md` (only if
  it lists engines), the spec's status line and open points

- [ ] **Step 1: One RED pass over the whole set.** For every `air A*` and
`air B*` gate, the report holds the mutation and the failing value. A gate
without one gets one now or gets deleted.

- [ ] **Step 2: `docs/engine-map.md`**: the AIR section is complete —
fan-in (which lane and which voice-row knob reaches which law), every
measured number from Tasks 2–10, the three measurement traps, and the
board results.

- [ ] **Step 3: `docs/gotchas.md`**: AIR's lines are host memory (a host
that forgets them gets a silent deck, not a crash); FOCUS is also a
sustain control and high notes ring shorter by structure (spec §3.2); a
deck at FOCUS 1 stays awake about ten seconds after its last note.

- [ ] **Step 4: `docs/by-ear-decisions.md`**: a section "AIR — first-try
values, NOT yet confirmed" listing spec §10 item by item with the
constant's name. Nothing there is a decision until Task 12.

- [ ] **Step 5: `docs/roadmap.md`** and the spec: status, the closed open
points, what Task 12 still owes.

- [ ] **Step 6: Full build, full `ctest`, `host/vcv/build-local.sh
install`.** Commit. **Do not merge**: Task 12 comes first.

---

### Task 12: The listening session

**NEEDS BASTIAN.** In VCV first, then on Rev A.

- [ ] Walk spec §10 in this order, changing one constant at a time and
rebuilding: the FOCUS ends (ring 15 ms / 7.5 s, cutoff 9 k / 3.15 k) →
FILT's reach on the loop (1.5 octaves), its two shelf corners (500 Hz,
1.5 kHz) and how far its left side fades → the FOCUS make-up → the vowel
order on the knob, Qs and amplitudes → VOCAL's top → GUST's corner, depth
and scale (the plateaus) → HISS → DTUN's ceiling → the glide → CHOKE's
150 ms → FLOW's minimum floor → unison cluster or octave spread on a
single note.
- [ ] On the board: how seven zones feel on the ENG pot, and the captions.
- [ ] Every confirmed value moves from "first try" to a dated entry in
`docs/by-ear-decisions.md` and loses its `BY EAR, first try` tag in
`air_config.h`. Every changed value re-runs the suite; a gate that
asserted the old literal was a defect in the gate.
- [ ] Merge on Bastian's go.

---

## Self-Review

**Spec coverage.**

| Spec | Where |
|---|---|
| §3.1 one comb, independent noise | Task 2 (`AirBankT`), B8 |
| §3.2 FOCUS laws, the ring-time table, the DC mode | Task 2 (B2, B3), Task 3 (A5, A21) |
| §3.3 tuning series, line length, slopes | Task 2 (B1, B6, B7), Task 3 (A4, A13) |
| §3.4 allocation, detune, pan, NEW | Task 3 (A9), Task 4 (A18) |
| §3.5 formants, tracking | Task 2 (B5, B9), Task 3 (A7, A8) |
| §3.6 make-up, ceiling, trim | Task 3 (A6, A10), Task 5 |
| §3.7 breath, gust | Task 4 (A17, A20) |
| §3.8 sleep | Task 4 (A11, A19) |
| §3.9 FILT is colour | Task 2 (B11), Task 3 (A7, A24, A25, A26) |
| §4 lanes and voice row | Task 4 Step 2, Task 7 Steps 1–3 |
| §5 STEP/FLOW/CHOKE/silence | Task 4 (A11, A12, A14, A15), Step 4 |
| §6 integration | Tasks 1, 7, 8 |
| §7 CPU strategy | Task 6 |
| §8 the board | Tasks 9, 10 |
| §9 gates 1–16 | A1/A3 (1), B1 (2), A5+B2 (3), A6 (4), A7+A8 (5), A17 (6, 7), A15 (8), A9 (9), A16 (10), A12+A14+A20 (11), A19 (12), A10 (13), A18 (14), A13+B7 (15), A21 (16), A24 (17), A25+B11 (18) |
| §10 by-ear | Task 11 Step 4, Task 12 |
| §13 open points | Task 0 Step 4, Task 4 Step 4, Task 5, Task 7 Step 5, Task 9 |

**What was compiled and probed before this plan was written.** The five
source blocks of Tasks 1–3 (`air_config.h`, `air_laws.h`, `air_bank.h`,
`air_engine.h`, `air_engine.cpp`) were extracted from this file and
compiled with clang against `1a6418c8`; every "measured" number in Tasks
2–5 is that probe's output on 2026-12-09, desktop, 48 kHz, K = 8. The
probe changed the design four times before the plan froze: the DC mode
and its high-pass, CHOKE's fall clamp, the gust counter's meaning, and
FILT's three jobs — where it also showed that the first idea (the loop
cutoff alone) left the knob dead at the wind end, which is why the tilt
exists.

**What was not.** The test code beyond Task 1's listing is specified, not
written. Nothing in Tasks 5–10 has run: VOCAL's law, the deck trim, the
libm listing, the host edits, the firmware build and both board
measurements. The `Part` and `Instrument` edits of Task 1 were not
compiled. The engine was never run inside a `Part`.

**Known weak gates, on purpose.** A23 cannot go red on the cost it is
named for and says so. A16 gates the glide's mechanics, not what a retune
sounds like. A2 is red until Task 9 by design.

**Execution record, 2026-12-09.** Tasks 0–8 and the desktop half of 11 ran
on branch `feat/air-engine`, one implementer per task, the controller
re-running build and `ctest` at each boundary. Tasks 9, 10 and 12 are open.
The text above is the plan as written; where the build went another way:

- *Task 2*: B11's reach clause was wrong as written (`air_cut_hz(0.5, −1)`
  is clamped); the gate checks the clamped expectation. "−1.35 ct" is
  −1.40 ct at 2^19 samples.
- *Task 3*: the hot set went into ITCM here, not in Task 8, because eight
  shell images no longer linked; `init` became cold, `_set_chord_tones` one
  copy, and `Part`'s constructor moved out of line (its own commit). A deck
  without lines never wakes (HISS made it audible). New gate A27 (silence()
  empties the lines); A5 got a margin so it can go red.
- *Task 4*: the FLOW swap-in is a resume plus the ordinary glide, no
  `silence()`. A11 asserts a ring, not a loud one.
- *Task 5*: the dry make-up is `kFocusMakeupDryDb * focus^2` (15.9 dB), not
  a second cube. A2's K half is its own ctest entry, `air_k_decided_guard`,
  so the suite shows one red entry instead of a red `spky_tests`.
- *After Task 6*: HISS rode the make-up (up to 15.7 dB); fixed, gate A28.
- *Task 7*: the plan's Python `round()` in the re-map formula rounds 100,
  500 and 900 one slot low; the tool uses the firmware's own rounding. The
  ENG zones are not seven equal ones. Stored gestures became staircases over
  slot positions, so none visits AIR. The parameter layout hash changed.
- *Task 8*: Steps 1–4 done on the desktop (memory links, play image built,
  placement, two builds equal but for the link stamp). The "before" map of
  `1a6418c8` was not built; the pre-AIR free bytes quoted in the spec are
  derived from the overflow, not read from a map.

The spec's §14 carries the measured results.

*2026-12-10, after Bastian's first listening (not a plan task):* FILT became
a DJ filter and left the loop; FOCUS carries the vowel; FLOOR is FLOW's alone
so a STEP note ends. Gates A7, A24, A25, A26 and B11 were rewritten for it,
A29 is new, A5 moved to the plain comb sum. Everything this plan says about
FILT's three jobs (Task 3's code, gates A24–A26 and B11 as listed, the VOWL
caption in Task 7) is history; spec §15 has what replaced it.

**Type and name consistency.** `AirEngine::kCombs`, `air_cfg::kCombs` and
`AirBank = AirBankT<air_cfg::kCombs>` are one number. `init_buffers(mem,
cells)` takes cells **per comb**; `FxMem::air_cells` is the same quantity.
`set_detune` receives the squared knob (the control law squares it for
every engine but FEED) and maps 0..1 to 0..`kDetuneMaxCt`.
