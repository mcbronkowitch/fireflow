#pragma once
#include <array>
#include <cstddef>
#include <cmath>
#include "parts/part.h"
#include "mod/lane_id.h"
#include "fx/reverb.h"
#include "fx/limiter.h"
#include "center/center.h"
#include "util/onepole.h"
#include "sampler/sampler_engine.h"

namespace spky {

enum PartId { PART_A = 0, PART_B = 1, PART_COUNT = 2 };

// FX memory injected by the host (spec "No heap"): one echo buffer of
// Flux::kMaxSamples floats per part, and storage for the one shared reverb.
// Desktop: static arrays / static object. Daisy (M6): SDRAM.
struct FxMem {
    float* echo[PART_COUNT][2] = {};
    AmbientReverb* reverb = nullptr;
    // M5 texture deck: one stereo record buffer per part. Spec sizing is
    // 42 s at 48 kHz (~16 MB/part) -- hosts allocate on the heap (desktop,
    // Rack) or in SDRAM (M6). nullptr -> that part's sampler runs silent.
    SampleBuffer::Frame* sampler_buf[PART_COUNT] = {};
    size_t sampler_frames = 0;
    // The BBD part engine's two lines per deck (spec 2026-07-31 §5.7). Sized
    // BbdEngine::kCells floats each = 32 KB per line, 128 KB for the
    // instrument. SDRAM on the Seed, static or heap on the desktop.
    // nullptr -> that deck's BBD engine runs silent.
    //
    float* bbd[PART_COUNT][2] = {};
    // The ZAP part engine's GLTCH ring, one block of zap_cells floats per deck,
    // a power of two (zap_cfg::kGlitchCells is what the hosts pass, 1 MB).
    // SDRAM on the Seed. nullptr -> GLTCH does nothing on that deck; ZAP
    // itself plays.
    float* zap[PART_COUNT] = {};
    size_t zap_cells = 0;
    // The REC snap's ring per part (spec 2026-11-07-sampler-records-other-
    // deck-on-the-bar §4.2): the deck's last input frames, which the delayed
    // writer records from. nullptr -> no ring, and the snap stays off.
    SampleBuffer::Frame* rec_ring[PART_COUNT] = {};
    size_t rec_ring_frames = 0;
};

static_assert(BbdEngine::kCells == bbd_tuning::kMaxStages / 2,
              "BBD engine storage is one cell per two physical stages");

// The complete public API. No hardware type crosses this boundary; the same
// object is driven by the desktop render host and (later) the firmware shell.
class Instrument {
public:
    void init(float sample_rate);                    // engine only, no FX chain
    void init(float sample_rate, const FxMem& mem);  // full FX chain
    void set_tempo_bpm(float bpm);
    // PACE (spec 2026-08-12 modulation-pace). Guards ONLY non-finite input --
    // NOT positivity, unlike set_tempo_bpm's guard on `bpm`. norm == 0.f is
    // itself the lowest legal knob position (pace_mult(0.f) == x1/32,
    // divisions.h), not bad input the way a non-positive bpm would be: do NOT
    // add a `norm > 0.f` check here, it would silently drop every push at or
    // below the knob's own minimum and freeze PACE wherever it last was.
    // host/render/scenario.cpp forwards scenario-file values unvalidated, the
    // same reason set_tempo_bpm needs its own guard; a NaN pace is worse than
    // a NaN BPM -- Transport::set_bpm catches the latter, but a NaN _base_hz
    // is mapped to 0 by set_rate_hz and both decks go silent with no error.
    void set_pace(float norm);

