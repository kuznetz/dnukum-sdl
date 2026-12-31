// ============================================================================
// m4_sim.cpp — headless run of the player physics (M4) for verification
// against the original.
//
// Loads level 1 (worldal1) with the same loaders and state as the game, and
// spins frames of "vertical camera + sub_127e7" with the given input,
// printing the player state every frame (format compatible with the DGROUP
// dumps of the original: camera.x/y, X=ds:0x0099, Y=ds:0x009B, dir/anim/...).
//
// Usage:
//   duke_remake_tests --scenario <fall|left|right|jump|walkjump> [--idle N]
//                     [--res <dir>] [--level N]
//   duke_remake_tests --menu-check
//   duke_remake_tests --intro-check [--res <dir>]
//   duke_remake_tests --m10-check [--res <dir>]
//   duke_remake_tests --m11-check [--res <dir>]
//   duke_remake_tests --m12-check [--res <dir>]
// ============================================================================

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <iterator>
#include <string>
#include <vector>

#include "data/finale_texts.hpp"
#include "data/menu_texts.hpp"
#include "data/save_texts.hpp"
#include "data/scores_texts.hpp"
#include "data/secret_texts.hpp"
#include "data/sound_tables.hpp"
#include "data/tables.hpp"
#include "renderer/palette.hpp"
#include "game/camera.hpp"
#include "game/demo.hpp"
#include "game/finale.hpp"
#include "game/hooks.hpp"
#include "game/level.hpp"
#include "game/intro.hpp"
#include "game/menu.hpp"
#include "game/objects.hpp"
#include "game/objects_common.hpp"
#include "game/player.hpp"
#include "game/scores.hpp"
#include "game/save.hpp"
#include "loaders/demo_loader.hpp"
#include "loaders/highscores_loader.hpp"
#include "loaders/level_loader.hpp"
#include "loaders/resource_dir.hpp"
#include "platform/speaker_synth.hpp"
#include "world/state.hpp"

namespace {

using namespace duke::world;

void print_state(const WorldState& s, int frame)
{
    const PlayerState& p = s.player;
    std::printf("f=%04d ph=%02x cam=%u,%04x X=%u Y=%u dir=%u anim=%u mov=%u "
                "og=%u ia=%u jf=%u gr=%u jt=%u hit=%u ef=%u et=%u\n",
                frame, unsigned(s.timers.anim_phase), unsigned(s.camera.x),
                unsigned(s.camera.y), unsigned(p.screen_x), unsigned(p.screen_y),
                unsigned(p.dir), unsigned(p.anim), unsigned(p.climbing),
                unsigned(p.on_ground), unsigned(p.in_air), unsigned(p.jump_frame),
                unsigned(p.grounded), unsigned(p.jump_timer), unsigned(p.hit),
                unsigned(p.effect), unsigned(p.effect_timer));
}

// M6: headless check of the PC-speaker scheduler (SpeakerSynth): note
// durations in 144.226 Hz ticks, the first divisor, the number of square-wave
// flips, rests (word 0) and the end of the sequence at 0xFFFF.
int run_sound_check()
{
    using duke::platform::SpeakerSynth;
    const double samples_per_tick =
        double(duke::platform::kSpeakerRate) / duke::platform::kSpeakerTickHz;

    int errors = 0;
    int checked = 0;
    int with_sound = 0;

    for (uint16_t id = 0; id < uint16_t(duke::data::kSoundCount); ++id) {
        const uint16_t len = duke::data::kSoundSeqLength[id];
        const uint16_t off = duke::data::kSoundSeqOffset[id];
        if (len == 0 || duke::data::kSoundNotes[off + len - 1] != 0xFFFF) {
            std::fprintf(stderr, "[sound] bad sequence id=0x%02x len=%u\n",
                         unsigned(id), unsigned(len));
            ++errors;
            continue;
        }

        SpeakerSynth synth;
        synth.start(id);

        std::vector<int16_t> buf(441, 0);
        std::vector<uint16_t> divs;
        double frames = 0.0;
        uint16_t prev_div = 0xFFFF;
        bool has_zero = false;
        bool has_tone = false;
        std::vector<int16_t> first_note;

        const uint16_t first_word = duke::data::kSoundNotes[off];
        bool first_tick_checked = false;
        double first_note_samples = 0.0;

        while (synth.active() && frames < 44100.0 * 8.0) {
            const uint32_t before_fin = synth.finished_count();
            // Render in small blocks to see the divisor change.
            for (int i = 0; i < 64 && synth.active(); ++i) {
                synth.render(&buf[0], 1);
                frames += 1.0;
                if (!first_tick_checked) {
                    if (synth.divisor() != first_word) {
                        std::fprintf(stderr,
                                     "[sound] id=0x%02x first divisor %04x != %04x\n",
                                     unsigned(id), unsigned(synth.divisor()),
                                     unsigned(first_word));
                        ++errors;
                    }
                    first_tick_checked = true;
                }
                if (synth.divisor() != prev_div) {
                    prev_div = synth.divisor();
                    divs.push_back(prev_div);
                    if (prev_div == 0) {
                        has_zero = true;
                        // Rest (word 0): the sample must be zero.
                        if (buf[0] != 0) {
                            std::fprintf(stderr,
                                         "[sound] id=0x%02x non-zero in rest\n",
                                         unsigned(id));
                            ++errors;
                        }
                    } else {
                        has_tone = true;
                    }
                }
                if (has_tone && first_note_samples < 1.0) {
                    first_note_samples = 1.0;
                    first_note.push_back(buf[0]);
                } else if (frames <= samples_per_tick + 1.0
                           && first_word != 0) {
                    first_note.push_back(buf[0]);
                }
            }
            if (synth.finished_count() != before_fin)
                break;
        }

        if (synth.active()) {
            std::fprintf(stderr, "[sound] id=0x%02x did not finish in 8s\n",
                         unsigned(id));
            ++errors;
            continue;
        }
        if (synth.finished_count() != 1) {
            std::fprintf(stderr, "[sound] id=0x%02x finished=%u\n", unsigned(id),
                         unsigned(synth.finished_count()));
            ++errors;
        }

        // Expected duration: (len-1) ticks up to the terminator.
        const double expected = double(len - 1) * samples_per_tick;
        if (std::fabs(frames - expected) > 2.0) {
            std::fprintf(stderr,
                         "[sound] id=0x%02x duration %.1f samples, expected %.1f\n",
                         unsigned(id), frames, expected);
            ++errors;
        }

        // Check of the first tone's frequency by the number of square-wave flips.
        if (first_word != 0 && !first_note.empty()) {
            int flips = 0;
            int16_t prev = first_note[0];
            for (size_t i = 1; i < first_note.size(); ++i) {
                if (first_note[i] != prev) {
                    ++flips;
                    prev = first_note[i];
                }
            }
            const double freq = double(duke::platform::kSpeakerPitHz)
                                / double(first_word);
            const double expected_flips =
                freq * (double(first_note.size()) / double(duke::platform::kSpeakerRate));
            if (std::fabs(double(flips) - expected_flips) > 2.0) {
                std::fprintf(stderr,
                             "[sound] id=0x%02x flips=%d expected~%.2f "
                             "(div=%04x freq=%.1f)\n",
                             unsigned(id), flips, expected_flips,
                             unsigned(first_word), freq);
                ++errors;
            }
        }

        // The last sample after finishing is not required to be zero, but there
        // must be no new divisors after the terminator.
        (void)has_zero;
        (void)has_tone;
        (void)divs;
        ++checked;
        if (first_word != 0)
            ++with_sound;
    }

    // "Continuity" check: over 9 ticks (one frame at speed=0) a sound with >=10
    // notes must change several divisors, not stay on the last one.
    {
        SpeakerSynth synth;
        synth.start(0x00); // 0x00: long sequence
        const int frame_samples = int(9.0 * samples_per_tick);
        std::vector<int16_t> buf(static_cast<size_t>(frame_samples), 0);
        synth.render(buf.data(), frame_samples);
        const uint16_t d = synth.divisor();
        // Expect the index to have advanced by ~9 ticks (not 0 and not 1).
        if (synth.index() < 8) {
            std::fprintf(stderr,
                         "[sound] scheduler collapsed: index=%u after one frame "
                         "(div=%04x)\n",
                         unsigned(synth.index()), unsigned(d));
            ++errors;
        }
    }

    std::printf("[sound] checked=%d with_tone=%d errors=%d\n", checked,
                with_sound, errors);
    return errors == 0 ? 0 : 3;
}

} // namespace

// M8 part 2: offline check of the demo mechanics (demo::step/record/playback).
// Synthetic buffer: playback overwrites the keys frame by frame and finishes
// on exhaustion; recording grows the buffer and stops at the 0x4259 limit.
// An empty buffer does not start playback.
int run_demo_check()
{
    using duke::game::demo::start_playback;
    using duke::game::demo::start_recording;
    using duke::game::demo::step;

    int errors = 0;
    WorldState s;

    // --- playback: 5 frames with different input -----------------------------
    const size_t n_frames = 5;
    s.demo.demo_a.frames.resize(n_frames);
    s.demo.demo_a.frames[0].left = 1;
    s.demo.demo_a.frames[1].right = 1;
    s.demo.demo_a.frames[2].fire = 1;
    s.demo.demo_a.frames[3].jump = 1;
    s.demo.demo_a.frames[4].up = 1;
    s.demo.limit_a = static_cast<uint16_t>(n_frames * 6);

    start_playback(s.demo, 1);
    if (s.demo.play_mode != 1 || s.demo.cursor != 0 || s.demo.record_mode != 0) {
        std::fprintf(stderr, "[demo] start_playback state wrong\n");
        ++errors;
    }

    size_t played = 0;
    bool finished = false;
    for (int i = 0; i < 10 && !finished; ++i) {
        s.keys = InputState{}; // reset, to verify the overwrite
        finished = step(s);
        // The frame was read and applied by step (even if it is the last one:
        // the buffer is exhausted AFTER the frame is read, see sub_1f664 loc_1f6ea..).
        ++played;
        const auto& f = s.demo.demo_a.frames[played - 1];
        const bool ok = s.keys.left == (f.left != 0) && s.keys.right == (f.right != 0)
                       && s.keys.fire == (f.fire != 0) && s.keys.jump == (f.jump != 0)
                       && s.keys.up == (f.up != 0) && s.keys.down == (f.down != 0);
        if (!ok) {
            std::fprintf(stderr, "[demo] frame %zu keys mismatch\n", played);
            ++errors;
        }
    }
    if (!finished || played != n_frames) {
        std::fprintf(stderr, "[demo] playback: finished=%d played=%zu expected=%zu\n",
                     int(finished), played, n_frames);
        ++errors;
    }
    if (s.demo.play_mode != 0) {
        std::fprintf(stderr, "[demo] play_mode not cleared after end\n");
        ++errors;
    }

    // --- empty buffer: playback is not started ---------------------------
    WorldState s2;
    start_playback(s2.demo, 2);
    if (s2.demo.play_mode != 0) {
        std::fprintf(stderr, "[demo] empty buffer started playback\n");
        ++errors;
    }

    // --- recording: the buffer grows, the frames match --------------------------
    start_recording(s2.demo, 2);
    if (s2.demo.record_mode != 2 || s2.demo.play_mode != 0
        || !s2.demo.demo_b.frames.empty() || s2.demo.cursor != 0) {
        std::fprintf(stderr, "[demo] start_recording state wrong\n");
        ++errors;
    }
    const size_t rec_frames = 4;
    for (size_t i = 0; i < rec_frames; ++i) {
        s2.keys = InputState{};
        s2.keys.left = (i == 0);
        s2.keys.right = (i == 1);
        s2.keys.fire = (i == 2);
        s2.keys.jump = (i == 3);
        if (step(s2)) {
            std::fprintf(stderr, "[demo] recording ended early\n");
            ++errors;
            break;
        }
    }
    if (s2.demo.demo_b.frames.size() != rec_frames) {
        std::fprintf(stderr, "[demo] recorded %zu frames, expected %zu\n",
                     s2.demo.demo_b.frames.size(), rec_frames);
        ++errors;
    } else {
        if (s2.demo.demo_b.frames[0].left != 1 || s2.demo.demo_b.frames[1].right != 1
            || s2.demo.demo_b.frames[2].fire != 1 || s2.demo.demo_b.frames[3].jump != 1) {
            std::fprintf(stderr, "[demo] recorded frames mismatch\n");
            ++errors;
        }
    }
    if (s2.demo.limit_b != static_cast<uint16_t>(rec_frames * 6)) {
        std::fprintf(stderr, "[demo] limit_b=%u expected %zu\n",
                     unsigned(s2.demo.limit_b), rec_frames * 6);
        ++errors;
    }

    // --- recording limit: stop at cursor >= 0x4259 and fix the limit -------
    // sub_1f664 loc_1f771: after writing `cursor += 6`; `if cursor < 0x4259` —
    // continue, otherwise stop with limit = cursor. The last frame is written at
    // cursor 16980 -> cursor 16986 (0x425A), limit = 16986, 2831 frames in total.
    WorldState s3;
    start_recording(s3.demo, 1);
    int steps = 0;
    while (s3.demo.record_mode == 1 && steps < 4000) {
        s3.keys = InputState{};
        s3.keys.right = true;
        step(s3);
        ++steps;
    }
    if (s3.demo.record_mode != 0) {
        std::fprintf(stderr, "[demo] recording did not stop at limit\n");
        ++errors;
    }
    if (s3.demo.cursor != duke::game::demo::kDemoMax
        || s3.demo.limit_a != duke::game::demo::kDemoMax) {
        std::fprintf(stderr, "[demo] limit stop: cursor=%u limit_a=%u expected %u\n",
                     unsigned(s3.demo.cursor), unsigned(s3.demo.limit_a),
                     unsigned(duke::game::demo::kDemoMax));
        ++errors;
    }
    if (s3.demo.demo_a.frames.size() != size_t(duke::game::demo::kDemoMax / 6)) {
        std::fprintf(stderr, "[demo] limit stop: frames=%zu expected %u\n",
                     s3.demo.demo_a.frames.size(),
                     unsigned(duke::game::demo::kDemoMax / 6));
        ++errors;
    }

    std::printf("[demo] check done, errors=%d\n", errors);
    return errors == 0 ? 0 : 2;
}

