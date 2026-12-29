#pragma once
// ============================================================================
// demo.hpp - the demo modes A/B: the recording and the playback (M8 part 2 /
// M11).
//
// The correspondence to the original (sub_1f664, sub_20685, sub_2060c,
// sub_1e97d, sub_1e7e1, sub_1e859, sub_1e8c7, sub_1e922):
//   ds:0x0098 - the recording mode (0 = none, 1 = the buffer A, 2 = the
//               buffer B);
//   ds:0xC683 - the playback mode (0 = none, 1 = the buffer A, 2 = the
//               buffer B);
//   ds:0x040C - the frame cursor (6 bytes/frame);
//   ds:0x040E / ds:0x0410 - the limits of the buffers A/B (from the file at
//                           the loading, at the recording - the cursor at
//                           the moment of the stop);
//   ds:0xC278 - the MY_DEMO.DNx is loaded (sub_1e859);
//   ds:0x530E - the USERDEMO.DNx is absent (sub_1e7e1).
//
// The frame order: in sub_1f664 the reading/writing of the demo goes between
// the vertical camera (sub_1327f) and the player update (sub_127e7). At the
// playback the 6 bytes of the frame (up/down/left/right/fire/jump) override
// the state of the keys; at the recording - the current state of the keys is
// written into the buffer.
//
// The buffers: A = USERDEMO.DNx (sub_1e7e1, ds:0x040E), B = MY_DEMO.DNx
// (sub_1e859, ds:0x0410). They are loaded at the loading of the resources
// (sub_1e97d, once per session). If the file is absent - the buffer is empty
// (c278/530e = 0/1).
// The menu: return 2 ('V'iew user demo) plays the A, return 5 ('P'reviews/
// Main Demo!) plays the B; the start of the new game writes into the A
// (ds:0x0098 = 1, sub_20685 loc_206d9), the transition to the next level -
// into the B (ds:0x0098 = 2, case 4).
//
// The demo B (MY_DEMO) is played on the auxiliary stage 0x14 (sub_1efc5
// loc_1f150), which in the table ds:0x03A4 corresponds to the worldalc.dn1
// (the level 12).
// The playback ends at the exhaustion of the limit (cursor >= limit /
// 0x425A), the zero lives (ds:0x4ED4 == 0) or the pressing of any key
// (loc_204bf).
// At the exit through the Quit the buffers are written into the files
// (sub_2060c -> sub_1e8c7 / sub_1e922): the uint16 limit + the buffer of
// 0x4268 bytes.
// ============================================================================

#include <cstdint>

#include "loaders/resource_dir.hpp"
#include "world/state.hpp"

namespace duke::game::demo {

// The maximum size of the demo buffer in bytes (sub_1f664: the threshold of
// the end of the playback 0x425A and the stop of the recording 0x4259).
inline constexpr uint16_t kDemoMax = 0x425A;     // the end of the playback
inline constexpr uint16_t kDemoMaxRec = 0x4259;  // the stop of the recording

// sub_1efc5 loc_1f150: the auxiliary stage of the playback of the demo B
// (MY_DEMO).
// The table ds:0x03A4: the stage 0x14 -> worldalc.dn1 (the level 12).
inline constexpr uint8_t kDemoBStage = 0x14;

// Load the USERDEMO.DNx (A) / MY_DEMO.DNx (B) into demo_a / demo_b.
// Sets user_demo_loaded (ds:0x530E == 0) and files_loaded
// (ds:0xC278 = the MY_DEMO is loaded). If the file is absent the buffer is
// empty, the limit = 0.
void load_buffers(const loaders::ResourceDir& res, world::DemoState& demo);

// sub_2060c -> sub_1e8c7 / sub_1e922: the writing of the USERDEMO/MY_DEMO
// into the resource directory at the exit through the Quit (the limit + the
// buffer of 0x4268). true - both files are written.
bool save_buffers(const loaders::ResourceDir& res, const world::DemoState& demo);

// The start of the playback of the buffer `mode` (1 = A, 2 = B). Resets the
// cursor and the recording mode. If the buffer is empty - does nothing
// (play_mode = 0).
void start_playback(world::DemoState& demo, uint8_t mode);

// The start of the recording into the buffer `mode` (1 = A, 2 = B). Clears
// the buffer and the limit, resets the cursor and the playback mode.
void start_recording(world::DemoState& demo, uint8_t mode);

// The step of the demo by the frame (sub_1f664): the reading/writing of 6
// bytes, the shift of the cursor.
// Called between the camera and the player update. Returns true if the
// playback is finished (the buffer is exhausted) - the game must return to
// the menu.
bool step(world::WorldState& s);

} // namespace duke::game::demo