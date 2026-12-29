// ============================================================================
// main.cpp — entry point of the Duke Nukem 1 remake (SDL3).
//
// M0: argument parsing, platform (window/renderer), Boot (resources/config/
// high scores), starting the main loop (Boot -> Playing, stub).
//
// Usage:
//   duke_remake [--res <dir>] [--episode <1|2|3>] [--level <N>] [--frames <N>]
//               [--quiet] [--camera <x> <y>] [--screenshot <file.bmp>] [--play]
//     --res        directory with episode resources (*.dn1..*.dn3), default: original
//     --episode    episode number 1..3 (suffix .dn1/.dn2/.dn3), default: 1
//     --level      auto-start level 1..12 (skip menu; object diagnostics)
//     --frames     exit after N rendered frames (0 = unlimited)
//     --quiet      do not print the Boot summary
//     --camera     starting camera in original X/Y units (diagnostics)
//     --screenshot save the frame to BMP (diagnostics/golden tests)
//     --play       straight to Playing (contour 1), no menu (M8)
//     --finale     straight to the episode finale scene (sub_1f2b7) with splash
//     --menu-screen screen for a screenshot (menu: title/main/credits/story/story2..5/
//                  ordering/ordering2/nodemo/quit; new game intro: intro/
//                  introdialog/introduke/introducedialog; M9: highscores/
//                  nameentry/gameover/quitdialog; M10: pause/hint/sound/help/
//                  saveslot/restore/notfound/...; M11: demoa/demob —
//                  demo playback; M12: instructions/keyremap/secrettip/
//                  secretnotes<N>, finale/finaledialog/finalecontinue/
//                  finaleordering/finaleordering2/finalenoboss), no key presses
// ============================================================================

#include <cstdlib>
#include <exception>
#include <iostream>
#include <string>

#include "data/tables.hpp"
#include "game/game.hpp"
#include "platform/sdl_app.hpp"

namespace {

void print_usage(std::ostream& os)
{
    os << "Usage: duke_remake [--res <dir>] [--episode <1|2|3>] [--level <N>] [--frames <N>]\n"
       << "                    [--quiet] [--camera <x> <y>] [--screenshot <file.bmp>]\n"
       << "                    [--play] [--finale] [--menu-screen <name>]\n"
       << "  --res        directory with episode resources (*.dn1..*.dn3), default: original\n"
       << "  --episode    episode number 1..3 (suffix .dn1/.dn2/.dn3), default: 1\n"
       << "  --level      auto-start level 1..12 (skip menu, for object diagnostics)\n"
       << "  --frames     stop after N rendered frames (0 = unlimited), default: 0\n"
       << "  --quiet      suppress boot summary\n"
       << "  --camera     initial camera in original X/Y units (for diagnostics)\n"
       << "  --screenshot save rendered frame to BMP (diagnostics/golden tests)\n"
       << "  --finale     start the episode finale scene (sub_1f2b7) immediately\n"
       << "  --menu-screen open a screen directly (menu: title/main/credits/story/\n"
       << "               story2..5/ordering/ordering2/nodemo/quit; intro: intro/\n"
       << "               introdialog/introduke/introducedialog; M9: highscores/\n"
       << "               nameentry/gameover/quitdialog/transition; M10: pause/hint/\n"
       << "               sound/help/saveslot/saveresult/savefail/savelimit/restart/\n"
       << "               gamesetup/restore/notfound/helphighscores; M11: demoa/demob;\n"
       << "               M12: instructions/keyremap/secrettip/secretnotes<N>,\n"
       << "               finale/finaledialog/finalecontinue/finaleordering/\n"
       << "               finaleordering2/finalenoboss)\n";
}

} // namespace

int main(int argc, char** argv)
{
    duke::game::BootConfig cfg;
    cfg.resource_dir = "original";
    cfg.episode = duke::loaders::Episode::One;
    cfg.log = true;

    uint64_t max_frames = 0;
    bool has_camera = false;
    uint16_t camera_x = 0;
    uint16_t camera_y = 0;
    std::string screenshot;
    bool play_direct = false; // --play: straight to Playing (contour 1), no menu (M8)
    int start_level = 0;      // --level: auto-start level 1..12 (skip menu)
    std::string menu_screen;  // --menu-screen: menu screen for golden tests (M8)

    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--help" || arg == "-h") {
            print_usage(std::cout);
            return 0;
        }
        if (arg == "--res" && i + 1 < argc) {
            cfg.resource_dir = argv[++i];
        } else if (arg == "--episode" && i + 1 < argc) {
            const int ep = std::atoi(argv[++i]);
            if (ep < 1 || ep > 3) {
                std::cerr << "[error] --episode must be 1..3\n";
                return 2;
            }
            cfg.episode = static_cast<duke::loaders::Episode>(ep);
        } else if (arg == "--level" && i + 1 < argc) {
            start_level = std::atoi(argv[++i]);
            if (start_level < 1 || start_level > duke::data::kLevelCount) {
                std::cerr << "[error] --level must be 1.."
                          << duke::data::kLevelCount << "\n";
                return 2;
            }
        } else if (arg == "--frames" && i + 1 < argc) {
            max_frames = std::strtoull(argv[++i], nullptr, 10);
        } else if (arg == "--camera" && i + 2 < argc) {
            camera_x = static_cast<uint16_t>(std::strtoul(argv[++i], nullptr, 0));
            camera_y = static_cast<uint16_t>(std::strtoul(argv[++i], nullptr, 0));
            has_camera = true;
        } else if (arg == "--screenshot" && i + 1 < argc) {
            screenshot = argv[++i];
        } else if (arg == "--quiet") {
            cfg.log = false;
        } else if (arg == "--play") {
            play_direct = true;
        } else if (arg == "--finale") {
            // M12: straight to the episode finale scene (sub_1f2b7), with splash.
            menu_screen = "finalestart";
        } else if (arg == "--menu-screen" && i + 1 < argc) {
            menu_screen = argv[++i];
        } else {
            std::cerr << "[error] unknown argument: " << arg << "\n";
            print_usage(std::cerr);
            return 2;
        }
    }

    try {
        // M0: window 1280x960 (x4 of 320x200, 4:3), resizable, native output.
        duke::platform::SdlApp app("DNukum SDL", 1280, 960);
        duke::game::Game game(app);
        game.start_in_menu(!play_direct);
        game.set_start_level(start_level);
        game.set_menu_screen(menu_screen);
        game.boot(cfg);
        if (has_camera)
            game.set_camera(camera_x, camera_y);
        if (!screenshot.empty())
            game.set_screenshot_path(screenshot);
        game.run(max_frames);
    } catch (const std::exception& e) {
        std::cerr << "[error] " << e.what() << "\n";
        return 1;
    }
    return 0;
}