    void set_rate(int p, float n)            { _parts[p].mod().set_rate(n); }
    void set_shape(int p, float n)           { _parts[p].mod().set_shape(n); }
    void set_density(int p, float d)         { _parts[p].mod().set_density(d); }
    void set_smooth(int p, float n)          { _parts[p].mod().set_smooth(n); }
    void set_range(int p, float n)           { _parts[p].mod().set_range(n); }
    void set_variation(int p, float n)       { _parts[p].mod().set_variation(n); }  // -1..+1
    void set_shuffle(float amount)           { for (auto& part : _parts) part.mod().set_shuffle(amount); }
    void set_form(int p, int form) {
        if (form < 0) form = 0;
        const int last = static_cast<int>(Principle::kCount) - 1;
        if (form > last) form = last;
        _parts[p].mod().set_form(static_cast<Principle>(form));
    }
    void set_song(int p, int song) {
        _parts[p].mod().set_song(clamp_song(song));
    }
    int form(int p) const {
        return static_cast<int>(_parts[p].mod().form());
    }
    int song(int p) const {
        return static_cast<int>(_parts[p].mod().song());
    }
    // Which snapshot (A/B) is currently playing -- an ordinary observer like
    // form()/song(), not a test-only path. The hardware panel's SONG lamp
    // (led_law.hpp) reads this at runtime to know which snapshot to show, so
    // it cannot live behind SPKY_TESTING the way active_pattern_for_test does.
    uint8_t active_pattern(int p) const {
        return _parts[p].mod().active_pattern();
    }
    // Wie form()/song() ein gewoehnlicher Observer, kein Testsonderweg.
    // tests/test_controls_map.cpp braucht ihn, um die Abbildung Mux-Kanal ->
    // Setter der Firmware-Shell auf dem Host pruefen zu koennen.
    float rate(int p) const { return _parts[p].mod().rate(); }
    // Observers for the mode invariant (spec 2026-08-06 §5): steps, count and
    // grid are one decision, and a test must be able to see all three parts.
    bool step_on(int p) const { return _parts[p].mod().step_mode(); }
    bool synced(int p) const  { return _parts[p].mod().synced(); }
    int  deck_steps(int p) const { return _parts[p].mod().deck_steps(); }
    void set_principle(int p, int pr) {
        set_form(p, pr);
    }
    void set_step(int p, bool on, int steps) { _parts[p].set_step(on, steps); }
#ifdef SPKY_TESTING
    // Tests only: compute the PAN gains and the CHOKE duck chain from scratch
    // every sample, as the mix did before they were memoised, to compare the
    // two bit for bit.
    void set_always_compute_mix_for_test(bool on) { _test_no_mix_memo = on; }
    // Tests only: push every set_flow / set_rhythm_pace again, as the code did
    // before the unchanged-value guards (BbdEngine::set_flow_redundant,
    // Flux::set_rhythm_pace), to compare the two bit for bit.
    void set_unguarded_for_test(bool on) {
        for (auto& p : _parts) {
            p.set_always_push_flow_for_test(on);
            p.fx().flux().set_always_update_pace_for_test(on);
        }
    }
#endif
    // Routed through Part, not straight into mod(): "what NEW means" is a
    // per-deck question, and Part is the only scope that knows which engine is
    // active (part.cpp). Until FEED there was no engine with an individual to
    // redraw, so the shortcut through mod() was harmless.
    void new_phrase(int p)                   { _parts[p].new_phrase(); }
#if defined(SPKY_PROBE_MARKS)
    // The firmware callback profile's window onto the lanes (shell/
    // cb_profile.cpp, engine/util/probe_mark.h); compiled only into its image.
    const SuperModulator& probe_mod(int p) const { return _parts[p].mod(); }
    int                   probe_voices(int p) const { return _parts[p].active_voices(); }
    // ...and onto a deck's WAVE engine split (synth_engine.h, ProbeEng), its
    // SYNTH one (the same struct) and its SAMPLER one (sampler_engine.h).
    const WaveEngine&     probe_wave(int p) const { return _parts[p].wave(); }
    const SynthEngine&    probe_synth(int p) const { return _parts[p].synth(); }
    const SamplerEngine&  probe_sampler(int p) const { return _parts[p].sampler(); }
#endif
#ifdef SPKY_TESTING
    uint32_t song_position_for_test(int p) const {
        return _parts[p].mod().song_position_for_test();
    }
    uint8_t active_pattern_for_test(int p) const {
        return active_pattern(p);
    }
    // What a mod lane actually clocks at, in Hz, plus the clocking mode that
    // decides how that Hz was derived. SuperModulator has held these observers
    // for a while; _parts is private, so from outside the engine they were
    // unreachable and only the SETTER side of a rate could be tested.
    //
    // That gap is what the Fireflow -> flow transfer rig needs closed
    // (tests/test_flow_transfer_diff.cpp). "RATE transferred correctly" and
    // "the lanes run at the speed the patch was built at" are DIFFERENT
    // claims, and only the second one is audible: RATE is one of five inputs
    // to a lane's Hz, alongside TIDE, kLaneRatio, the sync flag and -- when
    // synced -- the tempo. A rig that could only compare parameter values
    // would have reported a clean transfer for a patch running four times too
    // fast, which is precisely the failure it was built to find.
    float lane_rate_hz_for_test(int p, int lane) const {
        return _parts[p].mod().lane_rate_hz_for_test(lane);
    }
    // Real motion through the WHOLE stack -- see ModLane::wrap_count_for_test.
    uint32_t lane_wraps_for_test(int p, int lane) const {
        return _parts[p].mod().lane_wraps_for_test(lane);
    }
    // The unchanged-value early-outs' two test handles: how often a lane's
    // slew pair was rebuilt, and a switch back to the full path on every
    // push (the bit-identity reference). See SuperModulator::set_tempo_bpm.
    uint32_t lane_slew_updates_for_test(int p, int lane) const {
        return _parts[p].mod().lane_slew_updates_for_test(lane);
    }
    int lane_slots_for_test(int p, int lane) const {
        return _parts[p].mod().lane_slots_for_test(lane);
    }
    void set_skip_unchanged_for_test(bool on) {
        for (auto& p : _parts) p.mod().set_skip_unchanged_for_test(on);
    }
    // Fractional remainder, paired with lane_wraps_for_test into "turns".
    float lane_phase_for_test(int p, int lane) const {
        return _parts[p].mod().lane_phase_for_test(lane);
    }
    // The value a lane last emitted, read through the whole stack. See
    // ModLane::_last_out for why this is not _slew.value().
    float lane_value_for_test(int p, int lane) const {
        return _parts[p].mod().lane_last_out_for_test(lane);
    }
    // The melody engine's cross-mode phrase-length invariant, readable through
    // the whole stack: the length the lane is supposed to have right now vs the
    // length its pattern was actually generated at. A gate that hard-codes
    // either side stops testing the invariant the moment a host pushes a STEPS
    // the two happen to share (spec 2026-08-13 flow-melody-engine, §10 14-15).
    int lane_effective_length_for_test(int p, int lane) const {
        return _parts[p].mod().lane_effective_length_for_test(lane);
    }
    int lane_pattern_groove_len_for_test(int p, int lane) const {
        return _parts[p].mod().lane_pattern_groove_len_for_test(lane);
    }
    bool step_mode_for_test(int p)  const { return _parts[p].mod().step_mode(); }
    int  deck_steps_for_test(int p) const { return _parts[p].mod().deck_steps(); }
    float pace_for_test() const { return _pace; }
    // Reads the TRANSPORT's bpm, which carries the pace -- NOT Instrument::_bpm,
    // which is the raw value PACE never touches. A gate written against _bpm
    // would be measuring something this control cannot move.
    float transport_bpm_for_test() const { return _center.transport().bpm(); }
    // The transport's running beat count (paced beats), whole beats included --
    // beat_phase() drops them, and a clock gate counts beats across pulses.
    double transport_beats_for_test() const { return _center.transport().beats(); }
    // A window for the PULL gates (tests/test_pull.cpp): they have to see
    // which deck ended up bound, which is per-Part state with no host-facing
    // reason to exist. Same idiom as accent_for_test() in synth_engine.h --
    // compiled only for the tests target, so render and the firmware never
    // see it.
    const Part& part(int p) const { return _parts[p]; }
    // The semitone offset deck p latched at its last full phrase rebuild (or
    // init), whatever engine it runs now -- see Part::song_offset().
    int song_offset_for_test(int p) const { return _parts[p].song_offset(); }
#endif
    void set_fixed_slew(int p, bool on)      { _parts[p].mod().set_fixed_slew(on); }
    void set_depth(int p, float n)           { _parts[p].set_depth(n); }
    void set_tune(int p, float n)            { _parts[p].set_tune(n); }
    // The tuning aid (spec 2026-12-23-shift-turn-and-root-tuning section 3):
    // while on, the deck holds one steady root and the melody pauses. can_tune()
    // is false on SAMPLER, BBD and ZAP, where it does nothing. root_tune_*() name
    // the TUNE knob positions that put the melody's centre on a root of the
    // deck's current key (pitch/root_tune.h).
    void  set_tuning(int p, bool on) { _parts[p].set_tuning(on); }
    bool  tuning(int p) const        { return _parts[p].tuning(); }
    bool  can_tune(int p) const      { return _parts[p].can_tune(); }
    float root_tune_at(int p, float pos) const {
        const int off = song_offset_for_root(_parts[p].quant().root_semis());
        return root_tune_knob(off, root_tune_pick(off, pos));
    }
    void set_color(int p, float n)           { _parts[p].set_color(n); }
    void set_target_active(int p, int s, bool on) { _parts[p].set_target_active(s, on); }
    void set_target_base(int p, int s, float n)   { _parts[p].set_target_base(s, n); }
    void set_target_depth(int p, int s, float n)  { _parts[p].set_target_depth(s, n); }
    void set_scale(int scale_idx) {
        if (scale_idx < 0) scale_idx = 0;
        if (scale_idx >= SCALE_LIST_COUNT) scale_idx = SCALE_LIST_COUNT - 1;
        for (auto& part : _parts) part.quant().set_scale(SCALE_MASKS[scale_idx]);
        if (scale_idx != _last_scale_idx) {   // the LED law pulses on a real change
            _last_scale_idx = scale_idx;
            ++_scale_epoch;
        }
    }
    void set_quant_mode(int p, QuantMode m) { _parts[p].quant().set_mode(m); }
    void set_root(int p, int semis)         { _parts[p].quant().set_root(semis); }
    // Observer only, for tests: the semitone mask a deck is quantizing to.
    // set_scale() is index-in, mask-out and nothing read the mask back, so a
    // host pushing the wrong scale index was invisible from the engine side --
    // which is exactly how the VCV panel came to boot Lydian while the init
    // snapshot said Mixolydian (Fireflow.cpp's SCALE branch ignored the
    // snapshot for as long as it hard-coded SCALE_LYDIAN).
    uint16_t scale_mask_for_test(int p) const {
        return _parts[p].quant().scale_mask();
    }