// M8: offline check of the frontend state machine (sub_10e0f): the title
// screen, the text menu with hotkeys, sub-screens, the quit dialog.
int run_menu_check()
{
    using Menu = duke::game::Menu;
    using Kind = Menu::Result::Kind;
    using Screen = Menu::Screen;

    int errors = 0;

    // Scroll the fade to the end (4 steps per frame).
    auto settle = [](Menu& m) {
        for (int i = 0; i < 16 && m.fading(); ++i)
            m.update(0);
    };
    auto press = [&](Menu& m, uint8_t sc) {
        settle(m);
        const Menu::Result r = m.update(sc);
        settle(m);
        return r;
    };
    auto expect = [&](const char* what, bool ok) {
        if (!ok) {
            std::printf("[menu] FAIL: %s\n", what);
            ++errors;
        }
    };

    // --- title screen -> menu (any key) ---------------------------
    Menu m;
    m.reset();
    expect("start on title", m.screen() == Screen::Title);
    expect("reset fades in", m.fading());
    settle(m);
    expect("fade-in finished", !m.fading() && m.palette_mask() == 0);
    press(m, 0x39); // Space
    expect("title + Space -> main", m.screen() == Screen::Main);

    // --- menu: hotkeys (sub_10e0f) ---------------------------------
    Menu mm;
    mm.reset();
    press(mm, 0x2E); // any key on the title -> main
    expect("main after any key", mm.screen() == Screen::Main);

    // S / Enter / Space -> start the game (return 1)
    for (uint8_t sc : {uint8_t(0x1F), uint8_t(0x1C), uint8_t(0x39)}) {
        Menu t;
        t.reset();
        press(t, 0x2E);
        const auto r = press(t, sc);
        expect("S/Enter/Space -> StartGame", r.kind == Kind::StartGame);
    }
    // R -> RestoreGame (return 3), P -> MainDemo (return 5)
    {
        Menu t;
        t.reset();
        press(t, 0x2E);
        expect("R -> RestoreGame", press(t, 0x13).kind == Kind::RestoreGame);
    }
    {
        Menu t;
        t.reset();
        press(t, 0x2E);
        expect("P -> MainDemo", press(t, 0x19).kind == Kind::MainDemo);
    }
    // C -> credits, any key -> main
    {
        Menu t;
        t.reset();
        press(t, 0x2E);
        press(t, 0x2E);
        expect("C -> credits", t.screen() == Screen::Credits);
        press(t, 0x2E);
        expect("credits + key -> main", t.screen() == Screen::Main);
    }
    // T -> title screen
    {
        Menu t;
        t.reset();
        press(t, 0x2E);
        press(t, 0x14);
        expect("T -> title", t.screen() == Screen::Title);
    }
    // I -> instructions, 5 pages, then main
    {
        Menu t;
        t.reset();
        press(t, 0x2E);
        press(t, 0x17);
        expect("I -> story page 1", t.screen() == Screen::Story && t.page() == 0);
        for (int i = 1; i < static_cast<int>(duke::data::kStoryPageCount); ++i) {
            press(t, 0x39);
            expect("story page next", t.screen() == Screen::Story && t.page() == i);
        }
        press(t, 0x39);
        expect("story last page -> main", t.screen() == Screen::Main);
    }
    // O -> ordering 1 -> ordering 2 -> main
    {
        Menu t;
        t.reset();
        press(t, 0x2E);
        press(t, 0x18);
        expect("O -> ordering 1", t.screen() == Screen::Ordering1);
        press(t, 0x39);
        expect("ordering 1 -> ordering 2", t.screen() == Screen::Ordering2);
        press(t, 0x39);
        expect("ordering 2 -> main", t.screen() == Screen::Main);
    }
    // V: without USERDEMO -> message and waiting for ENTER; with USERDEMO -> UserDemo
    {
        Menu t;
        t.reset();
        press(t, 0x2E);
        press(t, 0x2F);
        expect("V without demo -> message", t.screen() == Screen::NoUserDemo);
        press(t, 0x39);
        expect("message waits for ENTER", t.screen() == Screen::NoUserDemo);
        press(t, 0x1C);
        expect("ENTER -> main", t.screen() == Screen::Main);

        Menu u;
        u.reset();
        u.set_user_demo_available(true);
        press(u, 0x2E);
        expect("V with demo -> UserDemo", press(u, 0x2F).kind == Kind::UserDemo);
    }
    // Q/Esc: from the title and from the menu -> dialog; 'Y' -> quit, other -> main
    {
        Menu t;
        t.reset();
        press(t, 0x10); // Q on the title
        expect("Q on title -> dialog", t.screen() == Screen::QuitConfirm);
        expect("Y -> Quit", press(t, 0x15).kind == Kind::Quit);
    }
    {
        Menu t;
        t.reset();
        press(t, 0x2E);
        press(t, 0x01); // Esc in the menu
        expect("Esc in menu -> dialog", t.screen() == Screen::QuitConfirm);
        expect("decline in dialog -> main", press(t, 0x39).kind == Kind::None
               && t.screen() == Screen::Main);
    }
    // Input during the fade is ignored (sub_20a89/sub_20916).
    {
        Menu t;
        t.reset();
        t.update(0x2E); // on the title during fade in
        expect("input during the fade is ignored", t.screen() == Screen::Title);
    }

    // --- M13: the gamepad (an independent channel, not scan codes) ----------
    {
        using duke::platform::GamepadState;
        // One pad press (an edge) of the menu.
        auto gpad = [&](Menu& m, bool GamepadState::*button) {
            settle(m);
            GamepadState gp;
            gp.*button = true;
            const Menu::Result r = m.update(0, gp);
            settle(m);
            return r;
        };

        Menu t;
        t.reset();
        gpad(t, &GamepadState::a); // A on the title -> the main menu
        expect("pad: A on the title -> main", t.screen() == Screen::Main);
        expect("pad: the cursor starts at the first item", t.main_item() == 0);
        gpad(t, &GamepadState::down);
        gpad(t, &GamepadState::down);
        expect("pad: DPAD_DOWN x2 -> item 2 (I)nstructions", t.main_item() == 2);
        gpad(t, &GamepadState::up);
        expect("pad: DPAD_UP -> item 1 (R)estore", t.main_item() == 1);
        expect("pad: A -> the selected item (R -> RestoreGame)",
               gpad(t, &GamepadState::a).kind == Kind::RestoreGame);

        // DPAD_UP on the first item wraps to the last one (Q)uit to DOS).
        Menu x;
        x.reset();
        gpad(x, &GamepadState::a);
        gpad(x, &GamepadState::up);
        expect("pad: DPAD_UP wraps to the last item (10)", x.main_item() == 10);
        expect("pad: A on the last item -> the quit dialog",
               gpad(x, &GamepadState::a).kind == Kind::None
                   && x.screen() == Screen::QuitConfirm);

        // B in the main menu -> the quit dialog; A in the dialog -> quit.
        Menu u;
        u.reset();
        gpad(u, &GamepadState::a);
        gpad(u, &GamepadState::b);
        expect("pad: B in the menu -> the quit dialog",
               u.screen() == Screen::QuitConfirm);
        expect("pad: A in the dialog -> quit",
               gpad(u, &GamepadState::a).kind == Kind::Quit);

        // B in the dialog -> back to the menu (fade out -> fade in).
        Menu v;
        v.reset();
        gpad(v, &GamepadState::a);
        gpad(v, &GamepadState::b);
        gpad(v, &GamepadState::b);
        expect("pad: B in the dialog -> back to the menu",
               v.screen() == Screen::Main);

        // B on the title -> the quit dialog.
        Menu w;
        w.reset();
        gpad(w, &GamepadState::b);
        expect("pad: B on the title -> the quit dialog",
               w.screen() == Screen::QuitConfirm);
    }

    // --- palette fades by register (sub_20a89 / sub_20916) ---------------
    {
        using duke::renderer::apply_palette_mask;
        using duke::renderer::fade_in_mask;
        using duke::renderer::fade_out_mask;
        using duke::renderer::kPalette;
        using duke::renderer::pack_argb8888;

        expect("fade_out_mask(0) == 0", fade_out_mask(0) == 0x0000);
        expect("fade_out_mask(4) == 0x000F", fade_out_mask(4) == 0x000F);
        expect("fade_out_mask(16) == 0xFFFF", fade_out_mask(16) == 0xFFFF);
        expect("fade_in_mask(0) == 0xFFFF", fade_in_mask(0) == 0xFFFF);
        expect("fade_in_mask(4) == 0xFFF0", fade_in_mask(4) == 0xFFF0);
        expect("fade_in_mask(16) == 0", fade_in_mask(16) == 0x0000);

        const uint32_t blue = pack_argb8888(kPalette[1]);
        const uint32_t green = pack_argb8888(kPalette[2]);
        expect("palette: extinguished index -> black",
                apply_palette_mask(blue, 0x0002u) == (blue & 0xFF000000u));
        expect("palette: non-extinguished index unchanged",
                apply_palette_mask(green, 0x0002u) == green);
        expect("palette: mask 0 does not change the pixel",
                apply_palette_mask(blue, 0) == blue);

        Menu t;
        t.reset();
        expect("fade in: start — all indices extinguished", t.palette_mask() == 0xFFFF);
        const uint16_t in_seq[] = {0xFFF0, 0xFF00, 0xF000, 0x0000};
        for (const uint16_t want : in_seq) {
            t.update(0);
            expect("fade in (sub_20916): mask per step", t.palette_mask() == want);
        }
        expect("fade in finished", !t.fading());

        press(t, 0x2E); // title -> main
        expect("title -> menu transition without fade",
               t.screen() == Screen::Main && !t.fading());
        t.update(0x17); // I -> story: fade out
        expect("fade out started with an empty mask",
               t.fading() && t.palette_mask() == 0x0000);
        const uint16_t out_seq[] = {0x000F, 0x00FF, 0x0FFF};
        for (const uint16_t want : out_seq) {
            t.update(0);
            expect("fade out (sub_20a89): mask per step", t.palette_mask() == want);
        }
        t.update(0); // 16 steps -> screen change, fade in start
        expect("after fade out: Story and all indices extinguished",
               t.screen() == Screen::Story && t.palette_mask() == 0xFFFF);

        // Story pages change without a fade (sub_20f0c).
        settle(t);
        press(t, 0x39);
        expect("Story: page 2 without fade",
               t.screen() == Screen::Story && t.page() == 1 && !t.fading());
    }

    // --- "yes/no" dialog (sub_245fe) and the sub_23150 prompt -------------------
    {
        Menu t;
        t.reset();
        settle(t);
        press(t, 0x2E); // title -> main
        const auto r = press(t, 0x10); // Q in the menu
        expect("Q -> dialog immediately, without fade",
               r.kind == Kind::None && t.screen() == Screen::QuitConfirm
               && !t.fading());
        expect("dialog cursor: position (184,96)",
               t.prompt_x() == 184 && t.prompt_y() == 96);
        expect("dialog cursor: frame 0", t.prompt_frame() == 0);
        t.update(0);
        expect("dialog cursor: animation", t.prompt_frame() == 1);

        // Decline (not 'Y'): final cursor frame, then fade out to the menu.
        const auto r2 = t.update(0x39);
        expect("decline: final cursor frame",
               r2.kind == Kind::None && t.screen() == Screen::QuitConfirm
               && t.prompt_frame() == 4 && t.palette_mask() == 0);
        t.update(0);
        expect("decline: 1st fade out step", t.palette_mask() == 0x000F);
        settle(t);
        expect("decline -> main without cursor",
               t.screen() == Screen::Main && t.prompt_frame() < 0);

        // 'Y' -> quit.
        expect("Y -> Quit", press(t, 0x10).kind == Kind::None
               && t.screen() == Screen::QuitConfirm
               && press(t, 0x15).kind == Kind::Quit);

        // Dialog cancel from the title: menu immediately, without fade (loc_10f46).
        Menu u;
        u.reset();
        settle(u);
        press(u, 0x10); // Q on the title
        expect("Q on title -> dialog immediately",
               u.screen() == Screen::QuitConfirm && !u.fading());
        press(u, 0x39); // decline
        expect("cancel from title -> main immediately without fade",
               u.screen() == Screen::Main && !u.fading());
    }

    // --- sub_216f9 message (NoUserDemo): prompt and ENTER -----------------
    {
        Menu t;
        t.reset();
        settle(t);
        press(t, 0x2E);
        press(t, 0x2F); // V without USERDEMO
        expect("V without demo: message immediately",
               t.screen() == Screen::NoUserDemo && !t.fading());
        expect("message cursor: position (248,80)",
               t.prompt_x() == 248 && t.prompt_y() == 80);
        t.update(0);
        expect("message cursor: animation", t.prompt_frame() == 1);
        t.update(0x39); // not ENTER — animation restarts
        expect("message waits for ENTER, cursor from frame 0",
               t.screen() == Screen::NoUserDemo && t.prompt_frame() == 0
               && t.prompt_x() == 248);
        const auto r = t.update(0x1C); // ENTER
        expect("ENTER: final frame and fade out",
               r.kind == Kind::None && t.prompt_frame() == 4
               && t.palette_mask() == 0 && t.fading());
        settle(t);
        expect("ENTER -> main", t.screen() == Screen::Main && !t.fading());
    }

    std::printf("[menu] check done, errors=%d\n", errors);
    return errors == 0 ? 0 : 2;
}

