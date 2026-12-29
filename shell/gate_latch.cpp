// CLOCK / RESET edges in the EXTI pending bits: see gate_latch.h.
//
// Register sequence (STM32H750, RM0433: SYSCFG and EXTI chapters). The CMSIS
// names are the single-core view of the EXTI: EXTI->IMR1 / EMR1 / PR1 at
// offsets 0x80 / 0x84 / 0x88 are RM0433's EXTI_CPUIMR1 / CPUEMR1 / CPUPR1.
#include "gate_latch.h"

#include <cstdint>

#include "daisy_patch_sm.h"
#include "stm32h7xx_hal.h"

#include "edge_age.h"

namespace shell {

namespace {

using daisy::patch_sm::DaisyPatchSM;

// Gate In 1 is CLOCK, Gate In 2 is RESET (P2 pin map, spec section 3). EXTI
// line n serves pin n of whichever port SYSCFG_EXTICRx selects; the code
// below selects port G for exactly these two lines.
static_assert(DaisyPatchSM::B10.port == daisy::PORTG && DaisyPatchSM::B10.pin == 13,
              "CLOCK (Gate In 1) must be PG13");
static_assert(DaisyPatchSM::B9.port == daisy::PORTG && DaisyPatchSM::B9.pin == 14,
              "RESET (Gate In 2) must be PG14");

constexpr uint32_t kClockLine = 1u << DaisyPatchSM::B10.pin;
constexpr uint32_t kResetLine = 1u << DaisyPatchSM::B9.pin;
constexpr uint32_t kLines     = kClockLine | kResetLine;

// The edge timer: HRTIM timers A and B, free-running at 240 MHz / 4 (APB2's
// timer clock; CKPSC 7 is the slowest prescaler), each captured by external
// event 10. Nothing else in the firmware or in libDaisy uses the HRTIM, and no
// output pin is enabled.
void edge_timer_init()
{
    __HAL_RCC_HRTIM1_CLK_ENABLE();
    HRTIM1->sCommonRegs.EECR2 = HRTIM_EECR2_EE10SNS_1;      // the pin, falling edge
    for(int t = 0; t < 2; ++t)
    {
        HRTIM_Timerx_TypeDef& tim = HRTIM1->sTimerxRegs[t];
        tim.TIMxCR  = HRTIM_TIMCR_CONT | HRTIM_TIMCR_CK_PSC;
        tim.PERxR   = t == 0 ? kEdgePeriodA : kEdgePeriodB;
        tim.CPT1xCR = HRTIM_CPT1CR_EXEV10CPT;
    }
    HRTIM1->sMasterRegs.MCR |= HRTIM_MCR_TACEN | HRTIM_MCR_TBCEN;

    // PG13 to AF2. The input path stays on in that mode, so EXTI line 13 and
    // the pin's level read as before.
    GPIOG->AFR[1] = (GPIOG->AFR[1] & ~GPIO_AFRH_AFSEL13)
                    | (uint32_t(GPIO_AF2_HRTIM1) << GPIO_AFRH_AFSEL13_Pos);
    GPIOG->MODER = (GPIOG->MODER & ~GPIO_MODER_MODE13) | GPIO_MODER_MODE13_1;
}

int32_t edge_timer_age()
{
    HRTIM_Timerx_TypeDef& a = HRTIM1->sTimerxRegs[0];
    HRTIM_Timerx_TypeDef& b = HRTIM1->sTimerxRegs[1];
    // Once more if an edge landed between the reads.
    for(int i = 0; i < 2; ++i)
    {
        const uint32_t cap_a = a.CPT1xR, cap_b = b.CPT1xR;
        const uint32_t now_a = a.CNTxR, now_b = b.CNTxR;
        if(a.CPT1xR == cap_a) return edge_age_ticks(cap_a, now_a, cap_b, now_b);
    }
    return -1;
}

} // namespace

void gate_latch_init()
{
    // SYSCFG_EXTICR4 holds the port selection of EXTI lines 12..15, four bits
    // each: line 13 in [7:4], line 14 in [11:8]. Port G is code 6. The
    // register needs the SYSCFG clock (RCC_APB4ENR.SYSCFGEN); the EXTI itself
    // has no clock enable.
    __HAL_RCC_SYSCFG_CLK_ENABLE();
    uint32_t cr = SYSCFG->EXTICR[3];
    cr &= ~(SYSCFG_EXTICR4_EXTI13 | SYSCFG_EXTICR4_EXTI14);
    cr |= SYSCFG_EXTICR4_EXTI13_PG | SYSCFG_EXTICR4_EXTI14_PG;
    SYSCFG->EXTICR[3] = cr;

    // Falling edge only (EXTI_FTSR1), no rising edge (EXTI_RTSR1).
    EXTI->RTSR1 &= ~kLines;
    EXTI->FTSR1 |= kLines;

    // The interrupt request is UNMASKED (CPUIMR1) and the NVIC line is
    // disabled -- that pair, not a masked line, is what keeps this ISR-free.
    // Why: it is unconfirmed whether CPUPR1 latches an edge while CPUIMR1
    // masks the line (RM0433 could not be checked, and the sources found
    // disagree). With the line unmasked the pending bit is set under either
    // reading; with EXTI15_10_IRQn disabled the request is never taken. The
    // NVIC line is disabled explicitly, first, so the property depends on no
    // default and no interrupt can slip in between the two writes. No event
    // (CPUEMR1 masked).
    //
    // THE TRAP: if anything later enables EXTI15_10_IRQn in the NVIC -- e.g.
    // a libDaisy GPIO in Mode::INTERRUPT_* on any pin 10..15, whose
    // GPIO::Init() calls HAL_NVIC_EnableIRQ -- libDaisy's EXTI15_10_IRQHandler
    // (per/gpio.cpp) runs and clears only its own registered pin. Lines 13/14
    // would stay pending and re-fire the IRQ forever, at priority 0, and the
    // board hangs in the handler. Never define EXTI15_10_IRQHandler here
    // either: libDaisy owns it. shell/test_clock_wiring.py holds both.
    NVIC_DisableIRQ(EXTI15_10_IRQn);
    EXTI->EMR1 &= ~kLines;
    EXTI->IMR1 |= kLines;

    edge_timer_init();

    // CPUPR1 is write-1-to-clear.
    EXTI->PR1 = kLines;
}

void gate_latch_arm()
{
    EXTI->PR1 = kLines;
}

GateEdges gate_latch_take()
{
    // Clear only what was read: an edge on the other line between the read
    // and the write stays pending for the next block.
    const uint32_t pr = EXTI->PR1 & kLines;
    if(pr != 0u) EXTI->PR1 = pr;
    const bool clock = (pr & kClockLine) != 0u;
    return GateEdges{clock, (pr & kResetLine) != 0u, clock ? edge_timer_age() : -1};
}

} // namespace shell