    // Excitation bus source selection (spec 2026-07-26 body-resonator §6,
    // Task 10): patch state, not a performance control. Default (tape on,
    // other-deck off, audio-in off) is set inside Part.
    void set_excitation_sources(int p, bool tape, bool other_deck, bool audio_in) {
        _parts[p].set_excitation_sources(tape, other_deck, audio_in);
    }
    void set_fx_on(int p, FxBlock which, bool on)  { _parts[p].fx().set_fx_on(which, on); }
    void set_grit_mode(int p, GritMode m)          { _parts[p].fx().set_grit_mode(m); }
    void set_fx_target_active(int p, int i, bool on) { _parts[p].set_fx_target_active(i, on); }
    void set_fx_target_base(int p, int i, float n) { _parts[p].set_fx_target_base(i, n); }
    void set_fx_target_depth(int p, int i, float n){ _parts[p].set_fx_target_depth(i, n); }
    void set_flux_mix(int p, float n)              { _parts[p].fx().set_flux_mix(n); }
    void set_flux_rate(int p, int slice_idx) { _parts[p].fx().set_flux_rate(slice_idx); }
    void set_grit_mix(int p, float n)              { _parts[p].fx().set_grit_mix(n); }
    void set_link(int p, float n)   { _parts[p].fx().set_link(n); }
    void set_comp(int p, float n)                  { _parts[p].fx().set_comp(n); }
    // ZAP's own two stages (spec 2026-12-22 section 7). The control law
    // re-points LINK and LVL's upper zone at them on a ZAP deck.
    void set_zap_glitch(int p, float n)            { _parts[p].zap().set_glitch(n); }
    void set_zap_squash(int p, float n)            { _parts[p].zap().set_squash(n); }
    // The developing rhythm of a ZAP deck (spec 2026-12-23 zap-evolve): HOLD
    // repeats what plays and makes it home; back returns there at the end of
    // the running pass. changes counts the passes in which something moved.
    void     set_zap_hold(int p, bool on) { _parts[p].set_zap_hold(on); }
    void     zap_back(int p)              { _parts[p].zap_evolve().back(); }
    bool     zap_held(int p) const        { return _parts[p].zap_evolve().held(); }
    uint32_t zap_changes(int p) const     { return _parts[p].zap_evolve().changes(); }
    // Observer only, for tests (spec 2026-08-09 hw-control-reduction task 4
    // review): whether a host's bipolar-GRIT sign/mix mapping actually
    // reached the engine the way it claims to, not just whether the host
    // source text contains the right substrings.
    GritMode grit_mode_for_test(int p) const {
        return _parts[p].fx().grit().mode();
    }
    bool grit_engaged_for_test(int p) const {
        return _parts[p].fx().grit().engaged();
    }
    float grit_mix_for_test(int p) const {
        return _parts[p].fx().grit().mix_for_test();
    }
    // Observer only, for tests (task 6, spec 2026-08-09
    // hw-control-reduction): the FLUX tape delay's target time, so a test
    // can prove a TIME knob's raw detent index (and the pinned-neutral
    // FXT_FLUX_TIME base) actually reach the tape's delay time, not just
    // that the host source text claims to route them there.
    float flux_delay_target_for_test(int p) const {
        return _parts[p].fx().flux().delay_target_for_test();
    }
    // Observer only, for tests (review finding IMPORTANT 6, 2026-08-09
    // hw-control-reduction final review): the compressor's own applied
    // amount, so a future LVL/COMP split change has to move a pinned number
    // instead of drifting unnoticed. Comp::amount() is already a plain
    // public getter -- this just reaches it through the same part/fx path
    // as comp_mix_for_test's siblings above.
    float comp_amount_for_test(int p) const {
        return _parts[p].fx().comp().amount();
    }
    // Observer only, for tests: the spread actually reaching voice 0's
    // oscillators (VoiceT<>::detune_cents() / BodyVoice::detune_cents()),
    // i.e. set_voice_detune(p, n)'s result AFTER SynthEngineT::set_detune
    // multiplies by kDetuneCeilCt -- not the raw panel knob. Both engines
    // share the same 0..kDetuneCeilCt (105 ct) units; BODY additionally
    // scales this by its own kDetuneScale (4/3) at the audio callsite
    // (body_voice.cpp), which this deliberately does NOT include, because
    // that scale is BODY's own private implementation detail, not part of
    // the shared VOICE contract this observer exposes.
    //
    // WAVE is here because the factory patch moved onto it (FF_hw_Init.vcvm,
    // 2026-08-09: deck A boots WAVE, deck B SYNTH). This used to answer 0 for
    // anything but SYNTH/BODY, on the stated grounds that the DETUNE contract
    // only pinned those two -- which stopped being true the moment a deck
    // booted WAVE with DETUNE at 0.377. The golden test would have pinned that
    // 0 and reported it as coverage. WAVE is SynthEngineT<VoiceT<WtOsc>>, the
    // same template with the same units, so there was nothing to model.
    //
    // Still 0 on BBD and SAMPLER: they receive set_voice_detune but neither
    // reaches a VoiceT, so there is no spread to report. A test pinning 0
    // there is pinning "this engine has no detuned voice pair", which is true
    // -- but do not read it as a pinned DETUNE value.
    float applied_detune_ct_for_test(int p) const {
        if (_parts[p].engine_id() == ENGINE_SYNTH)
            return _parts[p].synth().applied_detune_ct();
        if (_parts[p].engine_id() == ENGINE_WAVE)
            return _parts[p].wave().applied_detune_ct();
        if (_parts[p].engine_id() == ENGINE_BODY)
            return _parts[p].body().applied_detune_ct();
        return 0.f;
    }
    void set_reverb_size(float n)  { if (_reverb) _reverb->set_size(n); }
    void set_reverb_decay(float n) {
        if (_reverb) _reverb->set_decay(n);
        // Same public curve the tooltip reads: one source, no drift. The
        // seconds-slow slew stands in for hysteresis at the unity point.
        _duck_armed = AmbientReverb::decay_loop_gain(n) > 1.f;
    }
    void set_reverb_tone(float n)  { if (_reverb) _reverb->set_tone(n); }
    void set_reverb_diffusion(float n) { if (_reverb) _reverb->set_diffusion(n); }
    void set_reverb_smear(float n) { if (_reverb) _reverb->set_diffuser_mod_depth(n); }
    void set_reverb_mod(float n)   { if (_reverb) _reverb->set_mod_depth(n); }
    // Per-deck equal-power reverb mix (spec 2026-07-23 per-deck-reverb-mix):
    // one shared room, each deck's dry rides cos, its SEND rides sin.
    void set_reverb_mix(int part, float n);   // 0..1, exact endpoints
    void set_reverb_mix(float n);             // convenience: both decks
    void set_master_drive(float n) { _limiter.set_drive(n); }
    // Observer only, for tests (review finding IMPORTANT 6): the limiter's
    // actual pre-gain (Limiter::set_drive's `1 + 3*n*n`), so a pinned test
    // can catch PUSH's fixed-by-ear constant drifting without depending on
    // a source-text grep for "0.40f".
    float master_drive_pre_gain_for_test() const { return _limiter.pre_gain(); }
    // Observer only, for tests: LVL's smoothed per-deck level, read after a
    // control tick (see Center::level()'s comment for why).
    float part_level_for_test(int p) const { return _center.level(p); }
    // Observers only, for tests: the balance gains PAN actually produces after
    // a control tick (see Center::level()'s comment for why a caller must run
    // blocks first). Plain observers, not SPKY_TESTING-only, exactly like
    // part_level_for_test above.
    float pan_l_for_test(int p) const { return _center.pan_l(p); }
    float pan_r_for_test(int p) const { return _center.pan_r(p); }
    // Observers only, for tests: SMEAR/WOBL's fixed-by-ear constants, as
    // actually stored on the shared room (see AmbientReverb's _for_test
    // getters). 0.f with no reverb attached (engine-only init(sample_rate)).
    float reverb_smear_for_test() const {
        return _reverb ? _reverb->diffuser_mod_depth_for_test() : 0.f;
    }
    float reverb_mod_for_test() const {
        return _reverb ? _reverb->mod_depth_for_test() : 0.f;
    }
    float fx_target_value(int p, int i) const { return _parts[p].fx_target_value(i); }
    // Observer only, for tests (Task 10): the part's own FLUX tape tap, so a
    // test claiming "the excitation bus's tape source is hot" can assert it
    // instead of merely hoping FLUX ever engaged (see task-10-brief-addendum.md
    // section B -- init(sample_rate) alone builds no FX chain, so this would
    // read a permanent 0.f without a real FxMem and FLUX actually switched on).
    float tape_tap(int p) const { return _parts[p].fx().tape_tap(); }
    // Observer only, for tests (Task 10 review round 2): the excitation bus
    // value actually pushed to the engine at the last control tick -- see
    // Part::excitation_eff().
    float excitation_bus(int p) const { return _parts[p].excitation_eff(); }
    // Observer only, for tests: the bloom duck's gain on the dry bus. From
    // outside a duck is indistinguishable from quieter playing (the same
    // argument as limiter_gain()), so this is the only honest probe.
    float duck_gain() const { return _duck_gain; }
    // Observer only, for tests: the CHOKE sidechain duck's gain on the
    // yielding deck's share of the mix. Same argument as duck_gain() above --
    // from outside, a ducked deck is indistinguishable from a quiet one. Its
    // exact 1.0f at CHOKE noon is what the bypass rests on, so it is worth
    // being able to assert directly rather than inferring it from a render.
    float choke_duck_gain() const { return _choke_duck_gain; }
    // 0 while the master shaper is transparent, rising as it bends. This is
    // the audible onset, not the gain reduction -- see limiter.h.
    float limiter_squash() const { return _limiter.squash(); }
    // Observer only, for tests: deck p's post-FX output from the sample just
    // processed. ch 0 = L, 1 = R. Latency cannot be measured from the summed
    // output, which cannot distinguish 0 samples from 1.
    float deck_tap(int p, int ch) const { return _deck_tap[p][ch]; }

