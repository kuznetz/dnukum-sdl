#pragma once
// ============================================================================
// state.hpp - the world state of the remake (no SDL).
//
// M2/M3: the WorldState root contains the camera, the player state, the
// input, the phase/HUD counters, and the loaded level map. The fields
// correspond to the DGROUP variables of the original (the addresses are
// given in the comments).
// M4: the full player state was added (sub_127e7: physics/jump/animation),
// the vertical camera scroll (sub_1327f), the sound-event queue, and the
// player-sprite draw commands (sub_12165).
// M7: the score ds:0x68F8:0x68FA (WorldState::score); the other HUD fields
// are hud_counter (ds:0x4ED4), the flags ds:0x554F..0x5552, the count of
// the table ds:0xCB6D (ds:0xC295).
// The entity tables (entities.hpp), demos, etc. - M5+.
// ============================================================================

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "loaders/demo_loader.hpp"
#include "loaders/level_loader.hpp"
#include "world/entities.hpp"
#include "world/world.hpp"

namespace duke::world {

// Camera: ds:0x009D (X units, 2/tile) and ds:0x009F (Y units, 0x80/tile).
struct CameraState {
    uint16_t x = 0;
    uint16_t y = 0;
};

// Player state (sub_127e7 / sub_12165).
struct PlayerState {
    // ds:0x0099 - the player X relative to the camera; 1 unit = 8 px, a tile = 2.
    // World X = camera.x + screen_x (sub_11bb7).
    uint16_t screen_x = 0x10;
    // ds:0x009B - the player Y on the screen in pixels (a tile = 16).
    // World tile row = (screen_y - 0x10)>>4 + camera.y/0x80 (sub_11bb7).
    uint16_t screen_y = 0x30;
    // ds:0x043A - the direction/frame base: 0 = left, 4 = right.
    uint8_t dir = 4;
    // ds:0x043B - the animation frame/offset (0..3 walking, 9/0x0C idle, etc.).
    uint8_t anim = 0;
    // ds:0x0439 - the "hook" state (set by sub_11cc2 on a special tile).
    uint8_t climbing = 0;
    // ds:0x0610 - 1 = on the ground, 0 = in the air (allows the jump physics).
    uint8_t on_ground = 1;
    // ds:0x0611 - 1 = the airborne phase (falling/jump), 0 = no.
    uint8_t in_air = 0;
    // ds:0x0612 - the number of the jump-rise step (0..9, index in the height table).
    uint8_t jump_frame = 0;
    // ds:0x0644 - "on the floor": allows the vertical camera scroll (sub_1327f).
    uint8_t grounded = 0;
    // ds:0xD576 - the airborne-rise timer (countdown 3..0).
    uint8_t jump_timer = 0;
    // ds:0xD4BF - the invulnerability/blink timer (0x15 on start/death),
    // decremented in sub_12165 on each draw.
    uint8_t blink_timer = 0x15;
    // ds:0x6379 - the hit flag (triggers death when blink_timer == 0).
    uint8_t hit = 0;
    // ds:0xA679 - the "somersault" (flip) effect of the super jump boots:
    // 0 = none, 1 = the left flip (sprites 0x0E..0x14), 2 = the right flip
    // (sprites 0x15..0x1B). Set on the jump start by the LEFT/RIGHT key
    // (sub_127e7 loc_12c50..loc_12cac); purely cosmetic, no physics change.
    uint16_t effect = 0;
    // ds:0xD144 - the flip frame timer (0..0x0D, 2 ticks per frame).
    uint16_t effect_timer = 0;
    // ds:0xA0F3 - the jump key was held in the previous frame (anti-repeat).
    uint8_t jump_held = 0;
    // ds:0x9D98 - fire is held (anti-repeat of the shot).
    uint8_t fire_held = 0;
    // ds:0xA0F8 - "super mode" (GOD): access to special tiles (sub_11cc2).
    uint16_t power = 0;
    // ds:0x798A - the row of the jump-height table: 0 - the normal jump,
    // 1 - the super jump boots (Box_JumpingBoots 0x3006, sub_1462C).
    uint16_t jump_row = 0;
};

// Input, sampled once per frame (an analog of the key flags in the original).
// Filled by platform/input from SDL events via the KEYS.DNx layout.
struct InputState {
    bool left = false;
    bool right = false;
    bool up = false;
    bool down = false;
    bool fire = false;
    bool jump = false;

