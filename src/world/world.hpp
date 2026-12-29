#pragma once
// ============================================================================
// world.hpp - the reconstructed memory structure of the Duke Nukem 1 game
// logic.
//
// Reconstructed from:
//   - decomp/duke/inc/*.inc   (a rough decompilation of DN1.EXE, 336 functions)
//   - analyzed/logic/*.md     (67 game-logic cards)
//   - docs/main_loop.md       (the key DGROUP variables)
//
// Addresses are offsets inside DGROUP (the ds segment), the original
// ds:XXXX. A word is a little-endian uint16_t, as in the generated code:
// memoryAGet16(ds, 0xNNNN).
//
// Markers in the comments:
//   [code]    - confirmed by the instructions in the .inc files;
//   [card]    - follows from the analyzed/* cards and docs/main_loop.md;
//   [?]       - a plausible reconstruction, needs verification.
//
// Terminology and coordinate systems (confirmed by the code):
//   * The world is a tile map of 128 columns, a cell record is 2 bytes,
//     a row is 0x100 bytes.
//   * X units: 1 unit = 1 byte of a VGA plane = 8 pixels, a tile = 2 units.
//     (sub_11e1f: tile address = map + (camera_x & ~1) + camera_y*2 + row*0x100)
//   * Object Y units: 1 unit = 1/8 of a pixel, a tile = 0x80 units.
//     (sub_1a0c7: the screen row = (obj.y - camera_y) >> 3 + 0x10)
//   * The player Y (player_y) is stored in pixels: a tile = 16.
//     (sub_11bb7: row = (player_y - 0x10) >> 4)
//
// The kAuxTables / kEntityTables tables (M0) were moved to data/tables.hpp
// and are re-exported below in namespace duke::world for compatibility.
// ============================================================================

#include <cstdint>
#include <cstddef>

#include "data/object_codes.hpp"
#include "data/tables.hpp"

