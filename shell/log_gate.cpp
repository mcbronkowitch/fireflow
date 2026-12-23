// The status log never holds the foreground loop up: see log_gate.h.
//
// CDC_Transmit_FS() is libDaisy's one way to the USB port, and
// -Wl,--wrap=CDC_Transmit_FS (shell/Makefile) puts this in front of it, for
// every image and every PrintLine(). A line given up is reported as sent, which
// is what ends the logger's loop.
#include "log_gate.h"

#include "stm32h7xx_hal.h"
#include "usbd_def.h"

extern "C" uint8_t __real_CDC_Transmit_FS(uint8_t* buf, uint16_t len);

extern "C" __attribute__((cold)) uint8_t __wrap_CDC_Transmit_FS(uint8_t* buf, uint16_t len)
{
    static shell::LogGate gate;
    const uint8_t r = __real_CDC_Transmit_FS(buf, len);
    return gate.done(r == USBD_OK, HAL_GetTick()) ? static_cast<uint8_t>(USBD_OK) : r;
}
