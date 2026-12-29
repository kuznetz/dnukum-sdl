#pragma once
// ============================================================================
// file_io.hpp - reading the original Duke Nukem 1 resource files.
//
// The game resources live next to the EXE as separate files: *.DN1 (episode
// 1), *.DN2 (episode 2), *.DN3 (episode 3):
//   - levels:      WORLDAL1.DN1 .. WORLDALC.DN1
//   - sprites:     BORDER/FONT1/FONT2/NUMBERS/OBJECT0-2/MAN0-3/BACK0-3/
//                  SOLID0-3/ANIM0-5/DROP*/DUKE/BADGUY/DN/END/CREDITS
//   - sounds:      DUKE1.DN1, DUKE1-B.DN1 (bank "SND\0", 8-bit PCM)
//   - demos:       MY_DEMO.DNx, USERDEMO.DNx
//   - config:      KEYS.DNx (6 bytes), SPEED.DNx (2 bytes)
//   - high scores: HIGHS.DNx (text)
//
// The format of each file was reconstructed from the decompilation of the
// original (sub_132ce, sub_11a6b, sub_229e4, sub_1f20d, sub_22d91) and
// verified against the original files.
// ============================================================================

#include <cstdint>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace duke::loaders {

// Format / I/O error. All parsers throw exactly this one.
class FormatError : public std::runtime_error {
public:
    explicit FormatError(const std::string& msg) : std::runtime_error(msg) {}
};

// Read a file entirely (binary).
std::vector<uint8_t> read_file(const std::filesystem::path& path);

// Find a file in a directory case-insensitively (the original uses mixed-case
// names: "worldal1.dn1", but "KEYS.DN1", "HIGHS.DN1"). Throws FormatError
// if not found.
std::filesystem::path find_file(const std::filesystem::path& dir, std::string_view name);

// Same, but returns an empty path instead of throwing.
std::filesystem::path find_file_opt(const std::filesystem::path& dir, std::string_view name) noexcept;

// Reading little-endian values from a buffer.
inline uint16_t rd16(const uint8_t* p) { return uint16_t(p[0] | (uint16_t(p[1]) << 8)); }
inline uint32_t rd32(const uint8_t* p)
{
    return uint32_t(p[0]) | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24);
}

} // namespace duke::loaders