    // --- M2 synth voice API (spec "Instrument API") ---
    void set_engine(int p, EngineId e) {
        // Snap on: leaving SAMPLER stops the writer at once and drops what
        // is held or pending (spec §4.2); the take ends D short of the change.
        if (_snap && e != ENGINE_SAMPLER) _snap_leave(p);
        _parts[p].set_engine(e);
    }
    void set_voice_attack(int p, float n)    { _parts[p].set_voice_attack(n); }
    void set_voice_decay(int p, float n)     { _parts[p].set_voice_decay(n); }
    void set_voice_resonance(int p, float n) { _parts[p].set_voice_resonance(n); }
    void set_voice_sub(int p, float n)       { _parts[p].set_voice_sub(n); }
    void set_voice_detune(int p, float n)    { _parts[p].set_voice_detune(n); }
    void set_voice_filt(int p, float t)      { _parts[p].set_voice_filt(t); }
    void trigger_manual(int p)               { _parts[p].trigger_manual(); }
    int  active_voices(int p) const          { return _parts[p].active_voices(); }
    float voice_env(int p, int v) const      { return _parts[p].voice_env(v); }
    EngineId engine_id(int p) const          { return _parts[p].engine_id(); }

    // BBD observers (spec 2026-07-31 9). A BBD deck writes 0 into a_voices and
    // a_v0..3 and would otherwise expose nothing, so a demo scenario would
    // pass vacuously. Zero (or the stated sentinel) on every other engine,
    // which is what the CSV should show.
    //
    // clock_now(), not clock_hz(): DETUNE's glide means the two differ
    // whenever the clock is chasing a moved lane, which is exactly when a CSV
    // reader is most likely to be looking. The CSV should record what the
    // instrument actually did, not merely what it was asked to do.
    float bbd_clock_hz(int p) const {
        return _parts[p].engine_id() == ENGINE_BBD ? _parts[p].bbd().clock_now() : 0.f;
    }
    int   bbd_stages(int p) const {
        return _parts[p].engine_id() == ENGINE_BBD ? _parts[p].bbd().stages() : 0;
    }
    int   bbd_div(int p) const {
        return _parts[p].engine_id() == ENGINE_BBD ? _parts[p].bbd().div_index() : -1;
    }
    bool  bbd_frozen(int p) const {
        return _parts[p].engine_id() == ENGINE_BBD && _parts[p].bbd().frozen();
    }
    bool  bbd_time_clamped(int p) const {
        return _parts[p].engine_id() == ENGINE_BBD && _parts[p].bbd().time_clamped();
    }
    bool  bbd_scale_truncated(int p) const {
        return _parts[p].engine_id() == ENGINE_BBD && _parts[p].bbd().scale_truncated();
    }

    // --- M5 sampler API (spec "Instrument API") ---
    void sampler_record(int p, bool on) {
        if (_snap) { _snap_record(p, on); return; }
        _parts[p].sampler().set_recording(on);
        // Monitoring follows REC automatically, in one place, so both hosts
        // get it right (plan: deliberate deviation 3).
        _parts[p].sampler().set_monitor(on);
    }
    void  sampler_clear(int p)              { _snap_drop(p); _parts[p].sampler().clear(); }

