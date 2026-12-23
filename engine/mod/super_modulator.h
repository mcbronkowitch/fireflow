#pragma once
#include <array>
#include <cmath>
#include <cstdint>
#include "mod/lane.h"
#include "mod/lane_id.h"
#include "mod/divisions.h"
#include "mod/lane_len.h"
#include "mod/rhythm_view.h"
#include "util/math.h"
#include "util/probe_mark.h"

namespace spky {

// One performable macro surface driving five independent lanes at fixed
// musical ratios of the master RATE. The PITCH lane leads (rate x1).
class SuperModulator {
public:
    void init(float sample_rate, uint32_t seed_base);

    // Unchanged-value early-outs (2026-10-09, task 9a of the shared control
    // law): every host pushes these on every control tick, and each full pass
    // rebuilds all five lanes' slews -- 85 % of a law tick in the desktop
    // probe, and on the coupon the tick was 9x over its budget. Skipping is exact because every input the retiming
    // chain reads has its own setter that recomputes on change (_bpm, _pace,
    // _rate_norm, _synced, _tide_norm, _step_on/_deck_steps here; the
    // COUPLE/DRIFT scales through set_rate_scale), except the lanes' _ev_rate,
    // which refresh_slew() owes. _update_rate has run since init(), so these
    // three need no "never set" guard; the tide and step paths do (below).
    void set_tempo_bpm(float bpm)  {
        if (_skip_unchanged && same_bits(bpm, _bpm)) { _refresh_slews(); return; }
        _bpm = bpm; _update_rate();
    }
    // The global modulation time-stretch. Multiplies _base_hz in BOTH branches
    // of _update_rate -- synced via division_hz, free via free_hz -- because
    // free mode never reads _bpm and would otherwise ignore PACE entirely.
    void set_pace(float mult)      {
        if (_skip_unchanged && same_bits(mult, _pace)) { _refresh_slews(); return; }
        _pace = mult; _update_rate();
    }
    void set_rate(float norm)      {
        if (_skip_unchanged && same_bits(norm, _rate_norm)) { _refresh_slews(); return; }
        _rate_norm = norm; _update_rate();
    }
    void set_synced(bool on)       {
        if (_skip_unchanged && _tide_applied && on == _synced) { _refresh_slews(); return; }
        _synced = on; _update_tide(); _update_rate();
    }
    void set_tide(float norm);     // 0..1 texture-lane rate scale; 0.5 = neutral
    float tide_mult() const { return _tide_mult; }
    // Der zuletzt gesetzte RATE-Knopfwert, 0..1. Kein Testsonderweg, sondern
    // ein echter Observer wie tide_mult() darueber: die Firmware-Shell bildet
    // Mux-Kanaele auf Setter ab (shell/controls.cpp), und diese Abbildung
    // gehoert auf dem Host geprueft, bevor ein Poti daran haengt. Ohne
    // Lese-Zugriff waere sie nur auf der Hardware nachweisbar.
    float rate() const { return _rate_norm; }
    void set_shape(float s);
    void set_density(float d) { _lanes[LANE_PITCH].set_density(d); }
    // PITCH lane only, exactly like set_density: the texture lanes have no
    // melody and no phrase.
    void set_flow_melody(bool on) { _lanes[LANE_PITCH].set_flow_melody(on); }
    // ZAP's developing rhythm, see ModLane::set_evolver.
    void set_evolver(ZapEvolve* e) { _lanes[LANE_PITCH].set_evolver(e); }
    void set_smooth(float s);
    void set_range(float r);
    void set_variation(float v);
    void set_shuffle(float amount);
    void set_step(bool on, int steps);
    bool step_mode()  const { return _step_on; }
    int  deck_steps() const { return _deck_steps; }
    void set_fixed_slew(bool on);
    void set_form(Principle form) { _lanes[LANE_PITCH].set_form(form); }
    void set_song(SongMode song) { _lanes[LANE_PITCH].set_song(song); }
    Principle form() const { return _lanes[LANE_PITCH].form(); }
    SongMode song() const { return _lanes[LANE_PITCH].song(); }
    // Ordinary observer, not a test-only path -- see Instrument::active_pattern.
    uint8_t active_pattern() const { return _lanes[LANE_PITCH].active_pattern(); }
    void set_principle(Principle p) { set_form(p); }
    void new_phrase() { _lanes[LANE_PITCH].new_phrase(); }
    // RESET's song restart: phrase 0, first pattern. See ModLane::restart_song.
    void restart_song() { _lanes[LANE_PITCH].restart_song(); }
    // How often the PITCH lane has rebuilt its phrase from scratch -- see
    // ModLane::phrase_builds. Part's song offset latches when it moves.
    uint32_t pitch_phrase_builds() const { return _lanes[LANE_PITCH].phrase_builds(); }
#ifdef SPKY_TESTING
    uint32_t song_position_for_test() const {
        return _lanes[LANE_PITCH].song_position();
    }
    uint32_t lane_slew_updates_for_test(int i) const {
        return _lanes[i].slew_update_count_for_test();
    }
    // false restores the full path in every setter, lanes included: the
    // reference side of the early-outs' bit-identity gate.
    void set_skip_unchanged_for_test(bool on) {
        _skip_unchanged = on;
        for (auto& l : _lanes) l.set_skip_unchanged_for_test(on);
    }
    uint8_t active_pattern_for_test() const {
        return active_pattern();
    }
    float   lane_rate_hz_for_test(int i) const { return _lanes[i].rate_hz_for_test(); }
    float lane_last_out_for_test(int i) const { return _lanes[i].last_out_for_test(); }
    // Real motion, not the commanded rate -- see ModLane::wrap_count_for_test.
    uint32_t lane_wraps_for_test(int i)  const { return _lanes[i].wrap_count_for_test(); }
    // The fractional remainder of the current cycle. phase() is already
    // public and unguarded on ModLane (used outside SPKY_TESTING too); this
    // just extends the existing lane_rate_hz_for_test-style pass-through so
    // a caller outside the engine can fold it together with
    // lane_wraps_for_test into a continuous "turns" count.
    float   lane_phase_for_test(int i)   const { return _lanes[i].phase(); }
    int     lane_slots_for_test(int i)   const { return _lanes[i].steps(); }
    // Phrase-length pair for the melody engine's cross-mode invariant --
    // see ModLane::effective_length_for_test.
    int lane_effective_length_for_test(int i) const {
        return _lanes[i].effective_length_for_test();
    }
    int lane_pattern_groove_len_for_test(int i) const {
        return _lanes[i].pattern_groove_len_for_test();
    }
    int32_t deck_step_for_test()         const { return _deck_step; }
    // The amount PITCH's own phase (and so the deck's follow fraction) was
    // actually built from -- the reference a follower's phase must be
    // measured against, per shuffle_latched()'s contract (lane.h).
    float   pitch_shuffle_latched_for_test() const {
        return _lanes[LANE_PITCH].shuffle_latched();
    }
    // Whether the PITCH lane is currently a NOTE lane, i.e. whether the
    // melodic phrase machinery reaches it. Part derives this from the engine
    // id ("not SAMPLER and not BBD", part.cpp), so an engine added to that
    // exclusion list silently loses FORM, SONG and the phrase -- with nothing
    // to observe it. feed G3 is what observes it.
    bool pitch_lane_is_note_lane_for_test() const {
        return _lanes[LANE_PITCH].note_lane_for_test();
    }
#endif
    bool pitch_gate() const { return _lanes[LANE_PITCH].gate_state(); }
    bool pitch_sustain() const { return _lanes[LANE_PITCH].note_sustain(); }
    // Slice-groove side channel (spec 2026-07-22), master/PITCH lane only.
    int   pitch_cur_step()     const { return _lanes[LANE_PITCH].cur_step(); }
    int   pitch_steps()        const { return _lanes[LANE_PITCH].steps(); }
    float pitch_note_accent()  const { return _lanes[LANE_PITCH].note_accent(); }
    int   pitch_step_at_phase(float phase) const {
        return _lanes[LANE_PITCH].step_at_phase(phase);
    }
    float pitch_step_samples() const { return _lanes[LANE_PITCH].step_samples(); }
    // The running step's phrase value times RANGE, before SMOOTH (ZAP's slot).
    float pitch_phrase_value() const { return _lanes[LANE_PITCH].ranged_target(); }

