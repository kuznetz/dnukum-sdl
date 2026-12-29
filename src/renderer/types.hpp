#pragma once
// ============================================================================
// renderer/types.hpp - semantic renderer types (no SDL).
//
// Used by the game layer and the renderer as "references" to sprites/tiles.
// There are no SDL types here: the game does not know about SDL or textures
// (docs/remake-plan.md, 2.1, 2.3). Resolving a SpriteRef to a
// texture/sub-rectangle is done by TextureStore, which is only available
// inside the renderer.
// ============================================================================

#include <array>
#include <cstddef>
#include <cstdint>

namespace duke::loaders {
struct SpriteSet;
}

namespace duke::renderer {

// Sprite atlas identifiers: one per SpriteSet from EpisodeAssets,
// plus the combined tile atlas Tiles (Back* + Solid* + Anim*).
enum class AtlasId : uint8_t {
    Border = 0,
    Font1,
    Font2,
    Numbers,
    Object0, Object1, Object2,
    Man0, Man1, Man2, Man3,
    Back0, Back1, Back2, Back3,
    Solid0, Solid1, Solid2, Solid3,
    Anim0, Anim1, Anim2, Anim3, Anim4, Anim5,
    Tiles,
    Count
};

inline constexpr size_t kAtlasCount = static_cast<size_t>(AtlasId::Count);

// A sprite reference for draw commands.
struct SpriteRef {
    AtlasId atlas = AtlasId::Border;
    uint16_t index = 0;
};

// sub_10424: a 16x16 sprite from the object0..2 bank (ds:0xA0FB) - three
// files of 50 sprites each (0x1F40 bytes = 50 * 0xA0); offset is the offset
// in the combined bank, as in the original (OBJECT0 at 0x0000, OBJECT1 at
// 0x1F40, OBJECT2 at 0x3E80).
inline SpriteRef object_bank_sprite(uint16_t offset)
{
    constexpr int kSpritesPerFile = 0x1F40 / 0xA0; // 50
    const int idx = int(offset / 0xA0);
    const int set = idx / kSpritesPerFile;
    const int clamped = set < 0 ? 0 : (set > 2 ? 2 : set);
    return SpriteRef{
        static_cast<AtlasId>(int(AtlasId::Object0) + clamped),
        static_cast<uint16_t>(idx % kSpritesPerFile)};
}

// Full-screen 320x200 images (sub_23b96/sub_23a3d): dn.dnx, credits.dnx;
// new-game intro (sub_23cef/sub_23e48): badguy.dnx, duke.dnx;
// the episode finale scene (sub_23fa1): end.dnx.
// Stored as separate textures (not in sprite atlases): one image =
// one 320x200 texture, drawn at (0, 0) of the logical frame.
enum class ScreenImageId : uint8_t {
    Title = 0,   // dn.dnx      (sub_23b32 -> sub_23b96)
    Credits = 1, // credits.dnx (sub_23990 -> sub_23a3d)
    BadGuy = 2,  // badguy.dnx  (sub_23c8b -> sub_23cef, intro/finale)
    Duke = 3,    // duke.dnx    (sub_23de4 -> sub_23e48, intro/finale)
    End = 4,     // end.dnx     (sub_23f3d -> sub_23fa1, episode finale)
    Count
};

inline constexpr size_t kScreenImageCount = static_cast<size_t>(ScreenImageId::Count);

// A reference to a tile of the tile bank. code is the offset in the
// original's A400 bank (a multiple of 0x20 = one 16x16 tile):
//   back0..3  : 0x0000..0x17FF  (4 x 0x600)
//   solid0..3 : 0x1800..0x2FFF  (4 x 0x600)
//   border    : 0x3000..0x35FF  (48 tiles)
//   backdrop0 : 0x4000..0x503F  (dropA, 130 tiles)
//   backdrop1 : 0x8100..0x913F  (dropB, 130 tiles; tile 0x20 -> backdrop0+0x4100)
struct TileRef {
    uint16_t code = 0;
};

// Sources of the tile bank (loaded by the loader in IgnoreMask mode -
// pixels outside the mask are colored by planes, as in the original's A400).
struct TileBankAssets {
    std::array<const loaders::SpriteSet*, 4> back{};  // back0..3
    std::array<const loaders::SpriteSet*, 4> solid{}; // solid0..3
    const loaders::SpriteSet* border = nullptr;       // border
    const loaders::SpriteSet* backdrop0 = nullptr;    // dropA (bank 0x4000)
    const loaders::SpriteSet* backdrop1 = nullptr;    // dropB (bank 0x8100)
};

// Fonts. Game is the single 8x8 game font, assembled from FONT1 + FONT2
// (in the original sub_24096 looks up a glyph in a combined table: FONT1 -
// characters 0x20..0x47, FONT2 - 'H'..'Z' and 'a'..'z'). Numbers - HUD
// sprites (M7).
enum class FontId : uint8_t {
    Game = 0,
};

// A rectangle in logical 320x200 pixels.
struct ScreenRect {
    int x = 0, y = 0, w = 0, h = 0;
};

// A sub-rectangle of a sprite (in its pixels).
struct SrcRect {
    int x = 0, y = 0, w = 0, h = 0;
};

// The original's logical coordinate system (docs/remake-plan.md, 4.1).
inline constexpr int kLogicalWidth  = 320;
inline constexpr int kLogicalHeight = 200;
inline constexpr int kTilePx        = 16;

// A glyph of the single game font: ASCII -> (atlas, sprite index).
// The mapping was reconstructed from FONT1/FONT2 and sub_24096:
//   FONT1: sprites  0..9  - control codes 0x16..0x1F (arrows: 0x16->,
//          0x18 up, 0x19 down, 0x1B <- - as shown by the key-name table
//          ds:0x00A1: 0x48->0x18, 0x4B->0x1B, 0x4D->0x16, 0x50->0x19);
//   FONT1: sprites 10..49 - characters 0x20..0x47 (' '..'G');
//   FONT2: sprites  0..18 - characters 0x48..0x5A ('H'..'Z');
//   FONT2: sprites 19..44 - characters 0x61..0x7A ('a'..'z').
// Characters outside these ranges ('[', '\\', ']', '^', '_', '`') are absent.
inline bool game_font_glyph(char ch, SpriteRef& out)
{
    const unsigned char c = static_cast<unsigned char>(ch);
    if (c >= 0x16 && c < 0x20) {
        out = SpriteRef{AtlasId::Font1, static_cast<uint16_t>(c - 0x16)};
        return true;
    }
    if (c >= 0x20 && c <= 0x47) {
        out = SpriteRef{AtlasId::Font1, static_cast<uint16_t>(10 + (c - 0x20))};
        return true;
    }
    if (c >= 0x48 && c <= 0x5A) {
        out = SpriteRef{AtlasId::Font2, static_cast<uint16_t>(c - 0x48)};
        return true;
    }
    if (c >= 0x61 && c <= 0x7A) {
        out = SpriteRef{AtlasId::Font2, static_cast<uint16_t>(19 + (c - 0x61))};
        return true;
    }
    return false;
}

} // namespace duke::renderer
