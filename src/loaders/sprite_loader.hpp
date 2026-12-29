#pragma once
// ============================================================================
// sprite_loader.hpp - sprite sets (*.DN1: BORDER, FONT1/2, NUMBERS,
// OBJECT0-2, MAN0-3, BACK0-3, SOLID0-3, ANIM0-5, DROP*, DUKE, BADGUY, DN, END, CREDITS).
//
// The format was reconstructed from sub_132ce (loading: 3 header bytes +
// reading count bytes via BlockRead), sub_11a6b and sub_10424 (the order of
// 5-byte groups):
//
//   header (3 bytes):
//     [0] = number of sprites
//     [1] = groups per row (width / 8): 1 -> 8 px, 2 -> 16 px
//     [2] = sprite height in pixels (8 or 16)
//   data: count x height rows x groups groups of 5 bytes:
//     [mask][plane0][plane1][plane2][plane3]
//   mask is the VGA Bit Mask register (0x3CE/8): bit = 1 -> the pixel is
//   drawn, plane0..3 are the plane bytes (map mask 1,2,4,8), bits 0..3 =
//   the color number.
//   After the data the file is padded with garbage to a multiple of 128
//   bytes - not read.
//
// Special cases (verified on the original files):
//   * DROP* (20803 bytes) - header 00 00 00, effectively 130 sprites of
//     16x16 (after the 3 header bytes).
//
// IMPORTANT: DN/CREDITS/DUKE/BADGUY/END (32000 bytes) are NOT sprite sets,
// they are full-screen 320x200 images (4 planes of 8000 bytes,
// sub_23b96/sub_23a3d). They are parsed by loaders/screen_image
// (parse_screen_image); parse_sprite_set on such a file formally
// "succeeds" (200 "sprites" of 16x16), but it makes no sense.
// ============================================================================

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string_view>
#include <vector>

#include "file_io.hpp"

namespace duke::loaders {

// A pixel outside the mask (mask bit = 0): not drawn, the background remains.
inline constexpr uint8_t kTransparent = 0xFF;

// How to decode pixels outside the mask (mask bit = 0):
//   * ApplyMask  - transparent (kTransparent): player/object/HUD sprites;
//   * IgnoreMask - the color is taken from the planes (as in the A400 tile
//                  bank, sub_11a6b ignores the mask byte): background tiles.
enum class SpriteMaskMode : uint8_t {
    ApplyMask = 0,
    IgnoreMask = 1,
};

struct Sprite {
    int width  = 0;               // pixels (groups * 8)
    int height = 0;               // pixels
    std::vector<uint8_t> pixels;  // height * width: 0..15 - color, 0xFF - transparent

    uint8_t at(int x, int y) const { return pixels[size_t(y) * size_t(width) + size_t(x)]; }
};

struct SpriteSet {
    int count           = 0;      // number of sprites
    int groups_per_row  = 0;      // 8-px groups per row (width = groups*8)
    int height          = 0;      // pixels
    bool has_header     = false;  // whether there was a 3-byte header
    std::vector<Sprite> sprites;

    // Sprite width in pixels.
    int sprite_width() const { return groups_per_row * 8; }
};

SpriteSet parse_sprite_set(const uint8_t* data, size_t size, std::string_view what = {},
                           SpriteMaskMode mask = SpriteMaskMode::ApplyMask);
SpriteSet load_sprite_set(const std::filesystem::path& path,
                          SpriteMaskMode mask = SpriteMaskMode::ApplyMask);

} // namespace duke::loaders
