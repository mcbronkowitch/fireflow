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
