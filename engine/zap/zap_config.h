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
constexpr float kSilence    = 1e-5f;        // the hit ends here. SQSH lifts what is left
                                             // by up to 48 dB; at 1e-4 the end clicked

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
constexpr float kGlitchFresh  = 0.3f;        // chance per pass that the figures are redrawn
constexpr float kGlitchUnit   = 8192.f;      // samples, longest unit a figure is cut from
// Knob position from which each kind joins, indexed by ZapGlitch::Kind:
// Off, Stutter, Cross, Ghost, Bounce, Seq, Rise, Arp, Reverse, Strum, Stop, Gate, Buzz.
constexpr float kGlitchAt[13] = { 0.f, 0.f, 0.08f, 0.12f, 0.18f, 0.28f, 0.35f, 0.40f, 0.50f, 0.60f, 0.70f, 0.80f, 0.90f };
constexpr float kGhostGain = 0.4f;           // Ghost's hits beside the deck's own
constexpr float kPingAt     = 0.25f;         // knob position from which a figure may jump
constexpr float kPingChance = 0.4f;          // and how often it does
constexpr float kPingDepth  = 0.7f;          // 0 = middle, 1 = hard left and right
constexpr float kPingSlew   = 0.01f;         // per sample: about 2 ms from side to side
constexpr size_t kGlitchCells = 262144;      // per deck, floats, power of two (5.46 s):
                                             // the last hits of a slow RATE are still in it
// Made stronger 2026-12-22 at Bastian's request (24 dB, drive 1.5, release
// 50 ms, gain 1.6 before). The drive does most of it; the lower gain hands back
// most of the loudness it adds.
constexpr float kSquashDb     = 36.f;        // threshold at full knob, dB below 1.0
constexpr float kSquashGain   = 1.3f;        // out of the clip at full knob: about
                                             // as loud as SYNTH at the top of LVL
constexpr float kSquashDrive  = 3.f;         // how far the levelled body sits into the clip
constexpr float kSquashAttS   = 0.0004f;
constexpr float kSquashRelS0  = 0.15f;
constexpr float kSquashRelS1  = 0.03f;

// --- the developing rhythm (zap_evolve.h). BY EAR, first try. ---
constexpr float kEvoDead   = 0.03f;          // VARY around noon: nothing changes
constexpr float kEvoLin    = 0.25f;          // changes per pass = kEvoLin a + kEvoSquare a^2,
constexpr float kEvoSquare = 3.f;            // a = |VARY|
constexpr int   kEvoCycle  = 4;              // VARY left: home after every 4th pass
constexpr float kEvoMove   = 0.45f;          // share of the changes that move a hit ...
constexpr float kEvoSound  = 0.30f;          // ... or change a sound; the rest are rolls
constexpr int   kEvoSticky = 3;              // hits on 4, 8, 12 move a third as often
constexpr int   kEvoRolls  = 3;              // rolling steps at a time, at most
constexpr float kRollMinS  = 0.020f;         // closest two strikes of a roll
constexpr float kRollSoft  = 0.3f;           // accent of a roll's second strike (1 = weakest) ...
constexpr float kRollFade  = 0.1f;           // ... and what each further one adds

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
