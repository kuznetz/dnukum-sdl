#include "game/save.hpp"

#include <cstring>
#include <fstream>
#include <iterator>
#include <type_traits>

#include "data/tables.hpp"
#include "game/level.hpp"

namespace duke::game::save {

namespace {

// --- little-endian write/read --------------------------------------------

class Writer {
public:
    void u8(uint8_t v) { buf_.push_back(v); }
    void u16(uint16_t v)
    {
        u8(uint8_t(v & 0xFF));
        u8(uint8_t((v >> 8) & 0xFF));
    }
    void u32(uint32_t v)
    {
        u16(uint16_t(v & 0xFFFF));
        u16(uint16_t((v >> 16) & 0xFFFF));
    }
    void bytes(const void* p, size_t n)
    {
        const auto* b = static_cast<const uint8_t*>(p);
        buf_.insert(buf_.end(), b, b + n);
    }
    void zeros(size_t n) { buf_.insert(buf_.end(), n, uint8_t(0)); }
    const std::vector<uint8_t>& data() const { return buf_; }

private:
    std::vector<uint8_t> buf_;
};

class Reader {
public:
    explicit Reader(const std::vector<uint8_t>& b) : b_(b) {}
    bool ok() const { return ok_; }

    uint8_t u8()
    {
        if (!need(1))
            return 0;
        return b_[pos_++];
    }
    uint16_t u16()
    {
        const uint16_t lo = u8();
        const uint16_t hi = u8();
        return uint16_t(lo | (hi << 8));
    }
    uint32_t u32()
    {
        const uint32_t lo = u16();
        const uint32_t hi = u16();
        return lo | (hi << 16);
    }
    void bytes(void* p, size_t n)
    {
        if (!need(n))
            return;
        std::memcpy(p, b_.data() + pos_, n);
        pos_ += n;
    }

private:
    bool need(size_t n)
    {
        if (!ok_ || n > b_.size() - pos_) {
            ok_ = false;
            return false;
        }
        return true;
    }
    const std::vector<uint8_t>& b_;
    size_t pos_ = 0;
    bool ok_ = true;
};

constexpr uint8_t kMagic[4] = {'D', 'K', 'S', 'V'};

} // namespace

std::string slot_file_name(char slot, std::string_view suffix)
{
    // Original: "saved .dn1" (ds:0x0722 / ds:0x37c9), slot character — position 5.
    std::string name = "saved";
    name.push_back(slot);
    name.append(suffix.data(), suffix.size());
    return name;
}

bool slot_from_scancode(uint8_t sc, char& slot)
{
    // sub_10cc1/sub_10a96: 0x02..0x0a (digits 1..9) -> al = scan + 0x2f.
    if (sc < 0x02 || sc > 0x0a)
        return false;
    slot = static_cast<char>(sc + 0x2f);
    return true;
}

std::vector<uint8_t> serialize(const world::WorldState& s, int episode)
{
    Writer w;

    // Header: magic + version + episode/level tag (docs/remake-plan.md 6.4).
    w.bytes(kMagic, sizeof(kMagic));
    w.u32(kFormatVersion);
    w.u32(static_cast<uint32_t>(episode));
    w.u32(static_cast<uint32_t>(s.level.number));
    w.u32(static_cast<uint32_t>(s.level_stage));

    // Player (sub_10ac1: ds:0x0099/0x009B/0x798A/0xA0F8 and sub_127e7 state).
    const world::PlayerState& p = s.player;
    w.u16(p.screen_x);
    w.u16(p.screen_y);
    w.u8(p.dir);
    w.u8(p.anim);
    w.u8(p.climbing);
    w.u8(p.on_ground);
    w.u8(p.in_air);
    w.u8(p.jump_frame);
    w.u8(p.grounded);
    w.u8(p.jump_timer);
    w.u8(p.blink_timer);
    w.u8(p.hit);
    w.u16(p.effect);
    w.u16(p.effect_timer);
    w.u8(p.jump_held);
    w.u8(p.fire_held);
    w.u16(p.power);
    w.u16(p.jump_row);

    // Camera (ds:0x009D/0x009F), HUD timers, score (ds:0x68F8:0x68FA), flags.
    w.u16(s.camera.x);
    w.u16(s.camera.y);
    w.u16(s.timers.hud_counter); // ds:0x4ED4
    w.u16(s.timers.anim_phase);  // ds:0x0437
    w.u16(s.timers.frame_delay); // ds:0x4ED2
    w.u16(s.timers.render_flags);// ds:0x4ED6
    w.u32(s.score);
    w.u16(s.death_anim);       // ds:0x03A1
    w.u16(s.lift_flag);        // ds:0x5002
    w.u16(s.death_timer);      // ds:0xD247
    w.u16(s.tile_update_flag); // ds:0x530F
    w.u16(s.shoot_lock);       // ds:0x060E
    w.u16(s.far_handlers_dirty);// ds:0x554D
    w.u8(s.level_start_found ? 1 : 0);
    w.u16(s.hint_mode);        // ds:0x0B46
    w.u16(s.sound_on);         // ds:0x0097

    // SpawnGlobals: only uint16_t/arrays — a block of LE words (hint flags
    // ds:0x5A11..0x5C6A, object flags, handler timers, etc.).
    static_assert(std::is_trivially_copyable_v<world::SpawnGlobals>,
                  "SpawnGlobals must be trivially copyable");
    w.bytes(&s.spawn, sizeof(s.spawn));

    // Level map (cells are modified by spawn/tile destruction).
    w.u32(static_cast<uint32_t>(s.level.cells.cells.size()));
    for (uint16_t cell : s.level.cells.cells)
        w.u16(cell);

    // Entity tables (ds:base, stride, count ds:COUNT + raw entries).
    w.u32(static_cast<uint32_t>(s.tables.all().size()));
    for (const world::EntityTable& t : s.tables.all()) {
        w.u16(t.base());
        w.u8(t.stride());
        w.u16(t.count());
        const size_t n = size_t(t.count()) * size_t(t.stride());
        w.u32(static_cast<uint32_t>(n));
        if (n == 0)
            continue;
        if (n <= t.raw().size())
            w.bytes(t.raw().data(), n);
        else
            w.zeros(n);
    }
    return w.data();
}

bool deserialize(const std::vector<uint8_t>& data, int episode, world::WorldState& out)
{
    Reader r(data);
    uint8_t magic[4]{};
    r.bytes(magic, sizeof(magic));
    if (!r.ok() || std::memcmp(magic, kMagic, sizeof(kMagic)) != 0)
        return false;
    if (r.u32() != kFormatVersion)
        return false;
    if (int(r.u32()) != episode)
        return false;
    const uint32_t level_number = r.u32();
    const uint32_t level_stage = r.u32();
    if (level_number < 1 || level_number > uint32_t(duke::data::kLevelCount))
        return false;
    if (level_stage > 0x14) // 0x14 — utility stage for demo B (sub_1efc5)
        return false;

    world::WorldState s;

    world::PlayerState& p = s.player;
    p.screen_x = r.u16();
    p.screen_y = r.u16();
    p.dir = r.u8();
    p.anim = r.u8();
    p.climbing = r.u8();
    p.on_ground = r.u8();
    p.in_air = r.u8();
    p.jump_frame = r.u8();
    p.grounded = r.u8();
    p.jump_timer = r.u8();
    p.blink_timer = r.u8();
    p.hit = r.u8();
    p.effect = r.u16();
    p.effect_timer = r.u16();
    p.jump_held = r.u8();
    p.fire_held = r.u8();
    p.power = r.u16();
    p.jump_row = r.u16();

    s.camera.x = r.u16();
    s.camera.y = r.u16();
    s.timers.hud_counter = r.u16();
    s.timers.anim_phase = r.u16();
    s.timers.frame_delay = r.u16();
    s.timers.render_flags = r.u16();
    s.score = r.u32();
    s.death_anim = r.u16();
    s.lift_flag = r.u16();
    s.death_timer = r.u16();
    s.tile_update_flag = r.u16();
    s.shoot_lock = r.u16();
    s.far_handlers_dirty = r.u16();
    s.level_start_found = r.u8() != 0;
    s.hint_mode = r.u16();
    s.sound_on = r.u16();

    r.bytes(&s.spawn, sizeof(s.spawn));

    // Level map.
    const uint32_t cell_count = r.u32();
    if (cell_count != uint32_t(s.level.cells.cells.size()))
        return false;
    for (uint32_t i = 0; i < cell_count; ++i)
        s.level.cells.cells[i] = r.u16();
    s.level.number = static_cast<int>(level_number);
    s.level.loaded = true;
    s.level_stage = static_cast<uint8_t>(level_stage);

    // Entity tables: base/stride must match the table descriptions
    // (data::kEntityTables + auxiliary), otherwise the file is foreign/corrupt.
    const uint32_t table_count = r.u32();
    if (table_count != uint32_t(s.tables.all().size()))
        return false;
    for (uint32_t i = 0; i < table_count; ++i) {
        const uint16_t base = r.u16();
        const uint8_t stride = r.u8();
        const uint16_t count = r.u16();
        const uint32_t nbytes = r.u32();
        world::EntityTable* t = s.tables.find(base);
        if (!t || t->stride() != stride || nbytes > 0x100000u)
            return false;
        if (nbytes != uint32_t(count) * uint32_t(stride))
            return false;
        t->set_count(count);
        if (nbytes == 0)
            continue;
        if (t->raw().size() < nbytes)
            t->ensure_bytes(nbytes);
        r.bytes(t->raw().data(), nbytes);
    }

    if (!r.ok())
        return false;
    out = std::move(s);
    return true;
}

bool write_slot(const std::filesystem::path& dir, char slot, std::string_view suffix,
                const world::WorldState& s, int episode)
{
    try {
        const std::vector<uint8_t> data = serialize(s, episode);
        const std::filesystem::path path = dir / slot_file_name(slot, suffix);
        std::ofstream f(path, std::ios::binary | std::ios::trunc);
        if (!f)
            return false;
        f.write(reinterpret_cast<const char*>(data.data()),
                static_cast<std::streamsize>(data.size()));
        return f.good();
    } catch (...) {
        return false;
    }
}

bool read_slot(const std::filesystem::path& dir, char slot, std::string_view suffix,
               int episode, world::WorldState& out)
{
    try {
        const std::filesystem::path path = dir / slot_file_name(slot, suffix);
        if (!std::filesystem::exists(path))
            return false;
        std::ifstream f(path, std::ios::binary);
        if (!f)
            return false;
        std::vector<uint8_t> data((std::istreambuf_iterator<char>(f)),
                                  std::istreambuf_iterator<char>());
        if (data.empty())
            return false;
        return deserialize(data, episode, out);
    } catch (...) {
        return false;
    }
}

bool restore_slot(const loaders::ResourceDir& res, char slot, int episode,
                  world::WorldState& state,
                  std::array<loaders::SpriteSet, 2>& backdrops)
{
    world::WorldState snap;
    if (!read_slot(res.dir(), slot, res.suffix(), episode, snap))
        return false;

    // Background sets of the stage pair for the tile bank (sub_1ed50 sub_11a6b):
    // the ds:0x0B47 table is indexed by stage ds:0x02FA, not level number.
    std::array<loaders::SpriteSet, 2> bd{};
    if (!load_level_backdrops(res, snap.level_stage, bd))
        return false;

    // MY_DEMO/USERDEMO demo buffers belong to the session (sub_1e97d does not
    // re-read them); record/playback modes are reset (sub_20685
    // loc_207ba: ds:0x03A3 = 1, ds:0xC683 = 0, ds:0x0098 = 0).
    world::DemoState demos = std::move(state.demo);
    demos.record_mode = 0;
    demos.play_mode = 0;
    demos.cursor = 0;

    state = std::move(snap);
    state.demo = std::move(demos);
    state.keys = world::InputState{};
    state.sounds.clear();
    state.render = world::RenderState{};

    // sub_22a7d: when hint mode is off (ds:0x0B46 = 0) the 12 hint flags
    // are reset (even if the file had ones).
    if (!state.hint_mode)
        world::set_hint_mode(state, false);

    backdrops = std::move(bd);
    return true;
}

} // namespace duke::game::save