    // Service keys of the original.
    bool slow = false;       // ',' (ds:0x0643) - increase the frame period
    bool fast = false;       // '.' (ds:0xD148) - decrease the frame period
    bool pause = false;      // pause (ds:0x03A1) - M9
    bool save = false;       // save (M9)
    bool load = false;       // load (M9)
    bool menu = false;       // menu/quit (M8)

    bool quit = false;           // the quit request
    uint8_t last_scancode = 0;   // ds:0xA0FA: the last scan code (break | 0x80)

    void clear_actions()
    {
        left = right = up = down = fire = jump = false;
        slow = fast = pause = save = load = menu = false;
    }
};

// Counters/phases.
struct TimersState {
    uint16_t hud_counter = 9; // ds:0x4ED4: the HUD-indicator counter (start 9; not frames!)
    uint16_t anim_phase  = 0; // ds:0x0437: the background phase 0/0x20/0x40/0x60 (sub_11e1f)
    uint16_t frame_delay = 0; // ds:0x4ED2: the input/animation lock (sub_12165: <4)
    uint16_t render_flags = 0; // ds:0x4ED6: 1 - no active "horizontal" objects (sub_1912f)
    uint16_t render_flags2 = 0; // ds:0x4ED8: active Mech_Rocket (sub_14776, M12)
};

// A player-sprite draw command (sub_12165 -> sub_10424).
// A 32x32 frame (index 0..47) is assembled from 4 quadrants of 16x16:
//   quad 0 = TL (offset 0x00), 1 = TR (0xA0), 2 = BL (0x140), 3 = BR (0x1E0);
//   the man set = frame / 12 (man0..man3), the sprite in the set = (frame % 12) * 4 + quad.
struct PlayerSpriteCmd {
    uint16_t frame = 0; // the full frame 0..47
    uint8_t quad = 0;   // the quadrant 0..3
    int16_t x = 0;      // logical pixels (the top-left of the quadrant)
    int16_t y = 0;
};

// A 16x16 object sprite from one of the two banks of the original memory:
//   Object - ds:0xA0FB (OBJECT0..2, 3 sets of 50 sprites);
//   Anim   - ds:0x637A (ANIM0..5, 6 sets of 50 sprites).
// offset is the original offset in the bank (a multiple of 0xa0), as in sub_10424.
enum class SpriteBank : uint8_t {
    Object = 0,  // ds:0xA0FB: object0..2, 50 sprites each (file stride 0x1f40)
    Anim = 1,    // ds:0x637A: anim0..5, 48 sprites each (file stride 0x1e00)
    Numbers = 2, // ds:0xA0EF: numbers (HUD digits/effects A), 50 sprites
};

struct ObjectSpriteCmd {
    SpriteBank bank = SpriteBank::Object;
    uint16_t offset = 0; // the offset in the bank (ds:0xA0FB/0x637A + offset)
    int16_t x = 0;       // logical pixels (320x200)
    int16_t y = 0;
};

// A "shifted" background tile command (M6, sub_1746D/sub_10315): in the
// original a copy of a 16x16 block of the tile bank shifted relative to the
// background. In the remake the background is drawn from the map, so the
// shifted tile is added on top of it.
struct TileOverlayCmd {
    uint16_t code = 0; // the tile code (offset in the A400 bank)
    int16_t x = 0;     // logical pixels
    int16_t y = 0;
};

struct RenderState {
    uint16_t palette_mask = 0; // the mask of extinguished indices (sub_20a89/sub_20916)
    std::array<PlayerSpriteCmd, 8> player_sprites{};
    int player_sprite_count = 0;

    // Ordered object draw commands:
    //   pre_player  - sub_127e7 (the object subsystems before the player sprite);
    //   post_player - the post-logic of sub_1f664 and the far handlers (after the player).
    std::vector<ObjectSpriteCmd> pre_player;
    std::vector<ObjectSpriteCmd> post_player;
    std::vector<TileOverlayCmd> tile_overlays;
    bool phase_post = false; // true - the commands go into post_player

