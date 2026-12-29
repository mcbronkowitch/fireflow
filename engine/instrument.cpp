#include "instrument.h"
#include "mod/divisions.h"   // pace_mult(), used below -- arrives transitively
                              // through instrument.h -> parts/part.h ->
                              // mod/super_modulator.h too, but this file reads
                              // it directly, so it names its own dependency
                              // instead of leaning on that chain (see the
                              // SPKY_DECK_BUS #error just below for what an
                              // unnamed transitive dependency costs when the
                              // chain ever changes).
#include "util/math.h"
#include "sampler/rec_snap.h"
#include "util/probe_mark.h"
#include "util/probe_toggles.h"
#include <algorithm>
#include <cmath>
#include <cstring>

// SPKY_DECK_BUS is defined by parts/part.h (`#ifndef`/`#define`, default 1),
// reached transitively through instrument.h's `#include "parts/part.h"`.
// The `#if SPKY_DECK_BUS` guards below rely on that chain having already run
// by the time they're reached. If the include order above ever changes so
// that guard is no longer defined when the preprocessor gets here, `#if` on
// an undefined identifier evaluates to 0 silently -- the cross-deck bus
// would vanish from this translation unit with no diagnostic, and the
// desktop build never separately exercises SPKY_DECK_BUS=0 to catch it (only
// the bench build does, deliberately, via BENCH_DECK_BUS). This #error turns
// that silent failure into a build failure instead.
#if !defined(SPKY_DECK_BUS)
#error "SPKY_DECK_BUS is undefined here -- instrument.h must include " \
       "parts/part.h (which defines it) before this point; check the " \
       "include order at the top of this file and of instrument.h."
#endif

using namespace spky;

#if defined(SPKY_PROBE_MARKS)
ProbeRevClear spky::probe_rev_clear = {0, 0, 0};
#endif

namespace {
inline uint32_t float_bits(float f) { uint32_t u; std::memcpy(&u, &f, sizeof u); return u; }
constexpr float kHalfPi = 1.57079632679489661923f;
// Keeps the dry level (cos = 0.92, -0.7 dB) with a leaner room than the
// pre-M4.8 fixed mix (wet rides ON TOP of the reverb's internal trim, so
// 0.25 puts it -8.3 dB against the old join; the old balance sits at 0.5,
// -3 dB overall). Chosen by ear, 2026-07-14.
constexpr float kDefaultReverbMix = 0.25f;
constexpr float kMixSmoothS = 0.010f;    // dry/wet gain glide; ear-tunable

// Bloom duck (spec 2026-08-03-reverb-bloom-duck-design.md). While the room
// self-drives, its return envelope pulls the dry bus back so the sum the
// master sees stays at the level the player set. All ear-tunable.
constexpr float kDuckThresh = 0.30f;  // below: exactly 1.0 even when armed
constexpr float kDuckFull   = 0.60f;  // env at which the floor is reached
constexpr float kDuckFloor  = 0.316f; // -10 dB: makes room, does not mute

// SLOW, seconds not milliseconds, both directions: the reverb work measured
// (twice) that fast gain rides on a wash read as dirt, not level. Down a
// little faster than the 2-3 s swell it answers; up slower still.
constexpr float kDuckDownS = 1.5f;
constexpr float kDuckUpS   = 4.0f;

constexpr float kRevReturnFadeS = 0.15f;  // ear-tunable: tail fade-out before the room sleeps

// CHOKE sidechain duck (plan 2026-08-22-choke-sidechain-duck, task 1). Same
// shape as the Bloom duck above -- an envelope picks a floor-style gain -- but
// fed from the PRIORITY deck's own output instead of the room's return, and
// applied to the YIELDING deck's contribution to the mix instead of the whole
// dry bus. Audio-rate, not control-rate: this one answers a note, not a swell.
//
// All three are BY-EAR STARTING POINTS, chosen blind and not yet heard. They
// are the classic sidechain shape (fast in, slow out, a floor rather than a
// mute) at plausible values -- nothing here has been tuned against the
// instrument, and none of it is a measurement.
constexpr float kChokeDuckFloor = 0.15f;   // gain at full depth, top of the
                                           // window: -16.5 dB, ducked not muted
constexpr float kChokeDuckAtkS  = 0.005f;  // envelope attack -- catches a note's edge
constexpr float kChokeDuckRelS  = 0.150f;  // envelope release -- rides back between notes

// The window the envelope is normalised against, and it is NOT 0..1 -- that is
// the whole point. A deck's part output never approaches full scale, so
// normalising against it made kChokeDuckFloor unreachable: measured before this
// window existed, the duck bottomed out at 0.8315 (-1.60 dB) on FLOW drones and
// 0.8489 (-1.42 dB) on STEP plucks, against the -16.5 dB the floor names. Same
// shape and same reason as the Bloom duck's kDuckThresh/kDuckFull above.
//
// Sized from the envelope's measured distribution rather than from its peak
// (re-measured 2026-08-22 after the detector moved behind the MORPH/LEVEL gain,
// which rescaled every figure by the boot morph's 0.7071; three rigs, 10 s each
// after a 1 s settle, at the boot MORPH and LVL, identity window):
//
//   FLOW drones  min 0.0296  p10 0.0495  p50 0.0790  p90 0.1099  max 0.1402  <0.02:  0.0%
//   STEP plucks  min 0.0021  p10 0.0122  p50 0.0324  p90 0.0940  max 0.1257  <0.02: 25.5%
//   STEP sparse  min 0.0000  p10 0.0000  p50 0.0000  p90 0.0213  max 0.1132  <0.02: 89.6%
//
// THRESH 0.015 is the silence gate, set at about half the quietest SUSTAINED
// deck's floor: the sparse rig sits at exactly 0 for 89.6 % of its run while the
// drone rig never drops below 0.0296, so this lets a silent priority deck stop
// ducking without ever gating a sounding one.
// FULL 0.11 is the drone rig's p90 -- the level a deck reaches when it is
// properly sounding, not a peak it touches once. Choosing the p90 rather than
// the max is what makes the floor genuinely reachable instead of a corner case.
// Both are by-ear STARTING POINTS like the three above; what is measured is the
// distribution they are sized against, not that they sound right.
//
// These are in POST-GAIN units, so they are not comparable to a raw part
// output, and a deck played quiet ducks less by design -- that is the point of
// the detector's placement, not a defect to tune out.
constexpr float kChokeDuckThresh = 0.015f;  // below: no duck, whatever the knob
constexpr float kChokeDuckFull   = 0.11f;   // at and above: the floor is reached

// The overdrive region: the duck zone's top sixth pumps instead of merely
// ducking. |c| 0..0.5 maps to depth 0..kChokeDepthTop, so 100 % lands at
// |c| = 0.4167 and the knob keeps going for another fifth. The zone boundaries
// at 0.5 / 0.75 are untouched -- this rescales what happens INSIDE the duck
// zone, it does not move where the choke zones start.
//
// Past 100 % the depth stops deepening the multiply (which would run the gain
// formula through zero into a phase flip) and instead drives three things at
// once: the floor keeps falling, and BOTH follower times shorten. The times are
// what makes it read as a pump rather than as a deeper duck -- a hole that
// opens and closes around the transient instead of sagging around it.
//
// Like the four constants above these are by-ear STARTING POINTS. What is
// measured is only their effect (probe 2026-08-22, 48 kHz, |c| 0.4167 vs 0.5):
// on the FLOW-drone rig the floor goes 0.15 -> 0.02 (-16.5 -> -34 dB), and on a
// single plucked note with voice_decay 0 the 90 % recovery goes 7621 -> 2771
// samples (158.8 -> 57.7 ms) with the trough arriving 30 samples sooner. The
// recovery does not shorten by the full 150/40 because the source's own decay
// is part of it; at voice_decay 0.7 the same pair reads 472.2 -> 279.2 ms.
//
// KNOWN, MEASURED, AND NOT TUNED OUT: at kChokeDuckAtkHotS the follower tracks a
// sustained source's individual wave cycles instead of its level. On the drone
// rig the gain then swings 0.02..1.00 at roughly the priority deck's own pitch
// (~107 Hz), so the MEAN duck lightens (0.42839 -> 0.50611) while its peak
// deepens, and direction reversals go 214/s -> 265/s. That is amplitude
// modulation, not ducking. It is a difference of degree rather than of kind --
// the 5 ms attack already ripples at 214/s -- and it does not appear on plucks,
// which is the material the region was shaped for. Shortening the attack
// further makes it worse; the fix, if it is ever wanted, is a detector that
// holds its peak rather than a slower attack.
constexpr float kChokeDepthTop     = 1.2f;    // depth at the top of the duck zone
constexpr float kChokeDuckFloorHot = 0.02f;   // floor at 120 %: -34 dB, still not a mute
constexpr float kChokeDuckAtkHotS  = 0.001f;  // attack at 120 % -- snaps onto the transient
constexpr float kChokeDuckRelHotS  = 0.040f;  // release at 120 % -- lets go before the note does

// Release of the lamp observers' peak followers (deck_out_level, input_peak),
// seconds. Instant attack. Only enough to carry a lamp across one audio cycle
// without flicker (spec 2026-10-18 §4.2) -- by-eye candidate, not an invariant.
constexpr float kDeckLevelRelease = 0.02f;
}

