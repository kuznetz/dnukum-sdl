#pragma once
// ============================================================================
// renderer.hpp - the drawing API and frame composition from atlases (SDL3).
//
// The frame is drawn directly to the SDL renderer target of the native size
// (the window/output size in pixels) with SDL_RenderTexture commands from the
// atlas textures: no "frame texture" and no software framebuffer
// (docs/remake-plan.md, 4.1, 4.4, 4.5).
//
// All draw_* take logical 320x200 pixels. The renderer converts them to
// native ones: scale = floor(min(w/320, h/200)) (integer mode by default),
// centering with letterbox, a destination SDL_FRect. The scale is
// recomputed in begin_frame(), so window resizing is picked up without
// distortion.
//
// Palette fade (set_palette_mask, sub_20a89/sub_20916): a mask of
// extinguished palette indices (bit i = 1 - color i is black). During a
// fade the frame is composed into a 320x200 render-target, then the colors
// from the mask are replaced with black (apply_palette_mask) and the result
// is presented with scaling. Outside a fade the frame is drawn directly to
// the target, without an intermediate texture.
// ============================================================================

#include <SDL3/SDL.h>

#include <cstdint>
#include <string_view>

#include "loaders/resource_dir.hpp"
#include "renderer/palette.hpp"
#include "renderer/texture_store.hpp"
#include "renderer/types.hpp"

namespace duke::platform {
class SdlApp;
}

namespace duke::renderer {

class Renderer {
public:
    // Creates the renderer and loads the episode atlases and the level
    // tile bank. Throws std::runtime_error on an SDL error.
    Renderer(platform::SdlApp& app, const loaders::EpisodeAssets& assets,
             const TileBankAssets& tile_bank);
    ~Renderer();

    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;

    // Begin a frame: recompute the scale for the current output size and
    // clear the target to black (the original's background color - index 0).
    void begin_frame();

    // A whole sprite at logical coordinates (x, y) - the top-left corner.
    void draw_sprite(const SpriteRef& ref, int x, int y);

    // Part of a sprite: src is a sub-rectangle in the sprite's own pixels;
    // the result is drawn at (x + src.x, y + src.y). The src bounds are
    // clipped to the sprite size (protection against catching neighboring
    // sprites in the atlas).
    void draw_sprite_region(const SpriteRef& ref, const SrcRect& src, int x, int y);

    // A 16x16 tile from the tile bank (TileRef::code is the A400 offset).
    void draw_tile(const TileRef& ref, int x, int y);

    // M9: rebuild the tile bank (level transition - a new pair of
    // drop backgrounds). The Tiles atlas is reloaded entirely; the draw_*
    // commands work as before.
    void update_tile_bank(const TileBankAssets& tile_bank);

    // Part of a tile: src is a sub-rectangle in the tile's pixels; the
    // result is drawn exactly at (x, y) (unlike draw_sprite_region, where
    // x/y is the sprite's top-left corner). Needed for the original's
    // "half-tile" offsets (e.g. the background of text screens - tile
    // 0x1710 of the back3 bank).
    void draw_tile_region(const TileRef& ref, const SrcRect& src, int x, int y);

    // A full-screen 320x200 image (dn.dnx / credits.dnx) at (x, y).
    void draw_image(ScreenImageId id, int x, int y);

    // Text in the single game font (FONT1+FONT2, 8 px step).
    // color is reserved: the glyphs are already colored by the atlas
    // palette (as in the original, where the font palette sets the color),
    // not used in M1.
    void draw_text(FontId font, std::string_view text, int x, int y, uint8_t color = 0xFF);

    // Fill a rectangle (logical pixels) with a palette color and alpha.
    void fill_rect(const ScreenRect& r, Rgb color, uint8_t alpha = 255);

    // Palette fade (sub_20a89/sub_20916): a mask of extinguished indices
    // (bit i = 1 - palette color i is black). 0 - no fade, 0xFFFF - a black
    // frame. Takes effect from the next begin_frame().
    void set_palette_mask(uint16_t mask);
    uint16_t palette_mask() const { return palette_mask_; }

    // Integer scaling (on by default - pixel accuracy).
    void set_integer_scale(bool on);
    bool integer_scale() const { return integer_scale_; }

    // Save the current frame of the render target to a BMP (diagnostics/
    // golden tests). Call after draw_* and before present().
    bool save_screenshot(const char* path) const;

    // Present the frame: when dimmed - an overlay layer, then
    // SDL_RenderPresent.
    void present();

    float scale() const { return scale_; }
    int origin_x() const { return origin_x_; }
    int origin_y() const { return origin_y_; }

    const TextureStore& textures() const { return store_; }

private:
    void update_transform();
    SDL_FRect to_dest(float x, float y, float w, float h) const;
    void draw_info(const SpriteInfo& info, const SDL_FRect& src, float x, float y, float w, float h);

    platform::SdlApp& app_;
    SDL_Renderer* sdl_ = nullptr;
    TextureStore store_;
    float scale_ = 1.0f;
    int origin_x_ = 0;
    int origin_y_ = 0;
    bool integer_scale_ = true;
    uint16_t palette_mask_ = 0;
    SDL_Texture* fade_target_ = nullptr; // 320x200 target during a fade
    bool rendering_to_target_ = false;
};

} // namespace duke::renderer
