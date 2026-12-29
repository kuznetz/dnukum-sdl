#include "demo_loader.hpp"

#include <algorithm>
#include <fstream>
#include <string>

namespace duke::loaders {
namespace {
constexpr size_t kFrameSize = 6;

DemoFrame read_frame(const uint8_t* p)
{
    // Byte order is as in sub_1f664 (demo read/write):
    //   [0]=up (ds:0xC68C), [1]=down (ds:0xD134), [2]=left (ds:0xD13F),
    //   [3]=right (ds:0xD4C0), [4]=fire (ds:0xD135), [5]=jump (ds:0xD138).
    DemoFrame f;
    f.up    = p[0];
    f.down  = p[1];
    f.left  = p[2];
    f.right = p[3];
    f.fire  = p[4];
    f.jump  = p[5];
    return f;
}

void write_frame(uint8_t* p, const DemoFrame& f)
{
    p[0] = f.up;
    p[1] = f.down;
    p[2] = f.left;
    p[3] = f.right;
    p[4] = f.fire;
    p[5] = f.jump;
}

} // namespace

Demo parse_demo(const uint8_t* data, size_t size, std::string_view what)
{
    const std::string ctx =
        what.empty() ? std::string("demo") : ("demo " + std::string(what));
    Demo demo;
    if (size == 0)
        return demo;
    if (!data)
        throw FormatError(ctx + ": null data");

    // Main format: [uint16 limit][0x4268 buffer] (sub_1e7e1/sub_1e859).
    // The original recording file is always 0x426A bytes; if limit == 0 and
    // the file has the full size - this is an empty recording (0 frames).
    const bool full_file = (size == kDemoFileSize);
    const uint16_t hdr = (size >= 2) ? rd16(data) : uint16_t(0);
    const bool header_ok = size >= 2 && (hdr % kFrameSize) == 0
                           && hdr <= kDemoBufferSize
                           && (full_file || (hdr > 0 && size_t(hdr) <= size - 2));
    if (header_ok) {
        demo.limit = hdr;
        const size_t body = size - 2;
        const size_t body_frames = body / kFrameSize;
        const size_t frames = size_t(hdr) / kFrameSize;
        demo.frames.resize(frames);
        for (size_t i = 0; i < frames; ++i) {
            // The original reads the whole 0x4268 buffer (zeros in BSS when
            // the file is short); the missing bytes are treated as zero.
            if (i < body_frames && (i + 1) * kFrameSize <= body) {
                demo.frames[i] = read_frame(data + 2 + i * kFrameSize);
            } else {
                uint8_t zero[kFrameSize] = {};
                size_t avail = 0;
                if (i * kFrameSize < body)
                    avail = std::min<size_t>(kFrameSize, body - i * kFrameSize);
                for (size_t k = 0; k < avail; ++k)
                    zero[k] = data[2 + i * kFrameSize + k];
                demo.frames[i] = read_frame(zero);
            }
        }
        return demo;
    }

    // A "raw" buffer without a header: 6*N bytes (synthetic tests).
    if (size % kFrameSize == 0) {
        demo.limit = static_cast<uint16_t>(std::min<size_t>(size, kDemoBufferSize));
        const size_t frames = size / kFrameSize;
        demo.frames.reserve(frames);
        for (size_t i = 0; i < frames; ++i)
            demo.frames.push_back(read_frame(data + i * kFrameSize));
        return demo;
    }

    throw FormatError(ctx + ": size " + std::to_string(size)
                      + " is not 2 + 0x4268 (demo file) or 6*N (raw frames)");
}

Demo load_demo(const std::filesystem::path& path)
{
    const std::vector<uint8_t> raw = read_file(path);
    return parse_demo(raw.data(), raw.size(), path.filename().string());
}

std::vector<uint8_t> serialize_demo(const Demo& demo, uint16_t limit)
{
    uint16_t lim = std::min<uint16_t>(limit, kDemoBufferSize);
    lim = static_cast<uint16_t>(lim - lim % kFrameSize); // the limit is a multiple of 6
    const size_t frames = std::min<size_t>(demo.frames.size(), size_t(lim) / kFrameSize);

    std::vector<uint8_t> out(kDemoFileSize, 0);
    out[0] = static_cast<uint8_t>(lim & 0xFF);
    out[1] = static_cast<uint8_t>(lim >> 8);
    for (size_t i = 0; i < frames; ++i)
        write_frame(out.data() + 2 + i * kFrameSize, demo.frames[i]);
    return out;
}

bool write_demo(const std::filesystem::path& path, const Demo& demo, uint16_t limit)
{
    try {
        const std::vector<uint8_t> data = serialize_demo(demo, limit);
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

} // namespace duke::loaders