void Instrument::init(float sample_rate) { init(sample_rate, FxMem{}); }

void Instrument::init(float sample_rate, const FxMem& mem) {
    _sr = sample_rate;
    _reverb = mem.reverb;
    _parts[PART_A].init(sample_rate, 0x1234abcdu,
                        mem.echo[PART_A][0], mem.echo[PART_A][1],
                        mem.sampler_buf[PART_A], mem.sampler_frames,
                        mem.bbd[PART_A][0], mem.bbd[PART_A][1],
                        mem.zap[PART_A], mem.zap_cells);
    _parts[PART_B].init(sample_rate, 0x9e3779b9u,
                        mem.echo[PART_B][0], mem.echo[PART_B][1],
                        mem.sampler_buf[PART_B], mem.sampler_frames,
                        mem.bbd[PART_B][0], mem.bbd[PART_B][1],
                        mem.zap[PART_B], mem.zap_cells);
    for (int p = 0; p < PART_COUNT; ++p)
        _parts[p].sampler().set_ring(mem.rec_ring[p], mem.rec_ring_frames);
    if (_reverb) _reverb->init(sample_rate);
    for (int p = 0; p < PART_COUNT; ++p) {
        _rev_dry[p].init(sample_rate, kMixSmoothS);
        _rev_wet[p].init(sample_rate, kMixSmoothS);
    }
    _rev_primed = false;
    _rev_asleep = false;
    _rev_return_gain = 1.f;
    _rev_return_step = 1.f / (kRevReturnFadeS * sample_rate);
    _duck_gain = 1.f;
    _duck_target = 1.f;
    _duck_residual = 0.f;
    _duck_armed = false;   // set_reverb_decay() re-arms on the next param push
    set_reverb_mix(kDefaultReverbMix);   // convenience overload -> both decks
    _limiter.init();
    _duck_keep_down = std::exp(-1.f / (kDuckDownS * sample_rate));
    _duck_keep_up   = std::exp(-1.f / (kDuckUpS * sample_rate));
    _choke_env = 0.f;
    _deck_level[PART_A] = _deck_level[PART_B] = 0.f;
    _in_peak = 0.f;
    _level_release = 1.f - std::exp(-1.f / (kDeckLevelRelease * sample_rate));
    _choke_atk = 1.f - std::exp(-1.f / (kChokeDuckAtkS * sample_rate));
    _choke_rel = 1.f - std::exp(-1.f / (kChokeDuckRelS * sample_rate));
    // The overdrive pair, precomputed for the same reason the pair above is:
    // the per-sample path lerps between them, so no exp() rides the audio loop.
    _choke_atk_hot = 1.f - std::exp(-1.f / (kChokeDuckAtkHotS * sample_rate));
    _choke_rel_hot = 1.f - std::exp(-1.f / (kChokeDuckRelHotS * sample_rate));
    // The knob glide, not the envelope: it exists so a CHOKE move cannot step
    // the mix gain. Shares kMixSmoothS with the reverb crossfade because it is
    // the same job on the same bus, not because the two are coupled.
    _choke_depth.init(sample_rate, kMixSmoothS);
    _choke_depth.reset(0.f);
    _choke_duck_gain = 1.f;
    _center.init(sample_rate, 0x5ce47e12u);
    _pan_c_ok = false;     // the mix memos belong to the old init
    _ck_ok = false;
    _ctrl_ctr = 0;
    _frame = 0; _last_bar = 0; _bar_max = 0; _bar_seq = 0;   // beat 0 is a line
    // The REC snap: the host's setting survives a re-init if the rings do;
    // nothing held or requested survives it (the decks were just emptied).
    for (int p = 0; p < PART_COUNT; ++p) _snap_req[p] = _held_start[p] = _held_stop[p] = false;
    if (!(_parts[PART_A].sampler().has_ring() && _parts[PART_B].sampler().has_ring())) _snap = false;
    set_tempo_bpm(_bpm);
}

