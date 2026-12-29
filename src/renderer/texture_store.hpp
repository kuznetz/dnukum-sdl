#pragma once
// ============================================================================
// texture_store.hpp - loading sprite atlases into SDL_Texture.
//
// For each episode SpriteSet (border, font1/2, numbers, object*, man*,
// back*, solid*, anim*) and for the combined tile atlas (Back*+Solid*+Anim*)
// an Atlas (RGBA8888 per the palette) is built and loaded into an SDL_Texture:
//   * SDL_CreateTexture / SDL_UpdateTexture, format SDL_PIXELFORMAT_ARGB8888;
//   * SDL_SCALEMODE_NEAREST (pixel accuracy when scaling);
//   * metadata of each sprite - an SDL_FRect sub-rectangle in the atlas
//     (cache) and the original size w x h.
// Owns the textures (RAII, no leaks); the renderer gets non-owning
// SpriteInfo by SpriteRef/TileRef.
// ============================================================================

#include <SDL3/SDL.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "loaders/resource_dir.hpp"
#include "renderer/atlas.hpp"
#include "renderer/types.hpp"

namespace duke::renderer {

const char* atlas_id_name(AtlasId id);

// A resolved sprite: the atlas texture, sub-rectangle, and size in pixels.
struct SpriteInfo {
    SDL_Texture* texture = nullptr;
    SDL_FRect src{0, 0, 0, 0};
    int w = 0;
    int h = 0;
};

class TextureStore {
public:
    // Builds and loads all atlases, including the tile bank (Tiles).
    // On error throws std::runtime_error with the atlas name and
    // SDL_GetError(); already created textures are released.
    TextureStore(SDL_Renderer* renderer, const loaders::EpisodeAssets& assets,
                 const TileBankAssets& tile_bank);
    ~TextureStore();

    TextureStore(const TextureStore&) = delete;
    TextureStore& operator=(const TextureStore&) = delete;

    // A sprite by (atlas, index). Throws std::runtime_error out of bounds.
    const SpriteInfo& info(const SpriteRef& ref) const;

    // A tile from the tile bank by A400 offset (TileRef::code).
    // Throws std::runtime_error out of bounds / on a bad offset.
    const SpriteInfo& tile_info(const TileRef& ref) const;

    // A full-screen 320x200 image (dn.dnx / credits.dnx, sub_23b96/23a3d).
    const SpriteInfo& screen_image(ScreenImageId id) const;

    int sprite_count(AtlasId id) const;
    size_t total_sprites() const { return total_sprites_; }
    int texture_count() const { return texture_count_; }

    // M9: rebuild the tile bank on level transition (the pair of
    // drop backgrounds changes - the backdrop0/backdrop1 blocks of the
    // Tiles atlas).
    void update_tile_bank(const TileBankAssets& tile_bank);

private:
    // RAII ownership of an SDL_Texture: the atlases_ array is constructed
    // in advance, so on an exception in the TextureStore constructor the
    // already created textures are released by the element destructors.
    class OwnedTexture {
    public:
        OwnedTexture() = default;
        ~OwnedTexture() { reset(); }

        OwnedTexture(const OwnedTexture&) = delete;
        OwnedTexture& operator=(const OwnedTexture&) = delete;

        void reset(SDL_Texture* p = nullptr);
        SDL_Texture* get() const { return ptr_; }

    private:
        SDL_Texture* ptr_ = nullptr;
    };

    struct LoadedAtlas {
        OwnedTexture texture;
        std::vector<SpriteInfo> sprites;
    };

    // Tile bank blocks: back0..3, solid0..3, border, backdrop0, backdrop1.
    static constexpr int kTileBlockCount = 4 + 4 + 1 + 2;

    void load_atlas_(AtlasId id, const Atlas& atlas, const char* what);
    void build_tile_bank_(const TileBankAssets& src);
    void load_screen_(ScreenImageId id, const loaders::ScreenImage& image, const char* what);

    SDL_Renderer* renderer_ = nullptr;
    std::array<LoadedAtlas, kAtlasCount> atlases_{};
    std::array<size_t, kTileBlockCount> tile_block_base_{};
    std::array<size_t, kTileBlockCount> tile_block_size_{};
    std::array<OwnedTexture, kScreenImageCount> screen_tex_{};
    std::array<SpriteInfo, kScreenImageCount> screen_info_{};
    size_t total_sprites_ = 0;
    int texture_count_ = 0;
};

} // namespace duke::renderer
