#pragma once
#include <cstdint>
#include "util/onepole.h"
#include "mod/rng.h"
#include "mod/song_form.h"
#include "mod/shuffle_grid.h"
#include "util/probe_mark.h"

namespace spky {

class ZapEvolve;

// One modulation lane: wavetable core -> gate (groove rank x DENSE) -> step/flow
// -> smooth -> range. Bipolar output in [-1,1]. Deterministic given its seed.
class ModLane {
public:
    // Control-raster interval of the tick() path (spec 2026-07-19
    // mod-plane-control-rate). part.cpp static_asserts this against
    // SynthEngine::kCtrlInterval -- the mod layer must not include synth.
    static constexpr int kTickInterval = 96;

    // SMOOTH's ceiling on the four texture lanes, as a fraction of whichever
    // INTERVAL _update_slew() selected -- the lane cycle in FLOW LFO, one step
    // in STEP. Not always the cycle.
    //
    // LANE_PITCH uses kFlowSlewFrac instead, and one value cannot serve both
    // cases (spec 2.1). Its motivating case is "a note must arrive inside its
    // own slot", but it is the melodic lane's top on EVERY path, including the
    // ones with no notes at all: a Sampler or BBD deck's PITCH lane runs FLOW
    // LFO, where the interval is the whole cycle. Measured there: tau/cycle =
    // 0.2499 at SMOOTH 0.714, i.e. 0.35 * smooth of a full cycle.
    //
    // 0.5 rather than 1.0 by ear, 2026-08-14: at 0.5 the right stop lands
    // within 0.3% of where the OLD law's right stop already sat (p2p 0.322 vs
    // 0.323 at a 0.5 Hz patch), so the change is confined to the middle of the
    // axis -- which is where the complaint was. 1.0 buys 6 dB more ceiling at
    // a stop nobody asked for. Revisable by ear; the law does not depend on it.
    static constexpr float kSmoothTopTexture = 0.5f;

    void init(float sample_rate, uint32_t seed);

    void set_rate_hz(float hz);
    void set_shape(float s);          // 0..1
    void set_density(float d) { _density = pg_clampf(d, 0.f, 1.f); }  // 0..1 -> how deep into the groove ranking (k of L cell notes)
    void set_step(bool on, int steps);
    void set_shuffle(float amount) { _shuffle_target = shuffle_amount(amount); }
    void set_fixed_slew(bool on);     // panel switch 3 middle position
    void set_smooth(float s);         // 0..1
    // The skip path of the unchanged-value early-outs (set_smooth here, the
    // retiming setters in SuperModulator). With every setter input unchanged,
    // the one thing a full re-push still refreshed was the slew pair's view
    // of _ev_rate: _update_slew reads it, and it moves at wraps (GROW, RENEW)
    // and during SETTLE without a recompute of its own. Hosts that push every
    // control tick (VCV, the firmware) therefore rebuilt both slews from the
    // current _ev_rate on every tick. This keeps exactly that, bit for bit,
    // for one compare when nothing drifted.
    void refresh_slew();
    void set_range(float r);          // 0..1
    void set_variation(float v);      // -1..+1: renew / loop (0) / grow

