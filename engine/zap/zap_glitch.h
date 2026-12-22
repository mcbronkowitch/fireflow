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
