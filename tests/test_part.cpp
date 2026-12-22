#include <doctest/doctest.h>
#include <cmath>
#include <algorithm>
#include <vector>
#include <set>
#include "parts/part.h"
using namespace spky;

TEST_CASE("part: inactive target contributes only its base value") {
    Part p;
    p.init(48000.f, 5);
    p.set_target_active(LANE_SIZE, false);
    p.set_target_base(LANE_SIZE, 0.3f);
    p.mod().set_range(1.f);
    float l, r;
    for (int i = 0; i < 1000; ++i) p.process(l, r);
    CHECK(p.target_value(LANE_SIZE) == doctest::Approx(0.3f));
}

TEST_CASE("part detune: engine pitch shifts but pitch_cv stays quantized") {
    Part p; p.init(48000.f, 1u);
    p.set_target_depth(LANE_PITCH, 0.f);       // isolate the base value
    p.set_target_base(LANE_PITCH, 0.5f);
    p.set_tune(0.5f);
    float l, r;
    for (int i = 0; i < 4000; ++i) p.process(l, r);   // ride out the quantizer slew
    float cv0 = p.pitch_cv();
    p.set_detune_cents(50.f);                  // +50 cents on the engine pitch
    for (int i = 0; i < 4000; ++i) p.process(l, r);
    CHECK(p.pitch_cv() == doctest::Approx(cv0));       // rack CV out unchanged
}

TEST_CASE("part: active target modulates around its base, clamped to [0,1]") {
    Part p;
    p.init(48000.f, 5);
    p.set_target_active(LANE_PITCH, true);
    p.set_target_base(LANE_PITCH, 0.5f);
    p.set_target_depth(LANE_PITCH, 1.f);
    p.set_depth(1.f);
    p.mod().set_range(1.f);
    p.mod().set_shape(0.5f);
    p.mod().set_rate(0.6f);
    float minv = 1.f, maxv = 0.f, l, r;
    for (int i = 0; i < 48000; ++i) {
        p.process(l, r);
        float t = p.target_value(LANE_PITCH);
        if (t < minv) minv = t;
        if (t > maxv) maxv = t;
    }
    CHECK(maxv > minv);
    CHECK(minv >= 0.f);
    CHECK(maxv <= 1.f);
}

TEST_CASE("part: DEPTH 0 pins texture targets to base (pitch is exempt)") {
    Part p;
    p.init(48000.f, 5);
    p.set_target_active(LANE_SIZE, true);
    p.set_target_base(LANE_SIZE, 0.5f);
    p.set_depth(0.f);
    p.mod().set_range(1.f);
    float l, r;
    for (int i = 0; i < 5000; ++i) {
        p.process(l, r);
        CHECK(p.target_value(LANE_SIZE) == doctest::Approx(0.5f));
    }
}

TEST_CASE("part: a PITCH fire raises the gate") {
    Part p;
    p.init(48000.f, 5);
    p.set_target_active(LANE_PITCH, true);
    p.mod().set_rate(0.7f);
    bool saw_gate = false;
    float l, r;
    for (int i = 0; i < 48000; ++i) {
        p.process(l, r);
        if (p.gate()) saw_gate = true;
    }
    CHECK(saw_gate);
}

TEST_CASE("part: SCALE mode lands pitch only on allowed dorian degrees") {
    Part p;
    p.init(48000.f, 5);
    p.set_target_active(LANE_PITCH, true);
    p.set_target_base(LANE_PITCH, 0.5f);
    p.mod().set_range(1.f);
    p.mod().set_rate(0.6f);
    float l, r;
    for (int i = 0; i < 48000; ++i) {
        p.process(l, r);
        float semis = p.pitch_cv() * 36.f;
        int k = static_cast<int>(semis + 0.5f);
        CHECK(std::fabs(semis - k) < 1e-4f);                       // on the grid
        CHECK(((SCALE_MASKS[SCALE_DORIAN] >> (k % 12)) & 1) == 1); // in dorian
    }
}

TEST_CASE("part: FREE mode restores the raw continuous pitch path") {
    Part p;
    p.init(48000.f, 5);
    p.quant().set_mode(QuantMode::Free);
    p.set_target_base(LANE_PITCH, 0.5f);
    p.set_target_depth(LANE_PITCH, 0.f);
    float l, r;
    p.process(l, r);
    CHECK(p.pitch_cv() == doctest::Approx(0.5f));   // off-grid value passes through
}

TEST_CASE("part: inactive fx target contributes only its base value") {
    Part p;
    p.init(48000.f, 5);
    p.set_fx_target_base(FXT_FLUX_TIME, 0.37f);
    p.mod().set_range(1.f);
    float l, r;
    for (int i = 0; i < 1000; ++i) p.process(l, r);
    CHECK(p.fx_target_value(FXT_FLUX_TIME) == doctest::Approx(0.37f));
}

TEST_CASE("part: FXT_FLUX_TIME's base default is the neutral x1") {
    // The BBD reads this target as a multiplier around 0.5 == x1. A base of
    // 0.4 -- the value it carried while the target was retired and unread --
    // would put every un-modulated deck permanently 1.3x off its own synced
    // grid, which is the kind of bug that reads as "the delay is slightly
    // wrong" for weeks.
    Part p;
    p.init(48000.f, 0x1234abcdu, nullptr, nullptr, 0);
    CHECK(p.fx_target_value(FXT_FLUX_TIME) == doctest::Approx(0.5f));
}

TEST_CASE("part: active fx target modulates around its base, clamped") {
    Part p;
    p.init(48000.f, 5);
    p.set_fx_target_active(FXT_FLUX_TIME, true);
    p.set_fx_target_base(FXT_FLUX_TIME, 0.5f);
    p.set_fx_target_depth(FXT_FLUX_TIME, 1.f);
    p.set_depth(1.f);
    p.mod().set_range(1.f);
    p.mod().set_rate(0.6f);
    float minv = 1.f, maxv = 0.f, l, r;
    for (int i = 0; i < 48000; ++i) {
        p.process(l, r);
        float t = p.fx_target_value(FXT_FLUX_TIME);
        if (t < minv) minv = t;
        if (t > maxv) maxv = t;
    }
    CHECK(maxv > minv);
    CHECK(minv >= 0.f);
    CHECK(maxv <= 1.f);
}

TEST_CASE("part: master DEPTH 0 pins fx targets to base") {
    Part p;
    p.init(48000.f, 5);
    p.set_fx_target_active(FXT_REV_SEND, true);
    p.set_fx_target_base(FXT_REV_SEND, 0.4f);
    p.set_depth(0.f);
    p.mod().set_range(1.f);
    float l, r;
    for (int i = 0; i < 5000; ++i) {
        p.process(l, r);
        CHECK(p.fx_target_value(FXT_REV_SEND) == doctest::Approx(0.4f));
    }
}

TEST_CASE("part: fx targets are never quantized (unlike the PITCH lane)") {
    Part p;
    p.init(48000.f, 5);   // boots in SCALE mode
    p.set_fx_target_base(FXT_FX_MIX, 0.437f);   // off any scale grid
    float l, r;
    p.process(l, r);
    CHECK(p.fx_target_value(FXT_FX_MIX) == doctest::Approx(0.437f));
}

TEST_CASE("part: 4-output process yields sends that follow REV SEND") {
    Part p;
    p.init(48000.f, 5);
    p.set_fx_target_base(FXT_REV_SEND, 1.f);    // send fully open
    float l, r, sl, sr;
    for (int i = 0; i < 2000; ++i) p.process(l, r, sl, sr);
    CHECK(sl == doctest::Approx(l));            // sin(pi/2) = 1
    p.set_fx_target_base(FXT_REV_SEND, 0.f);
    for (int i = 0; i < 2000; ++i) p.process(l, r, sl, sr);   // ride out smoother
    CHECK(sl == doctest::Approx(0.f));
}

TEST_CASE("part: boots on the synth engine and hums in FLOW (drone promise)") {
    Part p;
    p.init(48000.f, 5);
    CHECK(p.engine_id() == ENGINE_SYNTH);
    float energy = 0.f, l, r;
    for (int i = 0; i < 48000; ++i) {
        p.process(l, r);
        energy += l * l;
    }
    CHECK(p.active_voices() >= 1);
    CHECK(energy > 1e-3f);
}

