#include "parts/part.h"
#include "util/fast_tanh.h"
#include "util/probe_mark.h"
#include <cmath>

using namespace spky;

#if defined(SPKY_PROBE_MARKS)
ProbeSwap spky::probe_swap = {0, -1, 0, 0, 0, 0};
#endif

// The mod tick must ride the same raster the engine control tick uses --
// Part::_control_tick() reads texture lane outputs the sample they are
// produced (spec 2026-07-19 mod-plane-control-rate).
static_assert(ModLane::kTickInterval == SynthEngine::kCtrlInterval,
              "mod tick interval must equal the engine control raster");

// See part.h: out of line and cold so it is compiled for size, once.
__attribute__((cold)) Part::Part() = default;

void Part::init(float sample_rate, uint32_t seed_base,
                float* echo_l, float* echo_r,
                SampleBuffer::Frame* sampler_mem, size_t sampler_frames,
                float* bbd_l, float* bbd_r,
                float* zap_mem, size_t zap_cells) {
    _sr = sample_rate;
    _seed_base = seed_base;
    _new_ctr = 0;
    _mod.init(sample_rate, seed_base);
    _tone.init(sample_rate);
    _synth.set_seed(seed_base ^ 0x5eedC0DEu);   // per-part drift decorrelation
    _synth.init(sample_rate);
    _wave.set_seed(seed_base ^ 0x57415645u);    // "WAVE", distinct melodic drift
    _wave.init(sample_rate);
    _body.set_seed(seed_base ^ 0x424F4459u);    // "BODY", own drift + string noise
    _body.init(sample_rate);
    _bbd.init(sample_rate);
    _bbd.init_buffers(bbd_l, bbd_r, BbdEngine::kCells);
    _feed.set_seed(seed_base ^ 0x46454544u);    // "FEED", distinct individual
    _feed.init(sample_rate);
    _zap.set_seed(seed_base ^ 0x5A415021u);     // "ZAP!"
    _zap.init_buffers(zap_mem, zap_cells);      // before init
    _zap.init(sample_rate);
    _zap_evo.init(seed_base ^ 0x45564F4Cu);     // "EVOL"
    _sampler.set_seed(seed_base ^ 0x5A11E20Du);
    _pull_rng.seed(seed_base ^ 0x50554C4Cu);   // 'PULL'
    _sampler.set_memory(sampler_mem, sampler_frames);
    _sampler.init(sample_rate);
    _last_gate = false;
    _engine_id = ENGINE_SYNTH;                  // boot default (M2 spec)
    // On a SAMPLER deck the PITCH lane is a read position, and on a BBD deck in
    // FLOW it is the continuous clock bend -- on both, the sweep IS the feature
    // and a slot sequencer would make it a staircase. Pushed at the two sites
    // where _engine_id is written, the same convention _engine_wants_in
    // follows, so the two cannot drift apart.
    //
    // This names the same two engines as the quantizer bypass in
    // _control_tick (SAMPLER || (BBD && !_step_on)) for the same underlying
    // reason -- on those decks the PITCH lane is not a note -- but it does NOT
    // derive from it. Do not move this to that per-tick site.
    _mod.set_flow_melody(_engine_id != ENGINE_SAMPLER && _engine_id != ENGINE_BBD);
    _mod.set_evolver(nullptr);
    _pending_engine = _engine_id;
    _switching = false;
    _engine = _engine_for(_engine_id);
    _engine_wants_in = _engine->consumes_input();   // pairs with _engine
    _engine_fade.init(sample_rate);
    _engine_fade.set_on(true, true);            // boot: engine fully on
    _step_on = false;
    // init() means "no prior observation of the switch exists" -- that is
    // exactly what _step_seen = false encodes. The VCV host calls init()
    // again mid-session (audio-device / sample-rate change), and if
    // _step_seen survived a reinit while STEP stayed physically held, the
    // next set_step(true, ...) push -- the same switch state, not a gesture
    // -- would read as a rising edge and fake a snap (spec 2026-07-23
    // sampler-performance-fixes, review finding on a5751f3).
    _step_seen = false;
    _step_snap = false;
    _engine->set_flow(true);                    // lanes boot in FLOW -> drone
    _last_master_hz = -1.f;                     // force a cycle forward on
                                                // the first process()
    _fx.init(sample_rate, echo_l, echo_r);
    _gate_len = static_cast<int>(sample_rate * 0.005f);
    _gate_ctr = 0;
    _inhibit = false;
    _root_hold = _tuning = _root_clear = false;
    _note_suppressed = false;
    // Excitation bus (spec §6, Task 10): _src_tape/_src_deck/_src_audio are
    // PATCH state, same footing as _active/_base/_tdepth above -- neither
    // group is touched here, so a reinit (VCV sample-rate change) does not
    // silently discard a live patch's source selection. _other_deck_tap and
    // _audio_in_tap are runtime-derived instead (same footing as _gate_ctr
    // just above), so they DO reset -- a reinit must not let stale
    // pre-reinit audio leak into the first post-reinit control tick.
    _other_deck_tap = 0.f;
    _audio_in_tap = 0.f;
    // PULL's gravity state is runtime-derived too -- _grav_mask/_grav_prob
    // are pushed fresh by Instrument every control tick and _chord_pc is
    // rebuilt every control tick from the currently-sounding chord, so all
    // four are on the taps' footing above, not the patch-state footing
    // below: a reinit must not let a stale pre-reinit chord or bind
    // probability carry into the first post-reinit _quant.process() call
    // (see this function's closing _pitch_q assignment).
    _grav_mask = 0; _grav_prob = 0.f; _grav_bound = false; _chord_pc = 0;
    _ticks_since_fire = 0; _note_ticks = 0;   // PULL glide's note-length memory
    // _bus_dc.Process() only ever runs from _control_tick(), i.e. once per
    // SynthEngine::kCtrlInterval samples (500 Hz at 48 kHz) -- NOT once per
    // sample. daisysp::DcBlock::Init(rate) sizes its pole from the rate it is
    // told Process() will be called at (dcblock.cpp: gain_ = 1 - 10/rate), so
    // it must be told the CALL rate, sample_rate / kCtrlInterval, not the
    // audio sample rate itself (task-10-review.md finding 1: at sample_rate
    // the corner lands near 0.017 Hz, a ~9.6 s time constant, instead of the
    // intended ~1.6 Hz). Contrast with PartFx::_tap_dc (part_fx.cpp), which
    // IS Process()ed every sample and is correctly Init(sample_rate) there --
    // do not "fix" one to match the other, they run at genuinely different
    // rates.
    _bus_dc.Init(sample_rate / static_cast<float>(SynthEngine::kCtrlInterval));
    _ctrl_ctr = 0;                              // first process() runs a tick
    _quant.init(sample_rate, SynthEngine::kCtrlInterval);   // slew in ticks
    // Song offset (spec 2026-10-18 root-and-wobl-knobs §2.1): init generated
    // a fresh phrase above (_mod.init), outside the lane's rebuild counter, so
    // it latches here -- from the root the quantizer still holds, since
    // neither Instrument::init nor Quantizer::init resets it. Taking the
    // count as seen makes _control_tick latch only on the NEXT rebuild.
    _seen_builds = _mod.pitch_phrase_builds();
    _song_offset = song_offset_for_root(_quant.root_semis());
    _pitch_q = _pitch_to = _quant.process(pitch_pre_quant(), _pitch_floor_semis());
    _chord.init();
    _sounding_n = 0;
}