    void set_melodic(bool m) { _melodic = m; }
    // FLOW melody mode (spec 2026-08-13 flow-melody-engine). Off by default:
    // the boot value is the legacy continuous-LFO behaviour and the new state
    // has to be asked for, so a missing push from Part is a silent revert to
    // the old sound rather than a silent adoption of the new one. Part drives
    // this from the engine id -- SAMPLER and BBD keep the LFO, because on those
    // decks the PITCH lane is not a note.
    void set_flow_melody(bool on);
    void set_form(Principle form);
    Principle form() const { return _song.selected_form; }
    void set_song(SongMode song);
    SongMode song() const { return _song.selected_song; }
    uint32_t song_position() const { return _song.phrase_index; }
    uint8_t active_pattern() const { return _song.active_pattern; }
    void set_principle(Principle p) { set_form(p); }
    void new_phrase();                 // audition a fresh phrase at the next STEP-mode wrap
    // RESET on a STEP deck (spec 2026-10-19 clock-and-reset-jacks §2.2, §6):
    // the song goes back to phrase 0 and its first pattern -- song_symbol_at(
    // mode, 0) is 0 in every mode, so no cadence binding is owed. Melodic
    // lanes only. Touches no pending flag and no pattern: pending work is
    // applied by the reset's own pre-roll (reset() leaves _cur_step = -1),
    // and VARY's mutations and the EVOLVE walk are not rewound (§2.2, §5).
    void restart_song();
    // How often _apply_pending_song_work() has rebuilt the phrase from scratch
    // (both patterns regenerated). The one outward signal of "a new song
    // starts here": Part latches its song offset when this moves (spec
    // 2026-10-18 root-and-wobl-knobs §2.1). Incremented in exactly one place,
    // that function's `if (rebuild)` branch -- not by init's own generation
    // (Part latches at init separately) and not by the partial RENEW
    // renewals, which must not re-latch. Monotonic, never reset: a reader
    // compares it against the count it last saw, so a reset would be a
    // missed or a phantom rebuild.
    uint32_t phrase_builds() const { return _phrase_builds; }
    // ZAP's developing rhythm (zap/zap_evolve.h). While set, the end of a pass
    // is its business and VARY's own laws rest; nullptr on every other engine.
    void set_evolver(ZapEvolve* e);
#ifdef SPKY_TESTING
    const MelodyPattern& pattern_for_test(uint8_t index) const {
        return _song.patterns[index & 1u];
    }
    uint8_t cadence_slot_for_test() const { return _song.cadence_slot; }
    float bound_a_opening_for_test() const { return _song.bound_a_opening; }
    float rate_hz_for_test() const { return _rate_hz; }
    // The length the phrase is CURRENTLY supposed to have: kFlowPhraseSlots in
    // FLOW melody mode, the (clamped) STEPS count everywhere else. Exposed so a
    // gate can compare it against the length the pattern was actually generated
    // at (pattern_for_test(...).pattern_groove.len) instead of hard-coding one
    // side of that comparison -- the invariant this lane has to keep across a
    // mode change is that the two agree.
    int effective_length_for_test() const { return _effective_length(); }
    // "this lane carries composed notes" -- the private _note_lane() predicate,
    // exposed so a test can pin that a newly added engine still reaches the
    // melodic phrase machinery. See _note_lane()'s NAMING TRAP comment below.
    bool note_lane_for_test() const { return _note_lane(); }
    // The active pattern's generated groove length, the other half of that
    // comparison, without the caller having to route through active_pattern().
    int pattern_groove_len_for_test() const {
        return static_cast<int>(_active_pattern().pattern_groove.len);
    }
    // Real motion, not the commanded rate: every Hz observer above stays
    // correct even while the phase accumulator is frozen solid, so only a
    // count of actual wraps can tell a stalled lane from a healthy one
    // (spec 2026-08-12 modulation-pace, Task 7). Incremented in process()'s
    // wrap loop, lane.cpp.
    uint32_t wrap_count_for_test() const { return _wraps; }
    // How often _update_slew() has run: the observable for the
    // unchanged-value early-outs (a repeated identical push must not
    // recompute, a changed one must).
    uint32_t slew_update_count_for_test() const { return _slew_updates; }
    // The slew pair's coefficients, per sample and per tick.
    float slew_coef_for_test() const      { return _slew.coef(); }
    float slew_tick_coef_for_test() const { return _slew_tick.coef(); }
    // false = every setter takes its full path again, as before the
    // early-outs existed: the reference side of the bit-identity gate.
    void set_skip_unchanged_for_test(bool on) { _skip_unchanged = on; }
    // false = process()'s STEP branch searches the grid on every sample, as
    // before the step cache existed, and set_step's live re-slot runs its
    // original search + fmod form: the reference side of both equivalence
    // tests. Both are CLASS-wide (see _grid_cache_on): every lane's searches
    // count into one total, and the switch flips every lane at once.
    static void set_step_cache_for_test(bool on) { _grid_cache_on = on; }
    static uint32_t step_searches_for_test() { return _grid_searches; }
    float last_out_for_test() const { return _last_out; }
    // kFlowSlewFrac itself stays private (it's an implementation constant of
    // _update_slew's top selection, not part of the public control surface);
    // this exposes its value so a test can derive an expectation from it
    // instead of pasting the number.
    static constexpr float kFlowSlewFrac_for_test() { return kFlowSlewFrac; }
#endif