// DENSE 0 leaves only the downbeat/anchor slot able to fire, so after the
// guaranteed first-sample fire (STEP entry: step -1 -> 0) the next natural
// note is a full cycle away. Settle past that single note's decay before
// checking silence, so the manual trigger is the only voice left.
TEST_CASE("part: manual trigger fires at the current pitch and raises the gate") {
    Part p;
    p.init(48000.f, 5);
    p.set_voice_decay(0.f);   // shortest decay ratio: settle window stays short
    p.set_step(true, 8);
    p.mod().set_density(0.f);     // anchor-only: next natural fire is a cycle away
    float l, r;
    for (int i = 0; i < 10000; ++i) p.process(l, r);   // past the boot note's decay
    CHECK(p.active_voices() == 0);          // silent before the tap
    p.trigger_manual();
    CHECK(p.gate());
    p.process(l, r);
    CHECK(p.active_voices() == 1);
}

// Restores the coverage lost when PROBABILITY was removed (the old test used
// set_probability(0) to freeze all natural firing, isolating a manual trigger
// so a full decay tail could be measured over several seconds of silence).
// DENSITY can no longer freeze the downbeat slot (it is unmaskable by design,
// see test_gate_density.cpp), so instead of waiting for silence this measures
// the decay tail WITHIN the first cycle, before any second trigger can occur:
//   - DENSITY 0 leaves only the downbeat slot able to fire, so after the
//     guaranteed first-sample fire (STEP entry: step -1 -> 0) the NEXT
//     natural fire cannot happen before a full master cycle elapses.
//   - The fixed 50 ms measurement offset is well inside both cycles under
//     test (144 ms @ rate 0.8, ~622 ms @ rate 0.6), so no second trigger can
//     land before voice_env(0) is sampled, in either case.
// voice_env(0) is read (not active_voices()/silence) because SynthEngine's
// decay is 1.5x the cycle length (by spec) - a full cycle is NOT long enough
// for the tail to reach idle, so envelope LEVEL at a shared time offset is
// the observable that distinguishes a fast decay from a slow one.
//
// This only passes if Part is actually forwarding mod().set_rate/set_cycle
// to the engine: if that wiring broke, both engines would keep the default
// 1.0 s cycle (1.5 s decay) regardless of rate_norm, so voice_env(0) would be
// (near) IDENTICAL at the fixed offset instead of clearly separated.
TEST_CASE("part: decay length follows the master cycle (set_cycle forwarding)") {
    auto env_at_offset = [](float rate_norm, int offset_samples) {
        Part p;
        p.init(48000.f, 5);
        p.set_step(true, 8);          // cancels the boot FLOW auto-trigger
        p.mod().set_density(0.f);     // only the unmaskable downbeat slot fires
        p.mod().set_rate(rate_norm);
        float l, r;
        p.process(l, r);              // downbeat fires here (step -1 -> 0)
        REQUIRE(p.lane_fired(LANE_PITCH));
        REQUIRE(p.active_voices() == 1);   // exactly one voice: the downbeat
        for (int i = 0; i < offset_samples; ++i) p.process(l, r);
        return p.voice_env(0);
    };
    const int offset = 2400;   // 50 ms @ 48 kHz
    float fast = env_at_offset(0.8f, offset);   // ~6.9 Hz -> cycle ~0.144 s
    float slow = env_at_offset(0.6f, offset);   // ~1.6 Hz -> cycle ~0.622 s
    CHECK(slow > fast);
    CHECK(slow - fast > 0.3f);   // clearly separated, not just noise
}

TEST_CASE("part: engine switch test tone <-> synth is click-free") {
    Part p;
    p.init(48000.f, 5);
    float prev_l = 0.f, max_delta = 0.f;
    float l, r;
    for (int i = 0; i < 48000; ++i) {
        if (i == 12000) p.set_engine(ENGINE_TEST_TONE);
        if (i == 30000) p.set_engine(ENGINE_SYNTH);
        p.process(l, r);
        if (i > 0) max_delta = std::max(max_delta, std::fabs(l - prev_l));
        prev_l = l;
    }
    // a hard swap would step by the level difference (~0.3-0.5); the 4 ms
    // Hann fade keeps sample-to-sample deltas at waveform scale.
    CHECK(max_delta < 0.15f);
    CHECK(p.engine_id() == ENGINE_SYNTH);   // second switch completed
}

// An unselected engine is not processed, so its voices freeze mid-note. Swapped
// back in STEP the old note used to resume where it stopped (SYNTH/WAVE at
// envelope 0.9065 after 30 s away); Part now silences the incoming engine in
// STEP. In FLOW the frozen drone resuming is the intended behaviour.
namespace {
struct SwapRun {
    float rms_note = 0.f;    // 150..200 ms into the 3rd PITCH fire's note
    float rms_back = 0.f;    // swap landing .. next fire (capped at 1 s)
    int   back_samples = 0;
};

float rms_of(const std::vector<float>& v) {
    double s = 0.0;
    for (float x : v) s += double(x) * x;
    return v.empty() ? 0.f : float(std::sqrt(s / double(v.size())));
}

// norm -> master_hz is monotonic; the free-rate law is not worth copying here.
float rate_norm_for_hz(Part& p, float hz) {
    float lo = 0.f, hi = 1.f;
    for (int i = 0; i < 40; ++i) {
        const float mid = 0.5f * (lo + hi);
        p.mod().set_rate(mid);
        (p.mod().master_hz() < hz ? lo : hi) = mid;
    }
    return 0.5f * (lo + hi);
}

SwapRun step_swap_run(EngineId eng) {
    Part p;
    p.init(48000.f, 0x1234abcdu + 2u * 2654435761u);
    p.set_engine(eng);
    p.set_voice_attack(0.f);
    p.set_voice_decay(1.f);
    p.set_step(true, 8);
    p.mod().set_density(0.f);          // downbeat only: one fire per cycle
    p.mod().set_rate(rate_norm_for_hz(p, 0.15f));
    float l, r;
    SwapRun out;
    int fires = 0;
    for (int i = 0; i < 48000 * 30 && fires < 3; ++i) {
        p.process(l, r);
        if (p.lane_fired(LANE_PITCH)) ++fires;
    }
    REQUIRE(fires == 3);
    REQUIRE(p.engine_id() == eng);
    std::vector<float> note;
    for (int i = 0; i < 9600; ++i) {    // 200 ms
        p.process(l, r);
        if (i >= 7200) note.push_back(l);
    }
    out.rms_note = rms_of(note);
    p.set_engine(ENGINE_SAMPLER);       // silent, takes the fires while away
    for (int i = 0; i < 48000 * 2; ++i) p.process(l, r);
    REQUIRE(p.engine_id() == ENGINE_SAMPLER);
    p.set_engine(eng);
    int guard = 0;
    while (p.engine_id() != eng && guard++ < 2000) p.process(l, r);
    REQUIRE(p.engine_id() == eng);
    std::vector<float> back;
    for (int i = 0; i < 48000; ++i) {
        p.process(l, r);
        if (p.lane_fired(LANE_PITCH)) break;
        back.push_back(l);
    }
    out.back_samples = int(back.size());
    out.rms_back = rms_of(back);
    return out;
}

float flow_rms_before_and_back(EngineId eng, float& rms_back) {
    Part p;
    p.init(48000.f, 0x1234abcdu + 2u * 2654435761u);
    p.set_engine(eng);
    p.set_step(false, 8);
    float l, r;
    for (int i = 0; i < 48000 * 2; ++i) p.process(l, r);
    std::vector<float> before;
    for (int i = 0; i < 24000; ++i) { p.process(l, r); before.push_back(l); }
    p.set_engine(ENGINE_SAMPLER);
    for (int i = 0; i < 48000 * 2; ++i) p.process(l, r);
    p.set_engine(eng);
    int guard = 0;
    while (p.engine_id() != eng && guard++ < 2000) p.process(l, r);
    std::vector<float> back;
    for (int i = 0; i < 24000; ++i) { p.process(l, r); back.push_back(l); }
    rms_back = rms_of(back);
    return rms_of(before);
}
} // namespace

