#include "renderer/palette.hpp"

#include <algorithm>

namespace duke::renderer {

Rgb dim(Rgb c, int step, int steps)
{
    if (steps <= 0)
        return c;
    step = std::clamp(step, 0, steps);
    const int k = steps - step;
    return Rgb{
        static_cast<uint8_t>(int(c.r) * k / steps),
        static_cast<uint8_t>(int(c.g) * k / steps),
        static_cast<uint8_t>(int(c.b) * k / steps),
    };
}

uint32_t apply_palette_mask(uint32_t argb, uint16_t mask)
{
    if (mask == 0)
        return argb;
    const uint8_t r = static_cast<uint8_t>((argb >> 16) & 0xFFu);
    const uint8_t g = static_cast<uint8_t>((argb >> 8) & 0xFFu);
    const uint8_t b = static_cast<uint8_t>(argb & 0xFFu);
    for (int i = 0; i < kColorCount; ++i) {
        if ((mask & (uint16_t(1) << i)) == 0)
            continue;
        if (kPalette[i].r == r && kPalette[i].g == g && kPalette[i].b == b) {
            return argb & 0xFF000000u; // same alpha channel, RGB = 0
        }
    }
    return argb;
}

} // namespace duke::renderer