// M9: headless check of the high scores (sub_11298/sub_111e4), level transitions
// New-game intro (sub_20685 loc_206d9): badguy.dnx/duke.dnx screens,
// the sub_244b7/sub_24518 lines, the sub_20a89/sub_20916/sub_208e9 fades,
// waiting for the key release (ds:0xA0FA & 0x80) and the sub_23150 prompt.
int run_intro_check(const std::string& res_dir)
{
    using Stage = duke::game::Intro::Stage;

    int errors = 0;
    auto expect = [&](const char* what, bool ok) {
        if (!ok) {
            std::printf("[intro] FAIL: %s\n", what);
            ++errors;
        }
    };

    // --- data: lines and geometry (ds:0x436E.., sub_244b7/sub_24518) ------
    expect("Dr. Proton line: 4 lines, col 1, rows 0x13..0x16",
           std::size(duke::data::kIntroBadguyLines) == 4
               && duke::data::kIntroBadguyLines[0].row == 0x13
               && duke::data::kIntroBadguyLines[3].row == 0x16
               && duke::data::kIntroBadguyLines[0].col == 1);
    expect("Duke's reply: 4 lines, col 0x0b (x=88), rows 0x13..0x16",
           std::size(duke::data::kIntroDukeLines) == 4
               && duke::data::kIntroDukeLines[0].row == 0x13
               && duke::data::kIntroDukeLines[3].row == 0x16
               && duke::data::kIntroDukeLines[0].col == 0x0b);
    bool lines_ok = true;
    for (const auto& l : duke::data::kIntroBadguyLines)
        lines_ok = lines_ok && std::strlen(l.text) == 24;
    for (const auto& l : duke::data::kIntroDukeLines)
        lines_ok = lines_ok && std::strlen(l.text) == 24;
    expect("intro lines: 24 characters (as in the DS EXE)", lines_ok);
    expect("line texts: \"So you're the pitiful\", \"time to watch Oprah!\"",
           std::strcmp(duke::data::kIntroBadguyLines[0].text,
                       "So you're the pitiful   ") == 0
               && std::strcmp(duke::data::kIntroDukeLines[3].text,
                              "time to watch Oprah!    ") == 0);
    expect("window sub_2466c(2, 9, 0 / 0x0a), prompts (0x18 / 0x22, 0x16)",
           duke::data::kIntroWindowTopRow == 9
               && duke::data::kIntroWindowRows == 2
               && duke::data::kIntroBadguyPage == 0
               && duke::data::kIntroDukePage == 0x0a
               && duke::data::kIntroPromptRow == 0x16
               && duke::data::kIntroBadguyPromptCol == 0x18
               && duke::data::kIntroDukePromptCol == 0x22);

    // --- resources: full-screen images badguy/duke ------------------------
    try {
        duke::loaders::ResourceDir res(res_dir, duke::loaders::Episode::One);
        const duke::loaders::ScreenImage bg = res.load_screen("badguy");
        const duke::loaders::ScreenImage dk = res.load_screen("duke");
        bool bg_ink = false, dk_ink = false, differ = false;
        for (size_t i = 0; i < bg.pixels.size(); ++i) {
            bg_ink = bg_ink || bg.pixels[i] != 0;
            dk_ink = dk_ink || dk.pixels[i] != 0;
            differ = differ || bg.pixels[i] != dk.pixels[i];
        }
        expect("badguy.dnx: 320x200, has an image", bg_ink);
        expect("duke.dnx: 320x200, has an image", dk_ink);
        expect("badguy.dnx and duke.dnx differ", differ);
    } catch (const std::exception& e) {
        expect(e.what(), false);
    }

    // --- state machine ---------------------------------------------------
    duke::game::Intro in;
    in.reset();
    expect("reset: badguy.dnx, the menu fade out is running",
           in.stage() == Stage::BadguyImage && in.fading()
               && in.palette_mask() == 0x0000 && in.menu_fading_out());
    in.update(0, false);
    expect("fade out (sub_20a89): 1st step — mask 0x000F, still the menu screen",
           in.palette_mask() == 0x000F && in.menu_fading_out());
    for (int i = 0; i < 32 && in.fading(); ++i)
        in.update(0, false);
    expect("fade in finished: badguy.dnx without a mask",
           !in.fading() && in.palette_mask() == 0 && in.stage() == Stage::BadguyImage);
    expect("after the transition the menu is extinguished (menu_fading_out cleared)",
           !in.menu_fading_out());
    expect("no prompt on the image", in.prompt_frame() < 0);

    // loc_20711: without a key release the window does not appear.
    in.update(0, false);
    expect("waiting for release: the stage does not change",
           in.stage() == Stage::BadguyImage);
    in.update(0, true);
    expect("release -> sub_244b7 window (BadguyDialog)",
           in.stage() == Stage::BadguyDialog && in.prompt_frame() == 0);
    expect("sub_23150 prompt: (192,176)", in.prompt_x() == 192 && in.prompt_y() == 176);
    in.update(0, false);
    expect("prompt: frame animation (0 -> 1)", in.prompt_frame() == 1);
    in.update(0x39, false); // any key
    expect("key: final frame 0x37A0 and fade out",
           in.prompt_frame() == 4 && in.fading());

    for (int i = 0; i < 32 && in.fading(); ++i)
        in.update(0, false);
    expect("after the fade: duke.dnx (DukeImage)",
           !in.fading() && in.stage() == Stage::DukeImage && in.prompt_frame() < 0);
    in.update(0, false);
    expect("duke.dnx: waiting for release (loc_2073b)", in.stage() == Stage::DukeImage);
    in.update(0, true);
    expect("release -> sub_24518 window (DukeDialog)",
           in.stage() == Stage::DukeDialog && in.prompt_frame() == 0);
    expect("second window prompt: (272,176)",
           in.prompt_x() == 272 && in.prompt_y() == 176);
    in.update(0x1c, false);
    expect("key: sub_208e9 (Flash), the prompt frame is final",
           in.stage() == Stage::Flash && in.prompt_frame() == 4);
    bool done = false;
    int flash_frames = 0;
    for (int i = 0; i < 16 && !done; ++i) {
        done = in.update(0, false);
        ++flash_frames;
    }
    expect("sub_208e9: 16-step fade and Done", done && in.stage() == Stage::Done);
    expect("sub_208e9: 4 steps per frame -> 5 frames", flash_frames == 5);
    expect("after Done update() is immediately true", in.update(0, false));

    std::printf("[intro] check done, errors=%d\n", errors);
    return errors == 0 ? 0 : 2;
}

// M12: the episode finale scene (sub_1f2b7): texts, END.DN1, the state
// machine (splash -> badguy/duke -> TO BE CONTINUED -> Ordering 1/2),
// the no-boss branch ds:0xB9DC == 0.
int run_finale_check(const std::string& res_dir)
{
    using Stage = duke::game::Finale::Stage;
    using Phase = duke::game::Finale::Phase;

    int errors = 0;
    auto expect = [&](const char* what, bool ok) {
        if (!ok) {
            std::printf("[finale] FAIL: %s\n", what);
            ++errors;
        }
    };

    // --- scene data (DS EXE lines) --------------------------------------
    expect("sub_24c14: 4 Dr. Proton lines (col 1, rows 0x13..0x16, 24)",
           std::size(duke::data::kFinaleBadguyLines1) == 4
               && duke::data::kFinaleBadguyLines1[0].col == 1
               && duke::data::kFinaleBadguyLines1[0].row == 0x13
               && duke::data::kFinaleBadguyLines1[3].row == 0x16
               && std::strlen(duke::data::kFinaleBadguyLines1[0].text) == 24);
    expect("sub_24c74: 4 Duke lines (col 0x0b, rows 0x13..0x16, 24)",
           std::size(duke::data::kFinaleDukeLines1) == 4
               && duke::data::kFinaleDukeLines1[0].col == 0x0b
               && duke::data::kFinaleDukeLines1[3].row == 0x16
               && std::strlen(duke::data::kFinaleDukeLines1[0].text) == 24);
    expect("sub_24cd5: 3 Dr. Proton lines (col 1, rows 0x13..0x15)",
           std::size(duke::data::kFinaleBadguyLines2) == 3
               && duke::data::kFinaleBadguyLines2[2].row == 0x15
               && std::strlen(duke::data::kFinaleBadguyLines2[0].text) == 23);
    expect("sub_24d24: 4 Duke lines (col 0x0b, rows 0x13..0x16)",
           std::size(duke::data::kFinaleDukeLines2) == 4
               && duke::data::kFinaleDukeLines2[3].row == 0x16
               && std::strcmp(duke::data::kFinaleDukeLines2[3].text,
                              "     Here I come!     ") == 0);
    expect("sub_24d85: 3 \"I won it all\" lines",
           std::size(duke::data::kFinaleWonLines) == 3
               && std::strcmp(duke::data::kFinaleWonLines[0].text,
                              "I won it all!!!!!!!") == 0);
    expect("sub_24e0b: \"TO BE CONTINUED\", 13 lines col 8",
           std::size(duke::data::kFinaleFinalLines) == 13
               && duke::data::kFinaleFinalLines[0].row == 5
               && duke::data::kFinaleFinalLines[0].col == 8
               && std::strcmp(duke::data::kFinaleFinalLines[0].text,
                              "     TO BE CONTINUED     ") == 0
               && duke::data::kFinaleFinalLines[12].row == 0x12);
    expect("finale window/prompt geometry",
           duke::data::kFinaleWindowTopRow == 9
               && duke::data::kFinaleWindowRows == 2
               && duke::data::kFinaleBadguyPage == 0
               && duke::data::kFinaleDukePage == 0x0a
               && duke::data::kFinalePromptRow == 0x16
               && duke::data::kFinaleBadguyPromptCol == 0x18
               && duke::data::kFinaleDukePromptCol == 0x22
               && duke::data::kFinaleFinalPage == 7
               && duke::data::kFinaleFinalTopRow == 2
               && duke::data::kFinaleFinalRows == 7
               && duke::data::kFinaleFinalPromptCol == 0x1f
               && duke::data::kFinaleFinalPromptRow == 0x12
               && duke::data::kFinaleOrderingPromptCol == 0x27
               && duke::data::kFinaleOrderingPromptRow == 0x18);

    // --- END.DN1 resource -----------------------------------------------------
    try {
        duke::loaders::ResourceDir res(res_dir, duke::loaders::Episode::One);
        const duke::loaders::ScreenImage end = res.load_screen("end");
        bool ink = false;
        for (uint8_t p : end.pixels)
            ink = ink || p != 0;
        expect("end.dnx: 320x200, has an image", ink);
    } catch (const std::exception& e) {
        expect(e.what(), false);
    }

    // --- branch ds:0xB9DC != 0 (with the END.DN1 splash) ------------------------
    duke::game::Finale f;
    auto settle = [&](duke::game::Finale& x) {
        for (int i = 0; i < 64 && x.fading(); ++i)
            x.update(0, false, 0, false);
    };

    f.start(/*with_tiles=*/true, /*cancel=*/false);
    expect("start: InitialFadeOut on the game frame",
           f.stage() == Stage::InitialFadeOut && f.under_game() && f.fading());
    f.update(0, false, 0, false);
    expect("sub_20a89: first fade out step — mask 0x000F",
           f.palette_mask() == 0x000F);
    settle(f);
    expect("after the fade: the End splash, the sprite animation",
           f.stage() == Stage::Splash && f.phase() == Phase::SplashAnim
               && f.palette_mask() == 0);
    f.update(0, false, 0, false);
    expect("splash animation: 1st sprite", f.sprite_steps() == 1);
    for (int i = 0; i < 200 && f.phase() != Phase::Idle; ++i)
        f.update(0, false, 0, false);
    expect("three sub_10424 cycles: 107 sprites (52+50+5)",
           f.phase() == Phase::Idle && f.sprite_steps() == 107);

    f.update(0x39, false, 0x39, false); // key -> scene
    expect("key on the splash: fade out to badguy.dnx", f.fading());
    settle(f);
    expect("badguy.dnx: waiting for release",
           f.stage() == Stage::Badguy1 && f.phase() == Phase::WaitRelease
               && f.prompt_frame() < 0);
    f.update(0, false, 0, false);
    expect("without release the stage does not change", f.stage() == Stage::Badguy1);
    f.update(0, true, 0, false);
    expect("release -> sub_24c14, prompt (192,176)",
           f.stage() == Stage::BadguyDialog1 && f.prompt_frame() == 0
               && f.prompt_x() == 192 && f.prompt_y() == 176);
    f.update(0, false, 0, false);
    expect("sub_23150 prompt: animation 0 -> 1", f.prompt_frame() == 1);
    f.update(0x1c, false, 0x1c, false);
    expect("key: final frame 0x37A0 + fade out",
           f.prompt_frame() == 4 && f.fading());
    settle(f);
    expect("duke.dnx (Duke1)", f.stage() == Stage::Duke1);
    f.update(0, true, 0, false);
    expect("sub_24c74: prompt (272,176)",
           f.stage() == Stage::DukeDialog1 && f.prompt_x() == 272
               && f.prompt_y() == 176);

    f.update(0x1c, false, 0x1c, false);
    settle(f);
    expect("badguy.dnx (Badguy2)", f.stage() == Stage::Badguy2);
    f.update(0, true, 0, false);
    expect("sub_24cd5: BadguyDialog2, prompt (192,176)",
           f.stage() == Stage::BadguyDialog2 && f.prompt_x() == 192
               && f.prompt_y() == 176);

    f.update(0x1c, false, 0x1c, false);
    settle(f);
    expect("duke.dnx (Duke2)", f.stage() == Stage::Duke2);
    f.update(0, true, 0, false);
    expect("sub_24d24: DukeDialog2, prompt (272,176)",
           f.stage() == Stage::DukeDialog2 && f.prompt_x() == 272
               && f.prompt_y() == 176);

    f.update(0x1c, false, 0x1c, false);
    settle(f);
    expect("sub_24e0b: TO BE CONTINUED + sound 0x2c",
           f.stage() == Stage::ToBeContinued && f.take_sound_request() == 0x2c);
    f.update(0, true, 0, false);
    expect("TO BE CONTINUED: prompt (248,144)",
           f.phase() == Phase::Prompt && f.prompt_x() == 248
               && f.prompt_y() == 144);
    f.update(0x1c, false, 0x1c, false);
    for (int i = 0; i < 8 && f.stage() != Stage::WaitKeyNotO; ++i)
        f.update(0, false, 0x1c, false);
    expect("sub_248c1: WaitKeyNotO (the screen is extinguished)",
           f.stage() == Stage::WaitKeyNotO && f.palette_mask() == 0xFFFF);
    f.update(0, false, 0x1c, false);
    expect("sub_248c1: key != 0x18 -> Ordering1 fade in",
           f.stage() == Stage::Ordering1 && f.fading());
    settle(f);
    expect("sub_20bd4: Ordering1 + prompt (312,192)",
           f.stage() == Stage::Ordering1 && f.phase() == Phase::Prompt
               && f.prompt_x() == 312 && f.prompt_y() == 192);
    f.update(0x1c, false, 0x1c, false);
    expect("Ordering1 -> Ordering2 without fade",
           f.stage() == Stage::Ordering2 && !f.fading());
    f.update(0, false, 0, false);
    expect("sub_20d71: waiting for release",
           f.phase() == Phase::WaitRelease);
    f.update(0, true, 0, false);
    expect("Ordering2: the first sub_23150 prompt",
           f.phase() == Phase::Ordering2Prompt1 && f.prompt_frame() == 0);
    f.update(0x1c, false, 0x1c, false);
    expect("Ordering2: the second sub_23150 prompt",
           f.phase() == Phase::Ordering2Prompt2 && f.prompt_frame() == 0);
    const bool done = f.update(0x1c, false, 0x1c, false);
    expect("Ordering2 -> Done (then end_session)", done && f.done());

    // --- branch ds:0xB9DC == 0 (without the splash) --------------------------------
    duke::game::Finale g;
    g.start(/*with_tiles=*/false, /*cancel=*/false);
    expect("no-boss branch: NoTilesWait on the game frame",
           g.stage() == Stage::NoTilesWait && g.under_game() && !g.fading());
    for (int i = 0; i < 80 && !g.fading(); ++i)
        g.update(0, false, 0, false);
    settle(g);
    expect("sub_23e48: duke.dnx (NoTilesDuke)", g.stage() == Stage::NoTilesDuke);
    g.update(0, true, 0, false);
    expect("sub_24d85: \"I won it all\", prompt (272,176)",
           g.stage() == Stage::NoTilesDialog && g.prompt_x() == 272
               && g.prompt_y() == 176);
    g.update(0x1c, false, 0x1c, false);
    settle(g);
    expect("after \"I won it all\" -> TO BE CONTINUED",
           g.stage() == Stage::ToBeContinued);

    std::printf("[finale] check done, errors=%d\n", errors);
    return errors == 0 ? 0 : 2;
}