// The modulation term alone: what the lanes add to the knob, before the base
// and before any clamping. target_raw() below adds the base to exactly this,
// and the LED law displays exactly this (spec 2026-08-16 §3.1) -- one
// expression, so the MODULATION CONTRIBUTION cannot drift between display and
// audio. Narrower than it used to be: since DPTH (spec 2026-08-19
// voice-knobs-dpth-edge), the TOTAL target can still differ between the two.
// On a sampler deck, _control_tick's LANE_MOTION write scales
// _base[LANE_MOTION] by sampler_cfg::kMotionBaseScale (0.5) before adding
// this same _mod_term(), while target_raw(LANE_MOTION) -- what the LED law
// reads -- adds this _mod_term() to the unhalved base. Only the modulation
// term itself is guaranteed to be the one shared expression; the base it
// gets added to is not.
float Part::_mod_term(int slot) const {
    float d = (slot == LANE_PITCH) ? 1.f : _depth;
    if (slot == LANE_SOURCE && _engine_id == ENGINE_SAMPLER)
        d = std::pow(d, sampler_cfg::kSourceModExp);
    // Sign picks the reading, magnitude scales (spec 2026-08-22 mod-sh-split
    // §4). Everything else in this expression is untouched -- master MOD, the
    // sampler SOURCE exponent above, and the operand order, so a positive
    // depth still produces exactly the float it produced before.
    const float td   = _tdepth[slot];
    const float lane = td < 0.f ? _mod.lane_output_stepped(slot)
                                : _mod.lane_output(slot);
    return _active[slot] ? lane * d * std::fabs(td) : 0.f;
}

float Part::target_raw(int slot) const {
    // Master MOD (ex-DEPTH) shapes the texture only; the PITCH lane is the
    // anchor and keeps its per-slot depth alone (spec 2026-07-17 mod-tide).
    // Die SOURCE-Lane ist auf einem Sampler-Deck die LESEPOSITION und greift
    // ueber die gesamte Aufnahme -- linear warf schon eine Prise MOD die
    // Position durchs Material (spec 2026-07-23 sampler-performance-fixes).
    // Bei MOD 1 unveraendert (1^n == 1); gebogen wird nur der untere Weg.
    //
    // Gilt in BEIDEN Modi: _targets[LANE_SOURCE] speist ueber _base_pos()
    // auch die Slice-Basisposition in STEP. Denselben Regler je nach Modus
    // verschieden tief wirken zu lassen waere genau die versteckte Kopplung,
    // die die FEEL-Spec abgeschafft hat.
    // Reads _engine_id here, NOT _pending_engine during a switch -- the
    // opposite of snap_sampler_cursor's rule (part.h), which counts the
    // target engine mid-switch. Deliberate, not an oversight: during the
    // fade the OLD engine is what is actually sounding, so shaping SOURCE's
    // MOD curve by the currently-sounding engine is defensible here even
    // though the two rules diverge.
    float mod = _mod_term(slot);
    float v = clampf(_base[slot] + mod, 0.f, 1.f);
    // LEVEL floor (play-test rev 2026-07-17): modulation may duck the part to
    // at most 40% of its set level, never into silence. Relative to the base,
    // so a hand-muted part (base 0) stays silent; FILT's deliberate fade and
    // the other slots are untouched.
    const float floor_v = kLevelFloor * _base[slot];
    if (slot == LANE_LEVEL && v < floor_v) v = floor_v;
    return v;
}