TEST_CASE("Part: a STEP deck swapped away and back does not resume its old note") {
    const struct { const char* name; EngineId id; } engines[] = {
        { "SYNTH", ENGINE_SYNTH }, { "WAVE", ENGINE_WAVE },
        { "BODY", ENGINE_BODY },   { "FEED", ENGINE_FEED },
        { "ZAP", ENGINE_ZAP },
    };
    for (const auto& e : engines) {
        SUBCASE(e.name) {
            const SwapRun run = step_swap_run(e.id);
            REQUIRE(run.rms_note > 1e-3f);          // the note really sounded
            REQUIRE(run.back_samples >= 4800);      // at least 100 ms observed
            CHECK(run.rms_back < 1e-3f * run.rms_note);
        }
    }
}

// ENGINE turned A -> B -> A inside the 4 ms fade re-points the pending engine
// back to A, so the swap lands on the engine that was already playing. That
// is no swap: its ringing note must survive.
TEST_CASE("Part: a STEP swap that lands on the same engine keeps the note") {
    Part p;
    p.init(48000.f, 0x1234abcdu + 2u * 2654435761u);
    p.set_engine(ENGINE_SYNTH);
    p.set_voice_attack(0.f);
    p.set_voice_decay(1.f);
    p.set_step(true, 8);
    p.mod().set_density(0.f);
    p.mod().set_rate(rate_norm_for_hz(p, 0.15f));
    float l, r;
    int fires = 0;
    for (int i = 0; i < 48000 * 30 && fires < 3; ++i) {
        p.process(l, r);
        if (p.lane_fired(LANE_PITCH)) ++fires;
    }
    REQUIRE(fires == 3);
    std::vector<float> note;
    for (int i = 0; i < 9600; ++i) {
        p.process(l, r);
        if (i >= 7200) note.push_back(l);
    }
    const float rms_note = rms_of(note);
    REQUIRE(rms_note > 1e-3f);
    const uint32_t epoch = p.engine_epoch();
    p.set_engine(ENGINE_SAMPLER);
    for (int i = 0; i < 48; ++i) p.process(l, r);   // 1 ms: still fading out
    REQUIRE(p.engine_epoch() == epoch);
    p.set_engine(ENGINE_SYNTH);
    int guard = 0;
    while (p.engine_epoch() == epoch && guard++ < 2000) p.process(l, r);
    REQUIRE(guard < 2000);
    REQUIRE(p.engine_id() == ENGINE_SYNTH);
    std::vector<float> after;
    for (int i = 0; i < 4800; ++i) {
        p.process(l, r);
        if (p.lane_fired(LANE_PITCH)) break;
        if (i >= 2400) after.push_back(l);
    }
    REQUIRE(after.size() == 2400u);
    CHECK(rms_of(after) > 0.1f * rms_note);
}

TEST_CASE("Part: a FLOW deck swapped away and back keeps sounding") {
    const struct { const char* name; EngineId id; } engines[] = {
        { "SYNTH", ENGINE_SYNTH }, { "WAVE", ENGINE_WAVE },
        { "BODY", ENGINE_BODY },   { "FEED", ENGINE_FEED },
        { "ZAP", ENGINE_ZAP },
    };
    for (const auto& e : engines) {
        SUBCASE(e.name) {
            float back = 0.f;
            const float before = flow_rms_before_and_back(e.id, back);
            REQUIRE(before > 1e-3f);
            CHECK(back > 0.1f * before);
        }
    }
}

TEST_CASE("part: engine ids stay patch-stable when BBD is appended") {
    CHECK(ENGINE_TEST_TONE == 0);
    CHECK(ENGINE_SYNTH == 1);
    CHECK(ENGINE_SAMPLER == 2);
    CHECK(ENGINE_WAVE == 3);
    // Appended, never renumbered: a saved patch stores the id, so moving one
    // silently reassigns every deck that used it.
    CHECK(ENGINE_BODY == 4);
    CHECK(ENGINE_BBD == 5);
    CHECK(ENGINE_FEED == 6);
    CHECK(ENGINE_ZAP == 7);
}

TEST_CASE("part: BODY switches through the existing 4 ms engine fade") {
    Part p;
    p.init(48000.f, 5u);
    float l, r;
    auto complete_switch = [&] {
        for (int i = 0; i < 500; ++i) p.process(l, r);
    };

    p.set_engine(ENGINE_BODY);
    complete_switch();
    CHECK(p.engine_id() == ENGINE_BODY);
    p.set_engine(ENGINE_SAMPLER);
    complete_switch();
    CHECK(p.engine_id() == ENGINE_SAMPLER);
    p.set_engine(ENGINE_BODY);
    complete_switch();
    CHECK(p.engine_id() == ENGINE_BODY);
}

TEST_CASE("part: a BODY deck sounds, and holds one note however big the chord") {
    Part p;
    p.init(48000.f, 5u);
    p.set_engine(ENGINE_BODY);
    float l, r;
    // The swap fade runs out before the energy is counted: in its first 4 ms
    // the boot engine is still fading out, and that tail alone is energy > 0
    // whatever the new engine does. RED (proven 2026-12-10): with the silent
    // ENGINE_SAMPLER selected here instead, the energy reads 0; counted from
    // the swap sample, as this case used to, the same silent deck read 0.0065.
    for (int i = 0; i < 960; ++i) p.process(l, r);
    REQUIRE(p.engine_id() == ENGINE_BODY);
    float energy = 0.f;
    for (int i = 0; i < 24000; ++i) {
        p.process(l, r);
        energy += l * l + r * r;
    }
    CHECK(energy > 0.f);                    // the deck is audible, not silent
    CHECK(p.active_voices() == 1);
    CHECK(p.max_voice_env() > 0.f);         // the meter reads the resonator

    // COLOR still builds a chord upstream -- Part does not know the engine is
    // monophonic -- but a one-voice engine holds the root and nothing else.
    // Before Task 8's clamp this re-struck the single voice every control
    // tick chasing the slots it had no voice for.
    p.set_depth(0.f);
    p.set_color(0.8f);
    for (int i = 0; i < 48000; ++i) p.process(l, r);
    CHECK(p.body().chord_n() >= 3);         // the surface pushed a real chord
    CHECK(p.body().sustain_count() == 1);   // the engine sustained one note
    CHECK(p.active_voices() == 1);
}