    // Advance one sample, return the post-range value. The parameters exist
    // only in the callback profile's build (util/probe_mark.h, fault R4):
    // SuperModulator::process forwards its stamp clock and slots, and the
    // asm label keeps the name shell/itcm_hot.ld lists (GNU toolchains only).
    float process(SPKY_PROBE_MOD_PARAMS)
#if defined(SPKY_PROBE_MARKS) && defined(__GNUC__) && !defined(_MSC_VER)
        __asm__("_ZN4spky7ModLane7processEv")
#endif
        ;
    float tick();                     // advance kTickInterval samples in one call

    bool  fired()   const { return _fired; }    // true on the sample a gated boundary fired
    // True on the sample the cycle phase wrapped (0 <= _phase < 1 crossing
    // back through 0). Distinct from fired(): a STEP lane can fire a
    // boundary on every step without wrapping, and a wrap in FLOW mode fires
    // exactly one boundary, so the two coincide there but not in STEP. Exists
    // so SuperModulator can maintain the onset-gap ring for LANE_PITCH
    // without ModLane itself carrying that state -- see super_modulator.cpp.
    bool  wrapped() const { return _wrapped; }
    bool  frozen() const { return _frozen; }  // last dice failed -> holding
    // GATE: melodic STEP sustains the composed note (age < hold); else high.
    bool  gate_state() const { return _step_mode ? (!_melodic || _note_age < _note_hold) : true; }
    // Step-mode-qualified sustain: true only while a melodic STEP note holds.
    // Unlike gate_state() this is false in FLOW and non-melodic lanes, so it
    // is safe to OR into a pulse-based gate without forcing it permanently high.
    bool  note_sustain() const { return _step_mode && _melodic && _note_age < _note_hold; }
    // STEP accent: 0 = the rank-0 anchor at full strength, 1 = the last note
    // DENSE reveals. Spec 2026-08-15-step-accent-design.md section 3.
    //
    // The guard is deliberate redundancy, not the load-bearing mechanism:
    // set_step()'s mode-changed branch already zeroes _note_accent
    // (lane.cpp:211) on every transition, before this guard is ever
    // consulted, and _start_note (STEP-only) is the value's only writer. No
    // gate can tell a guarded accessor from a guardless one here, which is
    // why none exists -- the guard is insurance against a future second
    // writer of _note_accent.
    float note_accent() const { return _step_mode ? _note_accent : 0.f; }
    float phase()  const { return static_cast<float>(_phase); }
    // What process() adds to the phase per sample right now, EVOLVE's rate
    // walk included (lane.cpp: _phase += _phase_inc * (1 + _ev_rate)).
    double phase_step() const { return _phase_inc * (1.0 + double(_ev_rate)); }
    // Step-clock factor on the cycle rate (spec 2026-07-17): 8/steps in STEP,
    // 1 in FLOW. The grid servo scales its transport target by this so a
    // synced bank locks its S-step cycle across S/8 divisions.
    float clock_scale() const { return _step_mode ? 8.f / static_cast<float>(_steps) : 1.f; }
    // Slice-groove side channel (spec 2026-07-22): the sampler needs to know
    // where in the phrase a fire sits and how long a step is in samples.
    int   cur_step() const { return _cur_step; }
    int   steps()    const { return _steps; }

