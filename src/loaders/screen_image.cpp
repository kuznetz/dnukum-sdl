#include "screen_image.hpp"

#include <string>

namespace duke::loaders {

ScreenImage parse_screen_image(const uint8_t* data, size_t size, std::string_view what)
{
    const std::string ctx = what.empty() ? std::string("screen image")
                                         : ("screen image " + std::string(what));
    if (!data || size != ScreenImage::kFileBytes) {
        throw FormatError(ctx + ": expected " + std::to_string(ScreenImage::kFileBytes)
                          + " bytes, got " + std::to_string(size));
    }

    ScreenImage img;
    img.pixels.assign(size_t(ScreenImage::kWidth) * size_t(ScreenImage::kHeight), 0);

    // Plane p is 200 consecutive rows of 40 bytes (8 pixels per byte, 0x80 = leftmost).
    for (int p = 0; p < 4; ++p) {
        const uint8_t* plane = data + size_t(p) * ScreenImage::kPlaneBytes;
        for (int y = 0; y < ScreenImage::kHeight; ++y) {
            const uint8_t* row = plane + size_t(y) * (ScreenImage::kWidth / 8);
            uint8_t* dst = img.pixels.data() + size_t(y) * size_t(ScreenImage::kWidth);
            for (int xb = 0; xb < ScreenImage::kWidth / 8; ++xb) {
                const uint8_t b = row[xb];
                for (int bit = 0; bit < 8; ++bit) {
                    if (b & uint8_t(0x80u >> bit))
                        dst[xb * 8 + bit] |= uint8_t(1u << p);
                }
            }
        }
    }
    return img;
}

ScreenImage load_screen_image(const std::filesystem::path& path)
{
    const std::vector<uint8_t> raw = read_file(path);
    return parse_screen_image(raw.data(), raw.size(), path.filename().string());
}

} // namespace duke::loaders