// PITCH target + TUNE offset (a bipolar +/-18-semi transpose, 0.5 = neutral).
// On a SYNTH part the sum is quantized afterwards, so the final audible pitch
// lands on the scale grid and both parts share one grid. On a SAMPLER part it
// is used as-is -- see the quantizer comment in _control_tick.
//
// Plus the song offset (_offset_norm(), part.h): the latched root distance,
// added BEFORE the quantizer so a song rebuilt in D quantizes onto D's grid
// exactly where the same song in C lands on C's, moved by the distance --
// the quantizer mask is root-relative, so this is exact except where the
// moved note would leave the 0..36 span (spec 2026-10-18 §3, measured).
// Added last: at offset 0 it is + 0.0f on the same sum, so the result is
// bit-identical.
//
// On a note deck the bound comes AFTER all of it (spec 2026-10-26
// pitch-range-law §4.2): base + MOD + TUNE + offset is summed unclamped and
// reflect_into mirrors a note that leaves the span at the edge, back inside
// by as far as it went out. The two clamps this replaces (the lane's, in
// target_raw, then this one) parked every overshoot on a rail, and the
// quantizer calls both rails the root: TUNE or a ROOT turn away from the
// centre piled the melody onto one note. A sum inside [0, 1] is untouched,
// bit for bit. Off a note deck (SAMPLER read position, BBD clock) the two
// clamps stay as they were. The sum is within [-2, 3] by construction (base
// 0..1, MOD +/-1, TUNE -30/36..+0.5 (_tune_norm), offset -5/36..+6/36), which
// is what the two passes of reflect_into cover. The fold's lower edge is the
// note floor, one octave below 0 (Quantizer::NOTE_FLOOR_SEMIS, 55 Hz).
float Part::pitch_pre_quant() const {
    if (_note_deck())
        return reflect_into(_base[LANE_PITCH] + _mod_term(LANE_PITCH)
                            + _tune_norm() + _offset_norm(),
                            _pitch_floor_norm());
    return clampf(target_raw(LANE_PITCH) + _tune_norm() + _offset_norm(), 0.f, 1.f);
}

float Part::target_value(int slot) const {
    return slot == LANE_PITCH ? _pitch_q : target_raw(slot);
}

// Same combine rule as target_raw, tapped from the SAME lanes — the FX breathe
// in the part's own character. Never quantized (that is a PITCH-lane concern).
float Part::fx_target_value(int slot) const {
    const float fd   = _fx_depth[slot];
    const float lane = fd < 0.f ? _mod.lane_output_stepped(slot)
                                : _mod.lane_output(slot);
    float mod = _fx_active[slot] ? lane * _depth * std::fabs(fd) : 0.f;
    return clampf(_fx_base[slot] + mod, 0.f, 1.f);
}

void Part::set_engine(EngineId e) {
    if (_switching ? e == _pending_engine : e == _engine_id) return;
    _pending_engine = e;
    _switching = true;
    _engine_fade.set_on(false);   // fade out; process() swaps at the idle point
}

// The engine drones while the aid is on, as in FLOW: that is one held note, and
// set_chord() moves it. Entering goes through the engine fade, so a long DECAY
// does not ring on over the root; leaving lets the drone decay like any note.
__attribute__((cold)) void Part::set_tuning(bool on) {
    if (on == _root_hold) return;
    const bool was = _tuning;
    _root_hold = on;
    _tuning = on && can_tune();
    if (_tuning) {
        _root_clear = true;
        if (!_switching) {
            _pending_engine = _engine_id;
            _switching = true;
            _engine_fade.set_on(false);
        }
    } else if (was) {
        _engine->set_flow(!_step_on);
        _engine->set_hold(_inhibit);
    }
}

void Part::set_step(bool on, int steps) {
    // Die steigende Flanke ist die Geste, nicht der Zustand: der Host pusht
    // hier jeden Control-Tick denselben Wert.
    if (_step_seen && on && !_step_on) _step_snap = true;
    _step_seen = true;
    _step_on = on;
    _mod.set_step(on, steps);
    const bool flow = !on || _tuning;
    bool skip = _engine->set_flow_redundant(flow);
#ifdef SPKY_TESTING
    if (_test_always_push_flow) skip = false;
#endif
    if (!skip) _engine->set_flow(flow);
}

int Part::_build_chord(float now, float to, float* chord) {
    const int n = _chord.build(to, _chord_mask(), _quant.root_semis(), chord,
                               _pitch_floor_semis());
    chord[0] = now;
    for (int i = 1; i < n; ++i) chord[i] = _beside(chord[i], now, to);
    for (int i = 0; i < n; ++i) _sounding[i] = chord[i];
    _sounding_n = n;
    return n;
}

void Part::trigger_manual() {
    _gate_ctr = _gate_len;
    float chord[ChordBuilder::kMaxNotes];
    // In STEP the voice keeps the pitch of its strike, so a strike by hand
    // lands on the note too, as a fire does in _control_tick.
    if (_step_on) _quant.end_slew();
    const int n = _build_chord(_step_on ? _pitch_to : _pitch_q, _pitch_to, chord);
    // A manual strike is an anchor by definition, not a groove note -- it
    // gets accent 0 (full strength) regardless of whatever accent the
    // sequencer's last STEP fire left in the engine. Same precedent as CHOKE:
    // trigger_manual() is a user gesture and is deliberately NOT subject to
    // the sequencer's policy (see the CHOKE comment on this method in
    // part.h). Without this push, a TRIG press landing while the engine held
    // a high accent struck at a fraction of full velocity and a shorter
    // decay -- measured: a press at _accent == 0.857143 differed from the
    // same press with the accent cleared in 9806/24000 rendered samples, max
    // |d| 0.0369 (spec 2026-08-15-step-accent-design.md section 4).
    _engine->set_accent(0.f);
    // Durch _flatten_for_sampler, genau wie der Fire-Pfad in
    // _fire_trigger(). Ohne das landeten bei COLOR > 0 bis zu vier Toene in
    // der SamplerEngine, bis der naechste _control_tick (<= 96 Samples) ueber
    // set_chord korrigiert -- weit genug fuer rund ein Dutzend Spawns mit
    // Oktavspruengen beim TRIG-Druck, auf einem Deck, das ausdruecklich EINE
    // Tonhoehe halten soll. Auf einer Synth-Part gibt der Helper nch
    // unveraendert zurueck, dort aendert sich also nichts.
    _engine->trigger_chord(chord, _flatten_for_sampler(chord, n));
}

