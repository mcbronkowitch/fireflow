// The status log's patience (shell/log_gate.h): a closed USB port must not hold
// the firmware's foreground loop, where the panel state is saved.
#include <doctest/doctest.h>
#include <initializer_list>
#include "../shell/log_gate.h"

namespace {
// libDaisy's Logger::TransmitSync() against a port: spins until done, one
// attempt per tick. Returns the milliseconds it held the loop, -1 for good.
int hold(shell::LogGate& g, uint32_t& now, bool reading) {
    for (int ms = 0; ms < 100000; ++ms, ++now)
        if (g.done(reading, now)) return ms;
    return -1;
}
} // namespace

TEST_CASE("log gate: a closed port holds the loop once, briefly, then not at all") {
    // Also across the wrap of the 32-bit millisecond count.
    for (uint32_t start : {1000u, 0xffffff00u}) {
        CAPTURE(start);
        shell::LogGate g;
        uint32_t now = start;
        for (int i = 0; i < 20; ++i) { CHECK(hold(g, now, true) == 0); now += 500; }
        now -= 499;                                  // the port closes right after a line
        const int first = hold(g, now, false);
        CHECK(first > 0);
        CHECK(first <= int(shell::kLogPatienceMs));
        for (int i = 0; i < 100; ++i) CHECK(hold(g, now, false) == 0);
        // Opened again: lines go out as before.
        for (int i = 0; i < 20; ++i) CHECK(hold(g, now, true) == 0);
    }
}

TEST_CASE("log gate: a PC that is only slow loses no line") {
    shell::LogGate g;
    uint32_t now = 5000;
    REQUIRE(g.done(true, now));
    for (int line = 0; line < 50; ++line) {
        for (int ms = 0; ms < 200; ++ms) { ++now; CHECK_FALSE(g.done(false, now)); }
        CHECK(g.done(true, ++now));
    }
}