    // --- REC on the bar (spec 2026-11-07-sampler-records-other-deck-on-the-
    // bar §4.2). Off by default; refused (stays off) unless both decks have a
    // ring (FxMem::rec_ring). On, a REC press goes through rec_snap.h: the
    // deck's writer runs one beat behind live (D, fixed while it is busy),
    // and the press becomes a target frame -- the last bar line when it came
    // late, the next one when it came early (held until the line), the press
    // itself otherwise or at slow settings. The monitor follows the press,
    // live.
    void set_rec_snap(bool on);
    bool rec_snap() const { return _snap; }
    // What the control law compares REC against. Snap off: is_recording(),
    // as before. Snap on: the last accepted press -- true from a start press
    // (held or not) to the stop press, so a held request is not pushed again
    // and the fade-out's re-push is no press.
    bool sampler_rec_requested(int p) const {
        return _snap ? _snap_req[p] : _parts[p].sampler().is_recording();
    }
    // A start or a stop waits for the next bar line (the REC lamp's blink).
    bool sampler_rec_held(int p) const { return _held_start[p] || _held_stop[p]; }
    float sampler_fill(int p) const         { return _parts[p].sampler().buffer_fill(); }
    bool  sampler_empty(int p) const        { return _parts[p].sampler().is_empty(); }
    bool  sampler_is_recording(int p) const { return _parts[p].sampler().is_recording(); }
    void  sampler_monitor(int p, bool on)   { _parts[p].sampler().set_monitor(on); }
    int   sampler_grains(int p) const       { return _parts[p].sampler().active_grains(); }
    // Live marker count. In the CSV this is the one observable that separates
    // the slice-groove's two STEP modes: >= sampler_cfg::kMinSlices means the
    // walk is following transients, below it means the tempo-grid fallback.
    // The render scenarios' whole claim about which mode they exercise rests
    // on this column -- before it existed, sampler_slice_field.json asserted
    // "falls back to the grid" in a comment and in fact ran in marker mode.
    int   sampler_slices(int p) const       { return _parts[p].sampler().slice_count(); }
    void  sampler_speed_mode(int p, bool tape) { _parts[p].sampler().set_tape_mode(tape); }
    void  sampler_reverse(int p, bool on)   { _parts[p].sampler().set_reverse(on); }
    void  sampler_feedback(int p, float n)  { _parts[p].sampler().set_feedback(n); }
    // --- M5c sampler controls (spec 2026-07-21 morphagene-controls) ---
    // NOTE: not "morph" -- set_morph is already taken by the global A/B
    // control (see set_morph above). This is the grain overlap.
    void  sampler_overlap(int p, float n)  { _parts[p].set_sampler_overlap(n); }
    void  sampler_scan(int p, float bipolar) { _parts[p].sampler().set_scan(bipolar); }
    void  sampler_punch(int p)             { _parts[p].sampler().punch(); }
    float sampler_scan_pos(int p) const    { return _parts[p].sampler().scan_pos(); }
    // last_spawn_pos(): the actual centre a grain last read from, i.e. SOURCE
    // (clamped) * span + scan_pos + jitter, folded (SamplerEngine::_spawn_one).
    // scan_pos() alone is only the tape-head OFFSET, not the read position --
    // it sits at 0 whenever ORGANIZE parks the head mid-buffer. The VCV ring's
    // read-position dot wants the read position (spec 2026-07-21
    // morphagene-controls, "Der Kopf wird sichtbar"), so it must use this, not
    // sampler_scan_pos(). sampler_scan_pos() itself stays -- tests/
    // test_scenario.cpp pins it directly.
    float sampler_last_spawn_pos(int p) const { return _parts[p].sampler().last_spawn_pos(); }
    // Observer for tests/scenarios: the knob plus MOTION's swing, as last
    // pushed to the engine on the most recent control tick (Part::overlap_eff).
    float sampler_overlap_eff(int p) const { return _parts[p].overlap_eff(); }
    // Observer only: the pitch ratio the most recent grain spawned at. Lets a
    // test pin that a sampler deck grants every grain ONE pitch.
    float sampler_last_spawn_ratio(int p) const {
        return _parts[p].sampler().last_spawn_ratio();
    }
    // Observer only, for tests: the engine's own cumulative spawn counter
    // (SamplerEngine::spawn_count()). last_spawn_pos()/last_spawn_ratio() hold
    // their value BETWEEN spawns, so a test that only watches those two can
    // pass vacuously if no spawn actually lands in its observation window --
    // this lets it assert a real count of spawns happened instead (K-01,
    // review 2026-07-22, mirroring the guard F-04's "ORGANIZE reaches the
    // spawn position" test already uses via the bare Part).
    int sampler_spawn_count(int p) const { return _parts[p].sampler().spawn_count(); }
    // Observer only: how many notes the SYNTH leg last received, so a test can
    // pin that the sampler's chord flattening does not reach the synth.
    int synth_chord_n(int p) const { return _parts[p].synth().chord_n(); }
    void  load_sample(int p, const float* l, const float* r, size_t frames) {
        _parts[p].sampler().load_sample(l, r, frames);
    }
    const SampleBuffer::Frame* sampler_data(int p) const {
        return _parts[p].sampler().sample_data();
    }
    size_t sampler_rec_size(int p) const { return _parts[p].sampler().rec_size(); }
    // Deck p's content generation (SamplerEngine::content_gen()).
    uint32_t sampler_content_gen(int p) const { return _parts[p].sampler().content_gen(); }
    // Saved-take restore, audio-callback side (SamplerEngine::begin_load()).
    void sampler_begin_load(int p)       { _snap_drop(p); _parts[p].sampler().begin_load(); }
    bool sampler_loading(int p) const    { return _parts[p].sampler().loading(); }
    bool sampler_restore(int p, size_t frames, const uint32_t* mf, const uint8_t* ms, int n) {
        return _parts[p].sampler().restore(frames, mf, ms, n);
    }
    void sampler_abort_load(int p)       { _parts[p].sampler().abort_load(); }
    SampleBuffer::Frame* sampler_buffer(int p) { return _parts[p].sampler().raw_buffer(); }
    size_t sampler_capacity(int p) const { return _parts[p].sampler().capacity(); }
    int  sampler_export_markers(int p, uint32_t* f, uint8_t* s, int max) const {
        return _parts[p].sampler().export_markers(f, s, max);
    }

    float lane_output(int p, int s)  const { return _parts[p].lane_output(s); }
    float lane_output_stepped(int p, int s) const {
        return _parts[p].lane_output_stepped(s);
    }
    // The modulation term alone -- what the LED law displays. Deliberately
    // NOT target_value(), which is base + mod and would show the knob.
    float lane_excursion(int p, int s) const { return _parts[p].lane_excursion(s); }
    // Transport beat in [0, 1). The TEMPO lamp's metronome pulse reads this;
    // it already carries PACE (the transport ticks at _bpm * _pace).
    float beat_phase() const { return _center.transport().beat_phase(); }

