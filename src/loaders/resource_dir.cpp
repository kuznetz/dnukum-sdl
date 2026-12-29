#include "resource_dir.hpp"

namespace duke::loaders {

const char* episode_suffix(Episode ep)
{
    switch (ep) {
    case Episode::One:   return ".dn1";
    case Episode::Two:   return ".dn2";
    case Episode::Three: return ".dn3";
    }
    return ".dn1";
}

std::string ResourceDir::file_name(std::string_view base) const
{
    std::string name(base);
    name += suffix_;
    return name;
}

std::filesystem::path ResourceDir::path_of(std::string_view base) const
{
    return find_file(dir_, file_name(base));
}

SpriteSet ResourceDir::load_sprites(std::string_view base, SpriteMaskMode mask) const
{
    return load_sprite_set(path_of(base), mask);
}

LevelMap ResourceDir::load_level(int number) const
{
    std::string base = "worldal";
    static constexpr char kDigits[] = "123456789ABC";
    if (number < 1 || number > 12)
        throw FormatError("level: index out of range: " + std::to_string(number));
    base += kDigits[number - 1];
    return duke::loaders::load_level(path_of(base));
}

SoundBank ResourceDir::load_sounds(std::string_view base) const
{
    return load_sound_bank(path_of(base));
}

Demo ResourceDir::load_demo(std::string_view base) const
{
    return duke::loaders::load_demo(path_of(base));
}

ScreenImage ResourceDir::load_screen(std::string_view base) const
{
    return duke::loaders::load_screen_image(path_of(base));
}

HighScores ResourceDir::load_highscores() const
{
    const std::filesystem::path p = find_file_opt(dir_, file_name("highs"));
    return duke::loaders::load_highscores(p);
}

bool ResourceDir::save_highscores(const HighScores& hs) const
{
    // sub_226fb: fopen("HIGHS.DN1", "w+") -> 10 entries "%lu" + "%s\n".
    return duke::loaders::save_highscores(dir_ / file_name("highs"), hs);
}

bool ResourceDir::save_demo(std::string_view base, const Demo& demo, uint16_t limit) const
{
    // sub_1e8c7/sub_1e922: fopen("USERDEMO.DN1"/"MY_DEMO.DN1", "wb"),
    // fwrite(uint16 limit), fwrite(buffer, 0x4268).
    return duke::loaders::write_demo(dir_ / file_name(base), demo, limit);
}

std::optional<Controls> ResourceDir::load_controls() const
{
    const std::filesystem::path p = find_file_opt(dir_, file_name("keys"));
    return load_controls_if_exists(p);
}

bool ResourceDir::save_controls(const Controls& c) const
{
    // sub_2293f: fopen("KEYS.DNx", "wb") -> 6 bytes ds:0x02F4..ds:0x02F9.
    return loaders::save_controls(dir_ / file_name("keys"), c);
}

std::optional<uint16_t> ResourceDir::load_speed() const
{
    const std::filesystem::path p = find_file_opt(dir_, file_name("speed"));
    return load_speed_if_exists(p);
}

EpisodeAssets load_episode_assets(const ResourceDir& res)
{
    EpisodeAssets a;
    a.border  = res.load_sprites("border");
    a.font1   = res.load_sprites("font1");
    a.font2   = res.load_sprites("font2");
    a.numbers = res.load_sprites("numbers");

    a.object.reserve(3);
    for (int i = 0; i < 3; ++i)
        a.object.push_back(res.load_sprites("object" + std::to_string(i)));

    a.man.reserve(4);
    for (int i = 0; i < 4; ++i)
        a.man.push_back(res.load_sprites("man" + std::to_string(i)));

    a.back.reserve(4);
    for (int i = 0; i < 4; ++i)
        a.back.push_back(res.load_sprites("back" + std::to_string(i)));

    a.solid.reserve(4);
    for (int i = 0; i < 4; ++i)
        a.solid.push_back(res.load_sprites("solid" + std::to_string(i)));

    a.anim.reserve(6);
    for (int i = 0; i < 6; ++i)
        a.anim.push_back(res.load_sprites("anim" + std::to_string(i)));

    a.sfx   = res.load_sounds("duke1");
    a.sfx_b = res.load_sounds("duke1-b");

    // Full-screen frontend images (sub_1f5ad: dn.dnx, credits.dnx),
    // the new-game intro (sub_23c8b: badguy.dnx, sub_23de4: duke.dnx) and
    // the episode finale scene (sub_23f3d: end.dnx).
    a.screen_dn = res.load_screen("dn");
    a.screen_credits = res.load_screen("credits");
    a.screen_badguy = res.load_screen("badguy");
    a.screen_duke = res.load_screen("duke");
    a.screen_end = res.load_screen("end");
    return a;
}

} // namespace duke::loaders
