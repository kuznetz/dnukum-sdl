#include "game/camera.hpp"

#include "world/world.hpp"

namespace duke::game::camera {

using namespace duke::world;

namespace {
inline int16_t s16(uint16_t v) { return static_cast<int16_t>(v); }
} // namespace

// ---------------------------------------------------------------------------
// sub_1327f - the vertical camera scroll
// ---------------------------------------------------------------------------
void follow_vertical(WorldState& s)
{
    PlayerState& p = s.player;

    if (s.lift_flag)
        return;
    if (!p.grounded)
        return;

    if (s16(p.screen_y) < 0x64) {
        if (s16(s.camera.y) <= 0)
            goto down;
        s.camera.y = static_cast<uint16_t>(s.camera.y - 0x80);
        p.screen_y = static_cast<uint16_t>(p.screen_y + 0x10);
        if (s16(p.screen_y) < 0x64)
            return;
        p.grounded = 0;
        return;
    }

down:
    if (s16(p.screen_y) <= 0x70)
        return;
    s.camera.y = static_cast<uint16_t>(s.camera.y + 0x80);
    p.screen_y = static_cast<uint16_t>(p.screen_y - 0x10);
    if (s16(p.screen_y) > 0x70)
        return;
    p.grounded = 0;
}

// ---------------------------------------------------------------------------
// sub_127e7 loc_12b13 - the scroll to the left
// ---------------------------------------------------------------------------
void scroll_after_left(WorldState& s)
{
    PlayerState& p = s.player;
    CameraState& c = s.camera;

    if (p.screen_x == 0x0b) {
        if (s16(c.x) <= 0)
            return;
        c.x = static_cast<uint16_t>(c.x - 1);
        p.screen_x = static_cast<uint16_t>(p.screen_x + 1);
        return;
    }
    if (s16(p.screen_x) > 0x0a)
        return;
    if (s16(c.x) <= 1)
        return;
    c.x = static_cast<uint16_t>(c.x - 2);
    p.screen_x = static_cast<uint16_t>(p.screen_x + 2);
    if (c.x == 1) {
        p.screen_x = static_cast<uint16_t>(p.screen_x + 1);
        c.x = static_cast<uint16_t>(c.x - 1);
    }
}

// ---------------------------------------------------------------------------
// sub_127e7 loc_12bd7 - the scroll to the right
// ---------------------------------------------------------------------------
void scroll_after_right(WorldState& s)
{
    PlayerState& p = s.player;
    CameraState& c = s.camera;

    if (p.screen_x == 0x11) {
        if (s16(c.x) >= int16_t(kCameraXMax))
            return;
        c.x = static_cast<uint16_t>(c.x + 1);
        p.screen_x = static_cast<uint16_t>(p.screen_x - 1);
        return;
    }
    if (s16(p.screen_x) < 0x12)
        return;
    if (s16(c.x) >= int16_t(kCameraXMax))
        return;
    c.x = static_cast<uint16_t>(c.x + 2);
    p.screen_x = static_cast<uint16_t>(p.screen_x - 2);
    if (c.x == 0xE5) {
        p.screen_x = static_cast<uint16_t>(p.screen_x - 1);
        c.x = static_cast<uint16_t>(c.x + 1);
    }
}

// ---------------------------------------------------------------------------
// sub_13bde - the visibility of the point in the frame
// ---------------------------------------------------------------------------
bool visible(const WorldState& s, uint16_t world_x, uint16_t world_y)
{
    const CameraState& c = s.camera;
    if (s16(world_x) < s16(c.x))
        return false;
    if (s16(static_cast<uint16_t>(c.x + 0x1D)) <= s16(world_x))
        return false;
    if (s16(static_cast<uint16_t>(c.y - 0x40)) > s16(world_y))
        return false;
    if (s16(static_cast<uint16_t>(c.y + 0x500)) <= s16(world_y))
        return false;
    return true;
}

} // namespace duke::game::camera
