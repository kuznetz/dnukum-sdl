#include "level_loader.hpp"

#include <string>

namespace duke::loaders {

LevelMap parse_level(const uint8_t* data, size_t size)
{
    if (size != LevelMap::kBytes)
        throw FormatError("level: bad size (" + std::to_string(size) + ", expected "
                          + std::to_string(LevelMap::kBytes) + ")");

    LevelMap map;
    for (size_t i = 0; i < LevelMap::kCells; ++i)
        map.cells[i] = rd16(data + i * 2);
    return map;
}

LevelMap load_level(const std::filesystem::path& path)
{
    const std::vector<uint8_t> raw = read_file(path);
    return parse_level(raw.data(), raw.size());
}

} // namespace duke::loaders
