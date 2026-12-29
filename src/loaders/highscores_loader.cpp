#include "highscores_loader.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <string>
#include <vector>

namespace duke::loaders {
namespace {

std::string_view trim(std::string_view s)
{
    while (!s.empty() && (s.front() == ' ' || s.front() == '\t' || s.front() == '\r'))
        s.remove_prefix(1);
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\r'))
        s.remove_suffix(1);
    return s;
}

std::optional<uint32_t> parse_u32(std::string_view s)
{
    s = trim(s);
    if (s.empty())
        return std::nullopt;
    uint64_t v = 0;
    for (char c : s) {
        if (c < '0' || c > '9')
            return std::nullopt;
        v = v * 10 + uint64_t(c - '0');
        if (v > 0xFFFFFFFFull)
            return std::nullopt;
    }
    return uint32_t(v);
}

std::vector<std::string_view> split_lines(std::string_view text)
{
    std::vector<std::string_view> lines;
    size_t start = 0;
    while (start <= text.size()) {
        size_t nl = text.find('\n', start);
        const size_t end = (nl == std::string_view::npos) ? text.size() : nl;
        lines.push_back(text.substr(start, end - start));
        if (nl == std::string_view::npos)
            break;
        start = nl + 1;
    }
    return lines;
}

std::string limit_name(std::string_view name)
{
    // In the original the name field is 11 bytes (10 characters + NUL),
    // ds:0x5008 + i*11.
    constexpr size_t kMaxName = 10;
    std::string out(name.substr(0, std::min(name.size(), kMaxName)));
    for (char& c : out)
        if (static_cast<unsigned char>(c) < 0x20)
            c = ' ';
    return out;
}

// The start of the line is a decimal number (to distinguish the old
// two-line format "score\nname\n" from the original "score+name\n").
bool starts_with_digits(std::string_view s)
{
    while (!s.empty() && (s.front() == ' ' || s.front() == '\t'))
        s.remove_prefix(1);
    return !s.empty() && s.front() >= '0' && s.front() <= '9';
}

} // namespace

bool HighScores::submit(uint32_t score, std::string_view who)
{
    const int n = kHighScoreCount;
    if (score <= entries[n - 1].score && !entries[n - 1].name.empty())
        return false;

    int pos = n - 1;
    while (pos > 0 && score > entries[pos - 1].score)
        --pos;

    for (int i = n - 1; i > pos; --i)
        entries[i] = entries[i - 1];
    entries[pos].score = score;
    entries[pos].name  = limit_name(who);
    return true;
}

HighScores default_highscores()
{
    // Values that sub_22d91 writes when HIGHS.DNx is absent:
    // ds:0x4FA2 = 0x9C40 (40000), 0x4FA6 = 0x7530 (30000), 0x4FAA = 0x4E20 (20000),
    // 0x4FAE = 0x2710 (10000), 0x4FB2 = 0x01F4 (500); the names are
    // ds:0x38DE.. (TODD, SCOTT, GEORGE, AL, JOHN). The other 5 entries stay
    // zero/empty.
    HighScores hs;
    hs.entries[0] = {40000, "TODD"};
    hs.entries[1] = {30000, "SCOTT"};
    hs.entries[2] = {20000, "GEORGE"};
    hs.entries[3] = {10000, "AL"};
    hs.entries[4] = {500,   "JOHN"};
    return hs;
}

std::optional<HighScores> parse_highscores(std::string_view text)
{
    const std::vector<std::string_view> lines = split_lines(text);
    HighScores hs;
    int n = 0;
    bool any = false;

    size_t i = 0;
    while (i < lines.size() && n < kHighScoreCount) {
        std::string_view line = lines[i];
        // Original: fscanf("%lu") skips leading spaces/newlines.
        while (!line.empty() && (line.front() == ' ' || line.front() == '\t'))
            line.remove_prefix(1);
        size_t digits = 0;
        uint64_t v = 0;
        bool overflow = false;
        while (digits < line.size() && line[digits] >= '0' && line[digits] <= '9') {
            v = v * 10 + uint64_t(line[digits] - '0');
            if (v > 0xFFFFFFFFull)
                overflow = true;
            ++digits;
        }
        if (digits == 0 || overflow) {
            ++i;
            continue;
        }

        std::string name;
        std::string_view rest = line.substr(digits);
        while (!rest.empty() && (rest.back() == '\r'))
            rest.remove_suffix(1);
        if (!rest.empty()) {
            // Original format: the name is the rest of the line after the
            // number (sub_226fb: "%lu" + "%s\n").
            name = limit_name(rest);
        } else if (i + 1 < lines.size() && !starts_with_digits(lines[i + 1])) {
            // Compatibility with the old two-line variant "score\nname\n".
            name = limit_name(trim(lines[i + 1]));
            ++i;
        }

        hs.entries[n].score = uint32_t(v);
        hs.entries[n].name  = name;
        ++n;
        any = true;
        ++i;
    }

    if (!any)
        return std::nullopt;
    return hs;
}

HighScores load_highscores(const std::filesystem::path& path)
{
    std::error_code ec;
    if (!std::filesystem::is_regular_file(path, ec))
        return default_highscores();

    const std::vector<uint8_t> raw = read_file(path);
    const std::string_view text(reinterpret_cast<const char*>(raw.data()), raw.size());
    const std::optional<HighScores> parsed = parse_highscores(text);
    return parsed ? *parsed : default_highscores();
}

std::string serialize_highscores(const HighScores& hs)
{
    // sub_226fb: for each of the 10 entries fprintf("%lu", score) and
    // fprintf("%s\n", name); the name is a C string (an 11-byte buffer).
    std::string out;
    for (int i = 0; i < kHighScoreCount; ++i) {
        const HighScoreEntry& e = hs.entries[static_cast<size_t>(i)];
        out += std::to_string(e.score);
        out += limit_name(e.name);
        out += '\n';
    }
    return out;
}

bool save_highscores(const std::filesystem::path& path, const HighScores& hs)
{
    try {
        const std::string text = serialize_highscores(hs);
        std::ofstream f(path, std::ios::binary | std::ios::trunc);
        if (!f)
            return false;
        f.write(text.data(), static_cast<std::streamsize>(text.size()));
        return f.good();
    } catch (...) {
        return false;
    }
}

} // namespace duke::loaders
