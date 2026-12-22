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