namespace duke::world {

// ----------------------------------------------------------------------------
// World geometry and units of measurement
// ----------------------------------------------------------------------------

inline constexpr uint16_t kTilePx        = 16;   // pixels per tile along Y (ds:0x009B is divided by 16)
inline constexpr uint16_t kMapCols       = 128;  // columns in the map (0x80), ds:0x7729:0x772B
inline constexpr uint16_t kMapRows       = 90;   // rows in the map (0x5A), init_level_objects(0x5a)
inline constexpr uint16_t kMapCellBytes  = 2;    // bytes per map cell (cell = tile code)
inline constexpr uint16_t kMapRowBytes   = kMapCols * kMapCellBytes; // 0x100
inline constexpr uint16_t kObjCodeBase   = ::duke::data::kObjectCodeFirst; // start of the object codes in a cell (ds:0x7729 map)
inline constexpr uint16_t kObjCodeLast   = ::duke::data::kObjectCodeLast;  // the last object code (switch sub_1cbf7)
inline constexpr uint16_t kXUnitsPerTile = 2;    // X: 2 units per tile (1 unit = 8 px), ds:0x009D
inline constexpr uint16_t kYUnitsPerTile = 0x80; // object Y: 0x80 units per tile (1 unit = 1/8 px), ds:0x009F
inline constexpr uint16_t kYUnitsPerPx   = 8;    // Y: units per pixel

// --- Screen and view (VGA 320x200x16 semantics, sub_11e1f/sub_102ad) -------
inline constexpr uint16_t kScreenW        = 320; // pixels
inline constexpr uint16_t kScreenH        = 200;
inline constexpr uint16_t kScreenRowBytes = 40;  // 320 px / 8 px per plane byte
inline constexpr uint16_t kScreenTilesX   = 20;  // 320 / 16
inline constexpr uint16_t kColorCount     = 16;
inline constexpr uint8_t  kTransparent    = 0xFF; // = loaders::kTransparent

// Background view (sub_11e1f): 14x10 tiles of 16x16, top-left (x=16,y=16).
// The last (14th) column x=224..239 is overlapped by the HUD border
// (sub_23282); the visible area is 13x10 tiles (208x160).
inline constexpr int kViewTilesX   = 14;
inline constexpr int kViewTilesY   = 10;
inline constexpr int kViewOriginX  = 16;  // byte 2 of the VGA plane
inline constexpr int kViewOriginY  = 16;  // row 16

// Camera limits (sub_127e7/sub_1327f): X units and Y units.
inline constexpr uint16_t kCameraXMax = 0x00E6; // 230; the visible 13 tiles end at col 127
inline constexpr uint16_t kCameraYMax = uint16_t((kMapRows - kViewTilesY) * kYUnitsPerTile); // 0x2800

// --- Coordinate types and conversions (the formulas are from
// sub_1a0c7/sub_11bb7) -------------------------------------------------------
struct WorldX { uint16_t units = 0; }; // 1 unit = 8 px, a tile = 2
struct WorldY { uint16_t units = 0; }; // 1 unit = 1/8 px, a tile = 0x80
struct PixelY { uint16_t px = 0; };    // the player Y in pixels, a tile = 16

// The screen column in pixels: (world_x - camera_x) * 8   (sub_1a0c7/sub_10424:
// x is stored in plane bytes: byte = world_x - camera_x).
inline constexpr int to_screen_x(WorldX world_x, WorldX camera_x)
{
    return (int(world_x.units) - int(camera_x.units)) * 8;
}

// The screen row in pixels: ((world_y - camera_y) >> 3) + 0x10 (sub_1a0c7).
inline constexpr int to_screen_y(WorldY world_y, WorldY camera_y)
{
    return ((int(world_y.units) - int(camera_y.units)) >> 3) + 0x10;
}

// Y units -> pixels: units >> 3.
inline constexpr int px_from_units(WorldY y) { return int(y.units) >> 3; }

// The map cell under the player (sub_11bb7):
//   col = ((player_world_x - 3) & ~1) / 2,  row = (player_y - 0x10) >> 4,
// where player_world_x = camera_x + player_screen_x (ds:0x009D + ds:0x0099).
struct CellCoord { int col = 0; int row = 0; };
inline constexpr CellCoord cell_col_row(WorldX player_world_x, PixelY player_y)
{
    const uint16_t x = static_cast<uint16_t>(player_world_x.units - 3u);
    return CellCoord{ int(x & 0xFFFEu) / 2, (int(player_y.px) - 0x10) >> 4 };
}

// ----------------------------------------------------------------------------
// Pointers (segment:offset) - in the original these are pairs of adjacent
// word variables. Below each "offset / segment" address pair is confirmed by
// the call code (procedure arguments: push(seg); push(ofs)).
// ----------------------------------------------------------------------------

// Layout of the pair ds:XXXX (ofs) / ds:XXXX+2 (seg), e.g. ds:0xA0FB / ds:0xA0FD.
struct FarPointer {
    uint16_t offset;  // ds:base+0  (passed as "data", SI)
    uint16_t segment; // ds:base+2  (DS of the data)
};
static_assert(sizeof(FarPointer) == 4);

// ----------------------------------------------------------------------------
// Records of the auxiliary tables
// ----------------------------------------------------------------------------

// The universal object-table record: state/type, X, Y (the most frequent
// form, found in 32+ tables of types, e.g. ds:0x669F, ds:0xA8DA, ds:0xC915,
// ds:0x6E0B). The fields are by the actual offsets in the code (es:bx+0/2/4).
struct ObjectRecord6 {
    uint16_t state; // ds:base+0: 0 - the slot is free, otherwise - state/frame/type
    uint16_t x;     // ds:base+2: X in X units
    uint16_t y;     // ds:base+4: Y in Y units
};
static_assert(sizeof(ObjectRecord6) == 6);

// Extended record (8 bytes) - an extra parameter/flag is added.
// Examples of bases: ds:0x637F, ds:0xB6BC, ds:0x52DD, ds:0xD4C3.
struct ObjectRecord8 {
    uint16_t state; // ds:base+0
    uint16_t x;     // ds:base+2
    uint16_t y;     // ds:base+4
    uint16_t param; // ds:base+6: an extra flag/sub-state/sprite parameter
};
static_assert(sizeof(ObjectRecord8) == 8);

// Short record (4 bytes) - types with the tables ds:0x70DB and ds:0x9688.
struct ObjectRecord4 {
    uint16_t f0; // ds:base+0
    uint16_t f1; // ds:base+2
};
static_assert(sizeof(ObjectRecord4) == 4);

// 10-byte record (type 3, table ds:0xC299) - the field layout is unknown.
struct ObjectRecord10 {
    uint16_t f[5]; // ds:0xC299 + i*10 + 0..8
};
static_assert(sizeof(ObjectRecord10) == 10);

// 12-byte record (types 14 and 25, tables ds:0x555D and ds:0x5EC9).
struct ObjectRecord12 {
    uint16_t f[6]; // ds:0x555D + i*12 + 0..10
};
static_assert(sizeof(ObjectRecord12) == 12);

// A "multi-sprite" object - 4 sub-sprites of 8x8 (a 2x2 grid) + animation
// phases. Filled in sub_13abc; base ds:0x5320, stride 0x1E (30), counter
// ds:0x043E.
struct MultiSpriteRecord {
    uint16_t state;      // ds:0x5320+i*30 + 0 : 1 = active
    uint16_t x[4];       // ds:... + 2, +6, +10, +14 : X of the four sub-sprites
    uint16_t y[4];       // ds:... + 4, +8, +12, +16 : Y of the four sub-sprites
    uint16_t phase[4];   // ds:... + 18, +20, +22, +24 : phases (0xA0/0x140/0x1E0/0x280)
    uint16_t reserved[2];// ds:... + 26, +28 : unknown
};
static_assert(sizeof(MultiSpriteRecord) == 30);

// An element of the far-procedure table: a per-type object handler.
// Base ds:0x514B (stride 4), added by sub_1cbb3, called in sub_1f664.
struct FarHandler {
    uint16_t offset;  // ds:0x514B+i*4 + 0 : IP
    uint16_t segment; // ds:0x514B+i*4 + 2 : CS
};
static_assert(sizeof(FarHandler) == 4);

// The table ds:0x03A4 (stride 4, index level_index ds:0x02FA): far pointers
// to the level file names "worldal1.dn1".. (checked against the DGROUP dump
// and sub_1efc5 -> sub_1ed50 -> sub_1e796: the pointer is read as a file
// name).
struct LevelFileRef {
    uint16_t offset;  // ds:0x03A4 + level*4 + 0
    uint16_t segment; // ds:0x03A4 + level*4 + 2
};
static_assert(sizeof(LevelFileRef) == 4);

// The table ds:0x0B47 (stride 4): far pointers to the background set names
// "drop*.dn1" (sub_1ed50/ sub_1cbf7: case 0x3032 loads the pair
// [level],[level+1]).
struct BackdropFileRef {
    uint16_t offset;  // ds:0x0B47 + n*4 + 0
    uint16_t segment; // ds:0x0B47 + n*4 + 2
};
static_assert(sizeof(BackdropFileRef) == 4);

// ----------------------------------------------------------------------------
// DGROUP addresses (ds:XXXX) - global variables of the game logic
// ----------------------------------------------------------------------------

namespace addr {

// --- Camera and player ------------------------------------------------------

inline constexpr uint16_t camera_x        = 0x009D; // ds:0x009D uint16, [code] the left edge of the view, X units (2/tile)
inline constexpr uint16_t camera_y        = 0x009F; // ds:0x009F uint16, [code] the view Y, Y units (1/8 px)
inline constexpr uint16_t player_screen_x = 0x0099; // ds:0x0099 uint16, [code] the player X relative to the camera;
                                                    //   world X = ds:0x009D + ds:0x0099 (sub_11bb7, sub_1c3a9)
inline constexpr uint16_t player_y        = 0x009B; // ds:0x009B uint16, [code] the player Y in pixels (a tile = 16)

inline constexpr uint16_t player_moving   = 0x0439; // ds:0x0439 uint8,  [code] a "hook" (sub_11cc2: special tile/lift);
                                                    //   1 = walking is drawn with frames 0x1C+/0x20+, 0 = no (M4)
inline constexpr uint16_t player_weapon   = 0x043A; // ds:0x043A uint8,  [code] the direction (frame base):
                                                    //   0 = left, 4 = right (M4: sub_127e7/sub_12165)
inline constexpr uint16_t player_anim     = 0x043B; // ds:0x043B uint8,  [code] the animation frame/offset
inline constexpr uint16_t anim_phase      = 0x0437; // ds:0x0437 uint16, [code] the background animation phase: 0/0x20/0x40/0x60
                                                    //   (sub_11e1f: += 0x20, reset at 0x80)

inline constexpr uint16_t player_jump_lock  = 0x0610; // ds:0x0610 uint8, [code] 1 = on the ground, 0 = in the air
inline constexpr uint16_t player_jump_go    = 0x0611; // ds:0x0611 uint8, [code] 1 = the airborne phase (falling/jump)
inline constexpr uint16_t player_jump_frame = 0x0612; // ds:0x0612 uint8, [code] the jump-rise step (0..9)
inline constexpr uint16_t jump_height_table = 0x0613; // ds:0x0613 uint8, [code] the jump-height table:
                                                      //   [ds:0x798A * 12 + ds:0x0612]
                                                      //   (captured in data::kJumpHeightTable)
inline constexpr uint16_t player_grounded   = 0x0644; // ds:0x0644 uint8, [code] "on the floor" (allows vertical camera scroll, sub_1327f)
inline constexpr uint16_t player_air_timer  = 0xD576; // ds:0xD576 uint8, [code] the jump/flight timer (countdown)
inline constexpr uint16_t player_death_timer= 0xD4BF; // ds:0xD4BF uint8, [code] the death timer (0x15 on death)
inline constexpr uint16_t player_hit_flag   = 0x6379; // ds:0x6379 uint8, [code] the damage-from-projectile flag
inline constexpr uint16_t player_effect     = 0xA679; // ds:0xA679 uint16,[card] special effect: 0 none, 1 fire, 2 ice
inline constexpr uint16_t player_effect_timer=0xD144; // ds:0xD144 uint16,[code] the special-effect timer (0..0x0E)
inline constexpr uint16_t jump_table_index  = 0x798A; // ds:0x798A uint16,[code] the jump_height_table row index (12 bytes);
                                                      //   [card] "the current weapon index" / HUD data
inline constexpr uint16_t player_death_anim = 0x03A1; // ds:0x03A1 uint16,[code] the death-animation counter (0..0x1E):
                                                      //   !=0 - sub_127e7 skips physics/input/drawing and does
                                                      //   not spend health; sub_1f664 cycles frames 1..0x1E;
                                                      //   sub_1137e resets it to 0 (WorldState::death_anim)
inline constexpr uint16_t session_abort     = 0x5318; // ds:0x5318 uint8, [card] abort the session
inline constexpr uint16_t saved_continue    = 0x03A3; // ds:0x03A3 uint8, [card] continuing/loading a save
inline constexpr uint16_t save_slot         = 0x554C; // ds:0x554C uint16,[code] the load_saved_position parameter (sub_22a7d)

// --- Keys and input ---------------------------------------------------------
// ds:0x02F4..ds:0x02F9 - the 6 scan codes from KEYS.DNx in the order
// up, down, left, right, fire, jump (EXE defaults: 0x48, 0x50, 0x4B, 0x4D,
// 0x38 (Alt = fire), 0x1D (Ctrl = jump)). sub_11f64 sets the flags:
//   [0]->0xC68C, [1]->0xD134, [2]->0xD13F, [3]->0xD4C0, [4]->0xD135, [5]->0xD138.

inline constexpr uint16_t key_layout      = 0x02F4; // ds:0x02F4 uint8[6]: up,down,left,right,fire,jump (scan codes)
inline constexpr uint16_t key_up          = 0xC68C; // ds:0xC68C uint8, [code] layout[0] (Up): a "hook"/rise
inline constexpr uint16_t key_down        = 0xD134; // ds:0xD134 uint8, [code] layout[1] (Down)
inline constexpr uint16_t key_left        = 0xD13F; // ds:0xD13F uint8, [code] layout[2] (Left)
inline constexpr uint16_t key_right       = 0xD4C0; // ds:0xD4C0 uint8, [code] layout[3] (Right)
inline constexpr uint16_t key_fire        = 0xD135; // ds:0xD135 uint8, [code] layout[4] (Alt = fire)
inline constexpr uint16_t key_jump        = 0xD138; // ds:0xD138 uint8, [code] layout[5] (Ctrl = jump)
inline constexpr uint16_t key_slow        = 0x0643; // ds:0x0643 uint8, [main_loop] ',' is held (slow down)
inline constexpr uint16_t key_fast        = 0xD148; // ds:0xD148 uint8, [main_loop] '.' is held (speed up)
inline constexpr uint16_t last_scancode   = 0xA0FA; // ds:0xA0FA uint8, [code] the last scan code from INT 09h (sub_11f64)
inline constexpr uint16_t key_toggle_22   = 0x7728; // ds:0x7728 uint8, [card] the flag of key 0x22
inline constexpr uint16_t key_toggle_18   = 0x772D; // ds:0x772D uint8, [card] the flag of key 0x18
inline constexpr uint16_t key_toggle_0E   = 0xA67D; // ds:0xA67D uint8, [card] the flag of the Backspace key (0x0E)

// --- Level and tile map -----------------------------------------------------

inline constexpr uint16_t level_index      = 0x02FA; // ds:0x02FA uint8, [code] the level/stage number;
                                                     //   index in the tables ds:0x03A4, ds:0x0B47
inline constexpr uint16_t level_starts     = 0x03A4; // ds:0x03A4 LevelFileRef[]: far pointers to "worldal*.dn1"
inline constexpr uint16_t level_indicators = 0x0B47; // ds:0x0B47 BackdropFileRef[]: far pointers to "drop*.dn1"
inline constexpr uint16_t map_offset       = 0x7729; // ds:0x7729 uint16, [code] the tile-map offset (BX)
inline constexpr uint16_t map_segment      = 0x772B; // ds:0x772B uint16, [code] the tile-map segment (ES)
inline constexpr uint16_t tile_update_flag = 0x530F; // ds:0x530F uint8, [card] the tile-update flag (sub_13fee)

// --- Demo record/playback ---------------------------------------------------

inline constexpr uint16_t demo_record_mode  = 0x0098; // ds:0x0098 uint8, [code] 0 - no, 1 - buffer A, 2 - buffer B
inline constexpr uint16_t demo_play_mode    = 0xC683; // ds:0xC683 uint8, [code] 0 - game, 1 - demo A, 2 - demo B
inline constexpr uint16_t demo_cursor       = 0x040C; // ds:0x040C uint16,[code] the position in the buffer (6-byte step)
inline constexpr uint16_t demo_limit_a      = 0x040E; // ds:0x040E uint16,[code] the limit of buffer A
inline constexpr uint16_t demo_limit_b      = 0x0410; // ds:0x0410 uint16,[code] the limit of buffer B
inline constexpr uint16_t demo_buf_a_offset = 0x9684; // ds:0x9684 uint16,[code] the offset of buffer A (BX)
inline constexpr uint16_t demo_buf_a_segment= 0x9686; // ds:0x9686 uint16,[code] the segment of buffer A (ES)
inline constexpr uint16_t demo_buf_b_offset = 0x5A0D; // ds:0x5A0D uint16,[code] the offset of buffer B (BX)
inline constexpr uint16_t demo_buf_b_segment= 0x5A0F; // ds:0x5A0F uint16,[code] the segment of buffer B (ES)

// --- Timing and the game loop -----------------------------------------------

inline constexpr uint16_t pit_ticks        = 0x02FB; // ds:0x02FB uint16,[code] the PIT tick counter (frame pacing)
inline constexpr uint16_t speed_setting    = 0x4ED0; // ds:0x4ED0 uint16,[code] speed 0..8: frame period = [4ED0]+9 ticks
inline constexpr uint16_t frame_counter    = 0x4ED4; // ds:0x4ED4 uint16,[code] the frame/animation counter (start 9)
inline constexpr uint16_t frame_delay      = 0x4ED2; // ds:0x4ED2 uint16,[card] an auxiliary frame counter
inline constexpr uint16_t render_flags     = 0x4ED6; // ds:0x4ED6 uint16,[card] the draw/update flags
inline constexpr uint16_t render_flags2    = 0x4ED8; // ds:0x4ED8 uint16,[card] the draw flags
inline constexpr uint16_t obj_flags_5006   = 0x5006; // ds:0x5006 uint16,[card] the draw-condition flag
inline constexpr uint16_t obj_flags_530C   = 0x530C; // ds:0x530C uint16,[card] the object-draw flag
inline constexpr uint16_t obj_flags_5310   = 0x5310; // ds:0x5310 uint16,[card] the object-draw flag
inline constexpr uint16_t obj_flags_531C   = 0x531C; // ds:0x531C uint16,[card] the pause-handling flag
inline constexpr uint16_t obj_flags_D57C   = 0xD57C; // ds:0xD57C uint16,[card] a flag, reset after drawing
inline constexpr uint16_t lift_flag        = 0x5002; // ds:0x5002 uint16,[card] the lift-lock flag
inline constexpr uint16_t lift_state_5000  = 0x5000; // ds:0x5000 uint16,[card] the lift flag (a pair to ds:0x5149)
inline constexpr uint16_t lift_state_5149  = 0x5149; // ds:0x5149 uint16,[card] the lift timer is running
inline constexpr uint16_t spawn_flag_52DB  = 0x52DB; // ds:0x52DB uint16,[card] projectile spawn is allowed
inline constexpr uint16_t active_flag_5307 = 0x5307; // ds:0x5307 uint16,[card] the object activity

// --- Sprite data and resources -----------------------------------------------

inline constexpr uint16_t sprite_data_offset     = 0xA0FB; // ds:0xA0FB uint16,[code] the sprite-data offset (SI)
inline constexpr uint16_t sprite_data_segment    = 0xA0FD; // ds:0xA0FD uint16,[code] the sprite-data segment (DS)
inline constexpr uint16_t sprite_palette_offset  = 0x637A; // ds:0x637A uint16,[card] the sprite table/palette: offset
inline constexpr uint16_t sprite_palette_segment = 0x637C; // ds:0x637C uint16,[card] the sprite table/palette: segment
inline constexpr uint16_t resource2_offset       = 0x6B54; // ds:0x6B54 uint16,[code] resource 2 (character sprites), offset
inline constexpr uint16_t resource2_segment      = 0x6B56; // ds:0x6B56 uint16,[code] resource 2, segment
inline constexpr uint16_t resource4_offset       = 0xA0EF; // ds:0xA0EF uint16,[code] resource 4, offset
inline constexpr uint16_t resource4_segment      = 0xA0F1; // ds:0xA0F1 uint16,[code] resource 4, segment
inline constexpr uint16_t old_int09_offset       = 0x5556; // ds:0x5556 uint16,[code] the old INT 09h vector, offset
inline constexpr uint16_t old_int09_segment      = 0x5558; // ds:0x5558 uint16,[code] the old INT 09h vector, segment
inline constexpr uint16_t draw_page              = 0x6E0A; // ds:0x6E0A uint8, [code] the current drawing page (0/1)
inline constexpr uint16_t hud_value_a            = 0xA0F8; // ds:0xA0F8 uint16,[card] HUD data (saved in a save)
inline constexpr uint16_t hud_value_b            = 0xCC82; // ds:0xCC82 uint16,[card] HUD data (saved in a save)
inline constexpr uint16_t death_timer            = 0xD247; // ds:0xD247 uint16,[card] a timer (reset on death)

// --- Handler and indicator tables -------------------------------------------

inline constexpr uint16_t far_handlers       = 0x514B; // ds:0x514B FarHandler[], [code] per-type object handlers
inline constexpr uint16_t far_handler_count  = 0x554D; // ds:0x554D uint16,[code] the number of far handlers (max 25)
inline constexpr uint16_t indicator_flags    = 0x554F; // ds:0x554F uint8[4]: ds:0x554F..ds:0x5552 the indicator flags
inline constexpr uint16_t level_display_a    = 0x554A; // ds:0x554A uint16,[code] the level-display counter/flag

// --- Object-table counters --------------------------------------------------

inline constexpr uint16_t count_t1   = 0x043C; // ds:0x043C uint16, tile 0x3000 objects (table ds:0x669F)
inline constexpr uint16_t count_ms   = 0x043E; // ds:0x043E uint16, multi-sprite objects (table ds:0x5320)
inline constexpr uint16_t count_fx_a = 0x0518; // ds:0x0518 uint16, effects A (table ds:0xD4C3)
inline constexpr uint16_t count_fx_b = 0x051A; // ds:0x051A uint16, effects B (table ds:0x551E)
inline constexpr uint16_t count_prj  = 0x051C; // ds:0x051C uint16, projectiles (table ds:0x52DD)
inline constexpr uint16_t count_pev  = 0x051E; // ds:0x051E uint16, player events (table ds:0xC8EB)
inline constexpr uint16_t count_fx_c = 0x0520; // ds:0x0520 uint16, effects C (table ds:0xD1CF)
inline constexpr uint16_t count_loose= 0x0522; // ds:0x0522 uint16, loose objects (table ds:0xB63C)

} // namespace addr

// ----------------------------------------------------------------------------
// Game-logic tables - moved to data/tables.hpp (M0)
// ----------------------------------------------------------------------------

using AuxTable        = ::duke::data::AuxTable;
using EntityTableDesc = ::duke::data::EntityTableDesc;
inline constexpr const auto& kAuxTables    = ::duke::data::kAuxTables;
inline constexpr const auto& kEntityTables = ::duke::data::kEntityTables;

// Names of the map object codes (0x3000..0x3059) - data/object_codes.hpp.
using TileObjectCode = ::duke::data::TileObjectCode;
using ::duke::data::is_object_code;
using ::duke::data::object_code_name;
using ::duke::data::to_object_code;

// ----------------------------------------------------------------------------
// Coordinate-conversion formulas (for reference; all from the .inc files,
// with ds addresses)
//
//   Tile under the player by X: col = ((ds:0x009D + ds:0x0099 - 3) & ~1) / 2     (sub_11bb7)
//   Tile under the player by Y: row = (ds:0x009B - 0x10) >> 4                     (sub_11bb7)
//   Map cell:                   (ds:0x7729:ds:0x772B) + row*0x100 + col*2 + ds:0x009F*2 (sub_11e1f)
//   Screen column (VGA):        col = obj.x - ds:0x009D                          (sub_1a0c7)
//   Screen row (VGA):           row = ((obj.y - ds:0x009F) >> 3) + 0x10          (sub_1a0c7)
//   Address in a VGA plane:     A000:row * 40 + col (+0x2000 when ds:0x6E0A != 0)  (sub_10424)
// ----------------------------------------------------------------------------

} // namespace duke::world
