#pragma once
// ROOT's twelve zones are note names, E at the left stop to D# at the right:
// Bastian plays with a guitarist, and E is the guitar's low string (2026-12-29,
// until then C to B). The song offset folds a root to -5..+6 semitones around A
// (part.h, song_offset_for_root), E being the lowest and D# the highest, so in
// this order the register rises all the way and never jumps an octave.
// The engine counts its root in semitones above A: its pitch 0 is 110 Hz
// (synth_engine.cpp pitch_to_hz). Until 2026-12-23 the zone went to the engine
// unchanged, so every deck sounded three semitones below the note its knob
// named (spec 2026-12-23-shift-turn-and-root-tuning section 2).
// One copy for the control law, VCV's reinit() and the bench's init patch.
#include <cmath>

namespace control {

inline constexpr int kRootLeft = 7;   // E, in semitones above A

inline int root_from_knob(float knob) {
    return (static_cast<int>(std::round(knob)) + kRootLeft) % 12;
}

} // namespace control