    // Advance all lanes one sample. The parameters exist only in the callback
    // profile's build (util/probe_mark.h, fault R4): Part::process forwards
    // its stamp clock and slots. Same mangled-name reason as
    // PartFx::process: shell/itcm_hot.ld lists the plain name, so the probe
    // build keeps it through an asm label (GNU toolchains only).
    void process(SPKY_PROBE_MOD_PARAMS)
#if defined(SPKY_PROBE_MARKS) && defined(__GNUC__) && !defined(_MSC_VER)
        __asm__("_ZN4spky14SuperModulator7processEv")
#endif
        ;

    float lane_output(int i) const { return _out[i]; }
    // The S&H twin of lane_output, on the same frozen frame. Reading
    // _lanes[i].stepped_output() directly would bypass the 96-sample raster
    // _out exists to enforce -- see the comment on process().
    float lane_output_stepped(int i) const { return _out_stepped[i]; }
    bool  lane_fired(int i)  const { return _lanes[i].fired(); }
    // Observers for the firmware callback profile (shell/cb_profile.cpp), read
    // once per block: a changed phrase index or step says what the lane did.
    uint32_t lane_song_position(int i) const { return _lanes[i].song_position(); }
    int      lane_cur_step(int i)      const { return _lanes[i].cur_step(); }
    bool  lane_frozen(int i) const { return _lanes[i].frozen(); }
    float lane_phase(int i)  const { return _lanes[i].phase(); }
    float pitch_phase()      const { return _lanes[LANE_PITCH].phase(); }
    float pitch_phase_eff()  const { return _lanes[LANE_PITCH].phase_eff(); }  // audible pitch phase
    float master_hz()        const { return _master_hz; }

