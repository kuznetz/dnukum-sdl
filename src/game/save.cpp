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
        if (n == 0)
            return;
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
    explicit Reader(const std::vector<uint8_t>& b, size_t offset = 0)
        : b_(b), pos_(offset) {}
    bool ok() const { return ok_; }
    size_t pos() const { return pos_; }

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
        if (!ok_ || pos_ > b_.size() || n > b_.size() - pos_) {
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

// CRC32 (IEEE 802.3, the reflected polynomial 0xEDB88320): the body integrity
// check of a v2 file (a truncated or a corrupt file is rejected).
uint32_t crc32(const uint8_t* p, size_t n)
{
    uint32_t c = 0xFFFFFFFFu;
    for (size_t i = 0; i < n; ++i) {
        c ^= p[i];
        for (int k = 0; k < 8; ++k)
            c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u)));
    }
    return ~c;
}

// The v2 header layout (LE): magic(4), version(u32), episode(u32), kind(u8),
// reserved(u8), level(u16), stage(u8), reserved(u8), spawn_size(u16),
// body_size(u32), body_crc32(u32) — 28 bytes, then the body.
constexpr size_t kHeaderSize = 28;

// Parsing and validating the v2 header; body_offset/body_crc describe the body.
bool parse_header(const std::vector<uint8_t>& data, SaveHeader& header,
                  size_t& body_offset, uint32_t& body_crc)
{
    Reader r(data);
    uint8_t magic[4]{};
    r.bytes(magic, sizeof(magic));
    if (!r.ok() || std::memcmp(magic, kMagic, sizeof(kMagic)) != 0)
        return false;
    const uint32_t version = r.u32();
    if (version != kFormatVersion)
        return false;
    const uint32_t episode = r.u32();
    if (episode < 1 || episode > 3)
        return false; // the episode number is 1..3 (DN1/DN2/DN3)
    const uint8_t kind = r.u8();
    if (kind > static_cast<uint8_t>(SaveKind::MidLevel))
        return false;
    (void)r.u8(); // reserved
    const uint32_t level_number = r.u16();
    const uint32_t level_stage = r.u8();
    (void)r.u8(); // reserved
    const uint16_t spawn_size = r.u16();
    const uint32_t body_size = r.u32();
    const uint32_t crc = r.u32();
    if (!r.ok())
        return false;
    if (level_number < 1 || level_number > uint32_t(duke::data::kLevelCount))
        return false;
    if (level_stage > 0x14) // 0x14 — utility stage for demo B (sub_1efc5)
        return false;
    if (spawn_size != sizeof(world::SpawnGlobals))
        return false; // the raw SpawnGlobals block layout has changed
    const size_t offset = r.pos();
    if (offset != kHeaderSize)
        return false;
    if (body_size != data.size() - offset)
        return false;
    if (crc32(data.data() + offset, body_size) != crc)
        return false;

    header.version = version;
    header.episode = static_cast<loaders::Episode>(episode);
    header.level = static_cast<int>(level_number);
    header.stage = static_cast<int>(level_stage);
    header.kind = static_cast<SaveKind>(kind);
    body_offset = offset;
    body_crc = crc;
    return true;
}

} // namespace

std::string slot_file_name(char slot, std::string_view suffix)
{
    // Original: "saved .dn1" (ds:0x0722 / ds:0x37c9), slot character — position 5.
    std::string name = "saved";
    name.push_back(slot);
    name.append(suffix.data(), suffix.size());
    return name;
}

std::string slot_file_name(char slot, loaders::Episode ep)
{
    return slot_file_name(slot, episode_suffix(ep));
}

bool slot_from_scancode(uint8_t sc, char& slot)
{
    // sub_10cc1/sub_10a96: 0x02..0x0a (digits 1..9) -> al = scan + 0x2f.
    if (sc < 0x02 || sc > 0x0a)
        return false;
    slot = static_cast<char>(sc + 0x2f);
    return true;
}

