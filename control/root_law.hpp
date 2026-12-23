#pragma once
// ROOT's twelve zones are note names, C at the left stop to B at the right.
// The engine counts its root in semitones above A: its pitch 0 is 110 Hz
// (synth_engine.cpp pitch_to_hz). Until 2026-12-23 the zone went to the engine
// unchanged, so every deck sounded three semitones below the note its knob
// named (spec 2026-12-23-shift-turn-and-root-tuning section 2).
// One copy for the control law, VCV's reinit() and the bench's init patch.
#include <cmath>

namespace control {

inline constexpr int kRootC = 3;   // C, in semitones above A

inline int root_from_knob(float knob) {
    return (static_cast<int>(std::round(knob)) + kRootC) % 12;
}

} // namespace control
