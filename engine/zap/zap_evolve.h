#pragma once
#include <cstdint>
#include "mod/rng.h"
#include "mod/song_form.h"
#include "util/math.h"
#include "zap/zap_config.h"

namespace spky {

// The rhythm of a ZAP deck develops by itself (spec 2026-12-23 zap-evolve).
// The PITCH lane hands its two song patterns over (attach) and calls wrap() at
// the end of every pass instead of running VARY's own law. A few steps change
// per pass, one thing at a time: a hit moves to a neighbouring rest, a step
// changes its sound, a step becomes a roll or stops being one.
//
//   VARY right   walks on and does not come back
//   VARY left    leaves, and is home again after every kEvoCycle-th pass
//   hold         nothing changes; what plays becomes the new home
//   back         home again at the end of this pass
//
// Step 0 is never touched, and a move swaps two groove ranks across the DENS
// line, so the number of hits stays DENS's business.
class ZapEvolve {
public:
    static constexpr int kSlots = 32;

    void init(uint32_t seed) { _rng.seed(seed); _pat = nullptr; _hold = _back = false; }

    // The lane's patterns A and B, nullptr when the deck leaves ZAP. What they
    // hold becomes home; a lane that composes a new phrase attaches again.
    void attach(MelodyPattern* two) {
        _pat = two;
        _back = false;
        if (!two) return;
        for (int i = 0; i < kSlots; ++i) _roll[0][i] = _roll[1][i] = 1;
        _keep();
    }

    void set_hold(bool on) {
        if (on && !_hold && _pat) _keep();
        _hold = on;
    }
    bool held() const { return _hold; }
    void back() { _back = true; }

    // Strikes on a step, 1 = no roll.
    int roll(int which, int step) const { return _roll[which & 1][step & (kSlots - 1)]; }
    // Counts the passes that changed something: the REC lamp's flash.
    uint32_t changes() const { return _changes; }

    // The end of a pass of pattern `which`, of which `hits` ranks sound.
    __attribute__((noinline, cold)) void wrap(int which, int hits, float vary) {
        if (!_pat) return;
        if (_back) { _home_again(); return; }
        if (_hold) return;
        const float a = vary < 0.f ? -vary : vary;
        if (a < zap_cfg::kEvoDead) return;
        const bool wander = vary < 0.f;
        ++_pass;
        if (wander && _pass >= zap_cfg::kEvoCycle) { _home_again(); return; }
        const float want = a * (zap_cfg::kEvoLin + zap_cfg::kEvoSquare * a);
        int n = static_cast<int>(want);
        if (_rng.next_unipolar() < want - static_cast<float>(n)) ++n;
        // A trip that went nowhere is no trip. Forced this early, so that it is
        // still heard before home when SONG alternates the two patterns.
        if (wander && n < 1 && !_away && _pass == zap_cfg::kEvoCycle - 2) n = 1;
        if (n > 0) { ++_changes; _away = true; }
        while (n-- > 0) _mutate(which & 1, hits);
    }

private:
    struct Home { float pitch[kSlots]; uint8_t rank[kSlots], roll[kSlots]; };

    // Out of line: drawn from in many places, and only when something is drawn.
    __attribute__((noinline, cold)) int _pick(int n) { const int i = static_cast<int>(_rng.next_unipolar() * static_cast<float>(n)); return i >= n ? n - 1 : i; }

    // home <- the patterns, or the patterns <- home
    __attribute__((noinline, cold)) void _copy(bool to_home) {
        for (int w = 0; w < 2; ++w) {
            MelodyPattern& p = _pat[w];
            Home& h = _home[w];
            for (int i = 0; i < kSlots; ++i) {
                uint8_t& rank = p.pattern_groove.rank_of_slot[i];
                if (to_home) { h.pitch[i] = p.pitch[i]; h.rank[i] = rank; h.roll[i] = _roll[w][i]; }
                else         { p.pitch[i] = h.pitch[i]; rank = h.rank[i]; _roll[w][i] = h.roll[i]; }
            }
        }
    }
    void _keep() { _copy(true); _pass = 0; _away = false; }
    void _home_again() { _copy(false); _pass = 0; _back = false; if (_away) ++_changes; _away = false; }

    // One change to one step.
    __attribute__((noinline, cold)) void _mutate(int w, int hits) {
        MelodyPattern& p = _pat[w];
        uint8_t* rank = p.pattern_groove.rank_of_slot;
        uint8_t* roll = _roll[w];
        int len = p.pattern_groove.len;
        if (len > kSlots) len = kSlots;
        if (len < 2) return;
        const float kind = _rng.next_unipolar();
        if (kind < zap_cfg::kEvoMove) {
            for (int t = 0; t < 12; ++t) {
                const int s = 1 + _pick(len - 1);
                if (rank[s] >= hits) continue;
                if ((s & 3) == 0 && _pick(zap_cfg::kEvoSticky)) continue;   // the beat holds on
                int d = _pick(4) == 0 ? 2 : 1;
                d = _pick(2) ? s + d : s - d;
                if (d < 1 || d >= len || rank[d] < hits) continue;
                const uint8_t r = rank[s];  rank[s] = rank[d];       rank[d] = r;
                const float   v = p.pitch[s]; p.pitch[s] = p.pitch[d]; p.pitch[d] = v;
                roll[d] = roll[s]; roll[s] = 1;
                return;
            }
        }
        int s = 0;
        for (int t = 0; t < 20 && s == 0; ++t) {
            const int c = 1 + _pick(len - 1);
            if (rank[c] < hits) s = c;
        }
        if (s == 0) return;                                     // only the one sounds
        if (kind < zap_cfg::kEvoMove + zap_cfg::kEvoSound) {
            // VARY's own walk: small steps common, leaps rare, a pull to the middle.
            const float b = _rng.next_bipolar();
            p.pitch[s] = clampf((p.pitch[s] + b * (0.15f + 1.2f * b * b)) * 0.9f, -1.f, 1.f);
            return;
        }
        int rolls = 0;
        for (int i = 0; i < len; ++i) rolls += roll[i] > 1;
        if (roll[s] == 1 && rolls < zap_cfg::kEvoRolls) {
            const int k = _pick(5);                             // 2 2 3 3 4
            roll[s] = static_cast<uint8_t>(2 + k / 2);
            return;
        }
        for (int i = 0, k = _pick(len); i < len; ++i) {         // full, or a roll already: one ends
            const int j = (k + i) % len;
            if (roll[j] > 1) { roll[j] = 1; return; }
        }
    }

    MelodyPattern* _pat = nullptr;
    Rng      _rng;
    int      _pass = 0;                 // since home
    uint32_t _changes = 0;
    bool     _hold = false, _back = false, _away = false;
    uint8_t  _roll[2][kSlots] = {};
    Home     _home[2];                  // attach() writes it before anything reads it
};

}  // namespace spky
