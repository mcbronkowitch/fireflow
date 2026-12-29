#pragma once
#include <cmath>

namespace spky {

// Master transport: a running beat counter advanced at the Center's control
// rate. The host reports external clock edges (one pulse per REAL beat, which
// is `pace` paced beats -- see clock_pulse()) through clock_pulse(); RST
// zeroes the downbeat. The accumulator is double — float loses beat-phase
// precision within minutes at 500 ticks/s.
class Transport {
public:
    void init(float ctrl_rate) { _cr = ctrl_rate; _beats = 0.0; _anchor = 0.0; _fresh = false; }
    // Guarded at the source, not at each reader: bpm() feeds a divide in
    // every consumer (nearest_division()/division_hz() for COUPLE's grid
    // gravity, and the transport's own beat_phase()/beats() readers), so a
    // single non-positive value stored here would otherwise reach all of
    // them as a non-finite result. A non-positive or non-finite
    // request is dropped and the last good tempo (default 120) is kept,
    // rather than clamped to some arbitrary floor BPM: scenario files forward
    // their `bpm` field unvalidated (host/render/scenario.cpp), and a
    // zero/negative value there is bad input, not a real slow tempo to honor.
    void set_bpm(float bpm) { if (bpm > 0.f && std::isfinite(bpm)) _bpm = bpm; }
    float bpm() const          { return _bpm; }

    void tick()        { _beats += static_cast<double>(_bpm) / (60.0 * static_cast<double>(_cr)); }
    // One external pulse is one REAL beat, which is `pace` paced-beats. The
    // snap grid is therefore a multiple of pace -- but anchored at the PREVIOUS
    // PULSE, not at absolute zero. _beats is the integral of bpm*pace, so after
    // a pace change _beats/pace is no longer the real beat count, and a
    // zero-anchored grid jumps: 100 beats at x1, then pace 1.32, and the next
    // pulse computes round(100/1.32)*1.32 = 100.28. Under a swept PACE macro
    // that fires on EVERY pulse, up to half a real beat, into the hard grid
    // servo (kLockCap 0.35). At pace == 1 the whole expression is bit-identical
    // to the round(_beats) it replaced.
    // `ago`: the edge came that many control ticks before now. The snap happens
    // there, and the beat stands where it has run to since; without it the
    // beat sat late by the time from the edge to the block that saw it.
    void clock_pulse(float pace, double ago = 0.0) {
        if (!(pace > 0.f) || !std::isfinite(pace)) return;
        const double run = _beats_in(ago);
        _anchor = _anchor + double(pace)
                          * std::round((_beats - run - _anchor) / double(pace));
        _beats  = _anchor + run;
        _fresh  = false;
    }
    // The pulse that starts a clock whose first edge came with a restart
    // (control::ClockOut::counted, spec 2026-10-19-clock-and-reset-jacks §10):
    // exactly one pace step after the anchor the reset set, not rounded. The
    // beat up to it ran at a stale tempo, and rounding snapped one under ~0.5x
    // or from ~1.5x of the source a whole beat off. Counted only if a reset
    // came since the last pulse -- with no STEP deck the restart leaves the
    // transport alone, and a stale anchor is no 1 -- otherwise rounded.
    void clock_pulse_counted(float pace, double ago = 0.0) {
        if (!_fresh) { clock_pulse(pace, ago); return; }
        if (!(pace > 0.f) || !std::isfinite(pace)) return;
        _anchor = _anchor + double(pace);
        _beats  = _anchor + _beats_in(ago);
        _fresh  = false;
    }
    // PACE moved: re-anchor so the grid follows the knob instead of lagging it.
    void set_pace_anchor() { _anchor = _beats; }
    void reset()       { _beats = 0.0; _anchor = 0.0; _fresh = true; }
    // A fractional number of control ticks at the current tempo: a back-dated
    // restart puts the bar where it would stand that long after its 1.
    void advance(double ticks) { _beats += _beats_in(ticks); }

    double beats() const     { return _beats; }
    float beat_phase() const { return static_cast<float>(_beats - std::floor(_beats)); }

private:
    double _beats_in(double ticks) const {
        return ticks * static_cast<double>(_bpm) / (60.0 * static_cast<double>(_cr));
    }
    double _beats = 0.0;
    double _anchor = 0.0;
    bool   _fresh = false;   // reset() since the last pulse
    float  _bpm = 120.f;
    float  _cr  = 500.f;
};

} // namespace spky