    // --- M4 center hooks ---
    void set_rate_scale(float pitch_s, float mod_s) {
        _pitch_scale = pitch_s; _mod_scale = mod_s; _apply_rate();
    }
    float pitch_scale() const { return _pitch_scale; }
    float mod_scale()   const { return _mod_scale; }
    void set_shape_offset(float o){ for (auto& l : _lanes) l.set_shape_offset(o); }
    void spot(Rng& rng);          // per-lane SPOT kicks (skips the PITCH lane)
    void settle()                { for (auto& l : _lanes) l.settle(); }
    // RST bar resync: all lanes restart at phase 0, so the loops land ON the
    // fresh downbeat instead of being dragged onto it by the grid servo.
    // The PITCH lane restarts on the very next sample (per-sample path). The
    // texture lanes only restart at their next 96-sample tick() call, up to
    // ~2 ms later; an off-grid RST leaves texture lane-time up to 95 samples
    // ahead of the reset pitch lane until that tick -- same accepted-
    // asymmetry class as the engine-swap case (see the spec's "Accepted
    // asymmetry" and part.h).
    // Resets every lane's phase AND this object's own onset-gap ring (moved
    // up from ModLane -- see the ring's declaration below): ModLane::reset()
    // no longer clears any rhythm state of its own, so the ring's reset must
    // happen here alongside it, the same way it used to happen inside
    // ModLane::reset() for every lane (even though only LANE_PITCH's ring
    // was ever read).
    //
    // `age` back-dates the reset (spec 2026-10-19 clock-and-reset-jacks §6, a
    // RESET just after a clock edge): each lane lands where it would stand
    // `age` samples after phase 0 at its own current increment. age == 0 is
    // the plain RST above, phase exactly 0.
    void reset_phases(uint32_t age = 0) {
        for (auto& l : _lanes) {
            const double ph = l.phase_step() * static_cast<double>(age);
            l.reset(age ? static_cast<float>(ph - std::floor(ph)) : 0.f);
        }
        // Every follower derives its slot from THIS counter, not from any
        // state ModLane::reset() clears -- resetting the lanes without also
        // resetting the deck clock leaves each texture lane re-arming at
        // slot_of(_deck_step, slots) on its next follow(), an arbitrary slot
        // that depends on how long the deck had been running, while PITCH
        // restarts at phase 0. RST is the resync gesture for the whole
        // deck's clock, not just the lanes' own state. A back-dated reset can
        // land PITCH past its first step; the deck clock starts on that step,
        // or every follower sits behind the melody until the next reset.
        _deck_step = (_step_on && age)
            ? _lanes[LANE_PITCH].step_at_phase(_lanes[LANE_PITCH].phase()) : 0;
        _last_pitch_step = -1;
        _since_onset = 0;
        _onsets = 0;
        _gap[0] = _gap[1] = 0;
        _rhythm = RhythmView{};
    }
    // STEP-Einstiegs-Snap (spec 2026-07-23 sampler-performance-fixes): setzt
    // NUR die PITCH-Lane auf eine gegebene Phase. Bewusst nicht reset_phases:
    // das ist die RST-Geste und setzt alle fuenf Lanes -- ein Sprung in den
    // Texturlanes waere ein hoerbarer Ruck in Filter und Pan, der dem
    // Rhythmus nicht hilft.
    //
    // Der Onset-Gap-Ring wird mitgenullt, dieselbe Kopplung, auf der
    // reset_phases oben besteht: nach einem Phasensprung misst der erste
    // Onset sonst einen Abstand, den es nie gab. Das Nullen hier setzt
    // _rhythm.valid auf false (super_modulator.cpp, _onsets >= 3).
    //
    // Bis zur BBD-Neufassung von FLUX
    // (docs/superpowers/plans/2026-07-27-flux-bbd-delay.md, Task 6) steuerte
    // dieser Rhythmus-Blick ueber Instrument die FX-Abgriffe des ANDEREN
    // Decks: derive_offsets (taps.cpp) las ein ungueltiges RhythmView als
    // kMuted auf beiden Taps, das andere Deck verlor also seine beiden
    // Tape-Abgriffe, bis das snappende Deck erneut drei Onsets gezaehlt
    // hatte. Diese Tap-Bank ist inzwischen entfernt -- eine BBD hat keinen
    // Lesezeiger, also widersprach die Tap-Bank dem Modell, das sie
    // fuettern sollte, nicht nur ihrem Budget. `rhythm()` hat heute wieder
    // einen FX-Konsumenten: THIN liest diesen Ring ueber Instrument's
    // Kontroll-Tick und fuettert damit die FLUX des ANDEREN Decks -- als
    // Repeat-Muster, nicht mehr als Position wie bei der alten Tap-Bank.
    //
    // Das Nullen hier bleibt trotzdem richtig, unabhaengig von diesem
    // Konsumenten: reset_phases loescht denselben Ring auf dieselbe Weise,
    // RST traegt also schon denselben Preis eines Phasensprungs, und ein
    // kuenftiger Cross-Deck-Konsument von rhythm() faende sonst denselben
    // unechten Onset vor. Ob dieser Preis bleibt, ist eine offene
    // Entscheidung des Autors, keine, die dieser Kommentar trifft.
    void snap_pitch_phase(float ph) {
        _lanes[LANE_PITCH].reset(ph);
        // ModLane::reset() leaves _cur_step at -1; without also resetting
        // this, the deck-step counter in process() reads the next real step
        // change as an extra elapsed step (cs != _last_pitch_step with
        // _last_pitch_step >= 0 still holding its pre-snap value) and
        // rotates every follower by one phantom slot it never actually
        // crossed.
        _last_pitch_step = -1;
        _since_onset = 0;
        _onsets = 0;
        _gap[0] = _gap[1] = 0;
        _rhythm = RhythmView{};
    }
    float base_hz()   const { return _base_hz; }   // rate before COUPLE/DRIFT scale
    bool  synced()    const { return _synced; }
    int   division()  const { return division_index(_rate_norm); }
    // Step-clock factor of the pitch/master lane (8/steps in STEP, 1 in FLOW):
    // the grid servo scales its transport target by this (spec 2026-07-17).
    float clock_scale() const { return _lanes[LANE_PITCH].clock_scale(); }
    // The master lane's rhythm. Fed the FX tap bank before it was deleted (a
    // BBD has no read pointer, docs/superpowers/plans/2026-07-27-flux-bbd-delay.md
    // Task 6); THIN is its current FX consumer: Instrument's control tick reads
    // this deck's rhythm
    // through this accessor and feeds it to the SIBLING deck's
    // `Flux::set_rhythm` (see the longer comment on engine/instrument.h's
    // rhythm(int p)). Also read directly by tests.
    const RhythmView& rhythm() const { return _rhythm; }

private:
    void _update_rate();
    void _apply_rate();
    void _update_tide();
    void _apply_steps();
    void _refresh_slews() { for (auto& l : _lanes) l.refresh_slew(); }

