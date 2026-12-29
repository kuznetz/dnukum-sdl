#pragma once
// ============================================================================
// palette.hpp - the game palette (16 colors) and dimming.
//
// The palette matches the original's gameplay (level 1) as captured in
// docs/pallette.png. The original runs in video mode 0Dh (320x200x16) and
// uses the BIOS default attribute palette (attrPal):
//   index 0..5  -> DAC 0x00..0x05,
//   index 6     -> DAC 0x14 (brown),
//   index 7     -> DAC 0x07 (light gray),
//   index 8..15 -> DAC 0x38..0x3F.
// The 6-bit DAC values are converted to 8-bit by multiplying by 4 - exactly
// how the reference runtime (CVga::GetPixel) outputs them, so the frame
// matches it pixel-by-pixel.
// ============================================================================

#include <array>
#include <cstdint>

namespace duke::renderer {

struct Rgb {
    uint8_t r = 0, g = 0, b = 0;
};

inline constexpr int kColorCount = 16;

// Sprite/tile pixel index (0..15) -> RGB888 color.
inline constexpr std::array<Rgb, kColorCount> kPalette = {{
    {0,   0,   0},    //  0  DAC 0x00 black
    {0,   0,   168},  //  1  DAC 0x01 blue
    {0,   168, 0},    //  2  DAC 0x02 green
    {0,   168, 168},  //  3  DAC 0x03 cyan
    {168, 0,   0},    //  4  DAC 0x04 red
    {168, 0,   168},  //  5  DAC 0x05 magenta
    {168, 84,  0},    //  6  DAC 0x14 brown
    {168, 168, 168},  //  7  DAC 0x07 light gray
    {84,  84,  84},   //  8  DAC 0x38 dark gray
    {84,  84,  252},  //  9  DAC 0x39 blue-gray
    {84,  252, 84},   // 10  DAC 0x3A green-gray
    {84,  252, 252},  // 11  DAC 0x3B cyan-gray
    {252, 84,  84},   // 12  DAC 0x3C red-gray
    {252, 84,  252},  // 13  DAC 0x3D magenta-gray
    {252, 252, 84},   // 14  DAC 0x3E yellow-gray
    {252, 252, 252},  // 15  DAC 0x3F white
}};

// Transparent pixel: matches loaders::kTransparent (VGA mask = 0).
inline constexpr uint8_t kTransparentIndex = 0xFF;

// Packing into SDL_PIXELFORMAT_ARGB8888 (0xAARRGGBB).
inline constexpr uint32_t pack_argb8888(Rgb c, uint8_t a = 255)
{
    return (uint32_t(a) << 24) | (uint32_t(c.r) << 16) | (uint32_t(c.g) << 8) | uint32_t(c.b);
}

// Dimmed color: steps steps (default 16, like sub_20a89);
// step = 0 - the original color, step = steps - black.
Rgb dim(Rgb c, int step, int steps = 16);

// --- Original palette fades (sub_20a89 / sub_20916) -------------------------
// The original programs the 16 palette registers one by one (INT 10h AX=1000h,
// sub_1029d): sub_20a89 fades registers 0..15 to black (fade out), sub_20916
// restores them (fade in). In the remake the palette is baked into textures,
// so a mask of "extinguished" indices (bit i = 1 - palette color i is black)
// is applied to the finished 320x200 frame.

// Mask of extinguished indices after k fade-out steps (0..16): bits 0..k-1.
inline constexpr uint16_t fade_out_mask(int step)
{
    const int k = step < 0 ? 0 : (step > kColorCount ? kColorCount : step);
    return static_cast<uint16_t>((uint32_t(1) << k) - 1u);
}

// Mask of extinguished indices after k fade-in steps (0..16): registers
// 0..k-1 are restored, k..15 are extinguished (bits k..15).
inline constexpr uint16_t fade_in_mask(int step)
{
    return static_cast<uint16_t>(~fade_out_mask(step));
}

// Extinguish palette indices by mask: an ARGB8888 pixel whose color exactly
// matches kPalette[i] and whose mask bit i is set becomes black
// (alpha is preserved). Colors outside the palette (e.g. semi-transparent
// overlays) are not changed.
uint32_t apply_palette_mask(uint32_t argb, uint16_t mask);

} // namespace duke::renderer
