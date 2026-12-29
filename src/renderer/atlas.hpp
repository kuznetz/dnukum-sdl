#pragma once
// ============================================================================
// atlas.hpp - building an atlas from SpriteSet (indices 0..15 -> RGBA8888).
//
// Input: sprite sets from the loaders (src/loaders/sprite_loader.hpp):
// pixels there are color indices 0..15, transparency is loaders::kTransparent.
// The atlas converts indices to RGBA using the current palette (palette.hpp),
// keeping metadata for each sprite (sub-rectangle in the atlas). Changing the
// palette requires rebuilding the atlas (docs/remake-plan.md, 4.2).
//
// Layout: shelf packing with width not exceeding kMaxWidth; sprite order is
// preserved, so the sprite index in the set = the region index.
// ============================================================================

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "renderer/palette.hpp"

namespace duke::loaders {
struct SpriteSet;
}

namespace duke::renderer {

// Sub-rectangle of a sprite in the atlas (in atlas pixels).
struct AtlasRect {
    int x = 0, y = 0, w = 0, h = 0;
};

class Atlas {
public:
    Atlas() = default;

    // Build an atlas from a single sprite set.
    static Atlas from_sprite_set(const loaders::SpriteSet& set);

    // Build a combined atlas from multiple sets (tile atlas).
    // Set order defines ranges: set_base(i) is the index of the first sprite
    // of set i in the combined list, set_count(i) is the sprite count of set i.
    static Atlas from_sprite_sets(std::span<const loaders::SpriteSet*> sets);

    int width() const { return width_; }
    int height() const { return height_; }

    // Atlas pixels: 0xAARRGGBB (SDL_PIXELFORMAT_ARGB8888).
    const std::vector<uint32_t>& pixels() const { return pixels_; }

    size_t count() const { return rects_.size(); }
    const AtlasRect& rect(size_t index) const { return rects_.at(index); }

    size_t set_base(size_t set_index) const { return set_bases_.at(set_index); }
    size_t set_count(size_t set_index) const { return set_sizes_.at(set_index); }

private:
    static constexpr int kMaxWidth = 512;

    int width_ = 0;
    int height_ = 0;
    std::vector<uint32_t> pixels_;
    std::vector<AtlasRect> rects_;
    std::vector<size_t> set_bases_;
    std::vector<size_t> set_sizes_;
};

} // namespace duke::renderer