// --- REC on the bar (instrument.h, set_rec_snap()) --------------------------

void Instrument::set_rec_snap(bool on) {
    if (on && !(_parts[PART_A].sampler().has_ring() && _parts[PART_B].sampler().has_ring()))
        on = false;                        // no rings, no snap
    if (on == _snap) return;
    // Either way, nothing stays held. Pending targets are absolute frames and
    // still land; a writer left behind at D > 0 keeps D until it is idle.
    for (int p = 0; p < PART_COUNT; ++p) {
        _held_start[p] = _held_stop[p] = false;
        _snap_req[p] = _parts[p].sampler().is_writing();
    }
    _snap = on;
}

uint64_t Instrument::_to_deck_frame(int p, uint64_t f) const {
    // The sampler counts only the samples it processed; the gap to the bar
    // clock's count is constant while it runs, so it is read at the call.
    const uint64_t off = _frame - _parts[p].sampler().frame_now();
    return f > off ? f - off : 0;
}

void Instrument::_snap_record(int p, bool on) {
    SamplerEngine& s = _parts[p].sampler();
    if (on) {
        if (_snap_req[p]) return;                 // already requested
        if (_held_stop[p]) {                      // a start cancels a held stop:
            _held_stop[p] = false;                // the take simply goes on
            _snap_req[p] = true;
            s.set_monitor(true);
            return;
        }
        if (s.loading()) return;                  // REC locked out while a take loads
        if (s.is_writing() && s.rec_pending()) {  // a stop the writer has not reached yet:
            s.rec_cancel_pending();               // the take simply goes on
            _snap_req[p] = true;
            s.set_monitor(true);
            return;
        }
        const float fpb = frames_per_beat();
        if (!s.writer_busy()) {
            const bool snaps = rec_snap_enabled_at(fpb);
            s.set_delay(snaps ? static_cast<uint32_t>(fpb) : 0u);
        }
        const SnapOut o = spky::rec_snap({ s.frame_now(), _to_deck_frame(p, _last_bar),
                                           _center.transport().beats(), fpb, s.delay(), true });
        _snap_req[p] = true;
        s.set_monitor(true);
        if (o.kind == SnapKind::HeldNext) _held_start[p] = true;
        else s.rec_at(o.kind == SnapKind::Past ? o.target : s.frame_now(), true);
        return;
    }
    // A stop.
    if (!_snap_req[p]) return;                    // nothing asked for: the fade-out's re-push
    _snap_req[p] = false;
    s.set_monitor(false);
    if (_held_start[p]) { _held_start[p] = false; return; }   // a stop cancels a held start
    const SnapOut o = spky::rec_snap({ s.frame_now(), _to_deck_frame(p, _last_bar),
                                       _center.transport().beats(), frames_per_beat(), s.delay(), false });
    if (o.kind == SnapKind::HeldNext) { _held_stop[p] = true; return; }
    uint64_t at = o.kind == SnapKind::Past ? o.target : s.frame_now();
    uint64_t start_at = 0;
    if (s.pending_start(&start_at) && at < start_at) at = start_at;   // never before its start
    s.rec_at(at, false);
}

void Instrument::_snap_on_line() {
    for (int p = 0; p < PART_COUNT; ++p) {
        if (!_held_start[p] && !_held_stop[p]) continue;
        SamplerEngine& s = _parts[p].sampler();
        uint64_t at = _to_deck_frame(p, _last_bar);
        if (_held_start[p]) { _held_start[p] = false; s.rec_at(at, true); }
        if (_held_stop[p]) {
            _held_stop[p] = false;
            uint64_t start_at = 0;
            if (s.pending_start(&start_at) && at < start_at) at = start_at;
            s.rec_at(at, false);
        }
    }
}

void Instrument::_snap_drop(int p) {
    _held_start[p] = _held_stop[p] = false;
    _snap_req[p] = false;
    _parts[p].sampler().rec_cancel_pending();
}

void Instrument::_snap_leave(int p) {
    SamplerEngine& s = _parts[p].sampler();
    if (!_snap_req[p] && !sampler_rec_held(p) && !s.rec_pending() && !s.is_writing()) return;
    _snap_drop(p);
    if (s.is_writing()) s.set_recording(false);
    s.set_monitor(false);
}

