#pragma once
// Where TUNE has to stand for a melody's centre to be the root (spec
// 2026-12-23-shift-turn-and-root-tuning section 3).
//
// A note deck's melody moves around semitone 18 + TUNE + song offset
// (Part::pitch_pre_quant). The offset is the root folded to -5..+6, so with a
// freshly latched offset the centre is a root exactly when TUNE is 12j - 18
// semitones, whatever the root is: -30, -18, -6, +6 or +18. A root other than A
// has only four of them inside the span of -12..36 semitones.
namespace spky {

// How many roots lie inside the span, for a song offset of -5..+6.
constexpr int root_tune_count(int offset) { return offset == 0 ? 5 : 4; }

// Root k, lowest first, in semitones above 110 Hz.
constexpr int root_tune_semis(int offset, int k) {
    return offset + 12 * (offset < 0 ? k : k - 1);
}

// The TUNE knob for root k. The left half of the knob spans 30 semitones, the
// right half 18 (Part::_tune_norm).
constexpr float root_tune_knob(int offset, int k) {
    const int s = root_tune_semis(offset, k) - offset - 18;
    return 0.5f + static_cast<float>(s) / (s < 0 ? 60.f : 36.f);
}

// The root a knob position picks: the travel in equal parts, lowest at the left.
constexpr int root_tune_pick(int offset, float pos) {
    const int n = root_tune_count(offset);
    const int k = static_cast<int>(pos * static_cast<float>(n));
    return k < 0 ? 0 : k >= n ? n - 1 : k;
}

} // namespace spky