// (sub_1f664 loc_1fd28 -> sub_1ed50) and the score/lives preservation.
int run_m9_check(const std::string& res_dir)
{
    using duke::game::NameEntry;
    int errors = 0;
    const auto expect = [&](const char* what, bool ok) {
        if (!ok) {
            std::fprintf(stderr, "[m9] FAIL: %s\n", what);
            ++errors;
        } else {
            std::printf("[m9] ok: %s\n", what);
        }
    };

    // --- sub_11298: row search (the first 8) and the shift insert ------------
    duke::loaders::HighScores hs = duke::loaders::default_highscores();
    expect("qualify 50000 -> 0", duke::game::scores_qualify_index(hs, 50000) == 0);
    expect("qualify 40000 (equality) -> 1",
           duke::game::scores_qualify_index(hs, 40000) == 1);
    expect("qualify 39999 -> 1", duke::game::scores_qualify_index(hs, 39999) == 1);
    expect("qualify 30000 -> 2", duke::game::scores_qualify_index(hs, 30000) == 2);
    expect("qualify 499 -> 5 (empty row 5)", duke::game::scores_qualify_index(hs, 499) == 5);
    expect("qualify 0 -> -1", duke::game::scores_qualify_index(hs, 0) == -1);
    duke::game::scores_insert(hs, 1, 35000, "DUKE");
    expect("insert: row1 = DUKE 35000",
           hs.entries[1].score == 35000 && hs.entries[1].name == "DUKE");
    expect("insert: row0 = TODD 40000",
           hs.entries[0].score == 40000 && hs.entries[0].name == "TODD");
    expect("insert: row2 = SCOTT 30000 (shift down)",
           hs.entries[2].score == 30000 && hs.entries[2].name == "SCOTT");
    expect("insert: row5 = JOHN 500 (shift down)",
           hs.entries[5].score == 500 && hs.entries[5].name == "JOHN");
    expect("insert: row9 empty (the table tail)",
           hs.entries[9].score == 0 && hs.entries[9].name.empty());

    // --- sub_111e4: name entry ---------------------------------------------
    expect("char 0x10 = Q", duke::game::name_entry_char(0x10) == 'Q');
    expect("char 0x1E = A", duke::game::name_entry_char(0x1E) == 'A');
    expect("char 0x2C = Z", duke::game::name_entry_char(0x2C) == 'Z');
    expect("char 0x32 = M", duke::game::name_entry_char(0x32) == 'M');
    expect("char 0x39 = space", duke::game::name_entry_char(0x39) == ' ');
    expect("char 0x1C (Enter) is not a character", duke::game::name_entry_char(0x1C) == 0);
    NameEntry e;
    for (uint8_t sc : {uint8_t(0x20), uint8_t(0x16), uint8_t(0x25), uint8_t(0x12)})
        duke::game::name_entry_key(e, sc); // D U K E
    expect("entering DUKE", e.name == "DUKE");
    duke::game::name_entry_key(e, 0x0E); // Backspace
    expect("backspace -> DUK", e.name == "DUK");
    for (int i = 0; i < 20; ++i)
        duke::game::name_entry_key(e, 0x1F); // S
    expect("10-character limit (11-byte buffer)",
           e.name.size() == size_t(duke::data::kNameMaxLen));
    const bool done = duke::game::name_entry_key(e, 0x1C); // ENTER
    expect("ENTER finishes the entry", done && e.pressed);

    // M13: name entry with the gamepad: DPAD cycles the pending letter,
    // SELECT appends it, B deletes the last character, A finishes.
    {
        using duke::platform::GamepadState;
        duke::game::NameEntry pad;
        GamepadState gp;
        gp.down = true; // the pending letter: 'B'
        duke::game::name_entry_pad(pad, gp);
        gp = GamepadState{};
        gp.up = true; // back to 'A'
        duke::game::name_entry_pad(pad, gp);
        gp = GamepadState{};
        gp.select = true; // append the pending letter
        duke::game::name_entry_pad(pad, gp);
        gp = GamepadState{};
        gp.select = true;
        duke::game::name_entry_pad(pad, gp);
        expect("pad name entry: SELECT appends the pending letter",
               pad.name == "AA");
        gp = GamepadState{};
        gp.b = true; // delete the last character
        duke::game::name_entry_pad(pad, gp);
        expect("pad name entry: B deletes the last character", pad.name == "A");
        gp = GamepadState{};
        gp.a = true; // finish (as ENTER)
        const bool pad_done = duke::game::name_entry_pad(pad, gp);
        expect("pad name entry: A finishes the entry", pad_done && pad.pressed);
    }

    // --- M9: level transitions (sub_1f664 loc_1fd28 -> sub_1ed50) -------------
    duke::loaders::ResourceDir res(res_dir, duke::loaders::Episode::One);
    WorldState s;
    std::array<duke::loaders::SpriteSet, 2> bd{};
    duke::game::load_level(res, 1, s, bd);
    s.score = 12345;
    s.timers.hud_counter = 7;
    s.death_anim = 0x1e;
    s.spawn.g0436 = 1;
    // The persistent upgrades of the episode (boots, grappling hook,
    // robohand, firepower) and the temporary quest items (the access card
    // and the keys) around the transition.
    s.player.jump_row = 1;
    s.player.power = 1;
    s.spawn.gcc82 = 1;
    s.tables.by_base(0xCB6D).set_count(3);
    s.spawn.gb3d4 = 1;  // the access card in the inventory
    s.spawn.g554f = 1;  // the red key
    s.spawn.g5552 = 1;  // the purple key
    const bool ok1 = duke::game::load_next_level(res, s, bd);
    expect("transition 1 -> 2 (stage 0 -> 1)",
           ok1 && s.level.number == 2 && s.level_stage == 1);
    expect("score and lives preserved (sub_1ed50)",
           s.score == 12345 && s.timers.hud_counter == 7);
    expect("the transition/death flags are cleared",
           s.spawn.g0436 == 0 && s.death_anim == 0);
    expect("the persistent upgrades survive the transition (sub_1ed50 keeps "
           "ds:0x798A/0xA0F8/0xCC82/0xC295)",
           s.player.jump_row == 1 && s.player.power == 1
               && s.spawn.gcc82 == 1
               && s.tables.by_base(0xCB6D).count() == 3);
    expect("the temporary quest items are cleared by the transition (sub_1ed50)",
           s.spawn.gb3d4 == 0 && s.spawn.g554f == 0 && s.spawn.g5552 == 0);
    int transitions = 0;
    bool seq_ok = true;
    while (duke::game::load_next_level(res, s, bd)) {
        ++transitions;
        seq_ok = seq_ok
            && s.level.number
                   == duke::game::level_number_for_stage(s.level_stage);
    }
    // The first transition (stage 0 -> 1) is done before the loop, the loop — the other 19.
    expect("stages 0..20 (worldalc — the last, stage 20)",
           transitions + 1 == duke::data::kFinalStage
               && s.level_stage == duke::data::kFinalStage
               && s.level.number == 12);
    expect("table ds:0x03A4: hallway worldal2 on odd stages",
           seq_ok);
    expect("no transition after the last stage",
           !duke::game::load_next_level(res, s, bd) && s.level.number == 12);

    // --- death: health spend (4ED4), the freeze on the animation (03A1) --------
    duke::game::load_level(res, 1, s, bd);
    s.keys = InputState{};
    s.timers.hud_counter = 1;
    s.death_anim = 0;
    s.player.hit = 1;
    s.player.blink_timer = 0;
    duke::game::player::update(s);
    // The death frame (sub_12165) immediately decrements the invulnerability timer: 0x15 -> 0x14.
    expect("a hit spends health 1 -> 0 (sub_127e7 loc_13201)",
           s.timers.hud_counter == 0 && s.player.hit == 0
               && s.player.blink_timer == 0x14);

    // With the death animation running (ds:0x03A1 != 0) the player is "dead": a hit
    // does not spend health (otherwise 0 -> 0xFFFF), physics/input are skipped.
    s.timers.hud_counter = 0;
    s.death_anim = 5;
    s.player.hit = 1;
    s.player.blink_timer = 0;
    const uint16_t frozen_x = s.player.screen_x;
    s.keys.left = true;
    s.keys.right = true;
    duke::game::player::update(s);
    expect("death animation: health does not go to 0xFFFF",
           s.timers.hud_counter == 0 && s.death_anim == 5);
    expect("death animation: the player does not move", s.player.screen_x == frozen_x);

    // sub_1137e (hud_on_death) resets ds:0x03A1 to 0.
    s.death_anim = 7;
    duke::game::hooks::hud_on_death(s);
    expect("sub_1137e resets ds:0x03A1", s.death_anim == 0);

    std::printf("[m9] check done, errors=%d\n", errors);
    return errors == 0 ? 0 : 2;
}

// M10: the persisted part of WorldState as a byte vector (the fields written
// by save::serialize) — the save round-trip and the determinism checks.
std::vector<uint8_t> save_digest(const duke::world::WorldState& s)
{
    std::vector<uint8_t> d;
    const auto u8 = [&](uint8_t v) { d.push_back(v); };
    const auto u16 = [&](uint16_t v) {
        d.push_back(uint8_t(v & 0xFF));
        d.push_back(uint8_t((v >> 8) & 0xFF));
    };
    const auto u32 = [&](uint32_t v) {
        u16(uint16_t(v & 0xFFFF));
        u16(uint16_t((v >> 16) & 0xFFFF));
    };

    const duke::world::PlayerState& p = s.player;
    u16(p.screen_x); u16(p.screen_y);
    u8(p.dir); u8(p.anim); u8(p.climbing); u8(p.on_ground); u8(p.in_air);
    u8(p.jump_frame); u8(p.grounded); u8(p.jump_timer); u8(p.blink_timer);
    u8(p.hit);
    u16(p.effect); u16(p.effect_timer); u8(p.jump_held); u8(p.fire_held);
    u16(p.power); u16(p.jump_row);

    u16(s.camera.x); u16(s.camera.y);
    u16(s.timers.hud_counter); u16(s.timers.anim_phase);
    u16(s.timers.frame_delay); u16(s.timers.render_flags);
    u16(s.timers.render_flags2);
    u32(s.score);
    u16(s.death_anim); u16(s.lift_flag); u16(s.death_timer);
    u16(s.tile_update_flag); u16(s.shoot_lock); u16(s.far_handlers_dirty);
    u8(s.level_start_found ? 1 : 0);
    u16(s.hint_mode); u16(s.sound_on);

    duke::world::SpawnGlobals sg = s.spawn;
    sg.sound_finished_seen = 0; // the internal counter, not a part of the state
    const auto* sb = reinterpret_cast<const uint8_t*>(&sg);
    d.insert(d.end(), sb, sb + sizeof(sg));

    u32(static_cast<uint32_t>(s.level.number));
    u32(static_cast<uint32_t>(s.level_stage));
    for (uint16_t cell : s.level.cells.cells)
        u16(cell);
    for (const duke::world::EntityTable& t : s.tables.all()) {
        u16(t.base());
        u8(t.stride());
        u16(t.count());
        const size_t n = size_t(t.count()) * size_t(t.stride());
        if (n <= t.raw().size())
            d.insert(d.end(), t.raw().begin(), t.raw().begin() + n);
        else
            d.insert(d.end(), n, uint8_t(0));
    }
    return d;
}

