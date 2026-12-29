#pragma once
// ============================================================================
// sound_loader.hpp - the sound bank: DUKE1.DNx, DUKE1-B.DNx.
//
// The format was reconstructed from sub_1f1ae/sub_24260/sub_24318 and
// verified on the files:
//   0x00: "SND\0"
//   0x04: uint16  (unknown; in duke1-b it matches the file size)
//   0x06: uint16  count of entries (24)
//   0x08: uint16  constant 50 (0x32)
//   0x0A: 6 zero bytes (alignment to 16)
//   0x10: count entries of 16 bytes each:
//           uint16 offset  - offset of the 8-bit PCM data in the file
//           uint16 rate    - sampling rate, Hz (2049..2302)
//           char   name[12]- sound name (z-string, e.g. "PLAYERDEATH")
//   then: the PCM data, length = the next offset - the current one (the
//         last one - up to EOF).
// ============================================================================

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "file_io.hpp"

namespace duke::loaders {

struct SoundEntry {
    std::string name;       // sound name from the table
    uint16_t    rate = 0;   // Hz
    uint32_t    offset = 0; // offset in the PCM buffer (SoundBank::pcm)
    uint32_t    length = 0; // bytes (8-bit samples)
};

struct SoundBank {
    std::vector<SoundEntry> entries;
    std::vector<uint8_t>    pcm; // 8-bit samples (all sounds in a row)

    const SoundEntry* find(std::string_view name) const;
    std::span<const uint8_t> samples(const SoundEntry& e) const
    {
        return std::span<const uint8_t>(pcm).subspan(e.offset, e.length);
    }
};

SoundBank parse_sound_bank(const uint8_t* data, size_t size, std::string_view what = {});
SoundBank load_sound_bank(const std::filesystem::path& path);

} // namespace duke::loaders