// The VOICE row is one panel row serving every engine ("no dead knobs"). On
// BODY each knob means something resonator-side (part.h), so each has to
// actually reach _body. Five of the six are judged by ear: the knob is moved
// on one of two otherwise identical struck decks and the two renders are
// compared -- how far apart they are, in dB below the untouched render. SUB is
// the exception and is read out of the engine instead, for the reason given
// at its check.
//
// The earlier form of this case could not go red (measured 2026-12-09: with
// `_body.set_resonance(n);` taken out of Part::set_voice_resonance it passed
// 7 of 7). It compared two renders with `!=`, and both began at the engine
// swap: for the first 4 ms SYNTH is still fading out, SYNTH hears the same
// six knobs, and one differing SYNTH sample is all `!=` needs.
//
// RED (proven 2026-12-10, one `_body.` forward taken out of part.h at a time):
//   set_attack     ATTACK row    -600 dB (the floor: the same samples)
//   set_decay      DECAY row     -600 dB
//   set_resonance  RESONANCE row -600 dB
//   set_sub        sub_level() reads 0.3, not 0.62
//   set_detune     DETUNE row    -600 dB; detune_spread_ct() 18, not 74.55
//   set_filt       FILT row      -600 dB
// Each removal turned its own row red and left the other four where they
// stand with every forward in place: +18.7, +3.2, +18.0, +4.0 and +11.9 dB.
TEST_CASE("part: the VOICE row reaches a BODY deck") {
    // SUB is the level of BODY's excitation bus (the deck's own FLUX tape).
    // This file's Part has no echo buffers, so nothing is on that bus and SUB
    // is silent here by design: both ends of the knob render the same samples
    // (measured, -600 dB). What is claimed is therefore the stored value;
    // that the value is HEARD is the FLUX case below, which goes red with
    // this forward as well. DETUNE is read here too, for its scale -- its
    // row below would pass on any spread that is merely different.
    {
        Part p;
        p.init(48000.f, 5u);
        p.set_engine(ENGINE_BODY);
        p.set_voice_sub(0.62f);
        p.set_voice_detune(0.71f);
        CHECK(p.body().sub_level() == doctest::Approx(0.62f));
        CHECK(p.body().detune_spread_ct()
              == doctest::Approx(0.71f * BodyEngine::kDetuneCeilCt));
    }

    constexpr int kLen = 24000;
    auto render = [](void (Part::*knob)(float), float v) {
        Part q;
        q.init(48000.f, 5u);
        // A STEP deck with nothing composed, so the one note in the capture
        // is the manual strike below. STEP because ATTACK is the length of
        // the strike: a FLOW deck bows, and a bow has no length to set.
        q.set_step(true, 8);
        q.mod().set_density(0.f);
        q.set_engine(ENGINE_BODY);
        // The swap fade runs out before anything is moved or captured. From
        // here on BODY is the only engine that is processed, so a knob that
        // moves the render moved it through _body and nothing else.
        float l, r;
        for (int i = 0; i < 960; ++i) q.process(l, r);
        REQUIRE(q.engine_id() == ENGINE_BODY);
        // The strike is the noise burst (RESO's middle zone). On the boot
        // character, the click, the exciter is one impulse and ATTACK has
        // next to nothing to lengthen (measured: -36.8 and -56.2 dB at the
        // two ends of the knob). Set on the engine itself, not through Part:
        // the baseline must not lean on a forward this case is judging.
        q.body().set_resonance(0.5f);
        if (knob) (q.*knob)(v);
        for (int i = 0; i < 192; ++i) q.process(l, r);   // two control ticks
        q.trigger_manual();
        std::vector<float> out;
        out.reserve(kLen);
        for (int i = 0; i < kLen; ++i) { q.process(l, r); out.push_back(l); }
        return out;
    };
    const std::vector<float> plain = render(nullptr, 0.f);
    REQUIRE(rms_of(plain) > 1e-3f);          // the deck sounds
    // The same render twice is the same samples, so every difference below is
    // the knob and not the engine drifting between runs.
    REQUIRE(render(nullptr, 0.f) == plain);

    // Each value is far from what the deck above stands on (ATTACK 2 % of the
    // cycle, DECAY 1.5 cycles, the noise burst, DETUNE 18 ct, FILT neutral).
    const struct { const char* name; void (Part::*knob)(float); float v; } rows[] = {
        { "ATTACK",    &Part::set_voice_attack,    1.f },
        { "DECAY",     &Part::set_voice_decay,     1.f },
        { "RESONANCE", &Part::set_voice_resonance, 1.f },
        { "DETUNE",    &Part::set_voice_detune,    1.f },
        { "FILT",      &Part::set_voice_filt,      1.f },
    };
    for (const auto& row : rows) {
        const doctest::String name(row.name);    // a bare char* prints as a pointer
        CAPTURE(name);
        const std::vector<float> moved = render(row.knob, row.v);
        std::vector<float> diff(plain.size());
        for (size_t i = 0; i < plain.size(); ++i) diff[i] = moved[i] - plain[i];
        const float rel_db = 20.f * std::log10(rms_of(diff) / rms_of(plain) + 1e-30f);
        MESSAGE("BODY ", name, ": the render moves by ", rel_db, " dB re the untouched one");
        CHECK(rel_db > -40.f);
    }
}

TEST_CASE("part: BODY's own FLUX tape reaches its excitation bus through Part::_control_tick") {
    // Task 9 (spec 2026-07-26 body-resonator, §6): Part::_control_tick()
    // (part.cpp) pushes _fx.tape_tap() into _engine->set_excitation() once
    // per control tick. Neither test_part_fx.cpp (PartFx in isolation) nor
    // test_body_engine.cpp (BodyEngine fed set_excitation() directly,
    // bypassing Part entirely) exercises that specific line -- this is the
    // one test where removing it is observable: an otherwise-identical BODY
    // deck must sound different once its own FLUX is switched on, because
    // doing so is the only thing that changes (its own echo now reaches its
    // own excitation bus; with FLUX off the deck's SUB gate is still open,
    // but nothing feeds it).
    //
    // Every other TEST_CASE in this file calls Part::init(sr, seed) with the
    // echo-buffer arguments left at their nullptr default, which pins
    // PartFx::_buf_ok false and makes FLUX a permanent no-op regardless of
    // set_fx_on() -- fine for those tests (none of them touch FLUX), but
    // this one needs real buffers, the same idiom test_instrument.cpp uses.
    // FX MIX is pinned to 0 so FLUX's own audible send-effect on the main
    // output stays bit-identical between the two renders (dry, either way);
    // the only channel left that CAN move the render is the excitation bus,
    // because the tap is captured pre-FX-MIX (part_fx.cpp) but consumed
    // by BODY's resonator, whose own dry output then differs. Without this,
    // FLUX's ordinary output-shaping would make the two renders diverge
    // regardless of whether Task 9's wiring exists at all, which is exactly
    // what happened the first time this test was written (see the WAVE/
    // SYNTH-style comment above about isolating claims from side effects).
    static std::vector<float> s_pbody_echo_l(Flux::kMaxSamples);
    static std::vector<float> s_pbody_echo_r(Flux::kMaxSamples);
    auto render = [](bool flux_on, float sub) {
        Part p;
        p.init(48000.f, 5u, s_pbody_echo_l.data(), s_pbody_echo_r.data());
        p.set_engine(ENGINE_BODY);
        p.set_voice_sub(sub);
        p.set_fx_target_base(FXT_FX_MIX, 0.f);      // isolate the tap from the send
        if (flux_on) p.fx().set_fx_on(FxBlock::Flux, true, true);
        std::vector<float> out;
        out.reserve(48000);
        float l, r;
        for (int i = 0; i < 48000; ++i) { p.process(l, r); out.push_back(l); }
        return out;
    };
    CHECK(render(false, 0.7f) != render(true, 0.7f));

    // Task 9 review (task-9-review.md), Minor 1. The isolation above rests
    // entirely on fx_target_value(FXT_FX_MIX) actually resolving to 0.f --
    // nothing before this asserted that. Pin SUB to 0 (excitation gate
    // closed, per BodyVoice's own guard) and require the two renders come
    // back IDENTICAL: with the excitation bus shut, FLUX on vs. off has no
    // channel left to move this render through EXCEPT a leaking FX MIX, so
    // an unexpected divergence here means the isolation assumption broke,
    // not that Task 9's wiring did.
    CHECK(render(false, 0.f) == render(true, 0.f));
}

TEST_CASE("part: WAVE switches through the existing 4 ms engine fade") {
    Part p;
    p.init(48000.f, 5u);
    float l, r;
    auto complete_switch = [&] {
        for (int i = 0; i < 500; ++i) p.process(l, r);
    };

    p.set_engine(ENGINE_WAVE);
    complete_switch();
    CHECK(p.engine_id() == ENGINE_WAVE);
    p.set_engine(ENGINE_SAMPLER);
    complete_switch();
    CHECK(p.engine_id() == ENGINE_SAMPLER);
    p.set_engine(ENGINE_WAVE);
    complete_switch();
    CHECK(p.engine_id() == ENGINE_WAVE);
}

TEST_CASE("part: WAVE is one voice in STEP and sustains the FLOW chord surface") {
    Part p;
    p.init(48000.f, 5u);
    float l, r;
    p.set_step(true, 8);                          // WAVE must enter STEP, not boot FLOW
    p.mod().set_density(0.f);
    p.set_engine(ENGINE_WAVE);
    for (int i = 0; i < 500; ++i) p.process(l, r);  // complete the fade
    REQUIRE(p.engine_id() == ENGINE_WAVE);

    p.trigger_manual();                           // an actual WAVE STEP trigger
    p.process(l, r);                               // STEP downbeat
    CHECK(p.active_voices() == 1);

    p.set_step(false, 8);
    p.set_depth(0.f);                              // high COLOR, no MOTION swing
    p.set_color(0.8f);
    for (int i = 0; i < 500; ++i) p.process(l, r);
    CHECK(p.wave().chord_n() >= 3);
    CHECK(p.active_voices() >= 3);
}