// M10: save/load (saved?.dn1): slot names (sub_10ac1/sub_22a7d),
// the slot number selection (sub_10cc1/sub_10a96), the WorldState round-trip
// (serialize/deserialize + the slot file), restore_slot with the map/tables/
// flags, the reset of the hint flags when hint mode is off.
int run_m10_check(const std::string& res_dir)
{
    using duke::game::save::kSlotTemp;
    int errors = 0;
    const auto expect = [&](const char* what, bool ok) {
        if (!ok) {
            std::fprintf(stderr, "[m10] FAIL: %s\n", what);
            ++errors;
        } else {
            std::printf("[m10] ok: %s\n", what);
        }
    };

    // --- sub_10ac1/sub_22a7d: the slot file name "saved .dn1" (ds:0x0722) ------
    expect("slot '1' -> saved1.dn1",
           duke::game::save::slot_file_name('1', ".dn1") == "saved1.dn1");
    expect("slot '9' -> saved9.dn1",
           duke::game::save::slot_file_name('9', ".dn1") == "saved9.dn1");
    expect("slot 'T' -> savedT.dn1",
           duke::game::save::slot_file_name(kSlotTemp, ".dn1") == "savedT.dn1");
    expect("episode 2: saved1.dn2",
           duke::game::save::slot_file_name('1', ".dn2") == "saved1.dn2");

    // --- sub_10cc1/sub_10a96: scan codes 0x02..0x0a -> '1'..'9' -------------
    char slot = 0;
    expect("sc 0x02 -> '1'",
           duke::game::save::slot_from_scancode(0x02, slot) && slot == '1');
    expect("sc 0x06 -> '5'",
           duke::game::save::slot_from_scancode(0x06, slot) && slot == '5');
    expect("sc 0x0a -> '9'",
           duke::game::save::slot_from_scancode(0x0a, slot) && slot == '9');
    expect("sc 0x01/0x0b/0x1c are not digits",
           !duke::game::save::slot_from_scancode(0x01, slot)
               && !duke::game::save::slot_from_scancode(0x0b, slot)
               && !duke::game::save::slot_from_scancode(0x1c, slot));

    // --- preparing the state on level 5 (stage 4) and the round-trip ------------
    duke::loaders::ResourceDir res(res_dir, duke::loaders::Episode::One);
    duke::world::WorldState s;
    std::array<duke::loaders::SpriteSet, 2> bd{};
    duke::game::load_level(res, 5, s, bd);
    s.player.screen_x = 0x37;
    s.player.screen_y = 0x55;
    s.player.dir = 0;
    s.player.anim = 3;
    s.player.jump_row = 1;
    s.player.power = 1;
    s.player.blink_timer = 7;
    s.camera.x = 0x42;
    s.camera.y = 0x180;
    s.timers.hud_counter = 4;
    s.timers.anim_phase = 0x40;
    s.score = 0x12345678u;
    s.level_stage = 5;
    s.hint_mode = 1;
    s.sound_on = 0;
    s.spawn.g5553 = 1;
    s.spawn.g68f7 = 1;
    s.spawn.gcc82 = 1;
    // The temporary quest items of the level and the weapon upgrade.
    s.spawn.gb3d4 = 1;  // the access card in the inventory (ds:0xB3D4)
    s.spawn.g554f = 1;  // the red key (ds:0x554F)
    s.spawn.g5552 = 1;  // the purple key (ds:0x5552)
    s.tables.by_base(0xCB6D).set_count(3); // the firepower 1 -> 3 (ds:0xC295)
    s.level.cells.cells[123] = 0x0ABC; // the modified map cell

    uint16_t probe_base = 0;
    for (const auto& t : s.tables.all()) {
        if (t.count() > 0) {
            probe_base = t.base();
            break;
        }
    }
    expect("there is a filled record in the level tables", probe_base != 0);
    if (probe_base)
        s.tables.by_base(probe_base).set_rec16(0, 0, 0x5371);

    // --- the WorldState round-trip (v2 format, docs/plans/ingame-saves.md) -----
    const std::vector<uint8_t> data = duke::game::save::serialize(
        s, duke::loaders::Episode::One, duke::game::save::SaveKind::MidLevel);
    duke::game::save::SaveHeader hdr;
    duke::world::WorldState r;
    expect("deserialize ok", duke::game::save::deserialize(data, hdr, r));
    expect("the header: episode/level/stage/kind",
           hdr.version == duke::game::save::kFormatVersion
               && hdr.episode == duke::loaders::Episode::One
               && hdr.level == 5 && hdr.stage == 5
               && hdr.kind == duke::game::save::SaveKind::MidLevel);
    expect("level/stage", r.level.number == 5 && r.level_stage == 5);
    expect("player: position/animation/upgrades",
           r.player.screen_x == 0x37 && r.player.screen_y == 0x55
               && r.player.dir == 0 && r.player.anim == 3
               && r.player.jump_row == 1 && r.player.power == 1
               && r.player.blink_timer == 7);
    expect("camera/timers/score",
           r.camera.x == 0x42 && r.camera.y == 0x180
               && r.timers.hud_counter == 4 && r.timers.anim_phase == 0x40
               && r.score == 0x12345678u);
    expect("flags/hint mode/sound",
           r.hint_mode == 1 && r.sound_on == 0 && r.spawn.g5553 == 1
               && r.spawn.g68f7 == 1 && r.spawn.gcc82 == 1);
    expect("SpawnGlobals round-trip",
           std::memcmp(&r.spawn, &s.spawn, sizeof(s.spawn)) == 0);
    // The persistent upgrades and the temporary quest items are in the save:
    // the jumpsuit/hook/robohand/firepower and the access card + the keys.
    expect("the persistent upgrades in the save (boots/hook/robohand/firepower)",
           r.player.jump_row == 1 && r.player.power == 1
               && r.spawn.gcc82 == 1
               && r.tables.by_base(0xCB6D).count() == 3);
    expect("the temporary quest items in the save (access card + keys)",
           r.spawn.gb3d4 == 1 && r.spawn.g554f == 1 && r.spawn.g5552 == 1);
    expect("level map round-trip", r.level.cells.cells[123] == 0x0ABC);
    expect("entity table round-trip",
           probe_base != 0
               && r.tables.by_base(probe_base).count()
                      == s.tables.by_base(probe_base).count()
               && r.tables.by_base(probe_base).rec16(0, 0) == 0x5371);
    // v2: the episode is an output of the reader (not a filter compared with
    // the session episode); the snapshot kind is stored in the header.
    {
        const std::vector<uint8_t> ep2 = duke::game::save::serialize(
            s, duke::loaders::Episode::Two, duke::game::save::SaveKind::Hallway);
        duke::game::save::SaveHeader h2;
        duke::world::WorldState r2;
        expect("episode 2: the header carries the episode and the kind",
               duke::game::save::deserialize(ep2, h2, r2)
                   && h2.episode == duke::loaders::Episode::Two
                   && h2.kind == duke::game::save::SaveKind::Hallway
                   && r2.level.number == 5 && r2.timers.hud_counter == 4);
    }
    expect("a corrupt file is rejected",
           !duke::game::save::deserialize(std::vector<uint8_t>{'D', 'K', 'S', 'V'}, hdr, r));
    {
        // v2: a truncated body, a broken CRC32 and a version 1 file are rejected.
        std::vector<uint8_t> cut(data.begin(), data.end() - 16);
        std::vector<uint8_t> bad = data;
        bad[bad.size() - 1] ^= 0xFF;
        std::vector<uint8_t> v1 = data;
        v1[4] = 1; // the version field
        duke::game::save::SaveHeader hx;
        duke::world::WorldState rx;
        expect("a truncated file / a broken CRC32 / v1 are rejected",
               !duke::game::save::deserialize(cut, hx, rx)
                   && !duke::game::save::deserialize(bad, hx, rx)
                   && !duke::game::save::deserialize(v1, hx, rx));
    }

    // --- the slot file + restore_slot ------------------------------------------
    expect("write_slot('7') ok",
           duke::game::save::write_slot(res.dir(), '7', duke::loaders::Episode::One,
                                        s, duke::game::save::SaveKind::MidLevel));
    duke::world::WorldState restored;
    std::array<duke::loaders::SpriteSet, 2> rbd{};
    duke::game::save::SaveHeader rhdr;
    expect("restore_slot('7') ok",
           duke::game::save::restore_slot(res, '7', restored, rbd, rhdr));
    expect("restore: episode/level/stage/score/health",
           rhdr.episode == duke::loaders::Episode::One
               && rhdr.kind == duke::game::save::SaveKind::MidLevel
               && restored.level.number == 5 && restored.level_stage == 5
               && restored.score == 0x12345678u && restored.timers.hud_counter == 4);
    expect("restore: position/camera",
           restored.player.screen_x == 0x37 && restored.camera.x == 0x42
               && restored.camera.y == 0x180);
    expect("restore: map and table",
           restored.level.cells.cells[123] == 0x0ABC
               && probe_base != 0
               && restored.tables.by_base(probe_base).rec16(0, 0) == 0x5371);
    expect("restore: backdrops loaded",
           rbd[0].count > 0 && rbd[1].count > 0);

    // sub_22a7d: with hint mode off (ds:0x0B46 = 0) the 12 hint flags
    // are cleared even if the file had ones.
    {
        duke::world::WorldState nohint = s;
        nohint.hint_mode = 0;
        duke::game::save::write_slot(res.dir(), '8', duke::loaders::Episode::One,
                                     nohint, duke::game::save::SaveKind::MidLevel);
        duke::world::WorldState out2;
        std::array<duke::loaders::SpriteSet, 2> bd2{};
        duke::game::save::SaveHeader h2;
        const bool ok2 = duke::game::save::restore_slot(res, '8', out2, bd2, h2);
        expect("hint mode off on restore -> 12 flags 0",
               ok2 && out2.hint_mode == 0 && out2.spawn.g5a11 == 0
                   && out2.spawn.g5553 == 0 && out2.spawn.g68f7 == 0);
    }
    {
        // No slot file -> restore_slot false ("Game not found!!").
        duke::world::WorldState out3;
        std::array<duke::loaders::SpriteSet, 2> bd3{};
        duke::game::save::SaveHeader h3;
        expect("a missing slot -> false",
               !duke::game::save::restore_slot(res, '9', out3, bd3, h3));
    }

    // --- a mid-level snapshot: the state after real frames (the remake feature) --
    {
        duke::loaders::ResourceDir resl(res_dir, duke::loaders::Episode::One);
        duke::world::WorldState live;
        std::array<duke::loaders::SpriteSet, 2> lbd{};
        // The stage ds:0x03A4 table: the stage 4 -> the level 4 (worldal4), the
        // even stage — a main level (the odd stages are the common hallway).
        expect("stage 4 (the main level worldal4) loads",
               duke::game::load_stage(resl, 4, live, lbd) && live.level.loaded);

        // The headless frame (camera::follow_vertical -> player::update ->
        // objects::update_post_logic, as in the --scenario runner).
        const auto step = [](duke::world::WorldState& st, bool right, bool jump) {
            duke::world::InputState k;
            k.right = right;
            k.jump = jump;
            st.keys = k;
            st.sounds.clear();
            st.render.clear_commands();
            duke::game::camera::follow_vertical(st);
            duke::game::player::update(st);
            duke::game::objects::update_post_logic(st);
        };

        // 60 frames: running right with a jump; the map/tables/objects change.
        for (int f = 0; f < 60; ++f)
            step(live, /*right=*/true, /*jump=*/(f % 20) == 15);

        const std::vector<uint8_t> snap_digest = save_digest(live);
        const bool wrote = duke::game::save::write_slot(
            resl.dir(), '4', duke::loaders::Episode::One, live,
            duke::game::save::SaveKind::MidLevel);
        expect("the mid-level slot is written", wrote);
        duke::game::save::SaveHeader mh;
        expect("the mid-level header: episode/level/stage/kind",
               duke::game::save::read_header(
                   resl.dir()
                       / duke::game::save::slot_file_name('4', duke::loaders::Episode::One),
                   mh)
                   && mh.episode == duke::loaders::Episode::One && mh.level == 4
                   && mh.stage == 4
                   && mh.kind == duke::game::save::SaveKind::MidLevel);

        // Continue the live state for 60 more frames...
        for (int f = 0; f < 60; ++f)
            step(live, /*right=*/true, /*jump=*/(f % 20) == 15);
        const std::vector<uint8_t> live_after = save_digest(live);

        // ...then restore the snapshot and replay the same 60 frames.
        duke::world::WorldState loaded;
        std::array<duke::loaders::SpriteSet, 2> lrbd{};
        duke::game::save::SaveHeader lh;
        const bool restored =
            duke::game::save::restore_slot(resl, '4', loaded, lrbd, lh);
        expect("the mid-level slot restores",
               restored && lh.kind == duke::game::save::SaveKind::MidLevel
                   && loaded.level.number == 4 && loaded.level_stage == 4);
        expect("the restored state is equal to the snapshot",
               restored && save_digest(loaded) == snap_digest);
        expect("the restored backdrops are loaded", lrbd[0].count > 0 && lrbd[1].count > 0);

        // restore_slot resets the session modes and the transient state
        // (the demo buffers themselves stay with the session).
        {
            duke::world::WorldState into;
            into.demo.record_mode = 1;
            into.demo.play_mode = 2;
            into.demo.cursor = 7;
            into.demo.limit_a = 0x1234;
            into.keys.right = true;
            into.sounds.push(0x0a);
            into.secret_requests.push(1);
            std::array<duke::loaders::SpriteSet, 2> bd4{};
            duke::game::save::SaveHeader h4;
            const bool ok4 = duke::game::save::restore_slot(resl, '4', into, bd4, h4);
            expect("restore: demo modes reset, keys/sounds/requests cleared",
                   ok4 && into.demo.record_mode == 0 && into.demo.play_mode == 0
                       && into.demo.cursor == 0 && into.demo.limit_a == 0x1234
                       && !into.keys.right && into.sounds.count == 0
                       && into.secret_requests.count == 0);
        }

        for (int f = 0; f < 60; ++f)
            step(loaded, /*right=*/true, /*jump=*/(f % 20) == 15);
        expect("the replayed frames match the live run (determinism)",
               save_digest(loaded) == live_after);
    }

    std::error_code ec;
    std::filesystem::remove(
        res.dir() / duke::game::save::slot_file_name('7', duke::loaders::Episode::One), ec);
    std::filesystem::remove(
        res.dir() / duke::game::save::slot_file_name('8', duke::loaders::Episode::One), ec);
    std::filesystem::remove(
        res.dir() / duke::game::save::slot_file_name('4', duke::loaders::Episode::One), ec);

    // --- sub_219d0/sub_20685: hint mode and the 12 hint flags ---------------
    {
        duke::world::WorldState h;
        duke::world::set_hint_mode(h, true);
        expect("hint mode ON -> 12 flags = 1",
               h.hint_mode == 1 && h.spawn.g5a11 == 1 && h.spawn.g5c6b == 1
                   && h.spawn.g5554 == 1 && h.spawn.g637e == 1
                   && h.spawn.g5ec8 == 1 && h.spawn.g555a == 1
                   && h.spawn.g555b == 1 && h.spawn.g68f7 == 1
                   && h.spawn.g555c == 1 && h.spawn.g5553 == 1
                   && h.spawn.g5555 == 1 && h.spawn.g5c6a == 1);
        duke::world::set_hint_mode(h, false);
        expect("hint mode OFF -> 12 flags = 0",
               h.hint_mode == 0 && h.spawn.g5a11 == 0 && h.spawn.g5c6a == 0
                   && h.spawn.g68f7 == 0);
    }

    std::printf("[m10] check done, errors=%d\n", errors);
    return errors == 0 ? 0 : 2;
}

