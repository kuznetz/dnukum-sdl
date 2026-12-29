#pragma once
// ============================================================================
// level_loader.hpp - the level map: WORLDALx.DNx.
//
// Format (confirmed by the size 23040 = 0x5A00 and the code of
// sub_1cbf7/sub_11bb7):
//   90 rows x 128 columns, uint16 little-endian per cell (2 bytes, 0x100 per row).
//   Codes 0x3000..0x3059 are objects (switch sub_1cbf7), the rest are
//   tiles/empty.
// ============================================================================

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>

#include "file_io.hpp"

namespace duke::loaders {

struct LevelMap {
    static constexpr int    kCols           = 128;      // 0x80
    static constexpr int    kRows           = 90;       // 0x5A (init_level_objects(0x5a))
    static constexpr size_t kCells          = size_t(kCols) * kRows;
    static constexpr size_t kBytes          = kCells * 2; // 23040 (0x5A00)
    static constexpr uint16_t kFirstObjCode = 0x3000;
    static constexpr uint16_t kLastObjCode  = 0x3059;

    std::array<uint16_t, kCells> cells{};

    uint16_t at(int col, int row) const { return cells[size_t(row) * kCols + size_t(col)]; }

    bool is_object(int col, int row) const
    {
        const uint16_t v = at(col, row);
        return v >= kFirstObjCode && v <= kLastObjCode;
    }

    // Object type 0..0x59 (cell code - 0x3000), as in the switch sub_1cbf7.
    int object_type(int col, int row) const { return int(at(col, row)) - int(kFirstObjCode); }
};

LevelMap parse_level(const uint8_t* data, size_t size);
LevelMap load_level(const std::filesystem::path& path);

// Level number (1..12 = '1'..'C') -> file name "worldal1.dn1" ... "worldalc.dn1".
std::string level_file_name(int levelNumber);

} // namespace duke::loaders