    // S&H slot count for a FLOW texture lane (spec 2026-08-22 mod-sh-split
    // §3). Deliberately NOT _steps: on the VCV host the STPS knob position
    // that SELECTS flow is 0 (Fireflow.cpp, set_step(p, steps > 0, steps)),
    // so every lane carries _steps == 1 in FLOW there and a _steps-derived
    // grid emits no edges at all -- measured p2p 0.0000 over 20 s (spec §7
    // probe 2). 8 is what the FLOW melody lane already runs on
    // (kFlowPhraseSlots), so the two FLOW rasters agree.
    static constexpr int kShFlowSlots = 8;

    // The finished output, held between S&H slot boundaries -- the left half
    // of a bipolar MOD depth knob reads this where the right half reads the
    // return value of process()/tick()/follow(). It IS one of their past
    // return values (post-SHAPE, post-SMOOTH, post-RANGE), never a separately
    // computed signal, which is why its edges are always hard no matter what
    // SMOOTH does.
    float stepped_output() const { return _stepped_out; }
    int step_at_phase(float phase) const {
        return shuffle_step_index(phase, _steps, _shuffle_latched);
    }
    // The shuffle amount this lane's current grid was built with. _shuffle_target
    // only reaches _shuffle_latched at an even step entry, so a live SHUFFLE turn
    // leaves the two apart for up to a step -- anyone deriving a position from
    // this lane's phase has to use the latched value or they are measuring
    // against boundaries that never existed.
    float shuffle_latched() const { return _shuffle_latched; }
    // Legacy straight-grid lookup kept for external callers until they
    // migrate to step_at_phase(), which follows this lane's latched shuffle.
    static int step_index(float phase, int steps) {
        int s = static_cast<int>(phase * static_cast<float>(steps));
        if (s >= steps) s = steps - 1;
        // Guard for callers that do not already constrain phase to [0, 1).
        if (s < 0)      s = 0;
        return s;
    }
    // Samples per STEP slot at the current rate: one slot is 1/_steps of the
    // cycle and the phase advances by _phase_inc * (1 + _ev_rate) per sample.
    // The EVOLVE rate walk is part of the answer, not a detail: lane.cpp
    // advances the phase by exactly that product (both in process() and in
    // tick()'s dp1), and _ev_rate is clamped to +-0.2, so leaving it out made
    // this up to 20% wrong under EVOLVE/GROW -- and the sampler's step clock,
    // pushed here via set_step_clock and sliced on directly by the STEP grid
    // fallback, inherits the error straight from here. 0 when stopped.
    float step_samples() const {
        return _phase_inc > 0.0
            ? static_cast<float>(1.0 / (_phase_inc * (1.0 + double(_ev_rate))
                                        * double(_steps)))
            : 0.f;
    }
    float phase_eff() const;                  // audible phase = (_phase + EVOLVE offset), wrapped
    float target() const { return _target; }  // pre-smooth, pre-range held value
    // The held phrase value times RANGE, BEFORE SMOOTH. ZAP picks its sound
    // from it: at the fire the slew has not arrived yet, and the smoothed
    // output names the wrong slot on 44-45 % of the hits (measured
    // 2026-12-22 at SMOOTH 0.3, 0.6 and 0.97).
    float ranged_target() const { return _ranged(_target); }

    void reset(float phase = 0.f);

    // --- M4 center hooks ---
    void set_shape_offset(float o) { _shape_offset = o; }  // DRIFT bank-wide shape tap
    void kick(float dphase, float dshape);                 // SPOT: phase jump + decaying shape
    void settle();                                         // panic: glide EVOLVE + kick to 0