// M11: demo modes (format [uint16 limit][0x4268 buffer], load/write
// USERDEMO/MY_DEMO, record/playback, demo B stage) and the high scores
// (HIGHS.DNx: the sub_226fb format "%lu" + "%s\n", write/read, round-trip).
int run_m11_check(const std::string& res_dir)
{
    using namespace duke::loaders;
    using duke::game::demo::kDemoBStage;
    using duke::game::demo::kDemoMax;
    using duke::game::demo::kDemoMaxRec;
    using duke::game::demo::save_buffers;
    using duke::game::demo::start_playback;
    using duke::game::demo::start_recording;
    using duke::game::demo::step;

    int errors = 0;
    const auto expect = [&](const char* what, bool ok) {
        if (!ok) {
            std::fprintf(stderr, "[m11] FAIL: %s\n", what);
            ++errors;
        } else {
            std::printf("[m11] ok: %s\n", what);
        }
    };

    // --- file format: [uint16 limit][0x4268 buffer] (sub_1e7e1/sub_1e859) ----
    {
        std::vector<uint8_t> raw(kDemoFileSize, 0);
        raw[0] = 12; // limit = 12 bytes = 2 frames
        raw[1] = 0;
        raw[2 + 0] = 1; // frame 0: up
        raw[2 + 3] = 1; // frame 0: right
        raw[2 + 6 + 4] = 1; // frame 1: fire
        raw[2 + 6 + 5] = 1; // frame 1: jump
        const Demo d = parse_demo(raw.data(), raw.size(), "synthetic");
        expect("format: limit=12 -> 2 frames", d.limit == 12 && d.frames.size() == 2);
        expect("format: frame 0 up+right",
               d.frames.size() == 2 && d.frames[0].up == 1 && d.frames[0].right == 1
                   && d.frames[0].left == 0 && d.frames[0].down == 0);
        expect("format: frame 1 fire+jump",
               d.frames.size() == 2 && d.frames[1].fire == 1 && d.frames[1].jump == 1);

        const std::vector<uint8_t> out = serialize_demo(d, 12);
        expect("serialize: size 0x426A and the LE limit",
               out.size() == kDemoFileSize && out[0] == 12 && out[1] == 0);
        const Demo d2 = parse_demo(out.data(), out.size(), "roundtrip");
        expect("serialize/parse round-trip",
               d2.limit == 12 && d2.frames.size() == 2
                   && d2.frames[0].up == 1 && d2.frames[0].right == 1
                   && d2.frames[1].fire == 1 && d2.frames[1].jump == 1);
        const std::vector<uint8_t> cut = serialize_demo(d, 6);
        expect("serialize: the limit cuts the frames",
               cut[0] == 6 && parse_demo(cut.data(), cut.size()).frames.size() == 1);
    }

    // --- the original MY_DEMO.DN2 (16986 = the 0x425A limit, 2635 frames) -------
    const std::filesystem::path my_demo2 = find_file_opt(res_dir, "MY_DEMO.DN2");
    if (my_demo2.empty()) {
        std::printf("[m11] skip: MY_DEMO.DN2 not found in %s\n", res_dir.c_str());
    } else {
        const Demo real = load_demo(my_demo2);
        expect("MY_DEMO.DN2: limit=15810 (0x3DC2), 2635 frames",
               real.limit == 15810 && real.frames.size() == 2635);
        bool flags01 = true;
        size_t active = 0;
        for (const DemoFrame& f : real.frames) {
            flags01 = flags01 && f.up <= 1 && f.down <= 1 && f.left <= 1
                      && f.right <= 1 && f.fire <= 1 && f.jump <= 1;
            if (f.any())
                ++active;
        }
        expect("MY_DEMO.DN2: frame bytes 0/1 (alignment after the limit)",
               flags01 && active > 100);
        expect("MY_DEMO.DN2: the first frame is empty", !real.frames.empty() && !real.frames[0].any());
    }

    // --- demo::load_buffers: episode 2 (MY_DEMO.DN2) / episode 1 (no files) ---
    {
        ResourceDir res2(res_dir, Episode::Two);
        WorldState s;
        duke::game::demo::load_buffers(res2, s.demo);
        if (!my_demo2.empty()) {
            expect("load_buffers ep2: MY_DEMO -> B (c278=1, 040E/0410)",
                   s.demo.files_loaded && s.demo.limit_b == 15810
                       && s.demo.demo_b.frames.size() == 2635);
        }
        expect("load_buffers ep2: USERDEMO absent (530e=1, buffer A empty)",
               !s.demo.user_demo_loaded && s.demo.limit_a == 0
                   && s.demo.demo_a.frames.empty());

        ResourceDir res1(res_dir, Episode::One);
        WorldState s1;
        duke::game::demo::load_buffers(res1, s1.demo);
        expect("load_buffers ep1: no demo files (c278=0, 530e=1)",
               !s1.demo.files_loaded && !s1.demo.user_demo_loaded
                   && s1.demo.demo_a.frames.empty() && s1.demo.demo_b.frames.empty());
    }

    // --- record -> save_buffers -> load_buffers -> playback ----------------
    std::error_code ec;
    const std::filesystem::path tmp =
        std::filesystem::temp_directory_path(ec) / "duke_remake_m11_test";
    std::filesystem::remove_all(tmp, ec);
    std::filesystem::create_directories(tmp, ec);
    if (ec) {
        std::fprintf(stderr, "[m11] FAIL: cannot create temp dir %s\n",
                     tmp.string().c_str());
        ++errors;
    } else {
        ResourceDir tmp_res(tmp, Episode::Two);
        WorldState rec;

        start_recording(rec.demo, 1);
        for (int i = 0; i < 6; ++i) {
            rec.keys = InputState{};
            rec.keys.left = (i % 3 == 0);
            rec.keys.right = (i % 3 == 1);
            rec.keys.up = (i % 3 == 2);
            rec.keys.fire = (i == 5);
            step(rec);
        }
        // Stopping the A recording (sub_1f664 loc_1fcf5): limit_a = cursor.
        rec.demo.record_mode = 0;
        rec.demo.limit_a = rec.demo.cursor;
        expect("A recording: 6 frames, limit_a=36",
               rec.demo.demo_a.frames.size() == 6 && rec.demo.limit_a == 36);

        start_recording(rec.demo, 2);
        for (int i = 0; i < 4; ++i) {
            rec.keys = InputState{};
            rec.keys.jump = (i % 2 == 0);
            rec.keys.down = (i == 2);
            step(rec);
        }
        rec.demo.record_mode = 0;
        expect("B recording: 4 frames, limit_b=24",
               rec.demo.demo_b.frames.size() == 4 && rec.demo.limit_b == 24);

        expect("save_buffers ok", save_buffers(tmp_res, rec.demo));
        expect("USERDEMO/MY_DEMO files 0x426A bytes",
               std::filesystem::file_size(tmp / "userdemo.dn2", ec) == kDemoFileSize
                   && std::filesystem::file_size(tmp / "my_demo.dn2", ec) == kDemoFileSize);

        WorldState back;
        duke::game::demo::load_buffers(tmp_res, back.demo);
        expect("save/load: the limits and the frame count",
               back.demo.user_demo_loaded && back.demo.files_loaded
                   && back.demo.limit_a == 36 && back.demo.limit_b == 24
                   && back.demo.demo_a.frames.size() == 6
                   && back.demo.demo_b.frames.size() == 4);
        bool same_a = back.demo.demo_a.frames.size() == 6;
        for (size_t i = 0; same_a && i < 6; ++i) {
            const DemoFrame& x = rec.demo.demo_a.frames[i];
            const DemoFrame& y = back.demo.demo_a.frames[i];
            same_a = x.left == y.left && x.right == y.right && x.up == y.up
                     && x.down == y.down && x.fire == y.fire && x.jump == y.jump;
        }
        expect("save/load: the A frames match", same_a);

        // Playback of the recorded: the frame keys = the recorded ones (the live
        // input is overwritten), finishing after 6 frames (cursor >= limit).
        start_playback(back.demo, 1);
        expect("start_playback A: play_mode=1, cursor=0",
               back.demo.play_mode == 1 && back.demo.cursor == 0
                   && back.demo.record_mode == 0);
        bool play_ok = true;
        bool fin = false;
        size_t played = 0;
        for (int i = 0; i < 10 && !fin; ++i) {
            back.keys = InputState{};
            back.keys.down = true; // the live input must not get into the demo
            fin = step(back);
            if (played >= back.demo.demo_a.frames.size()) {
                play_ok = false;
            } else {
                const DemoFrame& f = back.demo.demo_a.frames[played];
                play_ok = play_ok && back.keys.left == (f.left != 0)
                          && back.keys.right == (f.right != 0)
                          && back.keys.up == (f.up != 0)
                          && back.keys.down == (f.down != 0)
                          && back.keys.fire == (f.fire != 0)
                          && back.keys.jump == (f.jump != 0);
            }
            ++played;
        }
        expect("A playback: 6 frames, the keys overwritten, the end by limit",
               fin && played == 6 && play_ok && back.demo.play_mode == 0);

        // B recording: the B playback (limit_b = 24 -> 4 frames).
        start_playback(back.demo, 2);
        int played_b = 0;
        bool fin_b = false;
        for (int i = 0; i < 10 && !fin_b; ++i) {
            back.keys = InputState{};
            fin_b = step(back);
            ++played_b;
        }
        expect("B playback: 4 frames and the finish",
               fin_b && played_b == 4 && back.demo.play_mode == 0);

        // The recording limits: A stops at 0x4259 (cursor 0x425A),
        // B updates the limit every frame (0x425A).
        WorldState lim;
        start_recording(lim.demo, 1);
        int steps = 0;
        while (lim.demo.record_mode == 1 && steps < 4000) {
            lim.keys = InputState{};
            step(lim);
            ++steps;
        }
        expect("A recording: stop at 0x4259, limit_a=0x425A",
               lim.demo.record_mode == 0 && lim.demo.cursor == kDemoMax
                   && lim.demo.limit_a == kDemoMax && kDemoMax == 0x425A
                   && kDemoMaxRec == 0x4259);

        std::filesystem::remove_all(tmp, ec);
    }

    // --- demo B stage: ds:0x03A4, 0x14 -> worldalc.dn1 (level 12) -----------
    expect("stage 0x14 (demo B) -> level 12 (worldalc)",
           kDemoBStage == 0x14
               && duke::game::level_number_for_stage(kDemoBStage) == 12);
    expect("the stage table: 0->1, 1->2, 3->2, 20->12, 21->0",
           duke::game::level_number_for_stage(0) == 1
               && duke::game::level_number_for_stage(1) == 2
               && duke::game::level_number_for_stage(3) == 2
               && duke::game::level_number_for_stage(20) == 12
               && duke::game::level_number_for_stage(21) == 0);

    // --- high scores: HIGHS.DNx (sub_226fb: "%lu" + "%s\n") ------------------------
    {
        const HighScores hs = default_highscores();
        const std::string text = serialize_highscores(hs);
        const std::string expected =
            "40000TODD\n30000SCOTT\n20000GEORGE\n10000AL\n500JOHN\n"
            "0\n0\n0\n0\n0\n";
        expect("HIGHS serialize: the original 10-record format", text == expected);

        const auto parsed = parse_highscores(text);
        expect("HIGHS parse: 10 records", parsed.has_value());
        bool round = parsed.has_value();
        for (int i = 0; round && i < kHighScoreCount; ++i) {
            round = parsed->entries[static_cast<size_t>(i)].score
                        == hs.entries[static_cast<size_t>(i)].score
                    && parsed->entries[static_cast<size_t>(i)].name
                        == hs.entries[static_cast<size_t>(i)].name;
        }
        expect("HIGHS serialize/parse round-trip", round);

        const auto legacy = parse_highscores("12345\nLEGACY\n");
        expect("HIGHS parse: the old two-line format",
               legacy.has_value() && legacy->entries[0].score == 12345
                   && legacy->entries[0].name == "LEGACY");

        const auto inline_name = parse_highscores("50000DUKE NUKEM\n");
        expect("HIGHS parse: a name with a space in the score line",
               inline_name.has_value() && inline_name->entries[0].score == 50000
                   && inline_name->entries[0].name == "DUKE NUKEM");

        expect("HIGHS parse: empty/garbage text -> nullopt",
               !parse_highscores("").has_value()
                   && !parse_highscores("not a score\n").has_value());

        // Writing/reading the file in a temp directory (HIGH S.DN2 via ResourceDir).
        const std::filesystem::path tmp2 =
            std::filesystem::temp_directory_path(ec) / "duke_remake_m11_hs";
        std::filesystem::remove_all(tmp2, ec);
        std::filesystem::create_directories(tmp2, ec);
        if (ec) {
            std::fprintf(stderr, "[m11] FAIL: cannot create temp dir %s\n",
                         tmp2.string().c_str());
            ++errors;
        } else {
            ResourceDir tmp_res(tmp2, Episode::Two);
            expect("save_highscores ok", tmp_res.save_highscores(hs));
            const HighScores loaded = tmp_res.load_highscores();
            bool ok = true;
            for (int i = 0; i < kHighScoreCount; ++i) {
                ok = ok && loaded.entries[static_cast<size_t>(i)].score
                               == hs.entries[static_cast<size_t>(i)].score
                           && loaded.entries[static_cast<size_t>(i)].name
                               == hs.entries[static_cast<size_t>(i)].name;
            }
            expect("HIGHS file: save/load round-trip", ok);

            // Inserting a high score with a name-space and overwriting the file.
            HighScores hs2 = default_highscores();
            duke::game::scores_insert(hs2, 0, 50000, "DUKE NUKEM");
            const bool saved2 = tmp_res.save_highscores(hs2);
            const HighScores loaded2 = tmp_res.load_highscores();
            expect("HIGHS: the DUKE NUKEM 50000 score via the file",
                   saved2 && loaded2.entries[0].score == 50000
                       && loaded2.entries[0].name == "DUKE NUKEM"
                       && loaded2.entries[1].name == "TODD");

            std::filesystem::remove_all(tmp2, ec);
        }
    }

    std::printf("[m11] check done, errors=%d\n", errors);
    return errors == 0 ? 0 : 2;
}