    void clear_commands()
    {
        pre_player.clear();
        post_player.clear();
        tile_overlays.clear();
        phase_post = false;
    }
};

// One-shot global words/arrays filled by spawn (sub_1cbf7).
// The field names match the meaning/purpose; the comments give the DGROUP
// address.
struct SpawnGlobals {
    // 0x3006: coordinates of a single object (ds:0x0528/0x052A/0x052C)
    uint16_t g0528 = 0, g052a = 0, g052c = 0;
    // 0x3008: object ds:0xA67B/0xA67E/0x052E
    uint16_t ga67b = 0, ga67e = 0, g052e = 0;
    // 0x3011: ds:0xD570/0xD4BD/0xD4C1
    uint16_t gd570 = 0, gd4bd = 0, gd4c1 = 0;
    // 0x3013: a row of 9 objects ds:0xABD4/0xB09C/0xD249
    uint16_t g5310 = 0, gb636 = 0, gabd2 = 0, g06e6 = 0, gb0ae = 0;
    std::array<uint16_t, 10> gabd4{};
    std::array<uint16_t, 10> gb09c{};
    std::array<uint16_t, 10> gd249{};
    // 0x3019: bridge/row ds:0xD4B9/0xD4BB/0xC281/0xD155/0xB62E/0xB632/0xD136
    uint16_t gd4b9 = 0, gd4bb = 0, gc281 = 0, gd155 = 0;
    uint16_t gb62e = 0, gb632 = 0, gd136 = 0;
    // 0x3020: ds:0x0530/0x0532/0x0534
    uint16_t g0530 = 0, g0532 = 0, g0534 = 0;
    // 0x3024: ds:0xD57C
    uint16_t gd57c = 0;
    // 0x302B: ds:0xC8E9/0xC68D/0xC68F/0xD572/0xD56E
    uint16_t gc8e9 = 0, gc68d = 0, gc68f = 0, gd572 = 0, gd56e = 0;
    // 0x302F / 0x3030: two objects ds:0xC684/0xC279/0xC28B/0xD139/0xC686,
    //                  ds:0xC688/0xC27B/0xC28D/0xD13B/0xC68A
    uint16_t gc684 = 0, gc279 = 0, gc28b = 0, gd139 = 0, gc686 = 0;
    uint16_t gc688 = 0, gc27b = 0, gc28d = 0, gd13b = 0, gc68a = 0;
    // 0x3033: ds:0xB3D4/0x053C/0x0536/0x0538/0x053A
    uint16_t gb3d4 = 0, g053c = 0, g0536 = 0, g0538 = 0, g053a = 0;
    // 0x3034: ds:0x7F04/0x9D96/0xA0B9
    uint16_t g7f04 = 0, g9d96 = 0, ga0b9 = 0;
    // 0x3035: a shooting enemy ds:0x5307/0x52DB/0x5149/0xD13D/0xD140
    uint16_t g5307 = 0, g52db = 0, g5149 = 0, gd13d = 0, gd140 = 0;
    // 0x3036: ds:0x5316/0x5000/0xD574/0xD577
    uint16_t g5316 = 0, g5000 = 0, gd574 = 0, gd577 = 0;
    // 0x3007: ds:0x5006 (the draw-condition flag)
    uint16_t g5006 = 0;
    // Side arrays of spawn:
    //   0x3001 -> ds:0xD646[count] (the value of the tile above the object);
    //   0x300C -> ds:0x5081[count];
    //   0x300D -> ds:0xD57E[count];
    //   0x300E -> ds:0x4EDA[count].
    std::array<uint16_t, 64> gd646{};
    std::array<uint16_t, 64> g5081{};
    std::array<uint16_t, 64> gd57e{};
    std::array<uint16_t, 64> g4eda{};
    // 0x3040: ds:0xA677/0x9D92/0x9D94
    uint16_t ga677 = 0, g9d92 = 0, g9d94 = 0;
    // 0x3041: ds:0xC681/0xD146/0xC276/0xC289
    uint16_t gc681 = 0, gd146 = 0, gc276 = 0, gc289 = 0;
    // 0x3042/0x3043: ds:0xC283/0xB630/0xB634/0xD56C/0xB9DC/0xD142
    uint16_t gc283 = 0, gb630 = 0, gb634 = 0, gd56c = 0, gb9dc = 0, gd142 = 0;
    // 0x3037..0x303A: ds:0x530C; 0x302A: ds:0x531C (processing is in progress)
    uint16_t g530c = 0;
    uint16_t g531c = 0;

