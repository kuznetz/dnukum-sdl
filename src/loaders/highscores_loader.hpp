#pragma once
// ============================================================================
// highscores_loader.hpp - the high-score table: HIGHS.DNx (a text file).
//
// Reconstructed from sub_22d91 (loading) and sub_226fb (writing):
//   10 entries; each entry is a single line:
//     <number: "%lu", 32 bits><name: "%s", up to 10 characters, 11-byte
//     buffers ds:0x5008, 0x5013, ... 0x5067>\n
//   for example "40000TODD\n30000SCOTT\n...". Reading in the original is
//   fscanf "%lu" then "%[^\n]s" (the name is the rest of the line). An empty
//   name gives a line of a single number ("0\n").
//   If the file is absent, the EXE defaults are used:
//     TODD 40000, SCOTT 30000, GEORGE 20000, AL 10000, JOHN 500 (ds:0x38DE..).
//   sub_226fb is called from sub_2060c when quitting from the menu via Quit.
// ============================================================================

#include <array>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

#include "file_io.hpp"

namespace duke::loaders {

inline constexpr int kHighScoreCount = 10;

struct HighScoreEntry {
    uint32_t    score = 0;
    std::string name;
};

struct HighScores {
    std::array<HighScoreEntry, kHighScoreCount> entries{};

    // Insert a new result keeping descending sort order
    // (analog of the record check in sub_109b2). Returns true if the
    // result made it into the table.
    bool submit(uint32_t score, std::string_view who);
};

// Default values - as in sub_22d91.
HighScores default_highscores();

// Parsing the file text (the original "score+name" format in one line; the
// old two-line variant "score\nname\n" is also supported).
// Returns nullopt if no entry was parsed.
std::optional<HighScores> parse_highscores(std::string_view text);

// Loading HIGHS.DNx; if the file is absent or garbage - the default values.
HighScores load_highscores(const std::filesystem::path& path);

// sub_226fb: building/writing HIGHS.DNx in the original format
// ("%lu" + "%s\n" for each of the 10 entries).
std::string serialize_highscores(const HighScores& hs);
bool save_highscores(const std::filesystem::path& path, const HighScores& hs);

} // namespace duke::loaders