// M12: headless check of the episode 1 parity and the full cycle:
//   * all 12 levels of episode 1 and the drop-backdrop pairs;
//   * the stage table ds:0x03A4 (21 stages, the finale 0x14 -> worldalc);
//   * the secret screens (data/secret_texts.hpp): "Secret Tip" (sub_21778..
//     sub_223f9) and the stage notes (sub_1ba88), the request from the handlers
//     (WorldState::secret_requests — the frame-request queue);
//   * Instructions/KeyRemap (texts, geometry) and the key remap (KEYS.DNx);
//   * the full cycle without SDL: menu -> game start, the session end (score ->
//     name entry -> table -> HIGHS.DNx) -> the main menu.
int run_m12_check(const std::string& res_dir)
{
    using duke::data::SecretScreen;
    int errors = 0;
    const auto expect = [&](const char* what, bool ok) {
        if (!ok) {
            std::fprintf(stderr, "[m12] FAIL: %s\n", what);
            ++errors;
        } else {
            std::printf("[m12] ok: %s\n", what);
        }
    };

    // --- 1. All 12 levels of episode 1 and the drop-backdrop pairs ----------------------
    duke::loaders::ResourceDir res(res_dir, duke::loaders::Episode::One);
    int levels_ok = 0;
    int backdrops_ok = 0;
    for (int level = 1; level <= 12; ++level) {
        WorldState s;
        std::array<duke::loaders::SpriteSet, 2> bd{};
        if (duke::game::load_level(res, level, s, bd) && s.level.loaded
            && s.level.number == level)
            ++levels_ok;
        if (bd[0].count > 0 && bd[1].count > 0)
            ++backdrops_ok;
    }
    expect("the 12 levels of episode 1 load", levels_ok == 12);
    expect("the drop-backdrop pairs load for all 12 levels", backdrops_ok == 12);
    expect("21 stages (ds:0x02FA), the final one 0x14",
           duke::data::kStageCount == 21 && duke::data::kFinalStage == 0x14);
    expect("table ds:0x03A4: 0->1, 1->2, 3->2, 20->12",
           duke::game::level_number_for_stage(0) == 1
               && duke::game::level_number_for_stage(1) == 2
               && duke::game::level_number_for_stage(3) == 2
               && duke::game::level_number_for_stage(20) == 12);

    // --- 2. The secret screens: "Secret Tip" (sub_21778..sub_223f9) -----------
    expect("the \"Secret Tip\" table: 12 records",
           std::size(duke::data::kSecretTips) == 12);
    bool tips_ok = true;
    for (const duke::data::SecretTipDef& d : duke::data::kSecretTips) {
        if (d.count != 4 || d.lines == nullptr) {
            tips_ok = false;
            continue;
        }
        for (size_t i = 0; i < 4; ++i) {
            const char* t = d.lines[i].text;
            const size_t len = t ? std::strlen(t) : 0;
            // sub_24096: rows 7, 8, 9|8, 10; column 3; lines of 23-24
            // characters (a line from the DS EXE without padding to 40).
            const bool row_ok = (i == 2) ? (d.lines[i].row == 8 || d.lines[i].row == 9)
                                         : (d.lines[i].row == (i == 0 ? 7 : i == 1 ? 8 : 10));
            tips_ok = tips_ok && len >= 23 && len <= 24 && d.lines[i].col == 3 && row_ok;
        }
    }
    expect("\"Secret Tip\": 4 lines of 23-24 characters, col 3, rows 7/8/(8|9)/10", tips_ok);
    expect("\"Secret Tip\": the window sub_2466c(2,3,2), the cursor (0x1a,0x0a)",
           duke::data::kSecretWindowPage == 2
               && duke::data::kSecretWindowTopRow == 3
               && duke::data::kSecretWindowRows == 2
               && duke::data::kSecretPromptCol == 0x1a
               && duke::data::kSecretPromptRow == 0x0a);
    const duke::data::SecretTipDef* tip =
        duke::data::find_secret_tip(SecretScreen::Transporter);
    expect("sub_22198 (the teleporters): \"Secret Tip … TRANSPORTER.\"",
           tip != nullptr && tip->count == 4
               && std::strcmp(tip->lines[0].text, "Secret Tip: Press the UP") == 0
               && std::strcmp(tip->lines[2].text, "TRANSPORTER.            ") == 0
               && std::strcmp(tip->lines[3].text, "      Press ENTER:      ") == 0);
    expect("find_secret_tip: None and NotesScreen are not \"Secret Tip\"",
           duke::data::find_secret_tip(SecretScreen::None) == nullptr
               && duke::data::find_secret_tip(SecretScreen::NotesScreen) == nullptr);

    // --- 3. The stage notes (sub_1ba88, the table ds:0x0BA1) -------------------
    const char* const* n0 = duke::data::stage_notes(0);
    const char* const* n1 = duke::data::stage_notes(1);
    const char* const* n18 = duke::data::stage_notes(18);
    expect("notes: stage 0 empty, stage 1 — \"You are entering the … game.\"",
           std::strlen(n0[0]) == 0
               && std::strcmp(n1[0], "You are entering the") == 0
               && std::strcmp(n1[3], "game.               ") == 0);
    expect("notes: stage 18 — the final line, outside the table (19/20/-1) empty",
           std::strcmp(n18[0], "I'm coming down to crush") == 0
               && std::strlen(duke::data::stage_notes(19)[0]) == 0
               && std::strlen(duke::data::stage_notes(20)[0]) == 0
               && std::strlen(duke::data::stage_notes(-1)[0]) == 0);
    expect("sub_1ba88: the window (2,1,3), the notes rows 3..6, \"Press ENTER:\" row 8",
           duke::data::kNotesWindowTopRow == 1
               && duke::data::kNotesWindowRows == 3
               && duke::data::kNotesFirstRow == 3 && duke::data::kNotesCol == 3
               && duke::data::kNotesEnterRow == 8
               && std::strcmp(duke::data::kNotesEnterLine,
                              "      Press ENTER:      ") == 0
               && duke::data::kNotesPromptCol == 0x1a
               && duke::data::kNotesPromptRow == 0x08);

    // --- 4. The screen request from the handlers (WorldState::secret_requests) -----
    {
        WorldState s;
        duke::game::objutil::request_secret(s, SecretScreen::Soda);
        duke::game::objutil::request_secret(s, SecretScreen::Turkey);
        const bool queued =
            s.secret_requests.count == 2
            && s.secret_requests.ids[0] == uint8_t(SecretScreen::Soda)
            && s.secret_requests.ids[1] == uint8_t(SecretScreen::Turkey);
        const uint8_t first = s.secret_requests.pop_front();
        const uint8_t second = s.secret_requests.pop_front();
        expect("request_secret: the frame-request queue, the order is preserved",
               queued && first == uint8_t(SecretScreen::Soda)
                   && second == uint8_t(SecretScreen::Turkey)
                   && s.secret_requests.count == 0
                   && s.secret_requests.pop_front() == 0);
    }
    {
        // sub_1a9a2 (Point_TeleporterA): the flag ds:0x68F7 + a hit -> sub_22198.
        WorldState s;
        s.camera.x = 0x40;
        s.camera.y = 0x80;
        s.player.screen_x = 0x0A; // world x = 0x4A
        s.player.screen_y = 0x40;
        s.spawn.gc684 = 1;
        s.spawn.gd139 = 0;
        s.spawn.gc686 = 0;
        s.spawn.gc279 = 0x48; // +2 = 0x4A
        s.spawn.gc28b = 0x200;
        s.spawn.g68f7 = 1;
        duke::game::objects::update_1a9a2(s);
        expect("teleport A: sub_22198 -> SecretScreen::Transporter, the flag is cleared",
               s.secret_requests.count == 1
                   && s.secret_requests.ids[0] == uint8_t(SecretScreen::Transporter)
                   && s.spawn.g68f7 == 0);
    }
    {
        // sub_1aeaa (Trigger_RobohandSlot): the flag ds:0x555C -> sub_2206a.
        WorldState s;
        s.camera.x = 0x40;
        s.camera.y = 0x80;
        s.player.screen_x = 0x0A;
        s.player.screen_y = 0x40;
        s.spawn.g5307 = 1;
        s.spawn.gd13d = 0x4A;
        s.spawn.gd140 = 0x200;
        s.spawn.g555c = 1;
        duke::game::objects::update_1aeaa(s);
        expect("RobohandSlot: sub_2206a -> SecretScreen::Robohand, the flag is cleared",
               s.secret_requests.count == 1
                   && s.secret_requests.ids[0] == uint8_t(SecretScreen::Robohand)
                   && s.spawn.g555c == 0);
    }
    {
        // sub_1bb6d (Trigger_InfoMonitor): ds:0x5C6B -> sub_2180a (the tip),
        // UP -> sub_1ba88 (the stage notes).
        WorldState s;
        s.camera.x = 0x40;
        s.camera.y = 0x80;
        s.player.screen_x = 0x0A;
        s.player.screen_y = 0x40;
        s.spawn.ga677 = 1;
        s.spawn.g9d92 = 0x4A;
        s.spawn.g9d94 = 0x200;
        s.spawn.g5c6b = 1;
        duke::game::objects::update_1bb6d(s);
        const bool tip_ok =
            s.secret_requests.count == 1
            && s.secret_requests.ids[0] == uint8_t(SecretScreen::NotesTip);
        s.secret_requests.clear();
        s.keys.up = true;
        duke::game::objects::update_1bb6d(s);
        expect("InfoMonitor: sub_2180a -> NotesTip, UP -> sub_1ba88 NotesScreen",
               tip_ok && s.secret_requests.count == 1
                   && s.secret_requests.ids[0] == uint8_t(SecretScreen::NotesScreen));
    }
    {
        // sub_1c749 (Lock_*): "You need the correct key…" (sub_223f9) — only
        // on UP at the lock without the matching "size" (loc_1c95f); without UP
        // there is no window, otherwise the tip would repeat every frame.
        WorldState s;
        s.camera.x = 0x40;
        s.camera.y = 0x80;
        s.player.screen_x = 0x0A; // world x = 0x4A
        s.player.screen_y = 0x40;
        s.spawn.g5c6a = 1;
        EntityTable& t = s.tables.by_base(0xD157);
        t.set_count(1);
        t.set_rec16(0, 0, 0x0140); // the lock state
        t.set_rec16(0, 2, 0x4A);
        t.set_rec16(0, 4, 0x200);
        duke::game::objects::update_1c749(s);
        const bool no_key = (s.secret_requests.count == 0);
        s.keys.up = true;
        duke::game::objects::update_1c749(s);
        const bool need_key = s.secret_requests.count == 1
            && s.secret_requests.ids[0] == uint8_t(SecretScreen::NeedKey);
        s.secret_requests.clear();
        t.set_rec16(0, 0, 0x01E0); // the "size" 0x01E0 is matched -> the door is open
        s.spawn.g5550 = 1;
        duke::game::objects::update_1c749(s);
        expect("Lock: sub_223f9 only on UP without the matching size",
               no_key && need_key && s.secret_requests.count == 0);
    }

    // --- 4b. A repeated handler call does not open the window again -------------
    // The secret window must show once: the handler resets its
    // flag (g68f7/g555a/g555b/g555c/g5553/g5554/g637e/g5ec8/g5a11/g5c6b/g071e)
    // before the request, so the next frame without a new flag does not request the window.
    {
        const auto base_state = []() {
            WorldState s;
            s.camera.x = 0x40;
            s.camera.y = 0x80;
            s.player.screen_x = 0x0A; // world x = 0x4A
            s.player.screen_y = 0x40;
            s.level.loaded = true;
            s.level.number = 2;
            s.level.cells.cells.fill(0x2000); // solid tiles: the objects do not fall
            return s;
        };
        const auto one_shot = [&](const char* what, const WorldState& base,
                                  void (*handler)(WorldState&), SecretScreen want) {
            WorldState s = base;
            handler(s);
            const bool first = s.secret_requests.count == 1
                && s.secret_requests.ids[0] == uint8_t(want);
            s.secret_requests.clear();
            handler(s); // the next frame: the flag is already cleared
            const bool second = s.secret_requests.count == 0;
            expect(what, first && second);
        };

        { // sub_1a9a2 — teleport A (ds:0x68F7)
            WorldState b = base_state();
            b.spawn.gc684 = 1;
            b.spawn.gd139 = 0;
            b.spawn.gc279 = 0x48;
            b.spawn.gc28b = 0x200;
            b.spawn.g68f7 = 1;
            one_shot("once: teleport A (sub_22198)", b,
                     &duke::game::objects::update_1a9a2, SecretScreen::Transporter);
        }
        { // sub_1aeaa — RobohandSlot (ds:0x555C)
            WorldState b = base_state();
            b.spawn.g5307 = 1;
            b.spawn.gd13d = 0x4A;
            b.spawn.gd140 = 0x200;
            b.spawn.g555c = 1;
            one_shot("once: RobohandSlot (sub_2206a)", b,
                     &duke::game::objects::update_1aeaa, SecretScreen::Robohand);
        }
        { // sub_16c02 — Point_LevelExit/Door (ds:0x555A)
            WorldState b = base_state();
            b.spawn.gd570 = 1;
            b.spawn.gd4bd = 0x49; // x+1 = 0x4A
            b.spawn.gd4c1 = 0x200;
            b.spawn.g555a = 1;
            one_shot("once: the level door (sub_21fd3)", b,
                     &duke::game::objects::update_16c02, SecretScreen::Door);
        }
        { // sub_1bb6d — Trigger_InfoMonitor (ds:0x5C6B)
            WorldState b = base_state();
            b.spawn.ga677 = 1;
            b.spawn.g9d92 = 0x4A;
            b.spawn.g9d94 = 0x200;
            b.spawn.g5c6b = 1;
            one_shot("once: InfoMonitor (sub_2180a)", b,
                     &duke::game::objects::update_1bb6d, SecretScreen::NotesTip);
        }
        { // sub_1c3a9 — Decor_ProtonScreen (ds:0x071E)
            WorldState b = base_state();
            b.spawn.gc681 = 1;
            b.spawn.gc276 = 0x52; // outside the player hitbox — the flag will not be raised
            b.spawn.gc289 = 0x200;
            b.spawn.g071e = 1;
            one_shot("once: ProxyScreen (sub_1ba88)", b,
                     &duke::game::objects::update_1c3a9, SecretScreen::NotesScreen);
        }
        { // sub_141f2 — Mech_Elevator (ds:0x555B)
            WorldState b = base_state();
            b.spawn.g555b = 1;
            auto& t = b.tables.by_base(0xA8DA);
            t.set_count(1);
            t.set_rec16(0, 0, 0);
            t.set_rec16(0, 2, 0x4A);
            t.set_rec16(0, 4, 0x200);
            one_shot("once: the elevator (sub_218a1)", b,
                     &duke::game::objects::update_141f2, SecretScreen::Elevators);
        }
        { // sub_1ad57 — Trigger_AccessCardSlot (ds:0x5553)
            WorldState b = base_state();
            b.spawn.g7f04 = 1;
            b.spawn.g9d96 = 0x4A; // X (as the spawn sets it)
            b.spawn.ga0b9 = 0x200; // Y
            b.spawn.g5553 = 1;
            one_shot("once: the card slot (sub_22101)", b,
                     &duke::game::objects::update_1ad57, SecretScreen::AccessCard);
        }
        { // sub_174f2 — Box_Soda (ds:0x5554)
            WorldState b = base_state();
            b.spawn.g5554 = 1;
            auto& t = b.tables.by_base(0x5A12);
            t.set_count(1);
            t.set_rec16(0, 0, 2); // the raised can (state 2)
            t.set_rec16(0, 2, 0x4A);
            t.set_rec16(0, 4, 0x200);
            one_shot("once: Box_Soda (sub_21e14)", b,
                     &duke::game::objects::update_174f2, SecretScreen::Soda);
        }
        { // sub_17ad3 — Box_Turkey (ds:0x637E)
            WorldState b = base_state();
            b.spawn.g637e = 1;
            auto& t = b.tables.by_base(0xC01E);
            t.set_count(1);
            t.set_rec16(0, 0, 2);
            t.set_rec16(0, 2, 0x4A);
            t.set_rec16(0, 4, 0x200);
            one_shot("once: Box_Turkey (sub_21ea9)", b,
                     &duke::game::objects::update_17ad3, SecretScreen::Turkey);
        }
        { // sub_1930e — Box_NuclearMolecule (ds:0x5EC8)
            WorldState b = base_state();
            b.spawn.g5ec8 = 1;
            auto& t = b.tables.by_base(0x7063);
            t.set_count(1);
            t.set_rec16(0, 0, 2);
            t.set_rec16(0, 2, 0x4A);
            t.set_rec16(0, 4, 0x200);
            one_shot("once: Box_NuclearMolecule (sub_21f3e)", b,
                     &duke::game::objects::update_1930e, SecretScreen::NuclearMolecule);
        }
        { // sub_1c749 — Lock_* (ds:0x5A11 «Find the key…»)
            WorldState b = base_state();
            b.spawn.g5a11 = 1;
            auto& t = b.tables.by_base(0xD157);
            t.set_count(1);
            t.set_rec16(0, 0, 0);
            t.set_rec16(0, 2, 0x4A);
            t.set_rec16(0, 4, 0x200);
            one_shot("once: Lock \"Find the key\" (sub_21778)", b,
                     &duke::game::objects::update_1c749, SecretScreen::KeyHere);
        }
        { // sub_1ad57 — "Insert the ACCESS CARD" (ds:0x5555): only on UP
            WorldState b = base_state();
            b.spawn.g7f04 = 1;
            b.spawn.g9d96 = 0x4A; // X
            b.spawn.ga0b9 = 0x200; // Y
            b.spawn.g5555 = 1;
            duke::game::objects::update_1ad57(b);
            const bool no_key = (b.secret_requests.count == 0);
            b.secret_requests.clear();
            b.keys.up = true;
            duke::game::objects::update_1ad57(b);
            expect("card slot: sub_22362 only on UP (otherwise the window will not return)",
                   no_key && b.secret_requests.count == 1
                       && b.secret_requests.ids[0] == uint8_t(SecretScreen::InsertCard));
        }
    }

    // --- 5. Instructions (sub_227c1/sub_224db) and KEYBOARD MODE (sub_248e9) --
    expect("Instructions: the title row 3 col 2, 17 lines from row 4, the window 1/9",
           duke::data::kInstructionsTitleLine.row == 3
               && duke::data::kInstructionsTitleLine.col == 2
               && std::size(duke::data::kInstructionsLines) == 17
               && duke::data::kInstructionsFirstRow == 4
               && duke::data::kInstructionsWindowTopRow == 1
               && duke::data::kInstructionsWindowRows == 9
               && duke::data::kInstructionsPromptCol == 0x1a
               && duke::data::kInstructionsPromptRow == 0x14);
    expect("KEYBOARD MODE: 6 actions, the window 3/7, the prompt lines 15/16/20",
           std::size(duke::data::kKeyRemapLabels) == 6
               && duke::data::kKeyRemapWindowTopRow == 3
               && duke::data::kKeyRemapWindowRows == 7
               && duke::data::kKeyRemapPromptLine1.row == 15
               && duke::data::kKeyRemapPromptLine2.row == 16
               && duke::data::kKeyRemapPromptLine3.row == 20);
    expect("the key names ds:0x00A1: 84 records (ENTR/CTRL/ALT/F1/F10)",
           duke::data::kKeyNameCount == 84
               && std::strcmp(duke::data::kKeyNames[0x1c], "ENTR") == 0
               && std::strcmp(duke::data::kKeyNames[0x1d], "CTRL") == 0
               && std::strcmp(duke::data::kKeyNames[0x38], "ALT") == 0
               && std::strcmp(duke::data::kKeyNames[0x3b], "F1") == 0
               && std::strcmp(duke::data::kKeyNames[0x44], "F10") == 0);
    {
        // sub_229e4/sub_2293f: KEYS.DNx — 6 bytes (up, down, left, right, fire,
        // jump); remap (sub_248e9 -> sub_2304f) changes the action byte.
        duke::loaders::Controls c;
        c.scan[static_cast<size_t>(duke::loaders::ControlAction::Up)] = 0x48;
        c.scan[static_cast<size_t>(duke::loaders::ControlAction::Down)] = 0x50;
        c.scan[static_cast<size_t>(duke::loaders::ControlAction::Left)] = 0x4B;
        c.scan[static_cast<size_t>(duke::loaders::ControlAction::Right)] = 0x4D;
        c.scan[static_cast<size_t>(duke::loaders::ControlAction::Fire)] = 0x38;
        c.scan[static_cast<size_t>(duke::loaders::ControlAction::Jump)] = 0x1D;
        const auto bytes = duke::loaders::serialize_controls(c);
        expect("KEYS.DNx: 6 bytes (up,down,left,right,fire,jump) = 48 50 4B 4D 38 1D",
               bytes.size() == 6 && bytes[0] == 0x48 && bytes[1] == 0x50
                   && bytes[2] == 0x4B && bytes[3] == 0x4D && bytes[4] == 0x38
                   && bytes[5] == 0x1D);
        c.scan[static_cast<size_t>(duke::loaders::ControlAction::Jump)] = 0x11; // W
        const auto remapped = duke::loaders::serialize_controls(c);
        const duke::loaders::Controls back =
            duke::loaders::parse_controls(remapped.data(), remapped.size());
        expect("remap: jump -> W (0x11) survives the KEYS.DNx write/read",
               back.scan[static_cast<size_t>(duke::loaders::ControlAction::Jump)] == 0x11
                   && back.scan[static_cast<size_t>(duke::loaders::ControlAction::Up)] == 0x48);
    }

    // --- 6. The full cycle (menu -> game -> session end -> menu) --------------
    {
        using Menu = duke::game::Menu;
        Menu m;
        m.reset();
        for (int i = 0; i < 16 && m.fading(); ++i)
            m.update(0);
        m.update(0x39); // title: any key -> the main menu
        expect("cycle: title -> the main menu", m.screen() == Menu::Screen::Main);
        const Menu::Result r = m.update(0x1F); // S — start the game
        expect("cycle: S -> StartGame (sub_20685 loc_206d9)",
               r.kind == Menu::Result::Kind::StartGame);
    }
    {
        // The session end (sub_1f664 loc_20590): sub_11298 -> sub_111e4 ->
        // sub_22620 -> sub_20685 (the main menu).
        duke::loaders::HighScores hs = duke::loaders::default_highscores();
        const uint32_t score = 43210;
        const int idx = duke::game::scores_qualify_index(hs, score);
        expect("cycle: the score 43210 qualifies for the table (sub_11298)",
               idx == 0);
        duke::game::NameEntry e;
        for (uint8_t sc : {uint8_t(0x20), uint8_t(0x16), uint8_t(0x25),
                           uint8_t(0x12)})
            duke::game::name_entry_key(e, sc); // D U K E
        duke::game::name_entry_key(e, 0x1C); // ENTER
        expect("cycle: the name \"DUKE\" entered", e.name == "DUKE" && e.pressed);
        if (idx >= 0)
            duke::game::scores_insert(hs, idx, score, e.name);
        expect("cycle: the DUKE 43210 record is inserted into the table",
               idx >= 0 && hs.entries[size_t(idx)].score == score
                   && hs.entries[size_t(idx)].name == "DUKE");

        std::error_code ec;
        const std::filesystem::path tmp =
            std::filesystem::temp_directory_path(ec) / "duke_remake_m12_hs";
        std::filesystem::remove_all(tmp, ec);
        std::filesystem::create_directories(tmp, ec);
        if (ec) {
            std::fprintf(stderr, "[m12] FAIL: cannot create temp dir %s\n",
                         tmp.string().c_str());
            ++errors;
        } else {
            duke::loaders::ResourceDir tmp_res(tmp, duke::loaders::Episode::One);
            const bool saved = tmp_res.save_highscores(hs);
            const duke::loaders::HighScores loaded = tmp_res.load_highscores();
            expect("cycle: the HIGHS.DNx round-trip (sub_226fb)",
                   saved && loaded.entries[0].score == score
                       && loaded.entries[0].name == "DUKE");
            std::filesystem::remove_all(tmp, ec);
        }

        using Menu = duke::game::Menu;
        Menu m;
        m.set_main_screen(/*fade_in=*/true);
        expect("cycle: the return to the main menu with a fade (loc_111cc)",
               m.screen() == Menu::Screen::Main && m.fading());
        for (int i = 0; i < 16 && m.fading(); ++i)
            m.update(0);
        expect("cycle: the main menu after the fade",
               m.screen() == Menu::Screen::Main && !m.fading());
        const Menu::Result q = m.update(0x10); // Q
        expect("cycle: Q -> the quit dialog", q.kind == Menu::Result::Kind::None
               && m.screen() == Menu::Screen::QuitConfirm);
        expect("cycle: Y -> quit (sub_2060c)",
               m.update(0x15).kind == Menu::Result::Kind::Quit);
    }

    std::printf("[m12] check done, errors=%d\n", errors);
    return errors == 0 ? 0 : 2;
}

