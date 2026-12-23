#pragma once

// When the status log gives a line up instead of waiting for the PC.
//
// libDaisy's logger blocks for good: once two lines went out it spins until the
// next one does (Logger::TransmitSync), and with nobody reading the port none
// ever does. The foreground loop then stands still, and with it everything that
// is not audio: until 2026-12-23 the panel state was never saved on a board
// whose port had been opened once and closed again
// (docs/hardware/persist-measured.md).
//
// Pure, no hardware type, host tested (tests/test_log_gate.cpp). log_gate.cpp
// puts it in front of the USB transmit.
#include <cstdint>

namespace shell {

// A PC that reads takes a line within a millisecond or two; this long without
// one is a closed port. Waited once per closing: later lines go at once.
inline constexpr uint32_t kLogPatienceMs = 500;

struct LogGate
{
    uint32_t last_sent_ms = 0;

    // One attempt to hand a line to the USB: `sent` is whether it was taken.
    // True when the caller is done with the line, sent or given up; false when
    // it should try again.
    bool done(bool sent, uint32_t now_ms)
    {
        if(sent) last_sent_ms = now_ms;
        return sent || now_ms - last_sent_ms >= kLogPatienceMs;
    }
};

} // namespace shell
