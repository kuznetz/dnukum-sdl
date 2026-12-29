#include "file_io.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>

namespace duke::loaders {
namespace {

std::string to_lower(std::string s)
{
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char c) { return char(std::tolower(c)); });
    return s;
}

} // namespace

std::vector<uint8_t> read_file(const std::filesystem::path& path)
{
    std::ifstream f(path, std::ios::binary | std::ios::ate);
    if (!f)
        throw FormatError("cannot open file: " + path.string());
    const std::streamoff size = static_cast<std::streamoff>(f.tellg());
    if (size < 0)
        throw FormatError("cannot size file: " + path.string());
    std::vector<uint8_t> out(static_cast<size_t>(size));
    f.seekg(0);
    if (size > 0 && !f.read(reinterpret_cast<char*>(out.data()), static_cast<std::streamsize>(size)))
        throw FormatError("read failed: " + path.string());
    return out;
}

std::filesystem::path find_file_opt(const std::filesystem::path& dir, std::string_view name) noexcept
{
    std::error_code ec;
    if (!std::filesystem::is_directory(dir, ec))
        return {};
    const std::string want = to_lower(std::string(name));
    for (const auto& entry : std::filesystem::directory_iterator(dir, ec)) {
        if (ec)
            break;
        if (!entry.is_regular_file(ec) || ec)
            continue;
        if (to_lower(entry.path().filename().string()) == want)
            return entry.path();
    }
    return {};
}

std::filesystem::path find_file(const std::filesystem::path& dir, std::string_view name)
{
    const std::filesystem::path p = find_file_opt(dir, name);
    if (p.empty())
        throw FormatError("resource not found: " + dir.string() + "/" + std::string(name));
    return p;
}

} // namespace duke::loaders
