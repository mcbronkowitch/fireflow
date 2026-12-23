#pragma once
#include <cstddef>
#include <cstdint>
#include <cmath>
#include "mod/rng.h"
#include "util/math.h"
#include "zap/zap_config.h"

namespace spky {

// GLTCH: ZAP's own circuit-bent buffer, one knob (spec 2026-12-22 section 7,
// rhythm rework 2026-12-23). The deck's hits run into a ring, and the stage
// remembers where each one began. On a hit it may take over with a FIGURE: up
// to kCells cells in a row, each either an earlier hit played back (pitched,
// reversed, gated, looped) or the live deck let through. Going up the knob,
// each kind of figure is ADDED to the ones below it.
//
// A figure belongs to its place in the pattern: the same step draws the same
// figure on every pass until the dice for the whole pattern are thrown again
// (kGlitchFresh per pass). What it plays back is always the hits of now.
//
// Any figure made of repeats may PING: its cells jump left and right, the deck
// itself stays in the middle.
//
// Step 0 always hands back the dry signal: the one stays the one.
class ZapGlitch {
public:
    // Stutter: rolls. Cross: the hit answers itself in a cross-rhythm, the deck
    // plays on in between. Ghost: the deck plays on, quiet earlier hits in its
    // gaps. Bounce: repeats that close up or open out. Seq: the
    // last hits in a new order. Rise: repeats that climb or fall by an octave. Arp: the hit as a run of fifths and octaves.
    // Strum: the last hits as one quick cascade. Stop: a tape stop. Gate: a roll
    // with holes. Buzz: a roll at audio rate.
    enum Kind { Off, Stutter, Cross, Ghost, Bounce, Seq, Rise, Arp, Reverse, Strum, Stop, Gate, Buzz };
    static constexpr int kKinds = 13;
    static constexpr int kCells = 16;

    struct Cell {
        uint32_t from;          // ring position of the first sample
        int   dur;              // samples
        float len;              // loop length, samples of the ring
        float speed, slew;      // speed < 0: from the end backwards
        float open;             // share of the loop that sounds
        float gain;
        bool  live;             // the deck itself, the ring is not read
        bool  mix;              // the deck plays on under the cell
    };

    // Host memory, a power of two of floats. nullptr -> the stage is a wire.
    void init_buffer(float* mem, size_t cells) {
        _mem = mem; _cells = mem ? static_cast<uint32_t>(cells) : 0u; _mask = _cells ? _cells - 1u : 0u;
    }
    // Runs on every engine switch, inside the audio callback: the ring is NOT
    // cleared (1 MB of SDRAM); only hits remembered since here are read.
    void init(float sr, uint32_t seed) {
        _sr = sr; _dice.seed(seed); _w = _hits = 0; _last_step = 0;
        _pattern = _dice.next_u32();
        _res_c = std::exp(-1.f / (zap_cfg::kDeclickS * sr));
        kill();
    }
    void kill() { _left = _dur = 0; _res = _y = _pan = _pan_s = 0.f; _seam = _seam_next = false; }
    void set_amount(float a) { _a = clampf(a, 0.f, 1.f); }
    void set_step_samples(float n) { _step = n; }
    // HOLD: every pass draws the same figures.
    void set_frozen(bool on) { _frozen = on; }
    Kind kind() const { return _left > 0 ? _kind : Off; }
    // Where Ping holds the sound right now, -kPingDepth .. kPingDepth.
    float pan() const { return _pan_s; }