TEST_CASE("part: WAVE keeps VOICE edits made while sampler is active") {
    auto render_after_sampler_edit = [](float attack, float decay,
                                        float resonance, float filt) {
        Part p;
        p.init(48000.f, 91u);
        p.set_engine(ENGINE_SAMPLER);
        p.set_voice_attack(attack);
        p.set_voice_decay(decay);
        p.set_voice_resonance(resonance);
        p.set_voice_sub(0.62f);
        p.set_voice_detune(0.71f);
        p.set_voice_filt(filt);
        float l, r;
        for (int i = 0; i < 500; ++i) p.process(l, r);
        REQUIRE(p.engine_id() == ENGINE_SAMPLER);

        p.set_engine(ENGINE_WAVE);
        for (int i = 0; i < 500; ++i) p.process(l, r);
        REQUIRE(p.engine_id() == ENGINE_WAVE);
        CHECK(p.wave().sub_level() == doctest::Approx(0.62f));
        CHECK(p.wave().detune_spread_ct() == doctest::Approx(0.71f * WaveEngine::kDetuneCeilCt));

        p.set_step(true, 8);
        p.mod().set_density(0.f);
        p.trigger_manual();
        std::vector<float> out;
        out.reserve(4096);
        for (int i = 0; i < 4096; ++i) {
            p.process(l, r);
            out.push_back(l);
        }
        return out;
    };

    const auto base = render_after_sampler_edit(0.1f, 0.2f, 0.15f, 0.f);
    CHECK(base != render_after_sampler_edit(0.9f, 0.2f, 0.15f, 0.f));
    CHECK(base != render_after_sampler_edit(0.1f, 0.9f, 0.15f, 0.f));
    CHECK(base != render_after_sampler_edit(0.1f, 0.2f, 0.9f, 0.f));
    CHECK(base != render_after_sampler_edit(0.1f, 0.2f, 0.15f, 0.8f));
}

TEST_CASE("part: WAVE keeps composed chords while sampler remains flattened") {
    Part p;
    p.init(48000.f, 13u);
    p.set_depth(0.f);
    p.set_color(0.8f);
    float l, r;
    p.set_engine(ENGINE_WAVE);
    for (int i = 0; i < 500; ++i) p.process(l, r);
    REQUIRE(p.engine_id() == ENGINE_WAVE);
    CHECK(p.wave().chord_n() >= 3);

    // Existing sampler-part coverage pins the one-pitch sampler behavior.
    // This WAVE leg guards the engine qualification on _flatten_for_sampler:
    // a broadened sampler condition would collapse this surface to one note.
    p.set_engine(ENGINE_SAMPLER);
    for (int i = 0; i < 500; ++i) p.process(l, r);
    CHECK(p.engine_id() == ENGINE_SAMPLER);
}

TEST_CASE("part: the test tone engine reports zero active voices") {
    Part p;
    p.init(48000.f, 5);
    p.set_engine(ENGINE_TEST_TONE);
    float l, r;
    for (int i = 0; i < 1000; ++i) p.process(l, r);   // ride out the 4 ms fades
    CHECK(p.engine_id() == ENGINE_TEST_TONE);
    CHECK(p.active_voices() == 0);
}

// Composed-note sustain routed to the GATE output (rhythm-groove-design.md
// section 3). SYNCED + tempo 60 + rate norm 0.5 lands on division index 8
// ("1/4", cpb 1) -> base_hz 1 Hz -> PITCH lane rate = base_hz * kLaneRatio
// (2.0) = 2 Hz; with the step-clock a step is 48000/(8*2) = 3000 samples
// regardless of the 16-step count. Mirrors the ModLane-level timing in "gate
// releases before the next note when the gap is long"
// (tests/test_gate_density.cpp), but observed through Part.
TEST_CASE("part: gate sustains the composed STEP note, releasing before the next downbeat") {
    Part p;
    p.init(48000.f, 5);
    p.set_step(true, 16);
    p.mod().set_density(0.f);      // anchor-only: notes at steps 0 and 8 (L=8)
    p.mod().set_synced(true);
    p.mod().set_tempo_bpm(60.f);
    p.mod().set_rate(division_knob(11)); // 1/4 -> PITCH lane 2 Hz: 3000 samples/step
    const int step_samples = 3000;
    std::vector<char> gate;
    float l, r;
    for (int n = 0; n < 24000; ++n) { p.process(l, r); gate.push_back(p.gate()); }
    CHECK(gate[10]);                          // note sounding just after the downbeat
    // note_len is capped at 4 < the 8-step gap, so the gate MUST fall in between
    CHECK_FALSE(gate[7 * step_samples + 10]);
    int run = 0;                              // high run from the downbeat: 1..4 steps
    while (run < 24000 && gate[run]) ++run;
    CHECK(run >= 1 * step_samples - 2);
    CHECK(run <= 4 * step_samples + 2);
}

// FLOW must be unaffected by the composed-sustain wiring: ModLane::gate_state()
// returns true unconditionally in FLOW, so Part::gate() must NOT OR that in —
// only the retrigger pulse (_gate_ctr) should ever raise the gate here.
TEST_CASE("part: gate in FLOW stays pulse-only (never permanently high)") {
    Part p;
    p.init(48000.f, 5);   // boots in FLOW (drone); no set_step() call
    CHECK_FALSE(p.gate());   // nothing has fired yet: low at the very first sample
    bool saw_low = false;
    float l, r;
    for (int n = 0; n < 24000; ++n) {   // 0.5 s
        p.process(l, r);
        if (!p.gate()) saw_low = true;
    }
    CHECK(saw_low);
}

TEST_CASE("part: COLOR never touches pitch CV or gate (chords are engine-side)") {
    Part a, b;
    a.init(48000.f, 123u);
    b.init(48000.f, 123u);
    b.set_color(0.8f);                             // chords on part B's twin only
    a.set_step(true, 8); b.set_step(true, 8);
    for (int i = 0; i < 96000; ++i) {
        float al, ar, bl, br;
        a.process(al, ar);
        b.process(bl, br);
        CHECK(a.pitch_cv() == b.pitch_cv());       // exact — CV contract survives
        CHECK(a.gate() == b.gate());
    }
}

TEST_CASE("part: chord size follows COLOR") {
    Part p;
    p.init(48000.f, 5u);
    CHECK(p.chord_size() == 1);
    p.set_color(0.5f);
    float l, r;
    for (int i = 0; i < 4800; ++i) p.process(l, r);   // apply() refreshes slots
    CHECK(p.chord_size() == 3);
    p.set_color(0.0f);
    for (int i = 0; i < 4800; ++i) p.process(l, r);
    CHECK(p.chord_size() == 1);
}

TEST_CASE("part: COLOR swept and returned to 0 renders like never touched") {
    Part a, b;
    a.init(48000.f, 42u);
    b.init(48000.f, 42u);
    float al, ar, bl, br;
    for (int i = 0; i < 4800; ++i) { a.process(al, ar); b.process(bl, br); }
    b.set_color(0.9f);                             // sweep up...
    for (int i = 0; i < 4800; ++i) { b.process(bl, br); a.process(al, ar); }
    // now both back at COLOR 0 — but b carries surface history; release it
    b.set_color(0.f);
    a.set_step(true, 8); b.set_step(true, 8);      // drop surfaces, STEP world
    for (int i = 0; i < 48000; ++i) {
        a.process(al, ar);
        b.process(bl, br);
    }
    // state cleanliness: identical firing (pitch CV) from here on
    for (int i = 0; i < 48000; ++i) {
        a.process(al, ar);
        b.process(bl, br);
        CHECK(a.pitch_cv() == b.pitch_cv());
    }
}

TEST_CASE("part: COLOR reaches the chord builder through process(), not the setter") {
    Part p;
    p.init(48000.f, 5u);
    p.set_depth(0.f);                 // MOD = 0: today's-behaviour invariant
    p.set_color(0.5f);
    float l, r;
    for (int i = 0; i < 4800; ++i) p.process(l, r);
    CHECK(p.chord_size() == 3);       // triad zone, exactly the knob position
    p.set_color(0.75f);
    for (int i = 0; i < 4800; ++i) p.process(l, r);
    CHECK(p.chord_size() == 4);
    p.set_color(0.f);
    for (int i = 0; i < 4800; ++i) p.process(l, r);
    CHECK(p.chord_size() == 1);
}

// --- COLOR as a MOTION target (spec 2026-07-18 color-motion-target) ---

namespace {
// Run one part for `n` samples, recording the chord size on every PITCH-lane
// fire. Returns the sizes seen, in order.
static std::vector<int> chord_sizes_over(Part& p, int n) {
    std::vector<int> sizes;
    float l, r;
    for (int i = 0; i < n; ++i) {
        p.process(l, r);
        if (p.lane_fired(LANE_PITCH)) sizes.push_back(p.chord_size());
    }
    return sizes;
}
} // namespace