    // --- STEP follower mode (spec 2026-07-25 mod-lane-step-grid-lock) ---
    //
    // In STEP a texture lane owns no clock. Instead of integrating a phase it
    // is told where the deck is: `deck_step` is the cumulative count of steps
    // the master lane has entered, `frac` where the deck currently sits inside
    // its step. This lane's position is (deck_step + offset) mod _steps plus
    // that fraction.
    //
    // That is not a cheaper way to stay aligned, it is the only exact one.
    // Five phasors at the same nominal rate still round differently
    // depending on how large their phase gets, so lanes with different cycle
    // lengths drift apart -- a measurement once quoted here as ~2 samples
    // per 3000-sample step (a full step of slip in about 90 seconds) between
    // an 8-slot and a 16-slot lane, taken while `_phase` was `float`. It
    // predates `_phase`/`_phase_inc` moving to `double` (`e449bf4`) and has
    // not been re-measured since, so that number no longer applies and is
    // dropped rather than restated. One integer count and one shared
    // fraction cannot drift at all, which is the reason this mode exists
    // regardless of the phasors' width.
    //
    // Returns the post-range output, exactly like tick() does for FLOW.
    //
    // `shuffle` is the amount to build this lane's grid with -- NOT this
    // lane's own _shuffle_latched. In STEP a follower owns no clock: its
    // boundary times come entirely from the deck, so its slot-to-phase
    // mapping must use the same amount the deck's own phase (and `frac`,
    // which was measured against that phase) was built from, or the mapping
    // and `frac` disagree -- the mismatch this signature exists to prevent.
    // The caller passes the PITCH lane's shuffle_latched() (super_modulator.cpp).
    float follow(int32_t deck_step, float frac, float shuffle);
    // SPOT in STEP: shift this lane by `n` whole slots. The offset persists
    // and is exact; the new slot fires at the next follow() call, which is the
    // audible stumble. No rounding or parity care is needed -- boundary times
    // come from the deck, never from this lane's own warp. A draw that rounds
    // to n == 0 is common (SPOT's dphase can round to zero slots on a short
    // lane) and is a shape kick and nothing more, the same as a near-zero
    // dphase reaching kick() in FLOW: dshape still applies, but there is no
    // new slot to fire at the next follow().
    void  nudge_slots(int n, float dshape);

private:
    void  _update_slew();
    void  _update_inc();            // step-clock: inc = rate/sr * (STEP ? 8/steps : 1)
    void  _enter_step(int step, bool latch_now = false);
    // follow()'s boundary position in grid slots: the slot index, or a quarter
    // slot past it on a two-slot lane.
    float _boundary_pos(int slot, int slots) const;
    void  _on_boundary();
    void  _wrap_events();           // regen/EVOLVE/groove events at a cycle wrap
    float _compute_raw() const;
    int   _sh_slot() const;         // which _seq slot the S&H end reads now
    // The S&H slot this lane occupies now. NOT _sh_slot() above -- that one
    // is the SHAPE lookup's _seq slot and has nothing to do with this.
    int   _hold_slot() const;
    void  _latch_stepped(float out);
    void  _mutate_slot(int slot);   // GROW: variation dice + pitch walk on a fired step
    void  _fill_walk();             // deterministic contour-walk prefill (non-melodic lanes)
    bool  _effective_gate(int slot) const;  // melodic: groove rank < DENSE depth; else all-true
    // "this lane is running the FLOW melody engine right now"
    bool _flow_melody_on() const { return _melodic && !_step_mode && _flow_melody; }
    // "this lane runs the melody system at all" (STEP or FLOW melody). NOT
    // named melody(): it would sit next to set_melodic/_melodic and read as a
    // getter for the flag, which is the naming collision spotykach-gotchas
    // records for set_depth.
    bool _melody_engine_on() const { return _melodic && (_step_mode || _flow_melody); }
    // "this lane carries composed notes", i.e. the deck runs a note engine.
    // NAMING TRAP: _flow_melody reads as "FLOW melody is on" and is not that.
    // Part pushes it from the engine id at parts/part.cpp:43 and :441 --
    // `_engine_id != ENGINE_SAMPLER && != ENGINE_BBD` -- in BOTH modes, so it
    // is an engine-class flag. Gating on it rather than on _melody_engine_on()
    // is what keeps this out of a BBD deck's PITCH lane, which is the delay
    // clock and not a note, and the owner ruled for that trade 2026-08-07.
    // NOT the kBbdFlowRangeMax cap, which an earlier version of this comment
    // claimed: that cap lived in the terrain layer, applied in FLOW only, and
    // so never ran in STEP -- the one mode where the two candidate guards
    // differ. Measured over 400 masters while that layer still existed: all
    // 35 BBD decks drawn in STEP carried RANGE above the cap, up to 0.7266
    // against a cap of 0.0083. The layer was deleted 2026-08-14; the cap's
    // by-ear rationale survives in docs/attic/taste-by-ear-notes.md, "The BBD
    // flow bend budget".
    bool _note_lane() const { return _melodic && _flow_melody; }
    bool _evolving() const { return _evo && _melody_engine_on(); }
    // The RANGE law at this lane's output (spec 2026-10-26 pitch-range-law,
    // 4.1): a width around the base on a note lane, the amplitude law
    // everywhere else. Gated on the engine class above, for the reasons given
    // there; all three output sites (follow, process, tick) go through it.
    float _ranged(float v) const;
    void _prime_floors() { _since_fire = _note_min_samples;
                           _since_phrase = _phrase_min_samples; }
    int   _groove_k() const;              // DENSE -> how many ranked cell notes play
    void  _renew_units();           // RENEW (melodic/STEP): per-unit dice regeneration
    void  _renew_walk();            // RENEW (non-melodic): dice-gated whole-walk regen
    void  _mutate_groove(bool renew_side);  // VARIATION outer zone: rhythm dice (wrap only)
    void  _start_note(int slot);    // groove: set _note_hold (tie-capped) on fire
    int   _effective_length() const;
    // process()'s STEP step: shuffle_step_index(phase, _steps,
    // _shuffle_latched), searched only when the phase has left the last
    // result's interval or the grid changed (fault R4: the search cost ~270
    // cycles per sample on the board, for a step that changes a few times a
    // second). The result is a pure function of (phase, steps, shuffle) --
    // the search returns the one interval [b(i), b(i+1)) holding the phase,
    // with the outer edges open -- so nothing has to invalidate the cache
    // but its own key.
    int _grid_step(float phase) {
        if (_grid_cache_on && _steps == _grid_steps && _shuffle_latched == _grid_shuffle &&
            phase >= _grid_lo && phase < _grid_hi)
            return _grid_cur;
        return _grid_search(phase);
    }
    // The same step for a caller that holds a likely answer and does not need
    // the cache rebuilt: set_step's re-slot. The texture lanes' STEP path
    // never asks _grid_step, so their cache is cold at every re-slot (fault
    // R4: 0 hits in 1 600 on the noon patch), while _cur_step already is the
    // searched step in 93 % of them. shuffle_step_index_near tests the guess
    // and searches only when it misses.
    int _grid_step_near(float phase, int guess) const {
        if (_grid_cache_on && _steps == _grid_steps && _shuffle_latched == _grid_shuffle &&
            phase >= _grid_lo && phase < _grid_hi)
            return _grid_cur;
        return shuffle_step_index_near(phase, _steps, _shuffle_latched, guess);
    }
    int  _grid_search(float phase);
    void  _generate_pattern_a();
    void  _derive_pattern_b();
    void  _apply_pending_song_work();
    void  _apply_preroll_work();
    void  _advance_song();
    void  _evolve_outgoing_pattern();
    void  _clear_fresh_phrase_state();
    MelodyPattern& _active_pattern() {
        return _song.patterns[_song.active_pattern & 1u];
    }
    const MelodyPattern& _active_pattern() const {
        return _song.patterns[_song.active_pattern & 1u];
    }

