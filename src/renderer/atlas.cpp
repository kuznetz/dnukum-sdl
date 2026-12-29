#include "renderer/atlas.hpp"

#include <algorithm>
#include <stdexcept>

#include "loaders/sprite_loader.hpp"

namespace duke::renderer {
namespace {

uint32_t index_to_argb(uint8_t index)
{
    if (index == loaders::kTransparent || index >= kColorCount)
        return 0u; // fully transparent pixel (VGA mask = 0)
    return pack_argb8888(kPalette[index], 255);
}

} // namespace

Atlas Atlas::from_sprite_set(const loaders::SpriteSet& set)
{
    const loaders::SpriteSet* sets[1] = { &set };
    return from_sprite_sets(std::span<const loaders::SpriteSet*>(sets, 1));
}

Atlas Atlas::from_sprite_sets(std::span<const loaders::SpriteSet*> sets)
{
    Atlas a;
    a.set_bases_.reserve(sets.size());
    a.set_sizes_.reserve(sets.size());

    // Pass 1: shelf layout (width limited to kMaxWidth).
    int x = 0;
    int y = 0;
    int row_h = 0;
    int max_x = 0;
    size_t total = 0;
    for (const loaders::SpriteSet* s : sets) {
        if (!s)
            throw std::runtime_error("Atlas: null SpriteSet");
        total += s->sprites.size();
    }
    a.rects_.reserve(total);

    for (const loaders::SpriteSet* s : sets) {
        a.set_bases_.push_back(a.rects_.size());
        a.set_sizes_.push_back(s->sprites.size());
        for (const loaders::Sprite& sp : s->sprites) {
            if (sp.width <= 0 || sp.height <= 0)
                throw std::runtime_error("Atlas: sprite with zero size");
            if (x > 0 && x + sp.width > kMaxWidth) {
                x = 0;
                y += row_h;
                row_h = 0;
            }
            a.rects_.push_back(AtlasRect{x, y, sp.width, sp.height});
            max_x = std::max(max_x, x + sp.width);
            row_h = std::max(row_h, sp.height);
            x += sp.width;
        }
    }

    a.width_ = max_x > 0 ? max_x : 1;
    a.height_ = (y + row_h) > 0 ? (y + row_h) : 1;
    a.pixels_.assign(size_t(a.width_) * size_t(a.height_), 0u);

    // Pass 2: filling pixels (palette index -> ARGB8888).
    size_t index = 0;
    for (const loaders::SpriteSet* s : sets) {
        for (const loaders::Sprite& sp : s->sprites) {
            const AtlasRect& r = a.rects_[index];
            if (sp.pixels.size() < size_t(sp.width) * size_t(sp.height))
                throw std::runtime_error("Atlas: truncated sprite pixels");
            for (int sy = 0; sy < sp.height; ++sy) {
                const uint8_t* src = sp.pixels.data() + size_t(sy) * size_t(sp.width);
                uint32_t* dst = a.pixels_.data()
                              + size_t(r.y + sy) * size_t(a.width_)
                              + size_t(r.x);
                for (int sx = 0; sx < sp.width; ++sx)
                    dst[sx] = index_to_argb(src[sx]);
            }
            ++index;
        }
    }
    return a;
}

} // namespace duke::renderer