void Part::new_phrase() {
    _mod.new_phrase();
    // On a FEED deck NEW also redraws the engine's own individual -- the
    // SPREAD signature and the per-pair feedback offsets. The counter makes it
    // progressive as well as deterministic; see the members' comment in
    // part.h.
    if (_engine_id == ENGINE_FEED)
        _feed.reseed(_seed_base ^ (0x46454544u + (++_new_ctr)));
}

float Part::max_voice_env() const {
    float m = 0.f;
    for (int v = 0; v < SynthEngine::kVoices; ++v) {
        const float e = voice_env(v);   // engine-qualified: 0 on test tone
        if (e > m) m = e;
    }
    return m;
}

// The tuning aid's own half of the control tick, in place of PULL's: the lanes
// rest at their knobs, and the quantizer's override holds one pitch class, the
// root. The offset is latched too: TUNE's root positions are the root's only
// with the offset of the root that is set (pitch/root_tune.h), and nobody hears
// the jump. Returns the melody's centre, the pitch to quantize.
__attribute__((cold)) float Part::_tuning_tick() {
    const int r = ((_quant.root_semis() % 12) + 12) % 12;
    _song_offset = song_offset_for_root(r);
    for (int i = 0; i < LANE_COUNT; ++i)
        if (i != LANE_PITCH) _tg[i] = _base[i];
    _quant.set_gravity(static_cast<uint16_t>(1u << r), true);
    return reflect_into(_base[LANE_PITCH] + _tune_norm() + _offset_norm(),
                        _pitch_floor_norm());
}