    // --- M6: flags/counters of the object and projectile handlers ----------
    // ds:0x06e2 - the phase switch (sub_16c02)
    uint16_t g06e2 = 0;
    // ds:0x06e5 - the sprite jitter/offset (sub_1746d)
    uint16_t g06e5 = 0;
    // ds:0x06dc/0x06de - the phase counters (sub_15e51)
    uint16_t g06dc = 0, g06de = 0;
    // ds:0x071a/0x071c/0x071e - the object-sprite timers (sub_1c3a9)
    uint16_t g071a = 0, g071c = 0, g071e = 0;
    // ds:0x0720 - the animation counter (sub_1c749)
    uint16_t g0720 = 0;
    // ds:0x5314 - the object display state (sub_1c3a9; ds:0xD146 - above)
    uint16_t g5314 = 0;
    // ds:0x554f..0x5552 - the flags of the collected "sizes" (power-up)
    uint16_t g554f = 0, g5550 = 0, g5551 = 0, g5552 = 0;
    // ds:0x5553/0x5554/0x5555 - the secret/event flags
    uint16_t g5553 = 0, g5554 = 0, g5555 = 0;
    // ds:0x555a/0x555b/0x555c - the "secret found" flags (the hints
    // sub_21fd3/sub_218a1/sub_2206a - M12, see WorldState::secret_requests)
    uint16_t g555a = 0, g555b = 0, g555c = 0;
    // ds:0x5a11/0x5c6a/0x5c6b/0x5ec8/0x637e - the secret-trigger flags
    uint16_t g5a11 = 0, g5c6a = 0, g5c6b = 0, g5ec8 = 0, g637e = 0;
    // ds:0x68f7 - the hint flag #10 (toggled by sub_219d0, written to
    // saved?.dn1 in sub_10ac1, read in sub_22a7d) - M10.
    uint16_t g68f7 = 0;
    // ds:0xcc81/0xcc82 - the session cancel / secret mode
    uint16_t gcc81 = 0, gcc82 = 0;
    // M12: ds:0xc293 - the episode is complete (set by the boss sub_1bf05;
    // sub_1f664 resets it at the start of the frame and ends the session
    // when it is non-zero).
    uint16_t gc293 = 0;
    // ds:0x0436 - the level transition (raised by sub_16c02)
    uint16_t g0436 = 0;
    // ds:0xd149/0xd14b/0xd14d - the collected letters of the "DUK" code (sub_1b0cc)
    uint16_t gd149 = 0, gd14b = 0, gd14d = 0;
    // ds:0xd57a - how many code letters have been collected
    uint16_t gd57a = 0;
    // The sound subsystem (sub_109b2 / sub_22edc), the DGROUP state:
    uint16_t gd579 = 0;   // the current priority
    uint16_t g530b = 0;   // the start-new-sound flag
    uint16_t g531b = 0;   // the id of the current sound
    uint16_t ga8d8 = 0;   // a sound is playing
    uint16_t g0f2a = 0;   // the note index in the sequence
    // Internal (not DGROUP): the last seen number of finished sounds of the
    // audio thread - for resetting ds:0xD579 when the sequence ends.
    uint32_t sound_finished_seen = 0;

