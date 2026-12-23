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
    void silence() override { _voice.kill(); _glitch.kill(); _dj1 = _dj2 = 0.f; _auto_pending = false; _roll_ctr = 0; }

    // Part pushes this in front of every fire: the running step and the phrase
    // value it holds (times RANGE, before SMOOTH), and how many strikes it gets.
    void set_step(int step, float v, int roll = 1) { _step = step; _slot = zap_slot(step, v); _roll = roll; }
    void set_step_clock(float samples) { _step_len = samples; _glitch.set_step_samples(samples); }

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
    void set_figures_frozen(bool on) { _glitch.set_frozen(on); }       // HOLD

    int   active_voices() const { return _voice.active() || _glitch.kind() != ZapGlitch::Off ? 1 : 0; }
    float voice_env(int v) const { return v == 0 ? _voice.env() : 0.f; }

    // --- observation (tests). Not used on the audio path. ---
    int  slot_for_test() const { return _slot; }
    int  bank_for_test() const { return _bank; }
    ZapGlitch::Kind glitch_for_test() const { return _glitch.kind(); }
    float glitch_pan_for_test() const { return _glitch.pan(); }
    uint32_t glitch_hits_for_test() const { return _glitch.hits_for_test(); }
    const ZapSound& sound_for_test() const { return _last; }   // as struck

private:
    void _strike(float pitch_norm);
    void _start_roll(float pitch_norm);
    void _roll_strike();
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
    // The running roll: strikes left, samples between them and to the next one
    // (0 = no roll).
    int   _roll = 1, _roll_left = 0, _roll_gap = 0, _roll_ctr = 0;
    float _roll_pitch = 0.f, _roll_accent = 0.f, _step_len = 0.f;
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