// Everything the engine and FX read at their own control rate: the five lane
// targets, the quantized pitch, the chord surface, the set_targets push, and
// the five FX target values. Runs on the SynthEngine::kCtrlInterval-sample
// raster, phase-aligned with SynthEngine's own control tick (see the
// _ctrl_ctr comment in part.h). Not idempotent -- it advances
// Quantizer::process's slew and re-evaluates ChordBuilder::set_color's zone
// hysteresis -- so process()'s raster-tick and fire-refresh branches must
// stay mutually exclusive (else if, not a second if); calling this twice on
// the same sample double-steps the glide.
void Part::_control_tick() {
    // Song offset re-latch (spec 2026-10-18 root-and-wobl-knobs §2.1): only
    // when the PITCH lane did a FULL rebuild since the last tick -- a SONG
    // rung, a FORM change, a STEPS length change, entering STEP, NEW. That
    // rebuild lands at a phrase wrap together with a brand-new melody, so the
    // jump is never heard on an old one. The partial RENEW renewals
    // (_renew_units / _renew_walk in lane.cpp) deliberately do NOT re-latch:
    // they swap part of a running song, and moving the offset there would
    // transpose half a song against the other half (the spec author's call).
    // A ROOT turn on its own does not re-latch either; it moves the grid only.
    //
    // Here, at the top of the tick, ahead of pitch_pre_quant() below: the
    // rebuild happens inside _mod.process(), and every PITCH fire runs this
    // tick before process() strikes its note (_fire_trigger), so the first
    // note of the new phrase already carries the new offset, whether it falls
    // on the wrap sample or later. Latched on every engine (the value
    // is a property of the song, not of the engine); _offset_norm() decides
    // whether it is applied.
    const uint32_t builds = _mod.pitch_phrase_builds();
    if (builds != _seen_builds) {
        _seen_builds = builds;
        _song_offset = song_offset_for_root(_quant.root_semis());
    }

    // LANE_PITCH is skipped on purpose: the assignment further down (after the
    // quantizer) writes _tg[LANE_PITCH] unconditionally, so target_raw's value
    // for that slot was only ever discarded. Nothing between the two points
    // reads _tg[LANE_PITCH] -- the only statements in between are
    // pitch_pre_quant(), which builds its sum from members (on a note deck
    // _base[LANE_PITCH] + _mod_term(LANE_PITCH), elsewhere target_raw(LANE_PITCH))
    // instead of reading the cache, _quant.process(), whose Quantizer holds no
    // reference to this Part and touches only its own state, and the _pitch_q
    // assignment.
    //
    // Bit-exact for the four remaining slots: target_raw is const, and reads
    // only _base, _active, _tdepth, _depth, _engine_id and the lane outputs, so
    // it neither writes _tg nor depends on which slots were visited before it.
    for (int i = 0; i < LANE_COUNT; ++i)
        if (i != LANE_PITCH) _tg[i] = target_raw(i);

    float pitch_raw = pitch_pre_quant();
    // Called unconditionally, even when the sampler discards the result: the
    // quantizer carries a slew counter and a hysteresis note across calls, and
    // skipping it while a part is on the sampler would leave that state frozen
    // and make the first synth tick after an engine switch depend on how long
    // the part spent as a sampler. Cheap, and it keeps the synth's behaviour
    // exactly what it was.
    // PULL: the override is pushed every tick, not only on a fire, because a
    // bound note follows the leader's chord LIVE -- when the leader
    // re-triggers, this deck glides onto the nearest tone of the new mask over
    // the quantizer's own 40 ms change slew. Measured 2026-08-22: a sounding
    // SYNTH note does follow a mask change (24000/24000 samples differ,
    // max |d| 0.544), so no re-trigger machinery is needed here.
    //
    // The glide length scales with the note length (heard and accepted
    // 2026-11-10, see docs/by-ear-decisions.md "PULL"):
    // a live retarget takes kPullGlideFrac of the longer of the previous note
    // and the current one so far, floored at the 40 ms change slew and capped
    // at kPullGlideMaxS. Only notes under ~160 ms keep today's 40 ms (a
    // 1.33 s note glides ~0.33 s); a slow deck's long note is bent over a
    // matching portamento instead of a 40 ms jerk. The
    // fire tick itself passes 0 -- a chord change landing on this deck's own
    // fire is a new note, not a bend.
    if (_tuning) {
        pitch_raw = _tuning_tick();
    } else {
        constexpr float kPullGlideFrac = 0.25f;
        constexpr float kPullGlideMaxS = 1.2f;
        const int32_t len = _note_ticks > _ticks_since_fire ? _note_ticks : _ticks_since_fire;
        const int max_calls = static_cast<int>(kPullGlideMaxS * _sr
                                               / static_cast<float>(SynthEngine::kCtrlInterval));
        int glide = static_cast<int>(kPullGlideFrac * static_cast<float>(len));
        if (glide > max_calls) glide = max_calls;
        if (_ticks_since_fire == 0) glide = 0;
        _quant.set_gravity(_grav_mask, _grav_bound, glide);
        // A STEP note is struck on its own pitch, never inside a change slew:
        // binding or freeing it above, a ROOT or a SCALE turn just before it
        // all arm one, and the voice keeps the pitch of its strike. FLOW keeps
        // the slew, there the voices follow it to its end.
        // _ticks_since_fire is 0 on the fire's own tick only.
        if (_step_on && _ticks_since_fire == 0) _quant.end_slew();
    }
    const float pitch_quantized = _quant.process(pitch_raw, _pitch_floor_semis());

    // The SAMPLER does not quantize. The quantizer is a melody device: it snaps
    // a lane's pitch onto the scale so composed notes land in key. The sampler
    // has no melody -- the morphagene-controls work switched its PITCH lane off
    // -- and TUNE there means one thing only: transpose this recording as a
    // whole, to match material that may be tonal, atonal, or plainly out of
    // tune. Snapping that to the instrument's scale is meaningless, and at the
    // knob's centre it was actively wrong: 0.5 of a 36-semitone span is exactly
    // 18 semitones, a tritone above the root, which most scales do not contain.
    // Measured at TUNE 0.5 with the PITCH lane off: three of the eight scales
    // snapped the "neutral" detent a semitone flat, one a semitone sharp, and
    // only four left it at unity -- so recorded material played back off-pitch
    // against its own source, and which way depended on the SCALE knob.
    // Unquantized, the centre is exactly 1.0 for every scale and root, and the
    // knob transposes continuously (the author's call: out-of-tune material has
    // to be tunable to the key, which a semitone grid cannot do).
    // The SAMPLER does not quantize (see the comment above). The BBD does not
    // either, but only in FLOW: STEP puts the clock on scale steps so the bend
    // is in the key, and FLOW leaves it continuous, which is the gesture FLOW
    // exists for.
    const bool unquantized = _engine_id == ENGINE_SAMPLER ||
                             (_engine_id == ENGINE_BBD && !_step_on);
    _pitch_q  = unquantized ? pitch_raw : pitch_quantized;
    _pitch_to = unquantized ? pitch_raw : _quant.landed();
    _tg[LANE_PITCH] = _detuned(_pitch_q);

    // MOTION's base reaches a sampler deck scaled, not discarded. Same layer,
    // same reasoning as _flatten_for_sampler and the disabled PITCH lane: the
    // INSTRUMENT layer decides what a sampler deck does with a lane every
    // other engine reads at face value.
    //
    // The scale is measured, not aesthetic; the measurement lives next to
    // sampler_cfg::kMotionBaseScale (sampler_config.h), which this block
    // reads. At base >= 0.5 the position jitter in SamplerEngine::_spawn_one
    // is uniform over an interval exactly content wide, so (SOURCE*span +
    // _scan_pos + jitter) mod content is uniform independently of both
    // summands: ORGANIZE and SCAN had provably zero effect on spawn position
    // (measured: means 12036 / 11896 / 11951 at SOURCE 0 / 0.25 / 0.9 over
    // content 24000). That degenerate state used to be reached
    // unconditionally, because nothing wrote the compiled-in base of 0.5 and
    // SuperModulator::set_range only ever touches LANE_PITCH -- which is why
    // the base used to be discarded outright. DPTH now writes that base
    // directly (Fireflow.cpp), so the same window is reachable on purpose, at
    // the top of DPTH's travel, instead of unconditionally at rest.
    //
    // Deliberately on _tg, not on _base: COLOR (cmod) and DENS (omod) below
    // read _mod.lane_output(LANE_MOTION) directly and are unaffected by this
    // scale.
    //
    // For scenario authors: set_target_base(part, LANE_MOTION, …) on a
    // sampler deck now DOES move the sound -- the reverse of the finding a
    // 2026-07-22 review recorded here, from before DPTH existed to write it.
    //
    // Open listening question, carried over unresolved from the code this
    // replaced: the lane stays bipolar, and clampf(…, 0.f, 1.f) below still
    // throws away whatever the sum falls below 0. Call the modulation term
    // mmod (= _mod_term(LANE_MOTION)). At DPTH 0 (base_eff 0) that is exactly
    // the old behaviour: mmod's negative half is clamped away entirely, so
    // the scatter PULSES -- sits at 0 for half the modulation period, then
    // jumps into a positive excursion -- instead of breathing evenly. Above
    // DPTH 0 the sum sits off the floor by base_eff, so the clamp bites
    // progressively less as DPTH rises and the pulse should soften toward a
    // breathe -- unmeasured where or how far. Two alternatives, if pulsing at
    // low DPTH is not the wanted shape: fabsf(mmod) for a continuous
    // full-rate version (both half-waves contribute, never a standstill), or
    // a rescaled bipolar mapping (0.5f + 0.5f*mmod) that breathes throughout
    // instead of pulsing. The hard clamp here is still the currently
    // accepted form (variant a, docs/by-ear-decisions.md) -- which of the
    // three wins, and whether DPTH changes the answer, is a listening
    // decision, not one this comment makes.
    if (_engine_id == ENGINE_SAMPLER) {
        _tg[LANE_MOTION] = clampf(
            _base[LANE_MOTION] * sampler_cfg::kMotionBaseScale + _mod_term(LANE_MOTION),
            0.f, 1.f);
    }

    // chord layer: refresh the surface every tick (cheap interval apply);
    // full voice-leading build only on a fire
    // COLOR is MOTION's third destination, alongside pan fan and drift (spec
    // 2026-07-18 color-motion-target). Bipolar additive: the knob is the
    // centre, MOTION swings +/-kColorMod around it at MOD = 1. The gate makes
    // COLOR = 0 exactly silent by construction.
    const float cgate = clampf(_color / kColorGate, 0.f, 1.f);
    const float cmod  = _active[LANE_MOTION]
        ? _mod.lane_output(LANE_MOTION) * _depth * kColorMod * cgate
        : 0.f;
    _color_eff = clampf(_color + cmod, 0.f, 1.f);
    _chord.set_color(_color_eff);
    // Stereo width (spec 5.7, Task 7): the SAME effective COLOR the chord
    // layer just received, so a BBD deck's width breathes with MOTION exactly
    // the way the chord surface does. Default no-op (engine_iface.h), so
    // every other engine is untouched.
    _engine->set_width(_color_eff);

    // DENS -> grain overlap, with MOTION's swing on top (spec 2026-07-21
    // morphagene-controls). Pushed straight at _sampler rather than through
    // _engine: it is a sampler-only parameter, and _sampler is a concrete
    // member here just as it is for the voice row (part.h). On a synth part
    // this is one float store into an engine nobody is listening to.
    const float omod = _active[LANE_MOTION]
        ? _mod.lane_output(LANE_MOTION) * _depth * kOverlapMod
        : 0.f;
    _overlap_eff = clampf(_overlap + omod, 0.f, 1.f);
    _sampler.set_overlap(_overlap_eff);

    // Slice-groove side channel (spec 2026-07-22): the step clock rides the
    // same raster as every other engine push. Same idiom as set_overlap --
    // sampler-only, pushed at _sampler directly.
    // FEEL and dispersion (spec 2026-07-23) ride the same push, and between
    // them read BOTH values COLOR produced above: two consumers, two
    // different values of the same knob. Which gets which, and why, is
    // explained at the two calls below.
    if (_engine_id == ENGINE_SAMPLER) {
        _sampler.set_step_clock(_mod.pitch_step_samples());
        // Die beiden COLOR-Pushes lesen ABSICHTLICH verschiedene Werte, und
        // die Regel dahinter ist allgemeiner als dieser Regler:
        // DISKRETE EREIGNISSE BEKOMMEN KEINEN VERSTECKTEN SWING,
        // KONTINUIERLICHE TEXTUREN SCHON.
        //
        // FEEL ist Akzenttiefe auf einzelnen komponierten Noten -- eine
        // atmende Akzenttiefe waere genau die versteckte Kopplung, die die
        // FEEL-Spec abgeschafft hat. Also der rohe Knopf.
        //
        // Die Streuung ist eine Eigenschaft der WOLKE, und MOTION besitzt
        // dort bereits jede andere Streuachse: Position, Pan, Spawn-Timing.
        // Die Tonhoehe davon auszunehmen hiesse, eine Achse still stehen zu
        // lassen, waehrend die anderen drei atmen. Also _color_eff.
        //
        // Gepusht wird in BEIDEN Modi. Die Felder sind in STEP schlicht
        // wirkungslos (_spawn_slice liest sie nicht); ein Modus-Gate waere
        // Zustand ohne Sicherheitsgewinn.
        _sampler.set_feel(_color);
        _sampler.set_dispersion(_color_eff);
    }

    float chord[ChordBuilder::kMaxNotes];
    // apply() runs unconditionally even when the sampler discards its result:
    // ChordBuilder carries zone hysteresis and voice-leading state across
    // calls, and skipping it on a sampler part would freeze that state and
    // make the first synth tick after an engine switch depend on how long the
    // part had been a sampler. Same reasoning as the quantizer call above.
    //
    // The chord is spelled on the note the root is heading for, not on the
    // point it has reached: spelled on the way, a third or fifth would jump
    // whenever the root passes a scale note.
    const float to = _detuned(_pitch_to);
    int nch = _chord.apply(to, _chord_mask(),
                           _quant.root_semis(), chord, _pitch_floor_semis());
    // PULL, leader side. Taken here rather than after the flatten because the
    // flatten is a sampler-only collapse and a sampler publishes nothing
    // anyway -- reading before it keeps the two concerns separate.
    // A ZAP deck publishes none either: most of its notes are not heard as
    // notes, so it has no harmony to offer the other deck.
    _chord_pc = (_note_deck() && _engine_id != ENGINE_ZAP) ? pc_mask12(chord, nch) : 0;
    // While the root glides (PULL, a ROOT or SCALE turn), every upper voice
    // glides too, on the same curve, from where it is to its own new tone.
    const float step = _quant.slew_step();
    if (step < 1.f && !unquantized)
        for (int i = 1; i < nch; ++i)
            chord[i] = i < _sounding_n ? lerpf(_sounding[i], chord[i], step)
                                       : _beside(chord[i], _tg[LANE_PITCH], to);
    chord[0] = _tg[LANE_PITCH];
    for (int i = 0; i < nch; ++i) _sounding[i] = chord[i];
    _sounding_n = nch;
    nch = _flatten_for_sampler(chord, nch);
    if (_tuning) {                           // the tuning aid: the root alone
        chord[0] = _tg[LANE_PITCH];
        nch = 1;
    }
    _engine->set_chord(chord, nch);

    // Raster-rate push is safe because both receivers smooth on their own
    // side and neither ever sees the 96-sample staircase raw: SynthEngine::
    // process runs _targets[LANE_LEVEL] through a ~10 ms smoother, and
    // PartFx::process runs each of the five FX values through a 2 ms
    // smoother. Do not "optimize away" that smoothing -- it is what makes
    // this raster hold inaudible. (PartFx does skip its smoothers between
    // two pushes once all five have settled; that skip changes no value.)
    _engine->set_targets(_tg, _tune);
    float fxv[FXT_COUNT];
    for (int i = 0; i < FXT_COUNT; ++i) fxv[i] = fx_target_value(i);
    _fx.set_targets(fxv);

    // Excitation bus (spec §6, Tasks 9 + 10). Three enabled-by-flag sources,
    // each one control block late for its own reason:
    //   - _fx.tape_tap(): order within one sample is _control_tick() ->
    //     _engine->process() -> _fx.process() (Part::process, part.h), so
    //     the value read here is whatever the LAST sample of the PREVIOUS
    //     block left cached in PartFx -- no delay line of our own needed
    //     (Task 9's mechanism, unchanged).
    //   - _other_deck_tap: pushed by Instrument once per control block, from
    //     the SIBLING part's dry output latched at the end of the block
    //     before this one (instrument.cpp) -- symmetric and independent of
    //     which part CHOKE processes first (task-10-brief-addendum.md
    //     section D).
    //   - _audio_in_tap: this part's own doing, latched the same way
    //     Instrument latches its cross-deck floats -- see the capture point
    //     in Part::process (part.h).
    // Sum first, DC-block and soft-clip the SUM second: tape_tap() is
    // already DC-blocked and fast_tanh-clipped inside PartFx (that bound is
    // what makes tape_tap() a safe getter for ANY caller), but the cross-deck
    // and audio-in taps arrive un-blocked, and three sources summed can
    // reach toward 3.0 even when each is individually bounded. Both clips
    // stay -- fast_tanh(fast_tanh(x)) ~= x well below unity, so the double
    // compression is inaudible at ordinary levels and only bites in
    // self-oscillation territory, exactly where spec §6 wants a bound
    // (task-10-brief-addendum.md section E; a Task 12 listening item, not a
    // defect here). IPartEngine::set_excitation defaults to a no-op
    // (engine_iface.h), so this changes nothing for TestToneEngine,
    // SamplerEngine, SYNTH or WAVE; only SynthEngineT<BodyVoice> forwards it
    // anywhere, and BodyVoice hard-gates on SUB > 0 regardless of what this
    // sum contains (part.h set_voice_sub comment; BodyVoice::process).
    float bus = 0.f;
    if (_src_tape)  bus += _fx.tape_tap();
    if (_src_deck)  bus += _other_deck_tap;
    if (_src_audio) bus += _audio_in_tap;
    bus = fast_tanh(_bus_dc.Process(bus));
    _excitation_eff = bus;   // observer only (excitation_eff(), part.h)
    _engine->set_excitation(bus);
}