    Rng     _rng;
    OnePole _slew;
    OnePole _slew_tick;          // tick-rate twin of _slew; a lane is driven by
                                 // exactly ONE path, so the twin's state never
                                 // fights the per-sample instance

#ifdef SPKY_TESTING
    // The value this lane last EMITTED, whichever smoother produced it.
    // Reading _slew.value() instead would be wrong for every lane driven by
    // tick() -- which is the four texture lanes in FLOW -- because tick()
    // writes _slew_tick and leaves _slew at its init value. Written only
    // under SPKY_TESTING: the per-sample path sits inside a block budget
    // currently near 96%, and a test accessor does not get to spend it.
    float _last_out = 0.f;
#endif

    float _sr = 48000.f;
    // The phase accumulator is double, and so is its increment (spec
    // 2026-08-12 modulation-pace). LANE_PITCH adds _phase_inc once per sample:
    // in float, an increment below half an ulp of the current binade rounds
    // away entirely and the lane FREEZES -- measured stalls at phase 0.50 for
    // 0.00125 Hz and 0.25 for 0.000625 Hz, with a band just above where every
    // add rounds up to a full ulp and the lane runs fast (0.0025 Hz was 7%
    // fast). kRateFreeMin is 0.02 Hz, so float left only ~14x of margin and
    // PACE x1/32 spends all of it. tick()'s process_window_end shadow is part
    // of this accumulator and moves with it -- see lane.cpp.
    double _phase = 0.0;
    double _phase_inc = 0.0;
    ZapEvolve* _evo = nullptr;   // see set_evolver(); here it needs no padding
    float _rate_hz = 0.f;
    float _shape = 0.f;
    float _range = 1.f;
    float _smooth = 0.f;
    float _variation = 0.f;