std::vector<uint8_t> serialize(const world::WorldState& s, loaders::Episode ep,
                               SaveKind kind)
{
    // --- the body (the header needs its size and CRC32) ---------------------
    Writer bw;

    // Player (sub_10ac1: ds:0x0099/0x009B/0x798A/0xA0F8 and sub_127e7 state).
    const world::PlayerState& p = s.player;
    bw.u16(p.screen_x);
    bw.u16(p.screen_y);
    bw.u8(p.dir);
    bw.u8(p.anim);
    bw.u8(p.climbing);
    bw.u8(p.on_ground);
    bw.u8(p.in_air);
    bw.u8(p.jump_frame);
    bw.u8(p.grounded);
    bw.u8(p.jump_timer);
    bw.u8(p.blink_timer);
    bw.u8(p.hit);
    bw.u16(p.effect);
    bw.u16(p.effect_timer);
    bw.u8(p.jump_held);
    bw.u8(p.fire_held);
    bw.u16(p.power);
    bw.u16(p.jump_row);

    // Camera (ds:0x009D/0x009F), HUD timers, score (ds:0x68F8:0x68FA), flags.
    bw.u16(s.camera.x);
    bw.u16(s.camera.y);
    bw.u16(s.timers.hud_counter); // ds:0x4ED4
    bw.u16(s.timers.anim_phase);  // ds:0x0437
    bw.u16(s.timers.frame_delay); // ds:0x4ED2
    bw.u16(s.timers.render_flags);// ds:0x4ED6
    bw.u16(s.timers.render_flags2);// ds:0x4ED8
    bw.u32(s.score);
    bw.u16(s.death_anim);       // ds:0x03A1
    bw.u16(s.lift_flag);        // ds:0x5002
    bw.u16(s.death_timer);      // ds:0xD247
    bw.u16(s.tile_update_flag); // ds:0x530F
    bw.u16(s.shoot_lock);       // ds:0x060E
    bw.u16(s.far_handlers_dirty);// ds:0x554D
    bw.u8(s.level_start_found ? 1 : 0);
    bw.u16(s.hint_mode);        // ds:0x0B46
    bw.u16(s.sound_on);         // ds:0x0097

    // SpawnGlobals: only uint16_t/arrays — a block of LE words (hint flags
    // ds:0x5A11..0x5C6A, object flags, handler timers, etc.). The internal
    // audio-thread counter is not a part of the game state.
    static_assert(std::is_trivially_copyable_v<world::SpawnGlobals>,
                  "SpawnGlobals must be trivially copyable");
    world::SpawnGlobals spawn = s.spawn;
    spawn.sound_finished_seen = 0;
    bw.bytes(&spawn, sizeof(spawn));

    // Level map (cells are modified by spawn/tile destruction).
    bw.u32(static_cast<uint32_t>(s.level.cells.cells.size()));
    for (uint16_t cell : s.level.cells.cells)
        bw.u16(cell);

    // Entity tables (ds:base, stride, count ds:COUNT + raw entries).
    bw.u32(static_cast<uint32_t>(s.tables.all().size()));
    for (const world::EntityTable& t : s.tables.all()) {
        bw.u16(t.base());
        bw.u8(t.stride());
        bw.u16(t.count());
        const size_t n = size_t(t.count()) * size_t(t.stride());
        bw.u32(static_cast<uint32_t>(n));
        if (n == 0)
            continue;
        if (n <= t.raw().size())
            bw.bytes(t.raw().data(), n);
        else
            bw.zeros(n);
    }

    // --- the header + the body ---------------------------------------------
    const std::vector<uint8_t>& body = bw.data();
    Writer w;
    w.bytes(kMagic, sizeof(kMagic));
    w.u32(kFormatVersion);
    w.u32(static_cast<uint32_t>(ep)); // the episode number: 1..3
    w.u8(static_cast<uint8_t>(kind)); // Hallway / MidLevel
    w.u8(0);                          // reserved
    w.u16(static_cast<uint16_t>(s.level.number));
    w.u8(static_cast<uint8_t>(s.level_stage));
    w.u8(0);                                           // reserved
    w.u16(static_cast<uint16_t>(sizeof(world::SpawnGlobals)));
    w.u32(static_cast<uint32_t>(body.size()));
    w.u32(crc32(body.data(), body.size()));
    w.bytes(body.data(), body.size());
    return w.data();
}