    // Called for every hit, before the voice is struck.
    __attribute__((noinline, cold)) void hit(int step) {
        _on[_hits++ & 7u] = _w;                      // the hit about to be written
        if (step <= _last_step && !_frozen && _dice.next_unipolar() < zap_cfg::kGlitchFresh)
            _pattern = _dice.next_u32();
        _last_step = step;
        if (step == 0) { _end(); return; }
        if (_left > 0) return;                       // a figure runs its course
        if (_a <= 0.f || !_mem || _step < 64.f) return;
        _rng.seed(_mix(_pattern ^ static_cast<uint32_t>(step)));
        if (_rng.next_unipolar() >= _a * zap_cfg::kGlitchChance) return;

        // A slow RATE halves the unit until it is a roll again, so every cut
        // stays on the grid. Eight units always fit the ring.
        float unit = _step;
        while (unit > zap_cfg::kGlitchUnit || unit * 8.f > static_cast<float>(_cells) - 64.f) unit *= 0.5f;

        int top = 1;
        while (top < Buzz && _a > zap_cfg::kGlitchAt[top + 1]) ++top;
        _kind = static_cast<Kind>(1 + _pick(top));
        _n = 0; _t = 0.f;
        const uint32_t now = _on[(_hits - 1u) & 7u];
        const float hold = unit * static_cast<float>(1 + _pick(1 + static_cast<int>(_a * 3.f)));
        const float beat = _a > 0.35f && _pick(2) ? unit : 0.5f * unit;    // eight make a figure
        const float roll = unit / static_cast<float>(_div(_pick(_a > 0.5f ? 5 : 3)));
        switch (_kind) {
        case Cross: {
            // Three over four, five over eight, or an uneven grouping of eight.
            const int even = _pick(2) ? 3 + 2 * _pick(2) : 0;
            uint32_t groups = _groups(_pick(6));
            float at = 0.f;
            for (int i = 0; at < 7.9f && _n < kCells - 1; ++i) {
                const float w = even ? 8.f / static_cast<float>(even) : static_cast<float>(groups & 15u);
                groups >>= 4;
                const float on = i == 0 ? 0.f : (w < 1.f ? w : 1.f);
                if (i) _play(now, on * beat, 1.f, 1.f, 1.f - 0.12f * static_cast<float>(i));
                _live((w - on) * beat);
                at += w;
            }
            break;
        }
        case Ghost:
            _live(0.5f * unit);
            for (int i = 0; i < 7; ++i) {
                if (!_pick(3)) { _live(unit); continue; }
                _play(_hit_back(static_cast<uint32_t>(_pick(4)), 8.f * unit), unit, 1.f, 1.f, zap_cfg::kGhostGain);
                _cell[_n - 1].mix = true;
            }
            _live(0.5f * unit);
            break;
        case Bounce: {
            const int   n = 5 + _pick(4);
            const float r = _pick(3) ? 0.74f : 1.f / 0.74f;    // closing up, or opening out
            float sum = 0.f, l = 1.f;
            for (int i = 0; i < n; ++i) { sum += l; l *= r; }
            l = 4.f * beat / sum;
            _live(l);
            for (int i = 1; i < n; ++i) { l *= r; _play(now, l, 1.f, 1.f, 1.f - 0.07f * static_cast<float>(i)); }
            break;
        }
        case Seq: {
            // Four picks, said twice, the last one changed: A B C D A B C E.
            uint32_t m = _rng.next_u32();
            for (int i = 0; i < 8; ++i) {
                if (i == 7) m = _rng.next_u32();
                const uint32_t p = m >> (4 * (i & 3));
                if (i == 0 || (p & 7u) == 7u) _live(beat);
                else _play(_hit_back(p & 3u, 8.f * beat), beat, (p & 12u) == 12u ? -1.f : 1.f, 0.9f, 1.f);
            }
            break;
        }
        case Rise: {
            const float by = _pick(3) ? 1.f / 7.f : -1.f / 7.f;    // octaves per cell
            _live(beat);
            for (int i = 1; i < 8; ++i)
                _play(now, beat, std::pow(2.f, by * static_cast<float>(i)), 1.f, 1.f - 0.05f * static_cast<float>(i));
            break;
        }
        case Arp: {
            const int lo = _pick(2), dir = _pick(3);           // up, down, up and down
            _live(beat);
            for (int i = 1; i < 8; ++i) {
                const int turn = i % 6 < 4 ? i % 6 : 6 - i % 6;
                _play(now, beat, _rung(lo + (dir == 0 ? i & 3 : dir == 1 ? 3 - (i & 3) : turn)), 0.7f, 0.9f);
            }
            break;
        }
        case Strum: {
            const int   n = 3 + _pick(4);
            const float gap = unit / (_pick(2) ? 4.f : 3.f);
            for (int rep = 0; rep < 2; ++rep) {
                const float t0 = _t;
                for (int i = 0; i < n; ++i)
                    _play(_hit_back(static_cast<uint32_t>(n - 1 - i), 4.f * unit), gap, 1.f, 1.f,
                          0.5f + 0.5f * static_cast<float>(i + 1) / static_cast<float>(n));
                if (rep == 0) {                               // back on the grid
                    const float rest = unit * std::ceil((_t - t0) / unit - 0.01f) - (_t - t0);
                    if (rest > 1.f) _live(rest);
                    if (!_pick(2)) break;
                }
            }
            break;
        }
        case Reverse: _live(roll); _loop(now, hold - roll, roll, -1.f, 1.f); break;
        case Stop:
            if (_w == 0u) return;
            _loop(_w - 1u, hold, hold, 1.f, 1.f);
            _cell[0].slew = 1.f - 3.f / hold;
            break;
        case Gate: {
            const float open = 0.25f + 0.5f * _rng.next_unipolar();
            _live(roll); _loop(now, hold - roll, roll, 1.f, open);
            break;
        }
        case Buzz: {
            const float l = _sr * (0.002f + 0.006f * _rng.next_unipolar());
            _live(l); _loop(now, hold - l, l, 1.f, 1.f);
            break;
        }
        default: _live(roll); _loop(now, hold - roll, roll, 1.f, 1.f); break;   // Stutter
        }
        // Drawn last, so a figure's cells do not depend on it. Ghost sounds over
        // the deck, and Stop and Buzz have nothing to jump between.
        _ping = 0.f;
        if (_a > zap_cfg::kPingAt && _kind != Ghost && _kind != Stop && _kind != Buzz
            && _rng.next_unipolar() < zap_cfg::kPingChance)
            _ping = _pick(2) ? zap_cfg::kPingDepth : -zap_cfg::kPingDepth;
        _left = static_cast<int>(_t);
        _next = 0; _dur = 0;
    }