    // Working counters of the handler animations/phases (M5/M6).
    uint16_t g0646 = 0, g0648 = 0; // the offsets of the shot sprites
    uint16_t g064a = 0;            // sub_13403 (effects A)
    uint16_t g064c = 0;            // sub_13abc (the multi-sprite frame)
    uint16_t g064e = 0;            // sub_14408 (the conveyor frame, +1, reset at 4)
    uint16_t g06e0 = 0;            // sub_1687c (animation)
    uint16_t g06e3 = 0;            // sub_172b7 (the snake animation)
    uint16_t g06e7 = 0, g06e9 = 0, g06eb = 0; // sub_174f2/177e1
    uint16_t g06ed = 0; // sub_17e32 (the ForceFieldHoriz animation, +0xA0, reset at 0x280)
    uint16_t g06ef = 0; // sub_1866a (the ForceFieldVert animation, +0xA0, reset at 0x280)
    uint16_t g06f1 = 0; // sub_189d9 (M12, the Enemy_Helicopter animation)
    uint16_t g06f3 = 0, g06f5 = 0; // sub_18e76/1930e
    uint16_t g06f7 = 0, g06f9 = 0, g06fb = 0, g06fe = 0; // sub_19831/1a0c7/1a2f6/1ad57
    // ds:0x5A8 - the frame counter (sub_151e4, Enemy_FlyingTechbot), zeroed at 10
    uint16_t g5a8 = 0;
    // ds:0x5A6 - the sprite offset (sub_151e4), +0xA0, zeroed at 0x280
    uint16_t g5a6 = 0;
    // --- M12: fields of the other-level object handlers ---------------------
    uint16_t g05ae = 0, g05b0 = 0; // sub_1647b (FireWheel: the animation counters)
    uint16_t g0602 = 0, g0604 = 0, g0606 = 0, g0608 = 0, g060a = 0, g060c = 0; // sub_1bf05
    uint16_t g06fd = 0;             // sub_1a525 (the teleport frame, 0..2)
    uint16_t g0700 = 0;             // sub_1b904 (the FireMonster frame, 0..2)
    uint16_t g5312 = 0;             // sub_1b432 (KillerRabbitoid is active)
    uint16_t g554a = 0;             // sub_1bf05 (the boss finale animation)
};

// Demo modes (M8 part 2 / M11): recording and playback of the A/B buffers.
// The fields correspond to the DGROUP of the original (sub_1f664,
// sub_1e7e1/sub_1e859, sub_20685, sub_2060c):
//   ds:0x0098 - the record mode (0 = no, 1 = buffer A, 2 = buffer B);
//   ds:0xC683 - the playback mode (0 = no, 1 = buffer A, 2 = buffer B);
//   ds:0x040C - the frame cursor (6 bytes/frame);
//   ds:0x040E / ds:0x0410 - the limits of the A/B buffers (from the file on
//                            load; on record - the cursor at the moment of
//                            stop);
//   ds:0xC278 - MY_DEMO.DNx is loaded (sub_1e859; overwritten after
//               USERDEMO - the last call in sub_1e97d);
//   ds:0x530E - USERDEMO.DNx is absent (1 = the message sub_216f9).
struct DemoState {
    uint8_t record_mode = 0; // ds:0x0098
    uint8_t play_mode = 0;   // ds:0xC683
    uint16_t cursor = 0;     // ds:0x040C
    uint16_t limit_a = 0;    // ds:0x040E (buffer A - USERDEMO)
    uint16_t limit_b = 0;    // ds:0x0410 (buffer B - MY_DEMO)
    bool files_loaded = false;     // ds:0xC278: MY_DEMO is loaded
    bool user_demo_loaded = false; // ds:0x530E == 0: USERDEMO is loaded

    // The loaded demo files: A = USERDEMO.DNx, B = MY_DEMO.DNx
    // (sub_1e7e1 - A, ds:0x040E; sub_1e859 - B, ds:0x0410).
    loaders::Demo demo_a;
    loaders::Demo demo_b;

    void reset()
    {
        record_mode = 0;
        play_mode = 0;
        cursor = 0;
        limit_a = 0;
        limit_b = 0;
    }
};

// The queue of sound events per frame (id -> sample, sub_109b2).
struct SoundQueue {
    static constexpr int kMax = 64;
    std::array<uint16_t, kMax> ids{};
    int count = 0;

    void clear() { count = 0; }
    void push(uint16_t id)
    {
        if (count < kMax)
            ids[static_cast<size_t>(count++)] = id;
    }
};

// M12: the queue of secret-screen requests per frame (the values are
// data::SecretScreen). In the original the screen call blocks the handler
// until ENTER, so the requests of different objects of one frame are shown
// in order.
struct SecretRequests {
    static constexpr int kMax = 8;
    std::array<uint8_t, kMax> ids{};
    int count = 0;

