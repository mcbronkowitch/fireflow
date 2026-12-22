// ZAP's banks in D2 SRAM (spec 2026-12-22 zap-rhythm-engine section 5). They
// ship in QSPI (.qspi_rodata, shell-qspi.bin); at boot this copies them behind
// the wavetable bank's own copy (wt_bank_d2.cpp) and points the engine at it.
//
// Not for speed: a strike reads its sound in the audio interrupt, and the
// panel-state save takes the QSPI out of memory-mapped mode while the audio
// runs (persist_flash.h: nothing hot reads the QSPI). A hit inside a save
// would read an unmapped address.
#include <cstring>
#include "zap/zap_kit.h"

namespace {
// 7296 B. .d2_bss is NOLOAD, so the bootloader's copy does not grow.
spky::ZapSound __attribute__((section(".d2_bss")))
    g_zap_banks_d2[spky::zap_cfg::kBanks][spky::zap_cfg::kSlots];
} // namespace

namespace shell {

void zap_banks_to_d2()
{
    std::memcpy(g_zap_banks_d2, spky::kZapBanks, sizeof g_zap_banks_d2);
    spky::zap_set_banks(g_zap_banks_d2);
}

} // namespace shell