bool deserialize(const std::vector<uint8_t>& data, SaveHeader& header,
                 world::WorldState& out)
{
    SaveHeader hdr;
    size_t body_offset = 0;
    uint32_t body_crc = 0;
    if (!parse_header(data, hdr, body_offset, body_crc))
        return false;

    Reader r(data, body_offset);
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
    s.timers.render_flags2 = r.u16();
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
    s.spawn.sound_finished_seen = 0; // the internal counter, not the game state

    // Level map.
    const uint32_t cell_count = r.u32();
    if (cell_count != uint32_t(s.level.cells.cells.size()))
        return false;
    for (uint32_t i = 0; i < cell_count; ++i)
        s.level.cells.cells[i] = r.u16();
    s.level.number = hdr.level;
    s.level.loaded = true;
    s.level_stage = static_cast<uint8_t>(hdr.stage);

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
    header = hdr;
    out = std::move(s);
    return true;
}

bool read_header(const std::filesystem::path& path, SaveHeader& header)
{
    try {
        if (!std::filesystem::exists(path))
            return false;
        std::ifstream f(path, std::ios::binary);
        if (!f)
            return false;
        std::vector<uint8_t> data((std::istreambuf_iterator<char>(f)),
                                  std::istreambuf_iterator<char>());
        if (data.empty())
            return false;
        SaveHeader hdr;
        size_t body_offset = 0;
        uint32_t body_crc = 0;
        if (!parse_header(data, hdr, body_offset, body_crc))
            return false;
        header = hdr;
        return true;
    } catch (...) {
        return false;
    }
}

bool write_slot(const std::filesystem::path& dir, char slot, loaders::Episode ep,
                const world::WorldState& s, SaveKind kind)
{
    try {
        const std::vector<uint8_t> data = serialize(s, ep, kind);
        const std::filesystem::path path = dir / slot_file_name(slot, ep);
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

bool read_slot(const std::filesystem::path& dir, char slot, loaders::Episode ep,
               SaveHeader& header, world::WorldState& out)
{
    try {
        const std::filesystem::path path = dir / slot_file_name(slot, ep);
        if (!std::filesystem::exists(path))
            return false;
        std::ifstream f(path, std::ios::binary);
        if (!f)
            return false;
        std::vector<uint8_t> data((std::istreambuf_iterator<char>(f)),
                                  std::istreambuf_iterator<char>());
        if (data.empty())
            return false;
        SaveHeader hdr;
        world::WorldState state;
        if (!deserialize(data, hdr, state))
            return false;
        // The file name suffix and the episode stored in the header must agree
        // (otherwise the file is foreign or corrupt).
        if (hdr.episode != ep)
            return false;
        header = hdr;
        out = std::move(state);
        return true;
    } catch (...) {
        return false;
    }
}

bool restore_slot(const loaders::ResourceDir& res, char slot,
                  world::WorldState& state,
                  std::array<loaders::SpriteSet, 2>& backdrops,
                  SaveHeader& header)
{
    SaveHeader hdr;
    world::WorldState snap;
    if (!read_slot(res.dir(), slot, res.episode(), hdr, snap))
        return false;

    // Background sets of the stage pair for the tile bank (sub_1ed50 sub_11a6b):
    // the ds:0x0B47 table is indexed by stage ds:0x02FA, not level number.
    // For an odd stage (the common hallway) the pair is the previous even one —
    // the same backdrops the game keeps when it enters the hallway
    // (sub_1ed50 reloads them on the even stage only).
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
    state.secret_requests.clear(); // a transitional field, never a part of a save

    // sub_22a7d: when hint mode is off (ds:0x0B46 = 0) the 12 hint flags
    // are reset (even if the file had ones).
    if (!state.hint_mode)
        world::set_hint_mode(state, false);

    backdrops = std::move(bd);
    header = hdr;
    return true;
}

} // namespace duke::game::save