TEST_CASE("color-mod: COLOR 0 stays one note whatever MOD and MOTION do") {
    Part p;
    p.init(48000.f, 5u);
    p.set_color(0.f);
    p.set_depth(1.f);
    p.set_target_active(LANE_MOTION, true);
    p.set_step(true, 8);
    auto sizes = chord_sizes_over(p, 480000);      // 10 s, many MOTION cycles
    REQUIRE(!sizes.empty());
    for (int n : sizes) CHECK(n == 1);
}

TEST_CASE("color-mod: MOD 0 hands the ChordBuilder the knob, exactly") {
    Part p;
    p.init(48000.f, 5u);
    p.set_depth(0.f);
    p.set_target_active(LANE_MOTION, true);
    float l, r;
    for (float knob : {0.f, 0.2f, 0.5f, 0.77f, 1.f}) {
        p.set_color(knob);
        for (int i = 0; i < 480; ++i) p.process(l, r);
        CHECK(p.color_eff() == knob);              // exact, not Approx
    }
}

TEST_CASE("color-mod: a barely-open knob reaches up into chords") {
    Part p;
    p.init(48000.f, 5u);
    p.set_color(0.02f);                            // 2% of travel; gate fully open
    p.set_depth(1.f);
    p.set_target_active(LANE_MOTION, true);
    p.set_step(true, 8);
    auto sizes = chord_sizes_over(p, 480000);
    REQUIRE(!sizes.empty());
    int maxn = 0;
    for (int n : sizes) if (n > maxn) maxn = n;
    CHECK(maxn >= 2);                              // the swing is additive, not a ceiling
}

TEST_CASE("color-mod: density varies per note at a mid knob position") {
    Part p;
    p.init(48000.f, 5u);
    p.set_color(0.35f);                            // near the 2/3-note zone edge (0.375)
    p.set_depth(1.f);
    p.set_target_active(LANE_MOTION, true);
    p.set_step(true, 8);
    auto sizes = chord_sizes_over(p, 480000);
    REQUIRE(sizes.size() > 4);
    int mn = sizes[0], mx = sizes[0];
    for (int n : sizes) { if (n < mn) mn = n; if (n > mx) mx = n; }
    CHECK(mn < mx);                                // spread, not specific sizes
}

TEST_CASE("color-mod: an inactive MOTION target modulates nothing") {
    Part p;
    p.init(48000.f, 5u);
    p.set_color(0.5f);
    p.set_depth(1.f);
    p.set_target_active(LANE_MOTION, false);
    float l, r;
    for (int i = 0; i < 48000; ++i) {
        p.process(l, r);
        CHECK(p.color_eff() == 0.5f);              // exact
    }
}

TEST_CASE("color-mod: deterministic — same seed, same density sequence") {
    Part a, b;
    a.init(48000.f, 7u);
    b.init(48000.f, 7u);
    for (Part* p : {&a, &b}) {
        p->set_color(0.35f);
        p->set_depth(1.f);
        p->set_target_active(LANE_MOTION, true);
        p->set_step(true, 8);
    }
    auto sa = chord_sizes_over(a, 240000);
    auto sb = chord_sizes_over(b, 240000);
    CHECK(sa == sb);
    REQUIRE(!sa.empty());
}

TEST_CASE("part: an engine swapped in off the raster gets the commanded target immediately") {
    // Finding 3 regression. Before the fix, the engine-swap block in
    // process() completed the swap but left Part::_ctrl_ctr running on its
    // old schedule, so a freshly active engine got no set_targets()/
    // set_chord() push until the next natural raster tick -- up to
    // kCtrlInterval-1 samples on its power-on defaults. For TestToneEngine
    // that default is _freq = 220.f (test_tone_engine.h), not the commanded
    // pitch.
    //
    // Two warm-up process() calls (still on the boot engine) before
    // set_engine(): the SoftSwitch fade-out is a fixed 191-sample countdown
    // from the sample set_engine() starts it, so this lands the swap at
    // absolute sample 193 -- one sample past a raster tick (192), i.e. the
    // worst-case off-raster phase, which maximizes the stale window a bug
    // would leave (up to kCtrlInterval - 1 samples, here ending at the next
    // tick at 288).
    //
    // The swap sample itself is unusable as a probe: is_idle() -- and so the
    // swap -- fires exactly when SoftSwitch's fade output is at its silent
    // floor, and stays at/near exactly 0 for a few samples after (idle ->
    // rise transition), so amplitude there is dominated by the fade, not by
    // which engine state is behind it. Zero-crossing counting a window later
    // in the stale range sidesteps that: a positive scale factor from the
    // fade never flips the sign of the raw tone.
    // A tone held at the commanded 880 Hz completes ~1.3 cycles in an
    // 80-sample window (80/48000 s), i.e. several sign changes; a tone stuck
    // on TestToneEngine's 220 Hz power-on default cannot complete even half
    // a cycle in that window from a phase-0 start, i.e. zero sign changes.
    // That gap is what this test asserts on -- no exact-value/bit-matching
    // against a reference engine needed.
    Part p;
    p.init(48000.f, 11u);
    p.quant().set_mode(QuantMode::Free);   // passthrough: no slew to settle
    p.mod().set_rate(0.f);                 // park the LFOs so no lane fires in this window
    p.set_target_active(LANE_PITCH, false);
    p.set_target_base(LANE_PITCH, 1.f);    // commanded freq = 110 * 8^1 = 880 Hz

    float l = 0.f, r = 0.f;
    p.process(l, r);
    p.process(l, r);                       // two warm-up calls, see comment above
    p.set_engine(ENGINE_TEST_TONE);

    int swap_sample = -1;
    for (int i = 2; i < 96 * 4 && swap_sample < 0; ++i) {
        p.process(l, r);
        if (p.engine_id() == ENGINE_TEST_TONE) swap_sample = i;
    }
    REQUIRE(swap_sample == 193);   // pins the precondition this test relies on
    REQUIRE((swap_sample % SynthEngine::kCtrlInterval) != 0);   // deliberately off-raster

    int crossings = 0;
    float prev = 0.f;
    bool have_prev = false;
    for (int i = swap_sample + 1; i <= swap_sample + 80; ++i) {
        p.process(l, r);
        if (l == 0.f) continue;            // ambiguous fade-zero sample near the swap; skip
        if (have_prev && ((prev < 0.f) != (l < 0.f))) ++crossings;
        prev = l;
        have_prev = true;
    }
    // >=1 already rules out the 220 Hz power-on default from a phase-0
    // start over 80 samples (it cannot complete a half cycle); >=2 leaves
    // margin.
    CHECK(crossings >= 2);
}

TEST_CASE("part: targets reach the engine on the 96-sample raster") {
    // The quantized pitch is recomputed at the control tick and held between
    // ticks. pitch_cv() reads _pitch_q, so it must be a staircase with 96-
    // sample treads -- not a fresh value every sample.
    Part p;
    p.init(48000.f, 3u);
    p.set_target_active(LANE_PITCH, true);
    p.set_target_base(LANE_PITCH, 0.5f);
    p.set_target_depth(LANE_PITCH, 1.f);
    p.set_depth(1.f);
    p.quant().set_mode(QuantMode::Free);    // no grid, so any change shows
    p.mod().set_range(1.f);
    p.mod().set_smooth(0.f);
    p.mod().set_rate(0.9f);
    // This test is about Part's control-tick raster, not about the melody
    // engine: since spec 2026-08-13 flow-melody-engine task 8, Part::init
    // pushes set_flow_melody(true) for SYNTH (this Part's engine, the boot
    // default), which turns pitch_cv() into a phrase-slot staircase that
    // barely moves inside a 20-tick window instead of the continuous LFO
    // this test's margins (9 changes over 20 ticks) were measured against.
    // Force the continuous-LFO path explicitly so this test keeps exercising
    // what it names -- the FLOW melody engine's own behavior is covered by
    // tests/test_flow_melody_wiring.cpp and tests/test_flow_melody.cpp.
    p.mod().set_flow_melody(false);

    // Pin both the interval and the phase: every sample where pitch_cv()
    // changes must be either a raster tick (index % kCtrlInterval == 0) or a
    // sample where the PITCH lane fired (the event refresh legitimately
    // updates off-raster). This is what actually ties Part's counter to
    // SynthEngine's -- a bare change-count bound would pass under a
    // regressed raster interval too.
    float l, r;
    int changes = 0;
    bool any_change = false;
    float prev = p.pitch_cv();
    for (int i = 0; i < 96 * 20; ++i) {
        p.process(l, r);
        const float now = p.pitch_cv();
        if (now != prev) {
            ++changes;
            any_change = true;
            const bool on_raster = (i % SynthEngine::kCtrlInterval) == 0;
            const bool on_fire = p.lane_fired(LANE_PITCH);
            CHECK((on_raster || on_fire));
        }
        prev = now;
    }
    CHECK(any_change);
    // Finding 6: the phase check above (on_raster || on_fire) passes just as
    // well under a raster that fires on every 2nd or 3rd tick (192- or
    // 288-sample interval -- still a multiple of kCtrlInterval), i.e. a
    // regression that makes the raster coarser stays green with only that
    // check. Pin a lower bound too. This scenario observes 9 changes (all
    // of them on-raster; PITCH never fires here) over the 20 ticks this loop
    // renders; 6 leaves comfortable margin below that while still well
    // above what a 192- or 288-sample raster would produce over the same
    // window (10 and ~7 tick opportunities respectively, each hit at
    // roughly the same rate as here).
    CHECK(changes >= 6);
}