void Instrument::_pulse(uint32_t age, bool counted) {
    if (counted) _center.clock_pulse_counted(_pace, age);
    else         _center.clock_pulse(_pace, age);
    // A forward snap across a bar line logs the line here, at the edge.
    const int64_t k = _bar_index();
    if (k > _bar_max) _bar_log(_frame - (age < _frame ? age : _frame), k);
}

// The bar clock's per-tick half (instrument.h, last_bar_frame()). b0 and b1
// are the beat count before and after this tick; the tick's value is read as
// standing at its own frame, so the count runs linearly from b0 at
// _frame - kCtrlInterval to b1 at _frame and a crossing lies in between.
void Instrument::_bar_tick(double b0, double b1) {
    const int64_t k = static_cast<int64_t>(std::floor(b1 / double(kBarBeats)));
    if (k <= _bar_max) return;
    const double line = double(k) * kBarBeats;
    double f = b1 > b0 ? (line - b0) / (b1 - b0) : 1.0;
    f = f < 0.0 ? 0.0 : (f > 1.0 ? 1.0 : f);
    const uint64_t blk = Center::kCtrlInterval;
    const uint64_t start = _frame >= blk ? _frame - blk : 0;
    uint64_t at = start + static_cast<uint64_t>(std::floor(f * double(blk)));
    if (at > _frame) at = _frame;
    _bar_log(at, k);
}

void Instrument::set_reverb_mix(int part, float n) {
    n = clampf(n, 0.f, 1.f);
    if (n <= 0.f)      { _rev_dry_target[part] = 1.f; _rev_wet_target[part] = 0.f; }
    else if (n >= 1.f) { _rev_dry_target[part] = 0.f; _rev_wet_target[part] = 1.f; }
    else {
        _rev_dry_target[part] = std::cos(n * kHalfPi);   // equal-power crossfade
        _rev_wet_target[part] = std::sin(n * kHalfPi);   // rides the SEND, not the return
    }
    // Wake into the cleared room -- or, while its spread clear is still
    // running, on the control tick that finishes it (Instrument::process).
    if (_rev_wet_target[part] > 0.f && !(_reverb && _reverb->clearing())) _rev_asleep = false;
}

void Instrument::set_reverb_mix(float n) {   // convenience: both decks together
    set_reverb_mix(PART_A, n);
    set_reverb_mix(PART_B, n);
}

void Instrument::set_tempo_bpm(float bpm) {
    // The real single door (task 12 finding 2): Transport::set_bpm guards its
    // own readers, but SuperModulator::set_tempo_bpm and Flux::set_bpm each
    // keep their own _bpm and bypass Transport entirely -- guarding only
    // Transport left both reachable with an unvalidated value, including
    // host/render/scenario.cpp's unvalidated scenario-file `bpm` field, which
    // forwards straight into this method. Dropped silently, same policy as
    // Transport::set_bpm: the last good tempo is kept rather than clamped to
    // an arbitrary floor.
    if (!(bpm > 0.f) || !std::isfinite(bpm)) return;
    _bpm = bpm;
    _apply_tempo();
}

void Instrument::set_pace(float norm) {
    if (!std::isfinite(norm)) return;
    const float m = pace_mult(norm);
    if (m == _pace) return;              // Fireflow pushes every knob per tick
    _pace = m;
    _center.set_pace_anchor();           // the clock grid follows the knob
    _apply_tempo();
}

void Instrument::_apply_tempo() {
    _center.set_tempo_bpm(_bpm * _pace);
    for (auto& p : _parts) p.mod().set_pace(_pace);
    for (auto& p : _parts) p.mod().set_tempo_bpm(_bpm);
    for (auto& p : _parts) p.fx().set_bpm(_bpm);
    for (auto& p : _parts) p.fx().set_rhythm_pace(_pace);
}