    // --- the bar clock (spec 2026-11-07-sampler-records-other-deck-on-the-bar
    // §4.2). The engine has no bar of its own; a bar here is kBarBeats
    // transport beats, the RATE ladder's "2 bars = 8 steps" reading.
    static constexpr int kBarBeats = 4;
    // Samples processed since init(): the frame index the next sample gets.
    uint64_t frame_now() const      { return _frame; }
    // The frame of the last bar line: where the transport crossed a multiple
    // of kBarBeats, interpolated inside the control block. The value a tick
    // leaves is read as standing at that tick's frame, so a line crossed by
    // the tick at frame f lies in (f - 96, f]. RST and RESET log their own
    // frame (beat 0 is a downbeat); an external clock edge that snaps the
    // count backwards logs nothing, and the line it re-crosses is not logged
    // twice. Always <= frame_now().
    uint64_t last_bar_frame() const { return _last_bar; }
    // Counts the lines logged; a change means a new last_bar_frame().
    uint32_t bar_seq() const        { return _bar_seq; }
    // floor(beats) mod kBarBeats, 0 = beat 1 -- for the TEMPO lamp.
    int beat_in_bar() const {
        const double b = std::floor(_center.transport().beats());
        const int k = static_cast<int>(std::fmod(b, double(kBarBeats)));
        return k < 0 ? k + kBarBeats : k;
    }
    // One transport beat in frames: sample rate * 60 / (bpm * pace).
    float frames_per_beat() const { return _sr * 60.f / (_bpm * _pace); }

    float target_value(int p, int s) const { return _parts[p].target_value(s); }
    bool  lane_fired(int p, int s)   const { return _parts[p].lane_fired(s); }
    bool  gate(int p)  const { return _parts[p].gate(); }

    // --- Lamp observers (spec 2026-10-18 rev-a-p6b2 §4.2) ---
    // const reads for control/led_law.hpp; nothing here feeds back into the
    // audio path. The two followers are written in process(); the rest read
    // state the engine already keeps.
    //
    // The deck's own contribution to the mix: max(|L|, |R|) of the deck's
    // output times its MORPH/LEVEL gain (the same tap, and the same
    // exclusion of PAN, as the CHOKE detector), instant attack, one-pole
    // release of kDeckLevelRelease. The CHOKE duck is not folded in, so a
    // ducked deck still reads as delivering.
    float deck_out_level(int p) const { return _deck_level[p]; }
    // The same follower over max(|IN L|, |IN R|).
    float input_peak() const { return _in_peak; }
    // FLUX is on (or fading) on this deck.
    bool  flux_engaged(int p) const { return _parts[p].fx().flux().engaged(); }
    // Where the FLUX time period stands, [0, 1), for the FTIME lamp; 0 while
    // FLUX is off. Counted on the TRANSPORT, not in FLUX: the echo period is
    // 1/cpb raw beats and the transport runs at _pace paced beats per raw
    // beat, so beats * cpb / _pace advances at exactly the echo's rate -- and
    // it wraps where the TEMPO lamp's beat does whenever one divides the
    // other (PACE is a power-of-two ladder, divisions.h). The free-running
    // counter this replaced started wherever FLUX was switched on and sat a
    // fixed, arbitrary offset off the beat. A PACE change jumps the phase
    // once, as it re-anchors the transport's grid; an external clock pulse
    // moves it with the beat it snaps.
    float flux_repeat_phase(int p) const {
        if (!flux_engaged(p)) return 0.f;
        const double t = _center.transport().beats()
                       * static_cast<double>(_parts[p].fx().flux().rate_cpb())
                       / static_cast<double>(_pace);
        return static_cast<float>(t - std::floor(t));
    }
    // Counts engine swaps that have taken effect, per deck.
    uint32_t engine_epoch(int p) const { return _parts[p].engine_epoch(); }
    // Counts set_scale() calls that changed the scale index.
    uint32_t scale_epoch() const { return _scale_epoch; }
    float pitch_cv(int p) const { return _parts[p].pitch_cv(); }
    bool  pitch_gate(int p) const { return _parts[p].mod().pitch_gate(); }
    // The bank's own published rhythm (see mod/rhythm_view.h). Read again by
    // the control tick: each part's FLUX takes its THIN pattern from the
    // SIBLING's rhythm through this
    // accessor -- `_parts[PART_A].fx().set_rhythm(rhythm(PART_B))` and the
    // mirror, in instrument.cpp's control tick -- and tests read it directly
    // (tests/test_instrument.cpp).
    const RhythmView& rhythm(int p) const { return _parts[p].mod().rhythm(); }