    // Four flags in one word: test_song_form.cpp holds this lane to a budget.
    bool  _step_mode = false;
    bool  _fixed_slew = false;
    bool  _follow_armed  = false;   // see _follow_pos below
    bool  _follow_jumped = false;
    int   _steps = 8;
    float _shuffle_target = 0.f;
    float _shuffle_latched = 0.f;

    int   _cur_step = -1;
    // _grid_step()'s cache: the grid it was built on (_grid_steps 0 = empty,
    // _steps is never below 1), the step found and its interval. 16 bits
    // for the two counts keep the cache inside test_song_form.cpp's lane
    // budget; a STEPS beyond int16 never matches its key, so it only
    // searches every sample. The test switches are class-wide for the same
    // reason: a per-lane flag would cost the budget a padded word.
    int16_t _grid_steps = 0;
    int16_t _grid_cur = 0;
    float   _grid_shuffle = 0.f;
    float   _grid_lo = 0.f, _grid_hi = 0.f;
#ifdef SPKY_TESTING
    static inline bool     _grid_cache_on = true;
    static inline uint32_t _grid_searches = 0;
#else
    static constexpr bool _grid_cache_on = true;
#endif
    static constexpr int kSeqSlots = 32;
    // The free mode owns its phrase length. It cannot come from STEPS: Fireflow
    // spends STEPS == 0 on the mode switch (Fireflow.cpp:892-893) and set_step
    // clamps that to 1, while a caller that sets mode and count independently
    // -- the render host's set_step action, and engine/param_table.h's own
    // P_STEPS range -- pushes 2..16 in both modes, so STEPS would mean two
    // different things. It also cannot be made variable: generate_phrase
    // fills only [0, n) (phrase_gen.h:165-200) and pitch[32] is zero-init, so a
    // length that grows past the generated one plays the root instead of a note.
    static constexpr int kFlowPhraseSlots = 8;
    // Note-rate floor. A boundary arriving sooner than this after the last fire
    // HOLDS instead of firing, so the rate decimates to the floor rather than
    // falling off a cliff, and DENSITY keeps its full effect everywhere below
    // the ceiling. 60 ms is ~16 notes/s -- above anything ambient, below
    // anything that reads as a buzz. SET BY ARITHMETIC, then CONFIRMED BY EAR
    // (owner, 2026-08-13, against flow_melody.wav) -- the arithmetic above is
    // where the value came from, not an open question.
    static constexpr float kFlowNoteMinS = 0.060f;
    // Melody-mode slew ceiling, as a fraction of the slot interval: a note
    // reaches 1 - e^(-1/0.35) ~= 94 % of its target inside its own slot. This
    // is the MINIMUM needed for a melody to be heard as notes rather than a
    // wobble; everything else about SMOOTH belongs to the SHAPE/SMOOTH rework.
    // SET BY ARITHMETIC, then CONFIRMED BY EAR (owner, 2026-08-13).
    static constexpr float kFlowSlewFrac = 0.35f;
    SongForm _song;
    bool      _melodic   = false;
    bool      _flow_melody = false;
    bool      _melodic_at_init = false;
    uint32_t  _phrase_builds = 0;   // see phrase_builds()
    float     _density   = 1.f;
    float _target = 0.f;     // pre-smooth held value
    float _stepped_out  = 0.f;   // S&H twin of the return value
    int   _sh_prev_slot = -1;    // -1 arms the first call to latch
    bool  _fired = false;
    bool  _wrapped = false;
    bool  _frozen = false;
    // _phase_inc is derived from the CURRENT _rate_hz, _steps, _step_mode and
    // _sr. Cleared by init() (which may bring a new _sr), set by _update_inc():
    // until then set_rate_hz and set_step must take the full path.
    bool  _inc_applied = false;
#ifdef SPKY_TESTING
    uint32_t _wraps = 0;   // real wrap count; see wrap_count_for_test() above
    uint32_t _slew_updates = 0;     // see slew_update_count_for_test()
    bool     _skip_unchanged = true;
#else
    static constexpr bool _skip_unchanged = true;
#endif
    int   _note_age  = 0;    // steps since the current note fired
    int   _note_hold = 0;    // composed note length (capped at the next note)
    float _note_accent = 0.f;   // groove rank of the running note, normalized

