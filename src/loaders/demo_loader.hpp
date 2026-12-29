#pragma once
// ============================================================================
// demo_loader.hpp - demo recordings: MY_DEMO.DNx, USERDEMO.DNx.
//
// The format was reconstructed from sub_1e7e1 / sub_1e859 (reading) and
// sub_1e8c7 / sub_1e922 (writing), sub_27c8b reads a uint16,
// sub_2610e/sub_26277 - fread/fwrite of 0x4268 bytes, sub_27d1f - fwrite of
// a uint16:
//   +0x0000: uint16 limit - the length of the recorded data in bytes; read
//            into ds:0x040E (USERDEMO, buffer A) / ds:0x0410 (MY_DEMO,
//            buffer B).
//   +0x0002: 0x4268 bytes of buffer - frames of 6 bytes each:
//              [0] up (ds:0xC68C), [1] down (ds:0xD134), [2] left (ds:0xD13F),
//              [3] right (ds:0xD4C0), [4] fire (ds:0xD135), [5] jump (ds:0xD138)
//              (0/1 flags; the read/write order - sub_1f664).
//   The file is always 0x426A = 17002 bytes (verified on MY_DEMO.DN2/DN3:
//   limit = 0x3DC2 = 15810 -> 2635 frames). Only the first limit bytes are
//   written/played; the tail of the buffer after limit may contain stale
//   data and is not used (in the original the buffers are reused between
//   recordings).
// ============================================================================

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string_view>
#include <vector>

#include "file_io.hpp"

namespace duke::loaders {

// The demo buffer size (ds:0x9684 / ds:0x5A0D) and the full file size.
inline constexpr uint16_t kDemoBufferSize = 0x4268; // 17000 bytes
inline constexpr size_t   kDemoFileSize   = size_t(kDemoBufferSize) + 2; // 17002

struct DemoFrame {
    uint8_t left  = 0;
    uint8_t right = 0;
    uint8_t up    = 0;
    uint8_t down  = 0;
    uint8_t fire  = 0;
    uint8_t jump  = 0;

    bool any() const { return (left | right | up | down | fire | jump) != 0; }
};

struct Demo {
    uint16_t limit = 0;             // ds:0x040E/0x0410: number of data bytes (a multiple of 6)
    std::vector<DemoFrame> frames;  // limit / 6 frames

    size_t size() const { return frames.size(); }
};

// Parsing a demo file: [uint16 limit][0x4268 buffer]. Also accepts a "raw"
// buffer without a header (size a multiple of 6) - for synthetic tests.
Demo parse_demo(const uint8_t* data, size_t size, std::string_view what = {});
Demo load_demo(const std::filesystem::path& path);

// Building a demo file: uint16 limit + 0x4268 bytes of buffer (zeros after
// limit). Frames beyond limit/6 are not written; limit is limited to
// kDemoBufferSize.
std::vector<uint8_t> serialize_demo(const Demo& demo, uint16_t limit);

// Writing a demo file (sub_1e8c7/sub_1e922). true - the file was written.
bool write_demo(const std::filesystem::path& path, const Demo& demo, uint16_t limit);

} // namespace duke::loaders