    // --- M4 center section ---
    void set_morph(float m)  { _center.set_morph(m); }
    void set_part_level(int p, float lvl) { _center.set_level(p, lvl); }
    void set_pan(int p, float n) { _center.set_pan(p, n); }
    void set_couple(float c) { _center.set_couple(c); }
    void set_drift(float d)  { _center.set_drift(d); }
    void set_tide(float n)   { for (auto& p : _parts) p.mod().set_tide(n); }
    void set_sync(bool on) {
        _center.set_sync(on);
        for (auto& p : _parts) p.mod().set_synced(on);
    }
    // CHOKE (spec 2026-07-16 choke-priority, rev. 4 = plan 2026-08-22
    // choke-sidechain-duck): continuous, three zones per side by |c|.
    // 0 = off (bit-identical bypass); negative = A priority / B yields,
    // positive mirrored.
    //   0 < |c| <= 0.5   sidechain duck only, depth ramping 0 -> 100 %
    //   0.5 < |c| <= 0.75  duck at 100 % + events blocked while the priority
    //                      side holds a note
    //   |c| > 0.75       duck at 100 % + events blocked through the full decay
    void set_choke(float c) { _choke = clampf(c, -1.f, 1.f); }
    // PULL (spec 2026-07-19 pull-chord-gravity): bipolar chord gravity between
    // the decks, CHOKE's sign convention -- negative = A leads and B's notes
    // are pulled onto A's chord, positive mirrored, 0 = off and structurally
    // bypassed. |PULL| is the per-note probability of a note being bound,
    // rescaled off the dead zone so full deflection is exactly 1. The dead
    // zone exists so 12 o'clock on a real pot is reliably off.
    void set_pull(float p) { _pull = clampf(p, -1.f, 1.f); }
    static constexpr float kPullDead = 0.03f;
    // `age` (control::ClockOut::pulse_age): the clock edge came that many
    // samples ago; the beat snaps there and stands where it has run to since.
    void clock_pulse(uint32_t age = 0) { _pulse(age, false); }
    // The pulse control::ClockOut marks counted: the clock starting after a
    // RESET at its first edge lands one pace step after that restart instead
    // of rounding (Transport::clock_pulse_counted, spec 2026-10-19 §10).
    void clock_pulse_counted(uint32_t age = 0) { _pulse(age, true); }
    // RST = bar resync: zero the downbeat, drop the grid offsets a live STEPS
    // turn left behind, and restart the loops at phase 0 — everything lands on
    // the fresh bar start together (no servo drag).
    void reset_transport() {
        _center.reset_transport();
        for (auto& p : _parts) p.mod().reset_phases();
        _bar_after_reset(_frame);
    }
    // RESET at the jack (spec 2026-10-19 clock-and-reset-jacks §2.2): restart
    // the music, not only the bar. Returns false and changes nothing when no
    // deck is in STEP; otherwise it is RST plus a song restart:
    //  - Both decks' lanes go back to phase 0, the FLOW deck's too. Center
    //    couples both decks to the transport (GRID servo) and to each other
    //    (FREE Kuramoto), so resetting only the STEP deck's lanes would drag
    //    the FLOW deck for seconds to minutes afterwards (§3).
    //  - Only a STEP deck restarts its song (phrase 0, pattern A). A FLOW
    //    deck keeps its song position, as Bastian decided ("nur in STEP").
    // `age` back-dates the restart to a clock edge that many samples ago
    // (control::ClockLaw's post-edge window): the bar and every lane stand
    // where they would have reached by now. "Resync to bar" stays
    // reset_transport() and does not restart the song (§5).
    bool restart(uint32_t age) {
        if (!step_on(PART_A) && !step_on(PART_B)) return false;
        _center.reset_transport();
        _center.advance_transport(age);
        for (auto& p : _parts) p.mod().reset_phases(age);
        for (auto& p : _parts)
            if (p.mod().step_mode()) p.mod().restart_song();
        _bar_after_reset(_frame - (age < _frame ? age : _frame));
        return true;
    }
    void spot()   { _center.spot(_parts[PART_A].mod(),   _parts[PART_B].mod()); }
    void settle() { _center.settle(_parts[PART_A].mod(), _parts[PART_B].mod()); }
    float morph()     const { return _center.morph(); }
    float couple()    const { return _center.couple(); }
    float drift()     const { return _center.drift(); }
    float weather()   const { return _center.weather(); }
    float phase_err() const { return _center.phase_err(); }
    bool reverb_asleep() const { return _rev_asleep; }

    void process(const float* inL, const float* inR, float* outL, float* outR, size_t n);

#if defined(SPKY_PROBE_REVERB_INJECT)
    // shell/'s reverb grain layer only (SHELL_RGRAIN; spec
    // 2026-10-31-sd-use-cases-tests-design.md section 5, B1 and B2): two
    // block buffers of at least n samples that process() adds, sample by
    // sample, to the reverb's two inputs; nullptr adds nothing. Read once at
    // the top of each process() call, never inside its loop. Throwaway
    // measurement code; without the define (every build but those images)
    // neither the setter nor the members exist.
    void set_reverb_inject(const float* l, const float* r) { _inj_l = l; _inj_r = r; }
#endif

private:
    // The single door, shared by both set_tempo_bpm and set_pace. PACE reaches
    // the transport (_center.set_tempo_bpm(_bpm * _pace)) and the mod lanes
    // (SuperModulator::set_pace) as a tempo multiplier. FLUX's own delay
    // deliberately stays in real time -- it gets the RAW bpm
    // (p.fx().set_bpm(_bpm), no _pace) -- but its rhythm READER is corrected
    // for pace via set_rhythm_pace() below: Flux::update_thin_pattern
    // (engine/fx/flux.cpp) multiplies the already-paced gap it counts against
    // by that factor before comparing it to the delay's own real-time period,
    // so the thinning ratio means what it meant before PACE existed (spec
    // 2026-08-12 §3.3).
    void _apply_tempo();

