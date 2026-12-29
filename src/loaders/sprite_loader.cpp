#include "sprite_loader.hpp"

#include <string>

namespace duke::loaders {
namespace {

inline constexpr int kGroupBytes = 5; // mask + 4 planes

// Decode one sprite (height rows x groups groups) into pixels 0..15 / kTransparent.
// maskMode = IgnoreMask: pixels outside the mask are colored by the planes (tile bank).
Sprite decode_sprite(const uint8_t* src, int groups, int height, SpriteMaskMode maskMode)
{
    Sprite s;
    s.width  = groups * 8;
    s.height = height;
    s.pixels.assign(size_t(s.width) * size_t(s.height), kTransparent);

    for (int y = 0; y < height; ++y) {
        for (int g = 0; g < groups; ++g) {
            const uint8_t* grp = src + (size_t(y) * groups + g) * kGroupBytes;
            const uint8_t mask = grp[0];
            const uint8_t p0 = grp[1], p1 = grp[2], p2 = grp[3], p3 = grp[4];
            for (int bit = 0; bit < 8; ++bit) {
                const uint8_t bitMask = uint8_t(0x80u >> bit);
                if ((mask & bitMask) == 0 && maskMode == SpriteMaskMode::ApplyMask)
                    continue; // transparent pixel (VGA mask = 0)
                const uint8_t color = uint8_t(((p0 & bitMask) ? 1u : 0u)
                                            | ((p1 & bitMask) ? 2u : 0u)
                                            | ((p2 & bitMask) ? 4u : 0u)
                                            | ((p3 & bitMask) ? 8u : 0u));
                s.pixels[size_t(y) * size_t(s.width) + size_t(g * 8 + bit)] = color;
            }
        }
    }
    return s;
}

} // namespace

SpriteSet parse_sprite_set(const uint8_t* data, size_t size, std::string_view what,
                           SpriteMaskMode maskMode)
{
    const std::string ctx = what.empty() ? std::string("sprite set") : ("sprite set " + std::string(what));
    if (size < 3)
        throw FormatError(ctx + ": too small");

    int count  = data[0];
    int groups = data[1];
    int height = data[2];
    size_t body = 3;
    bool hasHeader = true;

    const size_t headerBytes = size_t(count) * size_t(groups) * size_t(height) * kGroupBytes;
    const bool headerOk = groups > 0 && height > 0 && count > 0 && headerBytes <= size - 3;

    if (!headerOk) {
        // No header: DUKE/BADGUY/CREDITS/DN/END and DROP* (header 00 00 00).
        hasHeader = false;
        groups = 2;                 // 16 px
        height = 16;
        const size_t spriteBytes = size_t(groups) * size_t(height) * kGroupBytes; // 160
        body = 0;
        if (size % spriteBytes != 0) {
            if (size >= 3 && (size - 3) % spriteBytes == 0)
                body = 3;           // DROP*: 3 zero bytes + 130 sprites
            else
                throw FormatError(ctx + ": size " + std::to_string(size)
                                  + " is not a multiple of a 16x16 sprite");
        }
        count = int((size - body) / spriteBytes);
    }

    const size_t spriteBytes = size_t(groups) * size_t(height) * kGroupBytes;
    if (body + size_t(count) * spriteBytes > size)
        throw FormatError(ctx + ": truncated data");

    SpriteSet set;
    set.count          = count;
    set.groups_per_row = groups;
    set.height         = height;
    set.has_header     = hasHeader;
    set.sprites.reserve(size_t(count));
    for (int i = 0; i < count; ++i)
        set.sprites.push_back(decode_sprite(data + body + size_t(i) * spriteBytes,
                                            groups, height, maskMode));
    return set;
}

SpriteSet load_sprite_set(const std::filesystem::path& path, SpriteMaskMode mask)
{
    const std::vector<uint8_t> raw = read_file(path);
    return parse_sprite_set(raw.data(), raw.size(), path.filename().string(), mask);
}

} // namespace duke::loaders