TEST_CASE("part: LEVEL reaches the engine (set_targets push) only on the raster") {
    // No public accessor exposes the raster-held _tg cache directly:
    // target_value(LANE_LEVEL) and fx_target_value() both recompute live and
    // bypass it entirely (part.cpp:55-65), and SynthEngine/PartFx keep the
    // pushed value and its own smoother private. TestToneEngine is the one
    // place the push is externally visible at all: set_targets() there
    // writes _amp = t[LANE_LEVEL] with no smoothing (test_tone_engine.h),
    // unlike SynthEngine's 10 ms level smoother or PartFx's 2 ms smoothers,
    // so its audio output is a direct, undistorted readout of whatever was
    // last pushed.
    //
    // Rather than reverse-engineering that amplitude out of the sine (fragile
    // -- tried it, the algebra is right but nails down bit-exactness only
    // asymptotically near the peak), run a second, independent TestToneEngine
    // ("shadow") fed the LIVE value every sample instead of Part's
    // raster-held cache, phase-locked to Part's real engine by starting both
    // from the same first active sample. If Part's push were live too, the
    // two outputs would always agree; because it is raster-held, they must
    // agree exactly AT a tick (both just received the identical fresh value)
    // and are free to disagree between ticks (the live target has moved on
    // but Part's cache has not).
    Part p;
    p.init(48000.f, 7u);
    p.fx().set_comp(0.f);   // 0 = bit-exact bypass (comp.h); the only always-on FX block

    // Land the engine-switch activation exactly on a raster tick. This is
    // STILL needed after Finding 3's fix, just for a different reason than
    // before: that fix re-arms Part::_ctrl_ctr to 0 in the swap block, so
    // TestToneEngine gets the commanded target on its very first active
    // sample regardless of where the swap lands (the cold-start staleness
    // this comment used to describe is gone). But re-arming the counter
    // also re-phases Part's raster from then on to (swap sample, swap
    // sample + kCtrlInterval, ...) -- harmless in general, but this test's
    // `i % kCtrlInterval == 0` checks below assume the raster is still on
    // Part's original 0, kCtrlInterval, 2*kCtrlInterval, ... grid from
    // construction. Landing the swap ON that grid keeps the re-phase a
    // no-op. The SoftSwitch fade-out is a fixed 191-sample countdown from
    // the sample set_engine() effectively starts it; one warm-up
    // process() call first (still on the boot engine, otherwise inert)
    // shifts that countdown by one sample, from absolute sample 191 to
    // 192 -- a multiple of kCtrlInterval.
    float warm_l, warm_r;
    p.process(warm_l, warm_r);
    p.set_engine(ENGINE_TEST_TONE);

    p.set_target_active(LANE_PITCH, false);
    p.set_target_base(LANE_PITCH, 1.f);       // freq = 110 * 8^1 = 880 Hz, fixed
    p.quant().set_mode(QuantMode::Free);       // passthrough: no slew to settle

    p.set_target_active(LANE_LEVEL, true);
    p.set_target_base(LANE_LEVEL, 0.8f);
    p.set_target_depth(LANE_LEVEL, 1.f);
    p.set_depth(1.f);
    p.mod().set_range(1.f);
    p.mod().set_smooth(0.f);
    p.mod().set_rate(1.f);                     // fast LFO: visible movement inside 96 samples

    TestToneEngine shadow;
    shadow.init(48000.f);
    float shadow_tg[LANE_COUNT] = { 0.f, 0.f, 0.f, 0.f, 0.f };
    shadow_tg[LANE_PITCH] = 1.f;                // matches Part's fixed PITCH target exactly

    float l, r;
    int  since_switch = 0;
    int  first_active_abs_i = -1;
    bool tick_mismatch = false;
    bool off_tick_exact_mismatch = false;

    for (int i = 0; i < 96 * 30; ++i) {
        const int abs_i = i + 1;                // +1 for the warm-up sample above
        p.process(l, r);
        const bool tone_active = (p.engine_id() == ENGINE_TEST_TONE);
        if (!tone_active) continue;             // shadow starts the instant Part's real tone does
        if (first_active_abs_i < 0) first_active_abs_i = abs_i;

        const float live = p.target_raw(LANE_LEVEL);   // same call _control_tick() makes internally
        shadow_tg[LANE_LEVEL] = live;
        float sl, sr;
        shadow.set_targets(shadow_tg, 0.5f);
        shadow.process(sl, sr);

        ++since_switch;
        if (since_switch <= 300) continue;      // let the 4 ms engine-switch fade settle

        const bool at_tick = (abs_i % SynthEngine::kCtrlInterval) == 0;
        const float d = std::fabs(l - sl);
        if (at_tick) {
            if (d > 1e-4f) tick_mismatch = true;
        } else {
            // Bit-exact, not a tolerance: target_raw(LANE_LEVEL) is a pure,
            // side-effect-free read (part.cpp: target_raw() is const, only
            // combines already-held state), so the "live" value fed to the
            // shadow is the exact same float Part's own _control_tick() read
            // when it last pushed -- both engines then run an identical,
            // phase-locked PITCH oscillator, so l and sl must be bit-for-bit
            // identical at every sample of the hold, not just at the tick.
            // Any per-sample leak into the LEVEL push -- e.g. a stray write
            // that bypasses the raster -- would perturb l here while sl
            // (fed the still-correctly-held live value) stayed put, so this
            // is independent information from tick_mismatch above, which
            // only ever samples the instant right after a fresh push.
            if (l != sl) off_tick_exact_mismatch = true;
        }
    }

    // Finding 5: assert the precondition the warm-up above exists to
    // establish, rather than leaving it an unstated coincidence of the fade
    // length and the warm-up count. If SoftSwitch's fade length or the Hann
    // table size ever changes, this fails here, by name, instead of showing
    // up downstream as an opaque tick_mismatch that points at the raster.
    REQUIRE(first_active_abs_i >= 0);
    REQUIRE((first_active_abs_i % SynthEngine::kCtrlInterval) == 0);

    // At every raster tick Part just latched the same live value the shadow
    // is fed every sample, so the two engines must agree there.
    CHECK_FALSE(tick_mismatch);
    // Task 4 (spec 2026-07-19 mod-plane-control-rate) moved LANE_LEVEL --
    // a texture lane -- onto the same 96-sample tick() raster as Part's own
    // push cache, phase-locked to it. That makes the old "the streams must
    // pull apart somewhere off-tick" divergence check a strictly laxer
    // restatement of tick_mismatch above (both would now trivially pass
    // together) -- it carries no information of its own. Assert the
    // Part-specific guarantee this test exists for instead: Part's
    // raster-held push is bit-exact against the live-fed shadow for the
    // WHOLE hold, not merely close-enough at the instant it refreshes. If
    // any per-sample path ever leaked into the LEVEL push again, l would
    // drift off sl between ticks and this fails; a laxer tolerance (or the
    // old, inverted divergence check) would not have caught it.
    // Scope note: this catches the held lane VALUE moving off-raster (a
    // per-sample write that changes what is pushed). It does not catch a
    // hypothetical per-sample push that keeps re-pushing the SAME already-
    // held value on every sample instead of only at the tick -- the shadow
    // would be fed that identical value too, so l and sl would still agree.
    // That would be a raster-cadence regression with no observable float
    // divergence here, not something this assertion is positioned to see.
    CHECK_FALSE(off_tick_exact_mismatch);
}