void Instrument::process(const float* inL, const float* inR,
                         float* outL, float* outR, size_t n) {
#if defined(SPKY_PROBE_TOGGLES)
    // The candidate toggles, once per block and never inside the loop below
    // (util/probe_toggles.h; shell/test_remote_wiring.py holds the place).
    _probe_tog = probe::toggles();
    // Once per block: every deck's SYNTH, WAVE and SAMPLER keep the word in a
    // member (BODY does not get it).
    for (int p = 0; p < PART_COUNT; ++p) {
        _parts[p].synth().set_probe_word(_probe_tog);
        _parts[p].wave().set_probe_word(_probe_tog);
        _parts[p].sampler().set_probe_word(_probe_tog);
    }
#if !OLIVERB_HALF_ONLY
    // Bit 9, once per block: the reverb tank at half rate. (With
    // SHELL_REVERB_HALF=1, the firmware default, the tank is always half and
    // there is nothing to select.)
    if (_reverb) _reverb->set_half_rate(probe::on(_probe_tog, probe::kBitReverbHalf));
#endif
#endif
#if defined(SPKY_PROBE_REVERB_INJECT)
    // shell/'s reverb grain layer (set_reverb_inject()), once per block and
    // never inside the loop below (shell/test_remote_wiring.py holds the place).
    const float* const inj_l = _inj_l;
    const float* const inj_r = _inj_r;
#endif
    SPKY_PROBE_DECL;
    for (size_t i = 0; i < n; ++i) {
        SPKY_PROBE_STAMP(i);
        const float in_l = inL ? inL[i] : 0.f;
        const float in_r = inR ? inR[i] : 0.f;
        if (_ctrl_ctr == 0) {                 // control-rate center update (per 96 samples)
            const double bar_b0 = _center.transport().beats();
            _center.update(_parts[PART_A].mod(), _parts[PART_B].mod(),
                           _parts[PART_A], _parts[PART_B]);
            _bar_tick(bar_b0, _center.transport().beats());
            // The pan gains are read from the PAN smoothers, which only
            // update() advances (and Center::init resets), so they are
            // constant until the next tick -- read them once here instead of
            // four times per sample in the mix.
            for (int p = 0; p < PART_COUNT; ++p) {
                _pan_c[p][0] = _center.pan_l(p);
                _pan_c[p][1] = _center.pan_r(p);
            }
            _pan_c_ok = true;
            // Excitation bus, cross-deck hand-over (spec §6, Task 10): each
            // part gets the SIBLING's dry mono output as latched at the end
            // of the block that just finished (see the capture point below,
            // after MORPH panning). _dry_tap still holds last block's values
            // here -- this block's capture has not run yet -- so the swap is
            // exactly "read the previous block", the same one-block lag
            // Task 9 gets for free from _control_tick() running before
            // _fx.process() each sample.
            _parts[PART_A].set_other_deck_tap(_dry_tap[PART_B]);
            _parts[PART_B].set_other_deck_tap(_dry_tap[PART_A]);
            // Each deck's FLUX derives its THIN pattern from the SIBLING's
            // PITCH-lane rhythm. Publication keeps the same cadence and
            // cross-over as the excitation tap above.
            _parts[PART_A].fx().set_rhythm(rhythm(PART_B));
            _parts[PART_B].fx().set_rhythm(rhythm(PART_A));

            // PULL: chord gravity, leader -> follower (spec 2026-07-19
            // pull-chord-gravity). Cross-deck knowledge stays here, exactly as
            // it does for CHOKE, the excitation bus and the FLUX rhythm: the
            // Parts never see each other. A leader with no harmony to offer --
            // a SAMPLER or BBD deck -- publishes mask 0, and Part::set_gravity
            // turns that into "off", so the knob is simply inert in that
            // direction rather than special-cased here.
            //
            // This block runs BEFORE both Parts' _control_tick() for this
            // sample (those happen inside the process() calls further down),
            // so _parts[lead].chord_pc_mask() here still holds whatever the
            // LEADER's own _control_tick computed at the previous raster tick
            // (up to Center::kCtrlInterval samples / ~2 ms old). Correct, and
            // the same one-block lag the excitation bus's _other_deck_tap
            // hand-over has just above -- that one spells the lag out
            // ("_dry_tap still holds last block's values here"), this one
            // hadn't, until now.
            //
            // Pushed every tick, unconditionally, rather than only when
            // `_pull` changes -- a `set_pace`-style guard here would look like
            // a harmless micro-optimisation and would break live-follow
            // entirely: it is this per-tick push that carries the leader's
            // NEW chord mask to the follower whenever the leader re-triggers,
            // and Part::_control_tick's own comment on the symmetric push
            // (part.cpp, beside `_quant.set_gravity(_grav_mask, _grav_bound)`)
            // explains why that side has to be per-tick too. Gate this one and
            // a bound note would freeze on the mask it happened to inherit the
            // one tick PULL last moved, deaf to every chord change after.
            {
                const float amt = _pull < 0.f ? -_pull : _pull;
                if (amt <= kPullDead) {
                    _parts[PART_A].set_gravity(0, 0.f);
                    _parts[PART_B].set_gravity(0, 0.f);
                } else {
                    const int lead = _pull < 0.f ? PART_A : PART_B;
                    const int foll = lead == PART_A ? PART_B : PART_A;
                    const float prob = (amt - kPullDead) / (1.f - kPullDead);
                    _parts[foll].set_gravity(_parts[lead].chord_pc_mask(), prob);
                    _parts[lead].set_gravity(0, 0.f);
                }
            }

            // Bloom duck target (spec 2026-08-03): feedforward from the
            // room's own return envelope -- seconds-slow by construction,
            // so it cannot pump the way the dead return-side rides did.
            float new_duck_target = 1.f;
            if (_reverb && _duck_armed) {
                const float env = _reverb->return_level();
                new_duck_target = env <= kDuckThresh
                    ? 1.f
                    : 1.f - (1.f - kDuckFloor)
                          * std::min(1.f, (env - kDuckThresh)
                                              / (kDuckFull - kDuckThresh));
            }
            // Re-base the residual onto the new target when (and only when)
            // the target actually moves -- see _duck_residual's declaration
            // in instrument.h for why this, not a per-sample rebuild, is what
            // keeps the slew from stalling.
            if (new_duck_target != _duck_target) {
                _duck_residual += _duck_target - new_duck_target;
                _duck_target = new_duck_target;
            }
            // The sleeping room's spread clear (fault R4): one chunk per tick
            // instead of 128 KB inside one sample. The room stays asleep --
            // process() untouched -- until the last chunk is zeroed; a send
            // reopened meanwhile wakes it on that tick, into an empty room.
            if (_reverb && _reverb->clearing()) {
                SPKY_PROBE_CLEAR_BEGIN;
                _reverb->clear_step();
                SPKY_PROBE_CLEAR_END;
                if (!_reverb->clearing() &&
                    (_rev_wet_target[PART_A] > 0.f || _rev_wet_target[PART_B] > 0.f))
                    _rev_asleep = false;
            }
            _ctrl_ctr = Center::kCtrlInterval;
        }
        --_ctrl_ctr;
        ++_frame;    // the bar clock's sample count (frame_now())

        // MORPH/LEVEL gains, hoisted above the CHOKE block because the duck's
        // detector needs them (see below). Value-identical to reading them at
        // the mix: within this loop _center is touched only by update() in the
        // control-tick branch above, and nothing between here and the mix calls
        // back into it -- Center::update takes the parts by reference, but a
        // Part never reaches Center. So this is one read, not two.
        const float ga = _center.gain_a();
        const float gb = _center.gain_b();

        // CHOKE: sidechain duck + event-priority between the decks (spec
        // 2026-07-16 choke-priority, rev. 2 discrete zones + rev. 3 env
        // windows; rev. 4 = plan 2026-08-22-choke-sidechain-duck). The knob is
        // continuous now, three zones per side by |c|; negative = A priority.
        const int pri = _choke > 0.f ? PART_B : PART_A;
        const int yld = 1 - pri;
        const float amt = _choke < 0.f ? -_choke : _choke;

        // Read the bus at the TOP of the sample, for BOTH decks, before either
        // one runs. Doing it here rather than between the two process() calls
        // is what makes the latency CHOKE-independent: a "whoever runs first
        // feeds whoever runs second" bus would be 0 samples one way and 1 the
        // other, and would swap as the knob crossed zero -- and a mutual
        // routing would then contain a 0-sample algebraic loop.
#if SPKY_DECK_BUS
        for (int p = 0; p < PART_COUNT; ++p)
            _parts[p].set_deck_in(_deck_tap[1 - p][0], _deck_tap[1 - p][1]);
#endif

        float pl[PART_COUNT], prr[PART_COUNT];
        float psl[PART_COUNT], psr[PART_COUNT];
        _parts[pri].set_inhibit(false);   // knob flips must never strand a part
        _parts[pri].process(in_l, in_r, pl[pri], prr[pri], psl[pri], psr[pri]
                            SPKY_PROBE_PART_ARGS1(i));
        SPKY_PROBE_DECK1(i, pri);

        // The duck stage, read straight after the priority deck ran so it
        // answers THIS sample. One follower, always on whichever deck has
        // priority right now: on a sign flip the roles swap and this state
        // carries over, which is what keeps the crossing continuous.
        //
        // The detector rectifies the priority deck's output AFTER its MORPH and
        // LEVEL gain, not the raw part output. A sidechain follows what you
        // HEAR: on the raw signal, a deck morphed away or with LVL at 0 was
        // inaudible and still pulled the other one to the floor. It is also the
        // same rule the reverb send obeys three lines down ("a morphed-away deck
        // injects no new reverb", M4) -- reading the raw output here gave the
        // engine two different answers to whether a silent deck still acts on
        // the bus.
        //
        // PAN stays OUT of this on purpose -- ga/gb here are the unpanned
        // morph gains, exactly as at the reverb send. The detector answers
        // "how loud is the priority deck", which is a property of the deck,
        // not of where it sits in the stereo field: a deck moved to one side
        // is not a quieter deck. Folding PAN in would not change that reading
        // uniformly: for a deck whose channels are equal (FEED, TEST_TONE) it
        // would change nothing at any knob position, and for a deck with real
        // side energy (SYNTH, BODY) it would lower the reading only on the
        // samples where the attenuated channel happened to be the louder one
        // -- signal-dependent, not proportional to how far the knob has
        // travelled. At a hard stop the detector still sees the unattenuated
        // channel at full unity, so the duck does not stop there either;
        // pri_gain is one scalar for the whole deck sum, not per-channel, so
        // there is no per-channel duck for a hard pan to "stop".
        // (An earlier draft of the spec argued this from max(|L|, |R|): the
        // law puts the UNATTENUATED channel at unity, so folding PAN in was
        // said to change nothing. That is false -- which channel is the loud
        // one is a property of the signal, and SYNTH and BODY carry real side
        // energy, L/R correlation 0.848 and 0.811 (probe, 2026-08-30). A
        // second pass the same day found the two consequence claims above
        // this parenthetical were themselves false; see the spec's §5.)
        // tests/test_pan.cpp's fifth gate guards this line.
        const float pri_gain = (pri == PART_A) ? ga : gb;
        const float rect = std::max(std::fabs(pl[pri] * pri_gain),
                                    std::fabs(prr[pri] * pri_gain));

        // Depth first, because the follower's coefficients depend on it now.
        // The duck zone (0 < |c| <= 0.5) maps 0 -> kChokeDepthTop, and both
        // choke zones sit pinned at the top above it -- the extreme knob
        // positions get the extreme duck, including on the tail of a deck their
        // event window has already blocked. Glided, so a knob move cannot step
        // the mix gain, and `over` inherits that glide rather than needing one.
        const float depth_raw =
            _choke_depth.process(std::min(amt, 0.5f) * (kChokeDepthTop / 0.5f));
        // Above 100 % the multiply stops deepening -- pushing depth past 1
        // through the gain formula below would cross zero and flip phase. The
        // surplus becomes `over` instead, 0 at 100 % and 1 at the top.
        //
        // over / depth / floor_g / atk / rel are a function of depth_raw and
        // of coefficients fixed at init(), so while the knob glide has
        // settled (depth_raw the same float as last sample) the stored five
        // are the values the expressions below would give. init() drops them.
        float over, depth, floor_g, atk, rel;
        if (mix_memo_on() && _ck_ok && float_bits(depth_raw) == _ck_bits) {
            over = _ck_over; depth = _ck_depth; floor_g = _ck_floor;
            atk = _ck_atk; rel = _ck_rel;
        } else {
            over  = std::min(1.f, std::max(0.f, (depth_raw - 1.f)
                                         / (kChokeDepthTop - 1.f)));
            depth = std::min(depth_raw, 1.f);
            floor_g = kChokeDuckFloor
                    + over * (kChokeDuckFloorHot - kChokeDuckFloor);
            // Lerping the coefficients, not the time constants: the two are
            // not the same curve, but both are monotone in the same direction
            // and the interval is crossed by a knob, not by a spec. What it
            // buys is an exp()-free audio loop.
            atk = _choke_atk + over * (_choke_atk_hot - _choke_atk);
            rel = _choke_rel + over * (_choke_rel_hot - _choke_rel);
            _ck_bits = float_bits(depth_raw); _ck_ok = true;
            _ck_over = over; _ck_depth = depth; _ck_floor = floor_g;
            _ck_atk = atk; _ck_rel = rel;
        }
        _choke_env += (rect > _choke_env ? atk : rel) * (rect - _choke_env);

        // Floor-style, like the Bloom duck, and windowed for the same reason:
        // at full depth with the priority deck at or above kChokeDuckFull the
        // yielding deck sits at floor_g, never muted; below kChokeDuckThresh it
        // is not ducked at all, whatever the knob says. See the window's
        // declaration for the distribution it is sized to.
        // Exactly 1.0f whenever depth is 0 -- which is the whole of CHOKE's
        // noon bypass, since a multiply by 1.0f is exact and the mix below
        // therefore stays bit-identical without a branch.
        const float env_n = _choke_env <= kChokeDuckThresh
            ? 0.f
            : std::min(1.f, (_choke_env - kChokeDuckThresh)
                                / (kChokeDuckFull - kChokeDuckThresh));
        _choke_duck_gain = 1.f - depth * (1.f - floor_g) * env_n;
        float duck[PART_COUNT] = { 1.f, 1.f };
        duck[yld] = _choke_duck_gain;             // the priority deck never ducks

        // Choke zones, on top of the duck. Held (0.5 < |c| <= 0.75): blocked
        // while the priority side HOLDS a note — STEP: gate high (note +
        // sustain, the tail is free); FLOW: a drone is always "on". Decay
        // (|c| > 0.75): additionally through the whole audible decay (env
        // floor 1e-4). Below 0.5 the events are free and the duck is alone.
        if (amt > 0.5f) {
            bool window = _parts[pri].gate() || _parts[pri].flow();
            if (!window && amt > 0.75f)
                window = _parts[pri].max_voice_env() > 1e-4f;
            _parts[yld].set_inhibit(window);
        } else {
            _parts[yld].set_inhibit(false);
        }
        _parts[yld].process(in_l, in_r, pl[yld], prr[yld], psl[yld], psr[yld]
                            SPKY_PROBE_PART_ARGS2(i));
        SPKY_PROBE_DECK2(i);

        // Lamp observers: peak followers, instant attack, one-pole release.
        // Written here and read by nothing below -- no branch or value in the
        // mix depends on them.
        {
            const float lv[PART_COUNT] = {
                std::max(std::fabs(pl[PART_A]), std::fabs(prr[PART_A])) * ga,
                std::max(std::fabs(pl[PART_B]), std::fabs(prr[PART_B])) * gb };
            for (int p = 0; p < PART_COUNT; ++p)
                _deck_level[p] += (lv[p] > _deck_level[p] ? 1.f : _level_release)
                                  * (lv[p] - _deck_level[p]);
            const float lin = std::max(std::fabs(in_l), std::fabs(in_r));
            _in_peak += (lin > _in_peak ? 1.f : _level_release) * (lin - _in_peak);
            // A decaying follower would otherwise walk into denormals.
            for (float& v : _deck_level) if (v < 1e-12f) v = 0.f;
            if (_in_peak < 1e-12f) _in_peak = 0.f;
        }

        const float al = pl[PART_A],  ar = prr[PART_A];
        const float bl = pl[PART_B],  br = prr[PART_B];
        const float asl = psl[PART_A], asr = psr[PART_A];
        const float bsl = psl[PART_B], bsr = psr[PART_B];

        // Excitation bus, cross-deck capture (spec §6, Task 10): write this
        // sample's dry mono output into _dry_tap only on the block's last
        // sample (the instant _ctrl_ctr -- already decremented above --
        // reaches 0). This guard is a micro-optimisation, not what makes the
        // hand-over "one block late": the top-of-loop read above only ever
        // runs once per block too, so it always sees whichever value was
        // written LAST before that boundary -- unconditional writes every
        // sample would leave the SAME value sitting there when the read
        // happens, just after 96 redundant writes instead of one. What the
        // guard actually buys is skipping those 96 writes (task-10-review.md
        // finding 6 -- an earlier version of this comment overclaimed that
        // the guard itself produced the one-block lag; it does not, the
        // once-per-block READ does).
        if (_ctrl_ctr == 0) {
            _dry_tap[PART_A] = 0.5f * (al + ar);
            _dry_tap[PART_B] = 0.5f * (bl + br);
        }

        // Write at the BOTTOM, every sample -- unlike _dry_tap's once-per-block
        // guard above, which is a control-rate quantity.
#if SPKY_DECK_BUS
        _deck_tap[PART_A][0] = al;  _deck_tap[PART_A][1] = ar;
        _deck_tap[PART_B][0] = bl;  _deck_tap[PART_B][1] = br;
#endif
        // Callback profile only: the observers and the taps end here.
        SPKY_PROBE_MIX(i, 0);

        // MORPH blend (null-reverb path keeps this). The CHOKE duck joins HERE
        // and nowhere earlier: al/ar/bl/br, _dry_tap and _deck_tap above are
        // already written and must stay untouched -- same argument as the
        // Bloom duck's at the reverb mix below. duck[] is { 1, 1 } whenever
        // CHOKE is at noon, and a multiply by 1.0f is exact.
        //
        // PAN joins HERE, with MORPH and the CHOKE duck, and for the same
        // reason: al/ar/bl/br, _dry_tap and _deck_tap above are already
        // written and must stay unpanned -- BODY's excitation bus and the deck
        // bus are not stereo destinations.
        //
        // These four multiply the DRY sums only. The reverb send below keeps
        // reading the unpanned ga/gb on purpose: the deck moves to the side,
        // its tail stays in the middle. Do not "simplify" this by folding the
        // pair into ga/gb -- tests/test_pan.cpp's third gate exists to catch
        // exactly that, because it would also pan the send.
        float pla, pra, plb, prb;
        if (mix_memo_on() && _pan_c_ok) {   // refreshed after every Center::update
            pla = _pan_c[PART_A][0]; pra = _pan_c[PART_A][1];
            plb = _pan_c[PART_B][0]; prb = _pan_c[PART_B][1];
        } else {
            pla = _center.pan_l(PART_A); pra = _center.pan_r(PART_A);
            plb = _center.pan_l(PART_B); prb = _center.pan_r(PART_B);
        }
        float l = al * ga * pla * duck[PART_A] + bl * gb * plb * duck[PART_B];
        float r = ar * ga * pra * duck[PART_A] + br * gb * prb * duck[PART_B];
        if (_reverb) {
            if (!_rev_primed) {              // snap the mix set before the first block
                for (int p = 0; p < PART_COUNT; ++p) {
                    _rev_dry[p].reset(_rev_dry_target[p]);
                    _rev_wet[p].reset(_rev_wet_target[p]);
                }
                if (_rev_wet_target[PART_A] == 0.f && _rev_wet_target[PART_B] == 0.f) {
                    _reverb->begin_clear();   // the control ticks zero the buffer
                    _rev_asleep = true;
                }
                _duck_gain = 1.f;
                _duck_target = 1.f;
                _duck_residual = 0.f;
                _rev_return_gain = 1.f;
                _rev_primed = true;
            }
            const float dga = _rev_dry[PART_A].process(_rev_dry_target[PART_A]);
            const float dgb = _rev_dry[PART_B].process(_rev_dry_target[PART_B]);
            const float wga = _rev_wet[PART_A].process(_rev_wet_target[PART_A]);
            const float wgb = _rev_wet[PART_B].process(_rev_wet_target[PART_B]);
            // Per-deck dry: each deck's dry gain rides its own cos before the
            // MORPH sum, so one deck can be wet-only while the other stays dry.
            // Duck multiplies the dry SUM only. al/ar/bl/br must stay
            // untouched: they feed _dry_tap (BODY's excitation) and
            // _deck_tap, which must not starve when the bloom peaks.
            // Per-sample ride toward the raster target. When idle both are
            // exactly 1.0 and this is a multiply-add by zero.
            //
            // NOT g = target + (g - target) * keep computed from the ROUNDED
            // g each sample: that reconstructs the residual by re-adding it
            // to target every sample, and the addition rounds the residual to
            // target's own precision grid (ulp ~1.2e-7 near 1.0) before the
            // *next* sample ever sees it -- so it stalls at the exact same
            // ~0.994 (measured, 48 kHz) as the additive form g += c*(t-g)
            // it was meant to replace; the two are algebraically identical
            // and share the same rounding failure (verified both ways with a
            // float32 simulation before writing this). `_duck_residual`
            // instead persists as its OWN float, decayed by a pure
            // multiply -- no addition, so no absorption -- and is only
            // re-based onto target up above, once per control tick and only
            // when the target actually moves. `_duck_gain` here is a fresh
            // read-out, never fed back as state, so it correctly rounds to
            // exactly `_duck_target` once the residual's magnitude drops
            // below half its ulp -- which happens in finite time because the
            // state itself never stalls.
            const float keep = _duck_target < _duck_gain ? _duck_keep_down
                                                         : _duck_keep_up;
            _duck_residual *= keep;
            _duck_gain = _duck_target + _duck_residual;
            l = (al * ga * dga * pla * duck[PART_A] + bl * gb * dgb * plb * duck[PART_B]) * _duck_gain;
            r = (ar * ga * dga * pra * duck[PART_A] + br * gb * dgb * prb * duck[PART_B]) * _duck_gain;
            SPKY_PROBE_MIX(i, 1);   // the blend, the dry / wet smoothers and the duck end here
            if (!_rev_asleep) {
                // Per-deck send: the equal-power wet curve (sin) rides the SEND
                // -- one shared room has only one return. MORPH fades the send
                // too (M4 rule): a morphed-away deck injects no new reverb.
                // So does the CHOKE duck: a ducked deck must not go on filling
                // the room at full level, or the duck would only be audible on
                // the dry half of a wet patch.
                float wl, wr;
                float send_l = asl * ga * wga * duck[PART_A] + bsl * gb * wgb * duck[PART_B];
                float send_r = asr * ga * wga * duck[PART_A] + bsr * gb * wgb * duck[PART_B];
#if defined(SPKY_PROBE_REVERB_INJECT)
                if (inj_l) send_l += inj_l[i];
                if (inj_r) send_r += inj_r[i];
#endif
                _reverb->process(send_l, send_r, wl, wr);
                SPKY_PROBE_MIX(i, 2);   // the reverb ends here
                const bool closing = wga == 0.f && wgb == 0.f &&
                    _rev_wet_target[PART_A] == 0.f && _rev_wet_target[PART_B] == 0.f;
                if (closing) {
                    _rev_return_gain -= _rev_return_step;      // linear, exact zero
                    if (_rev_return_gain < 0.f) _rev_return_gain = 0.f;
                } else if (_rev_return_gain < 1.f) {
                    _rev_return_gain += _rev_return_step;      // reopened mid-fade
                    if (_rev_return_gain > 1.f) _rev_return_gain = 1.f;
                }
                l += wl * _rev_return_gain;  // wl already carries kWetGain; the return joins at unity
                r += wr * _rev_return_gain;
                if (closing && _rev_return_gain == 0.f) {
                    _reverb->begin_clear();  // clear-on-sleep, spread over the next
                                             // control ticks: waking starts empty
                    _rev_asleep = true;      // Oliverb CPU is off until a MIX reopens
                    _rev_return_gain = 1.f;  // room is empty; the next wake starts at unity
                }
            } else {
                SPKY_PROBE_MIX(i, 2);   // asleep: the reverb segment is empty
            }
            // asleep: dga/dgb have snapped to 1 (both decks mix 0), so l/r stay full dry
        } else {
            SPKY_PROBE_MIX(i, 1);       // no reverb: nothing between the blend
            SPKY_PROBE_MIX(i, 2);       // and the limiter but the stamps
        }
        SPKY_PROBE_MIX(i, 3);   // the return and the sleep check end here
        _limiter.process(l, r);   // master ceiling (M6 engine delta 3, delivered early)
        outL[i] = l;
        outR[i] = r;
    }
    SPKY_PROBE_STAMP(n);
    SPKY_PROBE_END(n);
}
