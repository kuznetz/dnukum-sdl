#include "game/demo.hpp"

#include <algorithm>

#include "loaders/file_io.hpp"

namespace duke::game::demo {
namespace {

// Read the demo frame (6 bytes) by the cursor into the state of the keys.
// If the index is outside the buffer - all the keys are released (as the
// zero refilling in the original: the buffer is padded with zeros up to
// 0x4268).
void read_frame(const loaders::Demo& demo, uint16_t cursor, world::InputState& k)
{
    const size_t idx = cursor / 6;
    if (idx < demo.frames.size()) {
        const auto& f = demo.frames[idx];
        k.up = f.up;
        k.down = f.down;
        k.left = f.left;
        k.right = f.right;
        k.fire = f.fire;
        k.jump = f.jump;
    } else {
        k.up = k.down = k.left = k.right = k.fire = k.jump = false;
    }
}

// Write the current state of the keys into the demo frame by the cursor
// (extending the buffer).
void write_frame(loaders::Demo& demo, uint16_t cursor, const world::InputState& k)
{
    const size_t idx = cursor / 6;
    if (demo.frames.size() <= idx)
        demo.frames.resize(idx + 1);
    auto& f = demo.frames[idx];
    f.up = k.up;
    f.down = k.down;
    f.left = k.left;
    f.right = k.right;
    f.fire = k.fire;
    f.jump = k.jump;
}

} // namespace

void load_buffers(const loaders::ResourceDir& res, world::DemoState& demo)
{
    demo.reset();

    // The buffer A = USERDEMO.DNx (sub_1e97d: sub_1e7e1, ds:0x040E; played
    // by the return 2 / 'V'iew user demo). If the fopen is absent -
    // ds:0x530E = 1 (the item V shows the message sub_216f9), the buffer is
    // empty.
    if (const auto p = loaders::find_file_opt(res.dir(), res.file_name("userdemo"));
        !p.empty()) {
        demo.demo_a = loaders::load_demo(p);
        demo.limit_a = demo.demo_a.limit; // ds:0x040E = the word from the file
        demo.user_demo_loaded = true;
    } else {
        demo.demo_a = loaders::Demo{};
        demo.limit_a = 0;
        demo.user_demo_loaded = false;
    }

    // The buffer B = MY_DEMO.DNx (sub_1e859, ds:0x0410; played by the
    // return 5 / 'P'reviews/Main Demo!). It is called second, so ds:0xC278
    // (files_loaded) reflects exactly the MY_DEMO.
    if (const auto p = loaders::find_file_opt(res.dir(), res.file_name("my_demo"));
        !p.empty()) {
        demo.demo_b = loaders::load_demo(p);
        demo.limit_b = demo.demo_b.limit; // ds:0x0410 = the word from the file
        demo.files_loaded = true;
    } else {
        demo.demo_b = loaders::Demo{};
        demo.limit_b = 0;
        demo.files_loaded = false;
    }
}

bool save_buffers(const loaders::ResourceDir& res, const world::DemoState& demo)
{
    // sub_2060c: sub_1e8c7(USERDEMO, ds:0x040E) and sub_1e922(MY_DEMO,
    // ds:0x0410) - the writing of the limit (uint16) and the buffer of
    // 0x4268 bytes.
    const bool a = res.save_demo("userdemo", demo.demo_a, demo.limit_a);
    const bool b = res.save_demo("my_demo", demo.demo_b, demo.limit_b);
    return a && b;
}

void start_playback(world::DemoState& demo, uint8_t mode)
{
    demo.record_mode = 0;
    demo.cursor = 0;
    const auto& buf = (mode == 1) ? demo.demo_a : demo.demo_b;
    if (buf.frames.empty()) {
        demo.play_mode = 0; // the buffer is empty - the playback is not started
        return;
    }
    demo.play_mode = mode;
}

void start_recording(world::DemoState& demo, uint8_t mode)
{
    demo.play_mode = 0;
    demo.cursor = 0;
    auto& buf = (mode == 1) ? demo.demo_a : demo.demo_b;
    buf.frames.clear();
    if (mode == 1)
        demo.limit_a = 0;
    else
        demo.limit_b = 0;
    demo.record_mode = mode;
}

bool step(world::WorldState& s)
{
    auto& d = s.demo;
    auto& k = s.keys;

    // The order of the branches is as in sub_1f664 (loc_1f6ea..loc_1f8e1):
    //   1) the playback of the A (ds:0xC683 == 1), the buffer ds:0x9684,
    //      the limit ds:0x040E;
    //   2) the recording of the A (ds:0x0098 == 1), the same buffer/limit;
    //   3) the playback of the B (ds:0xC683 == 2), the buffer ds:0x5A0D,
    //      the limit ds:0x0410;
    //   4) the recording of the B (ds:0x0098 == 2), the same buffer/limit.

    // --- the playback of the A (loc_1f6ea) -----------------------------------
    if (d.play_mode == 1) {
        read_frame(d.demo_a, d.cursor, k);
        d.cursor = static_cast<uint16_t>(d.cursor + 6);
        // loc_1f75b: the end at cursor >= 0x425A or cursor >= limit (the
        // strict comparison in the original: ax < 040e - continue).
        if (d.cursor >= kDemoMax || d.cursor >= d.limit_a) {
            d.play_mode = 0;
            return true; // the buffer is exhausted - the return to the menu
        }
        return false;
    }

    // --- the recording of the A (loc_1f767) ----------------------------------
    if (d.record_mode == 1) {
        if (d.cursor != kDemoMax) {
            write_frame(d.demo_a, d.cursor, k);
            d.cursor = static_cast<uint16_t>(d.cursor + 6);
            if (d.cursor >= kDemoMaxRec) { // loc_1f771: cursor >= 0x4259
                d.record_mode = 0;
                d.limit_a = d.cursor;
            }
        }
        return false;
    }

    // --- the playback of the B (loc_1f7ea) -----------------------------------
    if (d.play_mode == 2) {
        read_frame(d.demo_b, d.cursor, k);
        d.cursor = static_cast<uint16_t>(d.cursor + 6);
        if (d.cursor >= kDemoMax || d.cursor >= d.limit_b) {
            d.play_mode = 0;
            return true;
        }
        return false;
    }

    // --- the recording of the B (loc_1f864) ----------------------------------
    if (d.record_mode == 2) {
        if (d.cursor != kDemoMax) {
            write_frame(d.demo_b, d.cursor, k);
            d.cursor = static_cast<uint16_t>(d.cursor + 6);
            d.limit_b = d.cursor; // loc_1f8e1: the limit of the B is updated
                                   // every frame
            if (d.cursor >= kDemoMaxRec)
                d.record_mode = 0;
        }
        return false;
    }

    return false;
}

} // namespace duke::game::demo