// --- the cold blocks of Part::process ---------------------------------------
//
// Part::process itself lives in part.h, inline, so that every call site can
// inline the per-sample path (see the comment on its definition there). The
// four blocks below are the ones that do NOT run every sample; each keeps its
// guard at the call site in part.h and its body here, statement for statement
// as process() carried it.

// Guard in part.h: `if (_switching && _engine_fade.is_idle())`. The fade value
// is read there BEFORE that test, and that order is load-bearing -- it decides
// which call of the ramp the swap lands on, and therefore how far apart
// engine_id()'s flip and the fade's end are. Do not reorder the two.
void Part::_engine_swap() {
#if defined(SPKY_PROBE_MARKS)
    const uint32_t t0 = *probe_clock;
    uint32_t tb0 = t0, tb1 = t0;
#endif
    // ENGINE turned A -> B -> A inside the fade re-points _pending_engine back
    // to A: the swap then lands on the engine that was playing all along.
    const bool changed = _pending_engine != _engine_id;
    _engine_id = _pending_engine;
    if (changed || !_root_clear) ++_engine_epoch;   // the tuning aid is no new engine
    _tuning = _root_hold && can_tune();
    _engine = _engine_for(_engine_id);
    _engine_wants_in = _engine->consumes_input();   // pairs with _engine
    // On a SAMPLER deck the PITCH lane is a read position, and on a BBD deck in
    // FLOW it is the continuous clock bend -- on both, the sweep IS the feature
    // and a slot sequencer would make it a staircase. Pushed at the two sites
    // where _engine_id is written, the same convention _engine_wants_in
    // follows, so the two cannot drift apart.
    //
    // This names the same two engines as the quantizer bypass in
    // _control_tick (SAMPLER || (BBD && !_step_on)) for the same underlying
    // reason -- on those decks the PITCH lane is not a note -- but it does NOT
    // derive from it. Do not move this to that per-tick site.
    _mod.set_flow_melody(_engine_id != ENGINE_SAMPLER && _engine_id != ENGINE_BBD);
    // The rhythm develops on a ZAP deck only.
    _mod.set_evolver(_engine_id == ENGINE_ZAP ? &_zap_evo : nullptr);
    // The BBD holds charge, and IPartEngine has no swap-away notification --
    // Part only ever pushes state INTO the engine being swapped in. Without
    // this a deck switched away from and back to returns the previous take.
#if defined(SPKY_PROBE_MARKS)
    tb0 = *probe_clock;
#endif
    if (_engine_id == ENGINE_BBD) _bbd.reset();
#if defined(SPKY_PROBE_MARKS)
    tb1 = *probe_clock;
#endif
    // The sampler's ring was not written while another engine ran: what it
    // holds is from before, so its history starts over (spec 2026-11-07-
    // sampler-records-other-deck-on-the-bar §4.2).
    if (_engine_id == ENGINE_SAMPLER && changed) _sampler.ring_reset();
    // Same reason for every other engine in STEP: an unselected engine is not
    // processed, so its voices froze mid-note and would resume it on return.
    // FLOW keeps the frozen drone -- resuming it is the intended behaviour.
    // A landing on the same engine was never away, so its note rings on.
    if (_step_on && changed) _engine->silence();
    // The tuning aid starts here: what still rings goes, and the FLOW edge
    // makes the engine strike the root as its drone.
    if (_root_clear && _tuning) {
        _engine->set_flow(false);
        _engine->silence();
    }
    _root_clear = false;
    _engine->set_flow(!_step_on || _tuning);               // re-sync state
    _engine->set_hold(_inhibit && !_tuning);
    _engine->set_gate(_last_gate);   // the freshly swapped-in engine
    if (_last_master_hz > 0.f) _engine->set_cycle(1.f / _last_master_hz);
    _switching = false;
    _engine_fade.set_on(true);
    // A freshly swapped-in engine holds none of the previous engine's
    // pushed state -- set_targets()/set_chord() never reached it while
    // it was inactive -- so re-arm the raster to run _control_tick()
    // later in THIS SAME process() call, rather than up to
    // SynthEngine::kCtrlInterval - 1 samples from now on its power-on
    // defaults (e.g. TestToneEngine's 220 Hz _freq, test_tone_engine.h).
    _ctrl_ctr = 0;
#if defined(SPKY_PROBE_MARKS)
    ProbeSwap& s = probe_swap;
    s.total = *probe_clock - t0;
    s.bbd   = tb1 - tb0;
    s.eng   = static_cast<int>(_engine_id);
    if (s.total > s.total_max) s.total_max = s.total;
    if (s.bbd > s.bbd_max) s.bbd_max = s.bbd;
    ++s.n;
#endif
}

