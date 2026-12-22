#include "mem.h"
#include "workload.h"
#include <daisy_seed.h>
#include <new>

namespace bench {
namespace {

float  BENCH_SRAM_EXEC_BSS g_sram[kSramFloats];
float  DSY_SDRAM_BSS g_sdram[kSdramFloats];

// One per part, so the instrument-level sampler row has two independent
// buffers exactly as the shipping allocation would.
spky::SampleBuffer::Frame DSY_SDRAM_BSS g_sampler[spky::PART_COUNT][kSamplerFrames];

spky::AmbientReverb g_rev_sram;

// g_rev_sdram is NOT a plain global object here (deviation from the brief's
// literal text -- see report). AmbientReverb has a non-trivial default
// constructor (member initializers on _sr/_ctrl, plus the embedded
// clouds::Oliverb), so a plain `AmbientReverb DSY_SDRAM_BSS g_rev_sdram;`
// gets a C++ static initializer that runs in .init_array, before main() and
// therefore before hw.Init() brings the FMC/SDRAM controller up. That
// constructor's write into SDRAM address space bus-faults (CFSR
// IMPRECISERR) on real hardware -- confirmed 2026-07-18 via
// arm-none-eabi-addr2line on the halted PC inside libDaisy's
// HardFault_Handler. Raw storage + placement-new on first call (after
// hw.Init() has run) sidesteps it; the public accessor signature is
// unchanged.
alignas(alignof(spky::AmbientReverb))
    unsigned char DSY_SDRAM_BSS g_rev_sdram_storage[sizeof(spky::AmbientReverb)];
spky::AmbientReverb* g_rev_sdram_ptr = nullptr;

// FLUX tape storage: one stereo pair per part, 4 MiB in total, in SDRAM.
float DSY_SDRAM_BSS g_echo[spky::PART_COUNT][2][spky::Flux::kMaxSamples];

// The BBD part engine's two lines per deck, same SDRAM idiom as the echo
// storage above: 2 x 2 x 8192 floats = 128 KB.
float DSY_SDRAM_BSS g_bbd[2][2][spky::BbdEngine::kCells];

// The ZAP part engine's GLTCH ring, one block of 256 KB per deck.
float DSY_SDRAM_BSS g_zap[2][spky::zap_cfg::kGlitchCells];

float g_input[kBlock];
bool  g_input_ready = false;

spky::FxMem g_mem;
bool        g_mem_ready = false;

} // namespace

float* sram_arena()  { return g_sram; }
float* sdram_arena() { return g_sdram; }

spky::SampleBuffer::Frame* sampler_arena(int part) { return g_sampler[part]; }

spky::AmbientReverb& reverb_sram()  { return g_rev_sram; }
spky::AmbientReverb& reverb_sdram()
{
    if (!g_rev_sdram_ptr)
        g_rev_sdram_ptr = new (g_rev_sdram_storage) spky::AmbientReverb();
    return *g_rev_sdram_ptr;
}

const spky::FxMem& fx_mem()
{
    if (!g_mem_ready) {
        for (int p = 0; p < 2; ++p) {
            g_mem.echo[p][0] = g_echo[p][0];
            g_mem.echo[p][1] = g_echo[p][1];
            g_mem.bbd[p][0] = g_bbd[p][0];
            g_mem.bbd[p][1] = g_bbd[p][1];
            g_mem.zap[p] = g_zap[p];
        }
        g_mem.zap_cells = spky::zap_cfg::kGlitchCells;
        g_mem.reverb = &g_rev_sram;
        // Injected for every Instrument the bench builds, not just the
        // sampler rows. Costs the synth rows nothing in the measured window:
        // SamplerEngine::init -> SampleBuffer::init -> clear() takes the
        // _size == 0 fast path (no memset) on a buffer nothing has written
        // to, and an unselected engine's process() is never called. Their
        // numbers are unchanged; only setup() touches this.
        for (int p = 0; p < spky::PART_COUNT; ++p)
            g_mem.sampler_buf[p] = sampler_arena(p);
        g_mem.sampler_frames = kSamplerFrames;
        g_mem_ready = true;
    }
    return g_mem;
}

const float* test_input()
{
    if (!g_input_ready) {
        // Seeded LCG, not rand() -- the checksum is a determinism check and
        // must not depend on library state.
        uint32_t s = 22222u;
        for (size_t i = 0; i < kBlock; ++i) {
            s = s * 1664525u + 1013904223u;
            g_input[i] = (static_cast<float>(s >> 8) / 8388608.f) - 1.f;
        }
        g_input_ready = true;
    }
    return g_input;
}

} // namespace bench