    // Samples since the last fire / the last phrase event, for the two floors.
    // Primed rather than zeroed at init/reset/mode entry -- at 0 the floor
    // would swallow the first note of every phrase start, including RST's.
    int _since_fire   = 0;
    int _since_phrase = 0;
    int _note_min_samples   = 0;   // kFlowNoteMinS * _sr, cached at init
    int _phrase_min_samples = 0;   // kFlowPhraseSlots * _note_min_samples

    float _ev_phase = 0.f;   // EVOLVE random-walk offsets: shape / phase / rate (Task 7)
    float _ev_shape = 0.f;
    float _ev_rate  = 0.f;
    float _slew_ev_rate = 0.f;   // the _ev_rate _update_slew last read; see refresh_slew()

    // M4 center hooks
    float _shape_offset = 0.f;   // DRIFT shape tap (set per control tick)
    float _kick_shape   = 0.f;   // SPOT shape offset, decays with _kick_coef
    float _kick_coef    = 1.f;   // per-sample decay for _kick_shape (tau ~ 1.5 s)
    int   _settle_ctr   = 0;     // >0: gliding EVOLVE walks + kick to 0
    float _settle_coef  = 1.f;   // per-sample settle glide (tau ~ 0.3 s)
    float _kick_coef_tick   = 1.f;   // _kick_coef ^ kTickInterval
    float _settle_coef_tick = 1.f;   // _settle_coef ^ kTickInterval

    // Follower state. _follow_pos is the last absolute position this lane was
    // advanced to (deck count + offset), _follow_armed false until the first
    // follow() call after init/reset/STEP entry so that entering STEP does not
    // replay history. _follow_jumped makes a nudge audible on the next call
    // even when no deck step has elapsed.
    int32_t _follow_pos    = 0;
    int32_t _follow_offset = 0;
};

} // namespace spky