// Guard in part.h: `if (hz != _last_master_hz && hz > 0.f)`, i.e. this runs
// only when the master lane's rate actually moved.
void Part::_push_master_cycle(float hz) {
    _last_master_hz = hz;
    _engine->set_cycle(1.f / hz);
}

// Guard in part.h: `if (fired && !_note_suppressed)`, called after the
// raster/fire branches. `fired` is true whenever this runs, so one of those two
// branches has already run _control_tick() exactly once for this sample.
void Part::_fire_trigger() {
    if (_engine_id == ENGINE_SAMPLER) {
        const int slot = _mod.pitch_cur_step();
        _sampler.set_phrase_pos(slot, _mod.pitch_steps(),
                                pg_metric_weight(slot));
    }
    if (_engine_id == ENGINE_BBD) _bbd.latch_clock();
    if (_engine_id == ENGINE_ZAP) {
        // Which sound this hit is: the step and the phrase value it holds. A
        // roll belongs to a step grid; in FLOW the sound holds instead.
        _zap.set_step(_mod.pitch_cur_step(), _mod.pitch_phrase_value(),
                      _step_on ? _zap_evo.roll(_mod.active_pattern(), _mod.pitch_cur_step()) : 1);
        _zap.set_step_clock(_mod.pitch_step_samples());
    }
    float chord[ChordBuilder::kMaxNotes];
    // build() unconditionally, for the same state reason as apply() in
    // _control_tick.
    int nch = _build_chord(_tg[LANE_PITCH], _detuned(_pitch_to), chord);
    nch = _flatten_for_sampler(chord, nch);
    // Before the strike, like set_material_character inside the engine: the
    // note being triggered must be struck with ITS OWN accent, not with the
    // one the previous fire left behind.
    _engine->set_accent(_mod.pitch_note_accent());
    _engine->trigger_chord(chord, nch);
}

// Guard in part.h: `if (g != _last_gate)`, with g == gate() computed there
// after _gate_ctr has been advanced.
void Part::_gate_edge(bool g) {
    _last_gate = g;
    _engine->set_gate(g);
}