// --- STEP-Einstiegs-Snap: die Flanke (spec 2026-07-23) ---------------------
//
// Hosts pushen set_step in JEDEM Control-Tick mit dem Schalterzustand
// (Fireflow.cpp:503), nicht nur beim Wechsel. Der Snap darf deshalb an der
// FLANKE haengen und nicht am Zustand, sonst schnappt das Deck jeden Tick neu
// und stuende dauerhaft still auf dem Raster.
TEST_CASE("part: the FLOW->STEP edge raises the snap request exactly once") {
    Part p;
    p.init(48000.f, 0, nullptr, nullptr, 0);

    // Erste Beobachtung des Schalters nach init(): KEIN Snap. Ein Patch, der
    // mit STEP an geladen wird, erzeugt hier eine steigende Flanke, aber es
    // gab keine Geste und keine Wolke, aus der man kaeme.
    p.set_step(true, 8);
    CHECK(p.take_step_snap() == false);

    // Zurueck in die Wolke und wieder heraus: DAS ist die Geste.
    p.set_step(false, 8);
    CHECK(p.take_step_snap() == false);
    p.set_step(true, 8);
    CHECK(p.take_step_snap() == true);

    // Genau einmal -- take_ loescht das Flag.
    CHECK(p.take_step_snap() == false);

    // Derselbe Zustand noch einmal gepusht ist keine Flanke.
    p.set_step(true, 8);
    CHECK(p.take_step_snap() == false);

    // Und der Rueckweg in die Wolke schnappt nicht.
    p.set_step(false, 8);
    CHECK(p.take_step_snap() == false);
}

// --- init() muss die Flankenerkennung mit zuruecksetzen (spec 2026-07-23) --
//
// init() ist nicht nur Konstruktion: der VCV-Host ruft inst.init(...) bei
// jedem Audiogeraete- oder Samplerate-Wechsel erneut auf, mitten in der
// Session. Wenn dabei _step_on auf false zurueckgesetzt wird, aber _step_seen
// (die Beobachtung "der Schalter wurde schon einmal gesehen") stehen bleibt,
// sieht der naechste set_step(true, ...)-Push -- der lediglich denselben,
// physisch weiter gehaltenen Schalterzustand vom Host bestaetigt -- wie eine
// steigende Flanke aus. Ein Reinit waehrend STEP gehalten wird darf keinen
// Snap erzeugen, den niemand gestisch ausgeloest hat.
TEST_CASE("part: init() resets the STEP edge memory so a mid-session reinit cannot fake a gesture") {
    Part p;
    p.init(48000.f, 0, nullptr, nullptr, 0);

    // Eine echte Geste: raus aus der Wolke, rein in STEP.
    p.set_step(false, 8);
    p.set_step(true, 8);
    CHECK(p.take_step_snap() == true);   // Flag konsumiert.

    // Samplerate-Wechsel waehrend STEP physisch weiter gehalten wird: der
    // Host ruft init() erneut auf, der Schalter selbst hat sich nicht bewegt.
    p.init(44100.f, 0, nullptr, nullptr, 0);

    // Derselbe (unveraenderte) Schalterzustand wird erneut gepusht. Das ist
    // keine Geste -- init() darf hier keine Flanke vorspiegeln.
    p.set_step(true, 8);
    CHECK(p.take_step_snap() == false);
}

TEST_CASE("part: FLOW to STEP latches the shuffle value already pushed in that control update") {
    Part current_order;
    Part stale_order;
    current_order.init(48000.f, 0, nullptr, nullptr, 0);
    stale_order.init(48000.f, 0, nullptr, nullptr, 0);

    // Rack pushes every control value once per control tick. The shared
    // target must arrive first: entering STEP copies it into the lane's
    // latched timing grid immediately.
    current_order.mod().set_shuffle(1.f);
    current_order.set_step(true, 8);

    // This is the former Rack order. A simultaneous knob update + STEP entry
    // latches the previous straight target; the later push cannot repair the
    // active pair.
    stale_order.set_step(true, 8);
    stale_order.mod().set_shuffle(1.f);

    constexpr float between_straight_and_shuffled_edge = 0.15f;
    CHECK(current_order.mod().pitch_step_at_phase(
              between_straight_and_shuffled_edge) == 0);
    CHECK(stale_order.mod().pitch_step_at_phase(
              between_straight_and_shuffled_edge) == 1);
}

TEST_CASE("part: a negative fx depth steps where the positive twin glides") {
    // Same magnitude, same lane, same base -- only the sign differs. At
    // SMOOTH 0.7 the continuous reading visits a large number of distinct
    // values and the held one a handful (engine-side echo of the lane gates
    // in tests/test_lane_sh.cpp).
    auto run = [](float depth) {
        Part p;
        p.init(48000.f, 5);
        p.set_step(false, 0);                 // FLOW, as the VCV host pushes
        p.set_fx_target_active(FXT_FLUX_TIME, true);
        p.set_fx_target_base(FXT_FLUX_TIME, 0.5f);
        p.set_fx_target_depth(FXT_FLUX_TIME, depth);
        p.set_depth(1.f);
        p.mod().set_range(1.f);
        p.mod().set_rate(0.6f);
        p.mod().set_smooth(0.7f);
        std::set<float> distinct;
        float l, r;
        for (int i = 0; i < 48000 * 4; ++i) {
            p.process(l, r);
            distinct.insert(p.fx_target_value(FXT_FLUX_TIME));
        }
        return distinct.size();
    };
    const size_t glides = run(+0.8f);
    const size_t steps  = run(-0.8f);
    CHECK(steps * 20 < glides);
    CHECK(steps > 1);          // it still moves; a pinned target is not S&H
}

TEST_CASE("part: depth sign selects the reading, it does not invert it") {
    // The load-bearing rule (spec §4). In STEP at SMOOTH 0 the two lane
    // readings are the same signal (measured max|difference| == 0.000000,
    // tests/test_lane_sh.cpp), so at equal magnitude the two signs must
    // produce the SAME target -- not mirrored ones.
    auto run = [](float depth) {
        Part p;
        p.init(48000.f, 5);
        p.set_step(true, 8);
        p.set_fx_target_active(FXT_FLUX_TIME, true);
        p.set_fx_target_base(FXT_FLUX_TIME, 0.5f);
        p.set_fx_target_depth(FXT_FLUX_TIME, depth);
        p.set_depth(1.f);
        p.mod().set_range(1.f);
        p.mod().set_rate(0.6f);
        p.mod().set_smooth(0.f);
        float l, r, last = 0.f;
        for (int i = 0; i < 48000 * 4; ++i) {
            p.process(l, r);
            last = p.fx_target_value(FXT_FLUX_TIME);
        }
        return last;
    };
    const float pos = run(+0.8f);
    const float neg = run(-0.8f);
    CHECK(neg == doctest::Approx(pos).epsilon(1e-6));
    CHECK(pos != doctest::Approx(0.5f));   // and it actually moved off base
}

TEST_CASE("part: an over-range negative depth clamps to -1, not to 0") {
    // Today's clamp is 0..1, so -3 lands on 0 and the target stops moving
    // altogether. Both halves of this gate matter: it must MOVE (the old
    // clamp pins it) and it must stay INSIDE the lane's own +-1 (a widened
    // clamp that forgot its floor would not).
    Part p;
    p.init(48000.f, 5);
    p.set_target_base(LANE_SIZE, 0.5f);
    p.set_target_active(LANE_SIZE, true);
    p.set_target_depth(LANE_SIZE, -3.f);
    p.set_depth(1.f);
    p.mod().set_range(1.f);
    p.mod().set_rate(0.6f);
    float l, r, worst = 0.f;
    for (int i = 0; i < 48000; ++i) {
        p.process(l, r);
        worst = std::fmax(worst, std::fabs(p.lane_excursion(LANE_SIZE)));
    }
    CHECK(worst > 0.f);        // -3 must not have been clamped to 0
    CHECK(worst <= 1.f);       // and not to -3 either
}