    float process(float x) {
        if (!_mem) return x;
        _mem[_w & _mask] = x;
        ++_w;
        float y = x;
        if (_left > 0) {
            if (_dur == 0) {                                  // the next cell
                _c = _cell[_next++];
                _dur = _c.dur;
                _pos = _c.speed < 0.f ? _c.len - 1.f : 0.f;
                _was_open = true;
                _seam = true;
                _pan = 0.f;
                if (!_c.live) _jump();
            }
            if (!_c.live) {
                const float f = _pos < 0.f ? 0.f : _pos;
                const uint32_t i = static_cast<uint32_t>(f);
                const float a = _mem[(_c.from + i) & _mask], b = _mem[(_c.from + i + 1u) & _mask];
                y = (a + (f - static_cast<float>(i)) * (b - a)) * _c.gain;
                const float at = _c.speed < 0.f ? _c.len - f : f;
                const bool open = at < _c.open * _c.len;
                if (!open) y = 0.f;
                if (_c.mix) y += x;
                if (open != _was_open) { _was_open = open; _seam = true; }
                _pos += _c.speed;
                _c.speed *= _c.slew;
                if (_pos >= _c.len || _pos < 0.f) {           // the next repeat
                    _pos = _c.speed < 0.f ? _c.len - 1.f : 0.f;
                    _seam_next = true;
                    _jump();
                }
            }
            --_dur;
            if (--_left == 0) { _seam_next = true; _pan = 0.f; }
        }
        if (_seam) { _res = _y - y; _seam = false; }
        if (_seam_next) { _seam = true; _seam_next = false; }
        y += _res; _res *= _res_c;
        _pan_s += zap_cfg::kPingSlew * (_pan - _pan_s);
        _y = y;
        return y;
    }