    // "Never set" guards for the early-outs: init() runs _update_rate but
    // neither _update_tide nor _apply_steps, so until each has run once the
    // stored _synced/_tide_norm and _step_on/_deck_steps are defaults that
    // _tide_mult and the lanes were never derived from. Cleared by init(), so
    // the first push after a (re-)init always takes the full path.
    bool _tide_applied  = false;   // _update_tide() has run since init()
    bool _steps_applied = false;   // _apply_steps() has run since init()
#ifdef SPKY_TESTING
    bool _skip_unchanged = true;
#else
    static constexpr bool _skip_unchanged = true;
#endif

    std::array<ModLane, LANE_COUNT> _lanes;
    std::array<float, LANE_COUNT>   _out {};
    std::array<float, LANE_COUNT>   _out_stepped {};

    float    _sr = 48000.f;
    float    _bpm = 120.f;
    float    _pace = 1.f;
    float    _rate_norm = 0.5f;
    bool     _synced = false;
    bool    _step_on    = false;   // the deck's STEP flag; drives the grid lock
    int     _deck_steps = 8;       // the phrase length; PITCH's slot count
    // The deck's own clock, in whole steps. This integer is what makes the
    // grid exact: every follower derives its slot from it, so no float
    // rounding can put two lanes on different boundaries. int32_t is ample
    // for how long this can actually run continuously. steps/s is always
    // 8 x master_hz regardless of STEPS (clock_scale() = 8/steps cancels
    // the step count back out -- lane.h), so the bound is on master_hz, and
    // the worst case is SYNC, not FREE: FREE tops out at kRateFreeMax (30 Hz,
    // divisions.h), but SYNC's fastest division, "1/32", has cpb = 8
    // (divisions.h) and its Hz scales with tempo, and the external-clock path
    // accepts BPM up to 400 (host/vcv/src/Fireflow.cpp), well past the 240
    // BPM the TEMPO knob alone reaches. That puts the true fastest rate at
    // 8 x (400/60 x 8) ~= 427 steps/s. INT32_MAX / 427 is about 58 days; at a
    // musical 8 steps/s it's still 8.5 years. That is a "practically never"
    // bound, not a "and it's fine if it does" one -- signed overflow is UB in
    // C++, not the graceful wraparound this comment used to imply. int32_t is
    // still the right choice: this engine ships on a Cortex-M7, where 64-bit
    // arithmetic is not free.
    int32_t _deck_step       = 0;
    int     _last_pitch_step = -1;
    float    _pitch_scale = 1.f;   // COUPLE/DRIFT on the melody clock
    float    _mod_scale   = 1.f;   // COUPLE/DRIFT on the texture lanes
    float    _master_hz = 1.f;
    float    _base_hz    = 1.f;   // rate from knob/sync, before rate_scale
    float    _tide_norm = 0.5f;   // TIDE knob position (0..1)
    float    _tide_mult = 1.f;    // effective factor: ladder rung or free curve
    int      _tick_ctr = 0;        // texture-lane raster; 0 = tick on next process()

    // Onset-gap ring for the PITCH lane only. Was 5 copies (one per lane) on
    // ModLane -- 28 bytes each, 10 total across both parts' lanes, of which
    // 9 were never read (only LANE_PITCH's rhythm ever reaches rhythm(),
    // above). Moved up here: this is also the object that actually knows
    // which lane is the master, so it is the structurally right owner, not
    // just a cheaper one.
    //
    // _since_onset counts samples since the last gated boundary; _gap holds
    // the last two completed gaps, most recent first; _onsets saturates at 3
    // (the count that makes two gaps real). _rhythm is the snapshot
    // consumers see, latched from the ring at a wrap. Fed from
    // _lanes[LANE_PITCH].wrapped()/.fired() in process() -- see there for
    // the load-bearing latch-then-record order this mirrors from ModLane's
    // old _wrap_events()-before-_on_boundary() sequence.
    static constexpr int32_t kSinceOnsetMax = 1 << 24;   // ~5.8 min @ 48 kHz
    int32_t    _since_onset = 0;
    int32_t    _gap[2] = { 0, 0 };
    int        _onsets = 0;
    RhythmView _rhythm;
};

} // namespace spky