    void clear() { count = 0; }
    void push(uint8_t id)
    {
        if (count < kMax)
            ids[static_cast<size_t>(count++)] = id;
    }
    // Take the first request (0 - the queue is empty).
    uint8_t pop_front()
    {
        if (count <= 0)
            return 0;
        const uint8_t id = ids[0];
        for (int i = 1; i < count; ++i)
            ids[static_cast<size_t>(i - 1)] = ids[static_cast<size_t>(i)];
        --count;
        return id;
    }
};

// Level data: the map + the number (for the HUD/indicators).
struct LevelData {
    loaders::LevelMap cells;
    int number = 0;     // 1..12
    bool loaded = false;

    uint16_t at(int col, int row) const
    {
        if (!loaded || col < 0 || row < 0 || col >= loaders::LevelMap::kCols
            || row >= loaders::LevelMap::kRows)
            return 0;
        return cells.at(col, row);
    }

    // The flat cell index (as in the original memory): row*128 + col.
    // Negative/out-of-map indices - an empty cell 0.
    uint16_t linear_at(int index) const
    {
        if (!loaded || index < 0 || size_t(index) >= loaders::LevelMap::kCells)
            return 0;
        return cells.cells[size_t(index)];
    }

    void linear_set(int index, uint16_t value)
    {
        if (!loaded || index < 0 || size_t(index) >= loaders::LevelMap::kCells)
            return;
        cells.cells[size_t(index)] = value;
    }
};

// The view geometry (sub_11e1f): 14x10 tiles at the point (16,16).
struct CameraView {
    int x = kViewOriginX;
    int y = kViewOriginY;
    int tiles_x = kViewTilesX;
    int tiles_y = kViewTilesY;
};

// The root of the world state.
struct WorldState {
    PlayerState player;
    CameraState camera;
    InputState keys;
    TimersState timers;
    RenderState render;
    SoundQueue sounds;
    LevelData level;
    EntityTables tables; // the DGROUP entity tables (M5)
    SpawnGlobals spawn;  // the one-shot globals of spawn (M5)
    DemoState demo;      // the demo modes A/B (M8 part 2 / M11)

    // ds:0x68F8 (lo) : ds:0x68FA (hi) - the 32-bit score (sub_114f5, M7).
    uint32_t score = 0;

    // M9: the stage number (ds:0x02FA): 0 = level 1; incremented on the
    // level transition (sub_1f664 loc_1fd28 -> sub_1ed50), 0x14 - demo B
    // (sub_1efc5 loc_1f150).
    uint8_t level_stage = 0;
    // M9: the death-animation counter (ds:0x03A1, 0..0x1E). While != 0:
    //   sub_1f664 loc_200eb/200f5 increments and draws parts of the sprite
    //   (sub_13abc by the switch cs:0xF7AD), sub_127e7 loc_127fa/12cce skips
    //   the player physics/input/drawing and does not spend health
    //   (loc_13201), sub_1137e (hud::hud_on_death) resets it to 0.
    uint16_t death_anim = 0;

    // Flags of the original (the addresses are in world.hpp::addr).
    uint16_t lift_flag = 0;        // ds:0x5002: the lift input/draw lock
    uint16_t death_timer = 0;      // ds:0xD247: reset on death
    uint16_t tile_update_flag = 0; // ds:0x530F: allow the tile destruction (sub_13fee)
    uint16_t shoot_lock = 0;       // ds:0x060E: the player shot prohibition (sub_127e7)
    uint16_t far_handlers_dirty = 0; // ds:0x554D reserve (the counter is in the table 0x514B)
    bool level_start_found = false;  // the cell 0x3032 is found (sub_1cbf7)

    // M10: the hint mode (ds:0x0B46). Toggled in sub_219d0 (the H key);
    // on enabling the 12 hint flags (ds:0x5A11..0x5C6A) are set to 1,
    // on disabling - to 0 (also sub_20685 on start/restore).
    uint16_t hint_mode = 0; // ds:0x0B46
    // M10: the PC-speaker sound (ds:0x0097): toggled in sub_21938 (the S key).
    uint16_t sound_on = 1;  // ds:0x0097