int main(int argc, char** argv)
{
    std::string scenario = "fall";
    std::string res_dir = "original";
    std::string dump_path;
    int idle = 80;
    int level = 1;
    bool full = false; // M6: call the objects post-logic (sub_1f664)
    bool sound_check = false; // M6: the SpeakerSynth offline check
    bool demo_check = false;  // M8 part 2: the demo offline check
    bool menu_check = false;  // M8: the menu state machine offline check
    bool intro_check = false; // the new-game intro (sub_20685 loc_206d9)
    bool finale_check = false; // M12: the episode finale scene (sub_1f2b7)
    bool m9_check = false;    // M9: the high scores and level transitions offline check
    bool m10_check = false;   // M10: the save/load offline check
    bool m11_check = false;   // M11: the demo and high scores offline check
    bool m12_check = false;   // M12: the episode 1 parity, the secret screens, the cycle

    for (int i = 1; i < argc; ++i) {
        const char* a = argv[i];
        if (std::strcmp(a, "--scenario") == 0 && i + 1 < argc)
            scenario = argv[++i];
        else if (std::strcmp(a, "--res") == 0 && i + 1 < argc)
            res_dir = argv[++i];
        else if (std::strcmp(a, "--idle") == 0 && i + 1 < argc)
            idle = std::atoi(argv[++i]);
        else if (std::strcmp(a, "--level") == 0 && i + 1 < argc)
            level = std::atoi(argv[++i]);
        else if (std::strcmp(a, "--dump") == 0 && i + 1 < argc)
            dump_path = argv[++i];
        else if (std::strcmp(a, "--full") == 0)
            full = true;
        else if (std::strcmp(a, "--sound-check") == 0)
            sound_check = true;
        else if (std::strcmp(a, "--demo-check") == 0)
            demo_check = true;
        else if (std::strcmp(a, "--menu-check") == 0)
            menu_check = true;
        else if (std::strcmp(a, "--intro-check") == 0)
            intro_check = true;
        else if (std::strcmp(a, "--finale-check") == 0)
            finale_check = true;
        else if (std::strcmp(a, "--m9-check") == 0)
            m9_check = true;
        else if (std::strcmp(a, "--m10-check") == 0)
            m10_check = true;
        else if (std::strcmp(a, "--m11-check") == 0)
            m11_check = true;
        else if (std::strcmp(a, "--m12-check") == 0)
            m12_check = true;
    }

    if (sound_check)
        return run_sound_check();
    if (demo_check)
        return run_demo_check();
    if (menu_check)
        return run_menu_check();
    if (intro_check)
        return run_intro_check(res_dir);
    if (finale_check)
        return run_finale_check(res_dir);
    if (m9_check)
        return run_m9_check(res_dir);
    if (m10_check)
        return run_m10_check(res_dir);
    if (m11_check)
        return run_m11_check(res_dir);
    if (m12_check)
        return run_m12_check(res_dir);

    try {
        duke::loaders::ResourceDir res(res_dir, duke::loaders::Episode::One);
        WorldState s;
        std::array<duke::loaders::SpriteSet, 2> backdrops{};
        if (!duke::game::load_level(res, level, s, backdrops)) {
            std::fprintf(stderr, "level start tile 0x3032 not found\n");
            return 1;
        }

        // M5: the dump of the entity tables and the far handlers after the spawn (sub_1cbf7).
        if (!dump_path.empty()) {
            // The M5 self-check: the record count in each spawn table equals
            // the count of the corresponding cell codes in the source map, and
            // the far handlers are registered in the map-traversal order
            // (verified against the 1097:XXXX decompilation procList for level 1).
            const duke::loaders::LevelMap raw = res.load_level(level);
            std::array<int, 0x10000> expectedByBase{};
            for (uint16_t cell : raw.cells) {
                if (cell < 0x3000 || cell > 0x3059)
                    continue;
                for (const duke::data::EntityTableDesc& d
                     : duke::data::kEntityTables) {
                    if (d.tile == cell) {
                        ++expectedByBase[d.base];
                        break;
                    }
                }
            }

            int errors = 0;
            for (const auto& t : s.tables.all()) {
                if (t.counter_addr() == 0x0518 || t.counter_addr() == 0x051A
                    || t.counter_addr() == 0x051C || t.counter_addr() == 0x051E
                    || t.counter_addr() == 0x0520 || t.counter_addr() == 0x0522
                    || t.counter_addr() == 0xC295 || t.counter_addr() == 0x043E
                    || t.counter_addr() == 0x554D)
                    continue;
                if (int(t.count()) != expectedByBase[t.base()]) {
                    std::fprintf(stderr,
                                 "[m5] MISMATCH table %04x count=%u expected=%d\n",
                                 unsigned(t.base()), unsigned(t.count()),
                                 expectedByBase[t.base()]);
                    ++errors;
                }
            }

            static constexpr uint16_t kExpectedHandlers[] = {
                0x9757, 0x6B82, 0x5F0C, 0x79D9, 0x7163, 0x9986, 0x8B5B,
                0x784B, 0x6445, 0x6E71, 0x8506, 0xC0C7, 0xC1B2, 0x376F,
                0x8EC1, 0x899E, 0x7B68, 0xBCCB, 0x54E1, 0x73D3, 0xA75C,
                0x4638, 0xA218, 0x43FA, 0x4F91,
            };
            const uint16_t hn = duke::game::objects::handler_count(s);
            bool handlers_ok = (hn == uint16_t(std::size(kExpectedHandlers)));
            for (uint16_t i = 0; handlers_ok && i < hn; ++i)
                handlers_ok = (duke::game::objects::handler_at(s, i)
                               == kExpectedHandlers[i]);
            if (level == 1 && !handlers_ok) {
                std::fprintf(stderr, "[m5] MISMATCH far handler order/count=%u\n",
                             unsigned(hn));
                ++errors;
            }

            if (level == 1
                && (s.camera.x != 0x60 || s.camera.y != 0x80
                    || s.player.screen_x != 0x10 || s.player.screen_y != 0x40)) {
                std::fprintf(stderr,
                             "[m5] MISMATCH start cam=(%u,%u) player=(%u,%u)\n",
                             unsigned(s.camera.x), unsigned(s.camera.y),
                             unsigned(s.player.screen_x),
                             unsigned(s.player.screen_y));
                ++errors;
            }

            duke::game::objects::dump_tables(s, dump_path.c_str());
            std::printf("[m5] tables=%zu handlers=%u cam=(%u,%u) player=(%u,%u) errors=%d\n",
                        s.tables.all().size(),
                        unsigned(hn),
                        unsigned(s.camera.x), unsigned(s.camera.y),
                        unsigned(s.player.screen_x), unsigned(s.player.screen_y),
                        errors);
            for (const auto& t : s.tables.all()) {
                if (t.count() != 0)
                    std::printf("  table %04x stride=%u count=%u counter=%04x\n",
                                unsigned(t.base()), unsigned(t.stride()),
                                unsigned(t.count()), unsigned(t.counter_addr()));
            }
            // The map objects by name (docs/enemies.md, data/object_codes.hpp):
            // cell code -> the name and the count of occurrences in the source map.
            std::array<int, size_t(duke::data::kObjectCodeLast) + 1> hits{};
            for (uint16_t c : raw.cells) {
                if (duke::data::is_object_code(c))
                    ++hits[c];
            }
            for (uint32_t c = duke::data::kObjectCodeFirst;
                 c <= duke::data::kObjectCodeLast; ++c) {
                if (hits[c] == 0)
                    continue;
                std::printf("  object %04x %-26s count=%d\n", unsigned(c),
                            duke::data::object_code_name(uint16_t(c)), hits[c]);
            }
            std::printf("[m5] far handlers:");
            for (uint16_t i = 0; i < hn; ++i)
                std::printf(" %04x", unsigned(duke::game::objects::handler_at(s, i)));
            std::printf("\n");
            return errors == 0 ? 0 : 2;
        }

        const int total = idle + 220;
        for (int f = 0; f < total; ++f) {
            InputState k;
            const int t = f - idle; // frames after the input start
            if (t >= 0) {
                if (scenario == "left") {
                    k.left = (t < 200);
                } else if (scenario == "right") {
                    k.right = (t < 200);
                } else if (scenario == "jump") {
                    k.jump = (t < 5);
                } else if (scenario == "walkjump") {
                    k.right = (t < 200);
                    k.jump = (t >= 15 && t < 20);
                } else if (scenario == "fire") {
                    k.fire = (t < 2);
                } else {
                    // fall: no input
                }
            }
            s.keys = k;
            s.sounds.clear();
            duke::game::camera::follow_vertical(s);
            duke::game::player::update(s);
            if (full)
                duke::game::objects::update_post_logic(s);
            print_state(s, f);
        }
        if (full && scenario == "fire") {
            const duke::world::EntityTable& shots = s.tables.by_base(0xCB6D);
            std::printf("[m6] shots:");
            for (uint16_t i = 0; i < shots.count(); ++i)
                std::printf(" #%u=%04x(%u,%u)", unsigned(i),
                            unsigned(shots.rec16(i, 0)), unsigned(shots.rec16(i, 2)),
                            unsigned(shots.rec16(i, 4)));
            std::printf("\n");
        }
    } catch (const std::exception& e) {
        std::fprintf(stderr, "error: %s\n", e.what());
        return 1;
    }
    return 0;
}
