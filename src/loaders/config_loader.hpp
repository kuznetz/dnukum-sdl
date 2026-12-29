#pragma once
// ============================================================================
// config_loader.hpp - config files: KEYS.DNx and SPEED.DNx.
//
// KEYS.DNx - key layout, 6 bytes (sub_229e4: six calls of sub_25b7f -> a byte
//   at ds:0x02F4..ds:0x02F9). File byte order: up, down, left, right, fire,
//   jump (as in the EXE default data: 0x48,0x50,0x4B,0x4D,0x38,0x1D).
//   sub_11f64: [0]->0xC68C, [1]->0xD134, [2]->0xD13F, [3]->0xD4C0,
//   [4]->0xD135 (fire), [5]->0xD138 (jump).
//
// SPEED.DNx - game speed, 2 bytes little-endian (sub_1f20d: sub_27c8b reads
//   a word -> ds:0x4ED0). Value 0..8; frame period = speed + 9 PIT ticks.
// ============================================================================

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string_view>

#include "file_io.hpp"

namespace duke::loaders {

inline constexpr int kControlActionCount = 6; // left,right,up,down,fire,jump
inline constexpr int kSpeedMin = 0;
inline constexpr int kSpeedMax = 8;

enum class ControlAction : int {
    Left = 0, Right = 1, Up = 2, Down = 3, Fire = 4, Jump = 5
};

struct Controls {
    std::array<uint8_t, kControlActionCount> scan{}; // scan codes from KEYS.DNx

    uint8_t at(ControlAction a) const { return scan[size_t(a)]; }
};

Controls parse_controls(const uint8_t* data, size_t size);
std::optional<Controls> load_controls_if_exists(const std::filesystem::path& path);

// M12: sub_2293f - writing KEYS.DNx: 6 bytes in file order
// (up, down, left, right, fire, jump).
std::array<uint8_t, kControlActionCount> serialize_controls(const Controls& c);
bool save_controls(const std::filesystem::path& path, const Controls& c);

// SPEED.DNx
uint16_t parse_speed(const uint8_t* data, size_t size);
std::optional<uint16_t> load_speed_if_exists(const std::filesystem::path& path);

} // namespace duke::loaders
