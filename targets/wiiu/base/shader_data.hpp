#pragma once
// The two small shaders drawing takes, written by hand from AMD's public description of the R700 ("R700-Family Instruction Set Architecture").
// The graphics chip reads words the other way round than the processor.
#include <cstdint>

namespace base::screen::shader {

constexpr uint32_t Word(uint32_t v) { return __builtin_bswap32(v); }
constexpr uint32_t kBarrier = 1u << 31, kEnd = 1u << 21;
enum { kPixel, kPosition, kParameter };
// Gives the register `gpr` to what comes next, as number `to`.
constexpr uint32_t ExportA(unsigned what, unsigned to, unsigned gpr) { return to | what << 13 | gpr << 15 | 3u << 30; }
constexpr uint32_t ExportB(bool last, uint32_t more) { return 1u << 3 | 2u << 6 | 3u << 9 | (last ? 40u : 39u) << 23 | more; }
// R0.channel = R0.channel * R1.channel
constexpr uint32_t MultiplyA(unsigned channel, bool last) { return channel << 10 | 1u << 13 | channel << 23 | (last ? 1u << 31 : 0); }
constexpr uint32_t MultiplyB(unsigned channel) { return 1u << 4 | 1u << 7 | channel << 29; }

// In: R1 the place, R2 where in the texture, R3 the color. The fetch shader puts them there.
alignas(256) inline constexpr uint32_t kVertexCode[] = {
    Word(0), Word(19u << 23),                                          // call the fetch shader
    Word(ExportA(kPosition, 60, 1)), Word(ExportB(true, kBarrier)),
    Word(ExportA(kParameter, 0, 2)), Word(ExportB(false, 0)),
    Word(ExportA(kParameter, 1, 3)), Word(ExportB(true, kEnd)),
};
// In: R0 where in the texture, R1 the color. Out: the texture's color times that.
alignas(256) inline constexpr uint32_t kPixelCode[] = {
    Word(8), Word(1u << 23 | kBarrier),                                // read the texture: one instruction, at 8
    Word(4), Word(3u << 18 | 8u << 26 | kBarrier),                     // multiply: four instructions, at 4
    Word(ExportA(kPixel, 0, 0)), Word(ExportB(true, kBarrier | kEnd)),
    Word(0), Word(0),
    Word(MultiplyA(0, false)), Word(MultiplyB(0)), Word(MultiplyA(1, false)), Word(MultiplyB(1)),
    Word(MultiplyA(2, false)), Word(MultiplyB(2)), Word(MultiplyA(3, true)), Word(MultiplyB(3)),
    Word(0x10u), Word(1u << 12 | 2u << 15 | 3u << 18 | 0xFu << 28), Word(1u << 23), Word(0),       // R0 = texture 0 at R0.xy, with sampler 0
};

}  // namespace base::screen::shader
