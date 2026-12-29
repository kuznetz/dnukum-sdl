#pragma once
// ============================================================================
// screen_image.hpp - full-screen 320x200 images (DN, CREDITS, DUKE, ...).
//
// The format was reconstructed from sub_23b32/sub_23990 (reading the whole
// file) and sub_23b96/sub_23a3d/sub_23cef/sub_23e48 (copying into the VGA
// planes):
//   file = 4 planes of 8000 bytes (200 rows x 40 bytes), 32000 in total;
//   pixel (x, y): the bit (0x80 >> (x % 8)) of each plane gives the bits
//   0..3 of the color number (0..15), as in sprites (plane0..3).
//
// These files have no sprite-set header, so loaders::parse_sprite_set does
// not parse them (see its comment).
// ============================================================================

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string_view>
#include <vector>

#include "file_io.hpp"

namespace duke::loaders {

// A full-screen 320x200 image, color 0..15.
struct ScreenImage {
    static constexpr int kWidth = 320;
    static constexpr int kHeight = 200;
    static constexpr size_t kPlaneBytes = size_t(kHeight) * (kWidth / 8); // 8000
    static constexpr size_t kFileBytes = kPlaneBytes * 4;                 // 32000

    int width = kWidth;
    int height = kHeight;
    std::vector<uint8_t> pixels; // width*height, 0..15

    uint8_t at(int x, int y) const { return pixels[size_t(y) * size_t(width) + size_t(x)]; }
};

// Parse a file buffer (it must be exactly 32000 bytes).
ScreenImage parse_screen_image(const uint8_t* data, size_t size, std::string_view what = {});

ScreenImage load_screen_image(const std::filesystem::path& path);

} // namespace duke::loaders
