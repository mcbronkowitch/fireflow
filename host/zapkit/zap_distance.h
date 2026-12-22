#pragma once
#include <cmath>
#include <vector>

// How different two hits sound, as one number. HOST ONLY: the bank tool and
// tests/test_zap_voice.cpp use it, nothing in the firmware does.
//
// A hit becomes a small picture: the energy in ten half-overlapping bands from
// 50 Hz to 14 kHz, in eight time slices that double in length (0-5, 5-10,
// 10-20 ... 320-640 ms), in dB below full scale, floored at -60. The distance
// is the mean difference of two pictures in dB, over the cells where at least
// one of them is above the floor.
namespace spky { namespace zapgen {

constexpr int kDistBands  = 10;
constexpr int kDistSlices = 8;
constexpr int kDistLen    = 30720;              // 640 ms at 48 kHz

struct HitPicture { double db[kDistBands][kDistSlices]; };

inline HitPicture hit_picture(const std::vector<float>& x) {
    HitPicture pic;
    for (int b = 0; b < kDistBands; ++b) {
        // RBJ band pass, constant peak gain, Q 1.4.
        const double hz = 50.0 * std::pow(14000.0 / 50.0, b / double(kDistBands - 1));
        const double w = 6.283185307179586 * hz / 48000.0, al = std::sin(w) / 2.8;
        const double a0 = 1.0 + al, b0 = al / a0, a1 = -2.0 * std::cos(w) / a0, a2 = (1.0 - al) / a0;
        double x1 = 0, x2 = 0, y1 = 0, y2 = 0, e = 0;
        int slice = 0, end = 240, start = 0;
        for (int i = 0; i < kDistLen; ++i) {
            const double in = i < int(x.size()) ? x[size_t(i)] : 0.0;
            const double y = b0 * (in - x2) - a1 * y1 - a2 * y2;
            x2 = x1; x1 = in; y2 = y1; y1 = y;
            e += y * y;
            if (i + 1 == end) {
                const double d = 10.0 * std::log10(e / (end - start) + 1e-12);
                pic.db[b][slice++] = d < -60.0 ? -60.0 : d;
                e = 0; start = end; end *= 2;
            }
        }
    }
    return pic;
}

inline double hit_distance(const HitPicture& a, const HitPicture& b) {
    double sum = 0; int n = 0;
    for (int i = 0; i < kDistBands; ++i)
        for (int j = 0; j < kDistSlices; ++j)
            if (a.db[i][j] > -60.0 || b.db[i][j] > -60.0) { sum += std::fabs(a.db[i][j] - b.db[i][j]); ++n; }
    return n ? sum / n : 0.0;
}

} }  // namespace spky::zapgen
