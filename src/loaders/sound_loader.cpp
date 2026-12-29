#include "sound_loader.hpp"

#include <cstring>
#include <string>

namespace duke::loaders {
namespace {

constexpr size_t kHeaderSize   = 0x10; // "SND\0" + 8 bytes of fields + 4? (in practice the table starts at 0x10)
constexpr size_t kEntrySize    = 16;   // uint16 offset + uint16 rate + char name[12]
constexpr size_t kNameSize     = 12;
constexpr size_t kMaxEntries   = 512;  // protection against garbage

std::string read_cstr(const uint8_t* p, size_t n)
{
    size_t len = 0;
    while (len < n && p[len] != 0)
        ++len;
    return std::string(reinterpret_cast<const char*>(p), len);
}

} // namespace

const SoundEntry* SoundBank::find(std::string_view name) const
{
    for (const SoundEntry& e : entries)
        if (e.name == name)
            return &e;
    return nullptr;
}

SoundBank parse_sound_bank(const uint8_t* data, size_t size, std::string_view what)
{
    const std::string ctx = what.empty() ? std::string("sound bank") : ("sound bank " + std::string(what));
    if (size < kHeaderSize + kEntrySize)
        throw FormatError(ctx + ": too small");
    if (std::memcmp(data, "SND\0", 4) != 0)
        throw FormatError(ctx + ": bad magic (expected SND\\0)");

    const uint16_t count = rd16(data + 6);
    if (count == 0 || count > kMaxEntries)
        throw FormatError(ctx + ": bad entry count " + std::to_string(count));

    const size_t tableEnd = kHeaderSize + size_t(count) * kEntrySize;
    if (tableEnd > size)
        throw FormatError(ctx + ": truncated entry table");

    SoundBank bank;
    bank.entries.reserve(count);
    for (uint16_t i = 0; i < count; ++i) {
        const uint8_t* e = data + kHeaderSize + size_t(i) * kEntrySize;
        SoundEntry s;
        s.name = read_cstr(e + 4, kNameSize);
        s.rate = rd16(e + 2);
        const uint32_t off = rd16(e);
        if (off < tableEnd || off > size)
            throw FormatError(ctx + ": entry " + std::to_string(i) + " offset out of range");
        s.offset = off - uint32_t(tableEnd); // relative to the PCM buffer
        bank.entries.push_back(std::move(s));
    }

    // Lengths: up to the next offset, the last one - to the end of the file.
    for (size_t i = 0; i < bank.entries.size(); ++i) {
        const uint32_t fileOff = bank.entries[i].offset + uint32_t(tableEnd);
        const uint32_t next = (i + 1 < bank.entries.size())
                                  ? bank.entries[i + 1].offset + uint32_t(tableEnd)
                                  : uint32_t(size);
        if (next < fileOff)
            throw FormatError(ctx + ": entry offsets are not monotonic");
        bank.entries[i].length = next - fileOff;
    }

    bank.pcm.assign(data + tableEnd, data + size);
    return bank;
}

SoundBank load_sound_bank(const std::filesystem::path& path)
{
    const std::vector<uint8_t> raw = read_file(path);
    return parse_sound_bank(raw.data(), raw.size(), path.filename().string());
}

} // namespace duke::loaders