    std::array<Part, PART_COUNT> _parts;
    AmbientReverb* _reverb = nullptr;
    // Per-deck equal-power mix (spec 2026-07-23): dry rides cos, the wet SEND
    // rides sin, one shared room. Indexed by PART_A / PART_B.
    float   _rev_dry_target[PART_COUNT] = { 1.f, 1.f };  // exact endpoints
    float   _rev_wet_target[PART_COUNT] = { 0.f, 0.f };
    OnePole _rev_dry[PART_COUNT], _rev_wet[PART_COUNT];  // 10 ms glide per deck
    bool    _rev_primed = false;    // first process() snaps the mix gains
    bool    _rev_asleep = false;    // both decks dry: room cleared, process() skipped
    // Return fade for clear-on-sleep: the wet gains ride the SEND, so the
    // moment they hit zero the room still holds a tail seconds long. Fade
    // the RETURN to zero first, then clear (audit 2026-08-04, finding 3).
    float _rev_return_gain = 1.f;
    float _rev_return_step = 0.f;
    // Bloom duck (spec 2026-08-03-reverb-bloom-duck): while the room is over
    // unity loop gain its return envelope pulls the dry bus back. Exactly
    // 1.0 whenever it is not ducking -- guarded by a test, like the return
    // ceiling's limiter_gain().
    float _duck_gain = 1.f, _duck_target = 1.f;
    // The residual itself (_duck_gain - _duck_target), maintained as its own
    // float and decayed by a pure multiply each sample: `_duck_residual *=
    // keep`. This is the state; `_duck_gain` is only ever a read-out
    // (`_duck_target + _duck_residual`), recomputed fresh and never fed back.
    // That split matters -- rebuilding the residual every sample by
    // subtracting target from an already-rounded _duck_gain is algebraically
    // the same update, but the intervening addition rounds the residual to
    // target's own ulp (~1.2e-7 near 1.0) before the next sample can act on
    // it, so it stalls at the exact same point the naive additive form
    // g += c*(t-g) does (measured and float32-simulated: both park ~0.994
    // forever after a bloom at 48 kHz). A pure multiply has no such
    // absorption step, so this one actually reaches the target in finite
    // time. Re-based onto a moved target in process() -- see there.
    float _duck_residual = 0.f;
    // Residual-form one-pole coefficients (the fraction of the gap KEPT each
    // sample): _duck_residual *= keep. Set in init().
    float _duck_keep_down = 1.f, _duck_keep_up = 1.f;
    // Who controls the room: below unity loop gain the player does (never
    // duck, at any level -- an ordinary long room legitimately returns +6 dB
    // over its send, overlapping the bloom's +7.6 dB, so LEVEL cannot tell
    // them apart; 10961a0 measured that). Above unity the loop drives itself
    // and the duck takes the envelope. Not 02134e3's dead trim: the knob is
    // read as a regime bit here, never as a level.
    bool _duck_armed = false;
    // CHOKE sidechain duck (plan 2026-08-22-choke-sidechain-duck). Unrelated to
    // the Bloom duck above and deliberately not merged with it: that one is a
    // control-rate feedforward from the reverb return onto the whole dry bus,
    // this one is an audio-rate follower on the PRIORITY deck that pulls only
    // the YIELDING deck's share of the mix (and its reverb send) down.
    //
    // One follower, not one per deck: it always tracks whichever deck has
    // priority at this sample, so a sign flip of _choke swaps the roles with
    // the envelope state intact instead of starting a fresh attack.
    float _choke_env = 0.f;
    float _choke_atk = 1.f, _choke_rel = 1.f;   // per-sample follower coefficients
    // The same pair at the top of the overdrive region (see kChokeDuckAtkHotS
    // in instrument.cpp). Precomputed here so the per-sample path lerps between
    // two coefficients instead of calling exp() -- the follower's times are
    // knob-dependent above 100 % depth, and the Daisy does not get a transcendental
    // in the audio loop for that.
    float _choke_atk_hot = 1.f, _choke_rel_hot = 1.f;
    // The knob's own glide (kMixSmoothS). The follower smooths the SIGNAL side;
    // this smooths the CONTROL side, so turning CHOKE cannot step the mix gain.
    OnePole _choke_depth;
    // Memos of the mix (see process()): the CHOKE duck's depth chain keyed on
    // depth_raw's bits, and the PAN gains read once per control tick. Both
    // are dropped by init().
#ifdef SPKY_TESTING
    bool     _test_no_mix_memo = false;
    bool     mix_memo_on() const { return !_test_no_mix_memo; }
#else
    static constexpr bool mix_memo_on() { return true; }
#endif
    bool     _ck_ok = false;
    uint32_t _ck_bits = 0;
    float    _ck_over = 0.f, _ck_depth = 0.f, _ck_floor = 0.f, _ck_atk = 0.f, _ck_rel = 0.f;
    bool     _pan_c_ok = false;
    float    _pan_c[PART_COUNT][2] = {};
    // The gain actually applied to the yielding deck. Exactly 1.0f whenever the
    // depth is 0 -- that exactness, not a branch, is what makes CHOKE at noon a
    // bit-identical bypass (see the mix in process()).
    float _choke_duck_gain = 1.f;
    Limiter _limiter;
    Center _center;
    // Excitation bus, cross-deck source (spec §6, Task 10): each part's own
    // dry mono output (pre-MORPH, pre-reverb-send, pre-limiter -- see the
    // capture point in process()), latched once per control block on the
    // block's LAST sample and handed to the SIBLING part on the FOLLOWING
    // block's first sample. That one-block lag is load-bearing, not
    // incidental: CHOKE picks which part processes first every sample
    // (process()'s `pri`/`yld` swap below), so a same-sample read would make
    // deck A hear deck B's current sample or its previous one depending on a
    // knob that has nothing to do with excitation. Reading the previous
    // block for both decks removes the question and keeps the coupling
    // symmetric regardless of that order. Instrument is the only scope where
    // both parts are visible; Part still gets no pointer to its sibling.
    float  _dry_tap[PART_COUNT] = { 0.f, 0.f };
    // Audio-rate cross-deck bus (spec 2026-07-31 bbd-part-engine §4.3).
    // Distinct from _dry_tap above, which is the control-rate MONO excitation
    // bus and is unchanged: this one is stereo, written every sample, and
    // carries the deck's post-*part*-FX output -- after that part's own
    // Grit/Flux/Comp chain, but taken BEFORE the cross-deck MORPH blend
    // (_center.gain_a/b below), the shared reverb return, and the master
    // Limiter. So it is not simply "what the player hears": the reverb
    // return in particular is deliberately excluded from the loop -- folding
    // one shared room back into both decks would couple them acoustically,
    // which this bus does not do. Read at the top of the sample and written
    // at the bottom, so the latency is one sample in both directions no
    // matter which deck CHOKE runs first.
    float _deck_tap[PART_COUNT][2] = { { 0.f, 0.f }, { 0.f, 0.f } };
    int    _ctrl_ctr = 0;    // counts down to the next control-rate Center::update
    float _choke = 0.f;        // -1..+1 event-priority knob (discrete zones)
                               // (boots true: the FLOW drone predates any fire)
    float _pull = 0.f;         // -1..+1 chord-gravity knob (dead zone at noon)
    float _sr = 48000.f;
    // The bar clock (see last_bar_frame()).
    uint64_t _frame    = 0;
    uint64_t _last_bar = 0;
    int64_t  _bar_max  = 0;    // highest bar index logged (floor(beats / kBarBeats))
    uint32_t _bar_seq  = 0;
    void _bar_log(uint64_t frame, int64_t idx) {
        _last_bar = frame; _bar_max = idx; ++_bar_seq;
        if (_snap) _snap_on_line();
    }
    // REC on the bar (set_rec_snap()).
    bool _snap = false;
    bool _snap_req[PART_COUNT]   = { false, false };
    bool _held_start[PART_COUNT] = { false, false };
    bool _held_stop[PART_COUNT]  = { false, false };
    void _snap_record(int p, bool on);
    void _snap_on_line();                 // a bar line was logged: release what is held
    void _snap_drop(int p);               // clear / load: nothing held, nothing pending
    void _snap_leave(int p);              // engine change: and the buffer stops now
    // An Instrument frame (the bar clock's) in deck p's sampler frames.
    uint64_t _to_deck_frame(int p, uint64_t f) const;
    int64_t _bar_index() const {
        return static_cast<int64_t>(std::floor(_center.transport().beats() / double(kBarBeats)));
    }
    // Both pulse doors, out of line: inlined twice into the firmware's block
    // tick they cost SRAM the SD images do not have.
    void _pulse(uint32_t age, bool counted);
    // After RST / RESET: the jump's frame is a line, whatever the count was.
    void _bar_after_reset(uint64_t frame) { _bar_log(frame, _bar_index()); }
    void _bar_tick(double b0, double b1);
    // Lamp-observer state (see deck_out_level() and friends). Written in
    // process() / set_scale(); read by nothing on the audio path.
    float    _deck_level[PART_COUNT] = { 0.f, 0.f };
    float    _in_peak = 0.f;
    float    _level_release = 1.f;   // per-sample coefficient, set in init()
    uint32_t _scale_epoch = 0;
    int      _last_scale_idx = -1;
    float _bpm = 120.f;
    float _pace = 1.f;
    // The candidate toggles of the remote CPU hunt (util/probe_toggles.h):
    // probe::toggles() latched once at the top of process(), and the word a
    // candidate tests with probe::on(_probe_tog, bit). Without
    // SPKY_PROBE_TOGGLES (every build but shell/'s measurement image) a
    // constant 0, so neither the member nor the read exists there.
#if defined(SPKY_PROBE_TOGGLES)
    uint32_t _probe_tog = 0;
#else
    static constexpr uint32_t _probe_tog = 0;
#endif
#if defined(SPKY_PROBE_REVERB_INJECT)
    // set_reverb_inject()'s buffers, latched by process() before its loop.
    const float* _inj_l = nullptr;
    const float* _inj_r = nullptr;
#endif
};

} // namespace spky
