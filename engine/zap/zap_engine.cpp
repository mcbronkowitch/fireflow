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

__attribute__((cold))   // once per deck at boot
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
    _roll_ctr = 0;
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
    _start_roll(pitch_norm);
}

// A roll strikes the voice again, so RAND makes every strike a little different.
// GLTCH does not take the further strikes for hits.
__attribute__((noinline, cold))
void ZapEngine::_start_roll(float pitch_norm) {
    _roll_ctr = 0;
    int n = _roll;
    while (n > 1 && _step_len < static_cast<float>(n) * zap_cfg::kRollMinS * _sr) --n;
    if (n < 2) return;
    _roll_left = n - 1;
    _roll_gap = _roll_ctr = static_cast<int>(_step_len / static_cast<float>(n));
    _roll_pitch = pitch_norm;
    _roll_accent = zap_cfg::kRollSoft;
}

__attribute__((noinline, cold))
void ZapEngine::_roll_strike() {
    if (--_roll_left > 0) _roll_ctr = _roll_gap;
    const float own = _accent;
    if (_accent < _roll_accent) _accent = _roll_accent;
    _strike(_roll_pitch);
    _accent = own;
    _roll_accent += zap_cfg::kRollFade;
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
    ZapSound s = zap_sound(_bank, _slot);
    if (_color > 0.f) {
        zap_morph(s, zap_sound(_bank, kZapPartner[_slot]), _color * zap_cfg::kMorphMax);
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
    if (_hold)      { _voice.release(); _auto_pending = false; _roll_ctr = 0; }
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
    if (_roll_ctr > 0 && --_roll_ctr == 0) _roll_strike();
    if (--_ctrl_ctr <= 0) { _ctrl_ctr = kCtrlInterval; _control_tick(); }
    const float x = _squash.process(_glitch.process(_voice.process()));
    const float v3 = x - _dj2;
    const float v1 = _dj_a1 * _dj1 + _dj_a2 * v3;
    const float v2 = _dj2 + _dj_a2 * _dj1 + _dj_a3 * v3;
    _dj1 = 2.f * v1 - _dj1;
    _dj2 = 2.f * v2 - _dj2;
    _gain += _gain_k * (_level * zap_cfg::kDeckGain - _gain);
    const float y = (_cx * x + _c1 * v1 + _c2 * v2) * _gain;
    const float w = _glitch.pan();
    outL = y * _gl * (1.f - w);
    outR = y * _gr * (1.f + w);
}

}  // namespace spky
