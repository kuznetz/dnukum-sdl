#include "config_loader.hpp"

#include <fstream>
#include <string>
#include <vector>

namespace duke::loaders {

Controls parse_controls(const uint8_t* data, size_t size)
{
    if (size < size_t(kControlActionCount))
        throw FormatError("KEYS: expected 6 bytes, got " + std::to_string(size));
    // Byte order is as in ds:0x02F4..ds:0x02F9 (sub_229e4 reads 6 bytes in a
    // row, sub_11f64 sets the flags: [0]->0xC68C, [1]->0xD134, [2]->0xD13F,
    // [3]->0xD4C0, [4]->0xD135, [5]->0xD138). Defaults in the EXE data:
    //   0x48 (Up), 0x50 (Down), 0x4B (Left), 0x4D (Right), 0x38 (Alt=fire),
    //   0x1D (Ctrl=jump).
    Controls c;
    c.scan[size_t(ControlAction::Up)]    = data[0];
    c.scan[size_t(ControlAction::Down)]  = data[1];
    c.scan[size_t(ControlAction::Left)]  = data[2];
    c.scan[size_t(ControlAction::Right)] = data[3];
    c.scan[size_t(ControlAction::Fire)]  = data[4];
    c.scan[size_t(ControlAction::Jump)]  = data[5];
    return c;
}

std::optional<Controls> load_controls_if_exists(const std::filesystem::path& path)
{
    std::error_code ec;
    if (!std::filesystem::is_regular_file(path, ec))
        return std::nullopt;
    const std::vector<uint8_t> raw = read_file(path);
    return parse_controls(raw.data(), raw.size());
}

std::array<uint8_t, kControlActionCount> serialize_controls(const Controls& c)
{
    // sub_2293f: fputc(ds:0x02F4..ds:0x02F9) - file order:
    // up, down, left, right, fire, jump.
    return {c.at(ControlAction::Up),   c.at(ControlAction::Down),
            c.at(ControlAction::Left), c.at(ControlAction::Right),
            c.at(ControlAction::Fire), c.at(ControlAction::Jump)};
}

bool save_controls(const std::filesystem::path& path, const Controls& c)
{
    try {
        const auto bytes = serialize_controls(c);
        std::ofstream f(path, std::ios::binary | std::ios::trunc);
        if (!f)
            return false;
        f.write(reinterpret_cast<const char*>(bytes.data()),
                static_cast<std::streamsize>(bytes.size()));
        return f.good();
    } catch (...) {
        return false;
    }
}

uint16_t parse_speed(const uint8_t* data, size_t size)
{
    if (size < 2)
        throw FormatError("SPEED: expected 2 bytes, got " + std::to_string(size));
    const uint16_t v = rd16(data);
    if (v > kSpeedMax)
        throw FormatError("SPEED: value " + std::to_string(v) + " out of range 0..8");
    return v;
}

std::optional<uint16_t> load_speed_if_exists(const std::filesystem::path& path)
{
    std::error_code ec;
    if (!std::filesystem::is_regular_file(path, ec))
        return std::nullopt;
    const std::vector<uint8_t> raw = read_file(path);
    return parse_speed(raw.data(), raw.size());
}

} // namespace duke::loaders
