// The playing image's per-block glue: see panel_step.h.
#include "panel_step.h"

#include <cmath>

#include "control/clock_law.hpp"
#include "control/control_law.h"
#include "control/mod_clear.hpp"

namespace shell {

bool pot_row_step(const ControlEntry& e, PotOwner& owner, PotFilter& filter,
                  uint16_t raw, const Span& span, float* knobs, float* v_out)
{
    const int target = pot_target(e, knobs);
    const Own own    = pot_own(owner, raw, target, span.valid, kPotTouch);
    // The jump: on the move that takes the target, the filter emits this
    // reading, the pot's current position, whatever it emitted before.
    if(own == Own::Took) filter.emitted = false;
    if(!pot_filter(filter, raw, span, pot_hysteresis(e.sense), v_out)) return false;
    if(own != Own::Idle && target >= 0) knobs[target] = knob_from_pot(target, *v_out);
    return true;
}

ShiftTurn pot_shift_step(const ControlEntry& e, PotOwner& owner, PotFilter& filter,
                         uint16_t raw, const Span& span, float* knobs, float* v_out)
{
    constexpr int kShiftTarget = -3;   // no parameter id, and not pot_target()'s -1
    ShiftTurn     r;
    const Own     own = pot_own(owner, raw, kShiftTarget, span.valid, kPotTouch);
    if(own == Own::Took)
    {
        filter.emitted = false;
        r.cleared = e.param >= 0 && knob_target(e, knobs) == e.param
                    && ffctl::clear_mod_of(knobs, e.param);
    }
    r.emitted = pot_filter(filter, raw, span, pot_hysteresis(e.sense), v_out);
    r.turned  = r.emitted && own != Own::Idle;
    if(r.turned && is_root(e)) knobs[e.param] = knob_from_pot(e.param, *v_out);
    return r;
}

bool is_root(const ControlEntry& e)
{
    return e.param == ffctl::ROOT_A || e.param == ffctl::ROOT_B;
}

int tune_deck(const ControlEntry& e)
{
    if(e.param == ffctl::TUNE_A || e.param == ffctl::ROOT_A) return 0;
    return e.param == ffctl::TUNE_B || e.param == ffctl::ROOT_B ? 1 : -1;
}

void apply_law_events(const control::Events& ev, float* knobs, PotOwner* owners,
                      const int flux_idx[2])
{
    for(int p = 0; p < 2; ++p)
    {
        if(ev.rec_release[p]) knobs[p ? ffctl::REC_B : ffctl::REC_A] = 0.0f;
        if(!ev.bbd_edge[p]) continue;
        knobs[p ? ffctl::FLUX_B : ffctl::FLUX_A] = 0.0f;
        if(flux_idx[p] >= 0) pot_release(owners[flux_idx[p]]);
    }
}

void apply_excite_events(const control::Events& ev, control::Options& opt)
{
    for(int p = 0; p < 2; ++p)
    {
        if(ev.bbd_edge[p] || ev.sampler_part[p]) opt.deck[p].excite_other_deck = true;
        else if(!ev.bbd_part[p])                 opt.deck[p].excite_other_deck = false;
    }
}

void apply_excite_hold(const control::Events& ev, const float* knobs, bool hold[2],
                       control::Options& opt)
{
    for(int p = 0; p < 2; ++p)
    {
        if(!hold[p]) continue;
        const float eng = knobs[p ? ffctl::ENGINE_B : ffctl::ENGINE_A];
        if(static_cast<int>(std::lround(eng)) != kEngineSlotBbd || ev.bbd_part[p])
            hold[p] = false;
        else
            opt.deck[p].excite_other_deck = true;
    }
}

namespace {

// The mux channel of the row that sends `param`, -1 if none: found the way
// panel_scan_tick() walks a step (group_at / channel_at per sense pin).
int param_channel(const ControlTable& t, const ChainProfile& p, int param)
{
    int out = -1;
    for(int r = 0; r < t.count; ++r)
    {
        const ControlEntry& e = t.entries[r];
        if(e.param != param) continue;
        const int step = step_of(p, e.group, e.ch);
        if(step < 0) continue;
        for(int s = 0; s < p.sense_pins; ++s)
            if(group_at(p, step, s) == e.group && channel_at(p, step, s) == e.ch)
                out = mux_channel(p, step, s);
    }
    return out;
}

} // namespace

void flux_channels(const ControlTable& t, const ChainProfile& p, int out[2])
{
    out[0] = param_channel(t, p, ffctl::FLUX_A);
    out[1] = param_channel(t, p, ffctl::FLUX_B);
}

int tempo_channel(const ControlTable& t, const ChainProfile& p)
{
    return param_channel(t, p, ffctl::TEMPO);
}

void apply_clock_events(const control::ClockOut& o, PotOwner* owners, int tempo_idx)
{
    if(o.lost && tempo_idx >= 0) pot_release(owners[tempo_idx]);
}

} // namespace shell