    // The hits remembered and the figure drawn last, for the tests.
    uint32_t hits_for_test() const { return _hits; }
    int cells_for_test() const { return _n; }
    const Cell& cell_for_test(int i) const { return _cell[i]; }

private:
    // Out of line: drawn from in many places, and only when something is drawn.
    __attribute__((noinline, cold)) int _pick(int n) { const int i = static_cast<int>(_rng.next_unipolar() * static_cast<float>(n)); return i >= n ? n - 1 : i; }
    // xorshift is linear: seeds that differ by a step number draw related
    // numbers, and then the same steps always fire together. This is not.
    static uint32_t _mix(uint32_t h) {
        h ^= h >> 16; h *= 0x85EBCA6Bu; h ^= h >> 13; h *= 0xC2B2AE35u; h ^= h >> 16;
        return h;
    }
    // Small tables as code: a constant table would land in SRAM_EXEC, which has
    // 32 bytes left in the firmware's tightest image.
    static int _div(int i) { return static_cast<int>((0x86432u >> (4 * i)) & 15u); }      // 2 3 4 6 8
    static uint32_t _groups(int i) {                          // first group in the low digit
        switch (i) {
        case 0: return 0x233u;  case 1: return 0x323u;  case 2: return 0x332u;
        case 3: return 0x35u;   case 4: return 0x1313u; default: return 0x2123u;
        }
    }
    static float _rung(int i) {                               // fifths and octaves
        return i <= 0 ? 0.5f : i == 1 ? 0.75f : i == 2 ? 1.f : i == 3 ? 1.5f : 2.f;
    }
    // The k-th hit back, or the oldest one the ring still holds at the end of a
    // figure of `span` samples.
    __attribute__((noinline, cold)) uint32_t _hit_back(uint32_t k, float span) const {
        const uint32_t have = _hits < 8u ? _hits : 8u;
        while (k > 0u) {
            if (k < have && static_cast<float>(_w - _on[(_hits - 1u - k) & 7u]) + span + 64.f
                                < static_cast<float>(_cells)) break;
            --k;
        }
        return _on[(_hits - 1u - k) & 7u];
    }
    // Every length comes from the running sum, so rounding never drifts.
    __attribute__((noinline, cold)) Cell* _add(float dur) {
        if (_n >= kCells) return nullptr;
        const int t0 = static_cast<int>(_t);
        const int d = static_cast<int>(_t + dur) - t0;
        if (d < 1) return nullptr;
        _t += dur;
        Cell& c = _cell[_n++];
        c.dur = d; c.len = static_cast<float>(d); c.speed = c.slew = c.open = c.gain = 1.f; c.live = true; c.mix = false; c.from = 0u;
        return &c;
    }
    void _live(float dur) { _add(dur); }
    __attribute__((noinline, cold)) void _loop(uint32_t from, float dur, float len, float speed, float open) {
        if (Cell* c = _add(dur)) { c->from = from; c->len = len; c->speed = speed; c->open = open; c->live = false; }
    }
    // One pass over a hit. It may only sound what is written by then: at double
    // speed (Arp) or backwards (Seq) a hit one cell old is just safe.
    __attribute__((noinline, cold)) void _play(uint32_t from, float dur, float speed, float open, float gain) {
        const float behind = static_cast<float>(_w - from) + _t;
        if (behind < 4.f) { _live(dur); return; }
        if (Cell* c = _add(dur)) {
            c->from = from; c->speed = speed; c->open = open; c->gain = gain; c->live = false;
            if (speed > 0.f) c->len = static_cast<float>(c->dur) * speed + 1.f;
        }
    }
    void _end() { if (_left > 0) { _left = 0; _dur = 0; _pan = 0.f; _seam = true; } }
    void _jump() { _pan = _ping; _ping = -_ping; }

    Rng _rng, _dice;
    float* _mem = nullptr;
    uint32_t _cells = 0, _mask = 0, _w = 0;
    uint32_t _on[8] = {}, _hits = 0, _pattern = 0;
    Cell  _cell[kCells], _c;    // written before they are read; clearing them costs 236 B of SRAM_EXEC
    Kind  _kind = Off;
    int   _last_step = 0, _n = 0, _next = 0, _dur = 0, _left = 0;
    float _sr = 48000.f, _step = 0.f, _a = 0.f, _t = 0.f, _pos = 0.f;
    float _res = 0.f, _res_c = 0.f, _y = 0.f;
    float _ping = 0.f, _pan = 0.f, _pan_s = 0.f;    // the next side, where to, where now
    bool  _seam = false, _seam_next = false, _was_open = true, _frozen = false;
};

}  // namespace spky