    // M12: the secret-screen requests (the values are data::SecretScreen).
    // The original calls the screen directly in the handler
    // (sub_21778..sub_223f9, sub_1ba88) and blocks the frame until ENTER;
    // in the remake the handler puts the request into the queue, and Game
    // turns it into the SecretDialog state. A transitional field (not
    // written to a save).
    SecretRequests secret_requests; // M12
};

// M10: the 12 hint flags (sub_219d0/sub_20685/sub_22a7d):
//   ds:0x5A11, 0x5C6B, 0x5554, 0x637E, 0x5EC8, 0x555A, 0x555B, 0x68F7,
//   0x555C, 0x5553, 0x5555, 0x5C6A.
struct HintFlags {
    uint16_t g5a11 = 0, g5c6b = 0, g5554 = 0, g637e = 0, g5ec8 = 0, g555a = 0;
    uint16_t g555b = 0, g68f7 = 0, g555c = 0, g5553 = 0, g5555 = 0, g5c6a = 0;
};

inline HintFlags get_hint_flags(const WorldState& s)
{
    return HintFlags{s.spawn.g5a11, s.spawn.g5c6b, s.spawn.g5554, s.spawn.g637e,
                     s.spawn.g5ec8, s.spawn.g555a, s.spawn.g555b, s.spawn.g68f7,
                     s.spawn.g555c, s.spawn.g5553, s.spawn.g5555, s.spawn.g5c6a};
}

inline void set_hint_flags(WorldState& s, const HintFlags& f)
{
    s.spawn.g5a11 = f.g5a11; s.spawn.g5c6b = f.g5c6b; s.spawn.g5554 = f.g5554;
    s.spawn.g637e = f.g637e; s.spawn.g5ec8 = f.g5ec8; s.spawn.g555a = f.g555a;
    s.spawn.g555b = f.g555b; s.spawn.g68f7 = f.g68f7; s.spawn.g555c = f.g555c;
    s.spawn.g5553 = f.g5553; s.spawn.g5555 = f.g5555; s.spawn.g5c6a = f.g5c6a;
}

// sub_219d0/sub_20685: set all 12 hint flags to 1/0 and remember the mode
// (ds:0x0B46).
inline void set_hint_mode(WorldState& s, bool on)
{
    s.hint_mode = on ? 1 : 0;
    const uint16_t v = on ? 1 : 0;
    HintFlags f;
    f.g5a11 = f.g5c6b = f.g5554 = f.g637e = f.g5ec8 = f.g555a = v;
    f.g555b = f.g68f7 = f.g555c = f.g5553 = f.g5555 = f.g5c6a = v;
    set_hint_flags(s, f);
}

// The persistent upgrades of the episode: the items which stay with the
// player through the whole episode. The original keeps them in memory across
// the level transition (sub_1ed50 does not touch them) and writes them to a
// save (sub_10ac1 / sub_22a7d):
//   ds:0x798A - the super jump boots (Box_JumpingBoots 0x3006, sub_1462c);
//   ds:0xA0F8 - the grappling hook (Box_GrapplingHook 0x3008, sub_14c28);
//   ds:0xCC82 - the robohand (Box_Robohand 0x3020, sub_160ad);
//   ds:0xC295 - the firepower: the count of the shot table ds:0xCB6D (1..4),
//               raised by Box_RaygunUpgrade 0x300F (sub_166df).
// The temporary quest items are NOT a part of it: the access card
// (ds:0xB3D4) and the four keys (ds:0x554F..0x5552) are cleared by sub_1ed50
// when a level starts (they are still a part of a save snapshot).
struct PersistentUpgrades {
    uint16_t jump_boots = 0;     // ds:0x798A
    uint16_t grappling_hook = 0; // ds:0xA0F8
    uint16_t robohand = 0;       // ds:0xCC82
    uint16_t firepower = 1;      // ds:0xC295 (the count of ds:0xCB6D)
};

inline PersistentUpgrades get_persistent_upgrades(const WorldState& s)
{
    return PersistentUpgrades{s.player.jump_row, s.player.power,
                              s.spawn.gcc82,
                              s.tables.by_base(0xCB6D).count()};
}

inline void set_persistent_upgrades(WorldState& s, const PersistentUpgrades& u)
{
    s.player.jump_row = u.jump_boots;
    s.player.power = u.grappling_hook;
    s.spawn.gcc82 = u.robohand;
    s.tables.by_base(0xCB6D).set_count(u.firepower);
}

} // namespace duke::world
