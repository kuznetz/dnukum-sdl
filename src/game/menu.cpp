#include "game/menu.hpp"

#include <algorithm>

#include "game/screens.hpp"
#include "renderer/palette.hpp"
#include "renderer/renderer.hpp"
#include "renderer/types.hpp"

namespace duke::game {

using duke::renderer::FontId;
using duke::renderer::ScreenImageId;
using duke::renderer::SrcRect;
using duke::renderer::TileRef;

namespace {

// The scan codes of the PC set 1 (the ds:0xA0FA of the original).
constexpr uint8_t kScEsc = 0x01;
constexpr uint8_t kScQ = 0x10;
constexpr uint8_t kScR = 0x13;
constexpr uint8_t kScT = 0x14;
constexpr uint8_t kScY = 0x15;
constexpr uint8_t kScI = 0x17;
constexpr uint8_t kScO = 0x18;
constexpr uint8_t kScP = 0x19;
constexpr uint8_t kScEnter = 0x1C;
constexpr uint8_t kScS = 0x1F;
constexpr uint8_t kScG = 0x22;
constexpr uint8_t kScH = 0x23;
constexpr uint8_t kScC = 0x2E;
constexpr uint8_t kScV = 0x2F;
constexpr uint8_t kScSpace = 0x39;

// The frame of the window (sub_2466c with the page = 7 -> x = 7*8 = 56):
// the border tiles 0x3220..0x3320.
constexpr int kWindowX = 56;      // the page 7 (the byte) * 8 pixels
constexpr int kWindowCols = 13;   // 13 tiles: x = 56..263
constexpr uint16_t kTileBody = 0x3220;
constexpr uint16_t kTileTopLeft = 0x3240;
constexpr uint16_t kTileTopRight = 0x3260;
constexpr uint16_t kTileBottomLeft = 0x3280;
constexpr uint16_t kTileBottomRight = 0x32A0;
constexpr uint16_t kTileLeftSide = 0x32C0;
constexpr uint16_t kTileRightSide = 0x32E0;
constexpr uint16_t kTileTop = 0x3300;
constexpr uint16_t kTileBottom = 0x3320;

// The background of the text screens (sub_20b66(0x1710)): the tile 0x1710
// = the half-tile offset in the block back3 (0x1200): the rows 8..15 of
// the tile 0x1700 + the rows 0..7 of the tile 0x1720.
constexpr uint16_t kTilePatternTop = 0x1700;    // 0x1710 - 0x10
constexpr uint16_t kTilePatternBottom = 0x1720; // 0x1710 + 0x10

// The fade (sub_20a89/sub_20916): the 16 registers of the palette one by
// one, in the remake - 4 steps per frame.
constexpr int kFadeSteps = 16;
constexpr int kFadePerFrame = 4;

// sub_23150: the cursor-hint "press the key" - the 16x16 sprites of the
// OBJECT1 No.35..39 (the offset 0x3520 + n*0xA0; the left top 8x8 part is
// used): the frames 35..38 - the animation, 39 - after the pressing of the
// key.
constexpr uint16_t kPromptOffset = 0x3520;
constexpr int kPromptAnimFrames = 4;

// sub_245fe(7): sub_23150(0x0c, si+0x10) -> y = 0x0c*8, x = (7+0x10)*8.
constexpr int kQuitPromptX = (7 + 0x10) * 8; // 184
constexpr int kQuitPromptY = 0x0c * 8;       // 96
// sub_216f9: sub_23150(0x1f, 0x0a) -> x = 0x1f*8, y = 0x0a*8.
constexpr int kNoDemoPromptX = 0x1f * 8; // 248
constexpr int kNoDemoPromptY = 0x0a * 8; // 80

// M13: the gamepad cursor of the main menu. The selectable items are the rows
// 9..19 of kMainMenuLines (11 items: the title and the dashes are skipped).
// The item text starts in column 10 (column 7 + 3 leading spaces); the 16 px
// cursor takes 2 character columns, so it stands in column 8 (x = 64) - its
// right edge touches the text.
constexpr int kMainItemFirstRow = 9;
constexpr int kMainItemCount = 11;
constexpr int kMainCursorX = 8 * 8; // column 8
// The 16 px sprite on the 8 px text row: from the top of the text row (half a
// character lower than the first variant - that one was not aligned with the
// text).
constexpr int kCursorYOffset = 0;

} // namespace

void Menu::reset()
{
    screen_ = Screen::Title;
    pending_ = Screen::Title;
    under_ = Screen::Title;
    page_ = 0;
    pending_page_ = 0;
    switching_ = false;
    fade_ = kFadeSteps;
    main_item_ = 0;
    reset_prompt();
}

void Menu::reset_prompt()
{
    prompt_step_ = 0;
    prompt_pressed_ = false;
}

void Menu::request(Screen s, int page)
{
    pending_ = s;
    pending_page_ = page;
    switching_ = true;
}

void Menu::show(Screen s, int page)
{
    screen_ = s;
    pending_ = s;
    page_ = page;
    pending_page_ = page;
    switching_ = false;
    fade_ = 0;
    if (s == Screen::Main)
        main_item_ = 0; // the cursor starts at the first item
    reset_prompt();
}

void Menu::set_main_screen(bool fade_in)
{
    // M9: the return from the table of the high scores to the main menu
    // (loc_111cc: sub_23b96 draws the title, sub_2466c/sub_2419e - the
    // window of the menu, sub_20916 - the fade in).
    show(Screen::Main);
    if (fade_in)
        fade_ = kFadeSteps; // fade_in_mask(kFadeSteps - fade_) = 0xFFFF
}

void Menu::debug_set_screen(Screen s, int page, Screen dialog_background)
{
    screen_ = s;
    pending_ = s;
    under_ = dialog_background;
    page_ = page;
    pending_page_ = page;
    switching_ = false;
    fade_ = 0;
    main_item_ = 0;
    reset_prompt();
}

uint16_t Menu::palette_mask() const
{
    if (switching_)
        return renderer::fade_out_mask(fade_); // sub_20a89: the registers
                                               // 0..fade_-1
    if (fade_ > 0)
        return renderer::fade_in_mask(kFadeSteps - fade_); // sub_20916
    return 0;
}

bool Menu::has_prompt() const
{
    return screen_ == Screen::QuitConfirm || screen_ == Screen::NoUserDemo;
}

int Menu::prompt_frame() const
{
    if (!has_prompt())
        return -1;
    if (prompt_pressed_)
        return kPromptAnimFrames; // the final frame 0x37A0 (the sprite
                                  // No.39)
    return prompt_step_ % kPromptAnimFrames;
}

int Menu::prompt_x() const
{
    if (screen_ == Screen::QuitConfirm)
        return kQuitPromptX;
    if (screen_ == Screen::NoUserDemo)
        return kNoDemoPromptX;
    return -1;
}

int Menu::prompt_y() const
{
    if (screen_ == Screen::QuitConfirm)
        return kQuitPromptY;
    if (screen_ == Screen::NoUserDemo)
        return kNoDemoPromptY;
    return -1;
}

Menu::Result Menu::update(uint8_t sc, const platform::GamepadState& gp)
{
    // The hint sub_23150 and the main-menu cursor blink independently of the
    // input.
    if ((has_prompt() && !prompt_pressed_) || screen_ == Screen::Main)
        ++prompt_step_;

    // The fade: the fade out -> the change of the screen -> the fade in
    // (sub_20a89/sub_20916).
    if (switching_) {
        fade_ = std::min(kFadeSteps, fade_ + kFadePerFrame);
        if (fade_ >= kFadeSteps) {
            switching_ = false;
            screen_ = pending_;
            page_ = pending_page_;
            reset_prompt();
        }
        return Result{};
    }
    if (fade_ > 0) {
        fade_ = std::max(0, fade_ - kFadePerFrame);
        return Result{};
    }
    if (sc == 0 && !gp.any())
        return Result{};

    // The dialog/message is drawn over the previous screen (sub_245fe,
    // sub_216f9 do not clear the window) - we remember the background
    // under the dialog.
    const auto remember_background = [this]() {
        if (screen_ != Screen::QuitConfirm && screen_ != Screen::NoUserDemo)
            under_ = screen_;
    };

    switch (screen_) {
    case Screen::Title:
        // The title screen: Q/Esc - the question about the exit, any other
        // - the menu. Gamepad: A - the menu, Start/B - the question.
        remember_background();
        if (sc == kScQ || sc == kScEsc || gp.start || gp.b)
            show(Screen::QuitConfirm); // sub_245fe over the title, without
                                       // the fade
        else
            show(Screen::Main); // loc_10f78: the window immediately over
                                // the title
        return Result{};

    case Screen::Main: {
        // M13: the gamepad moves the cursor over the 11 items (cyclic), A
        // confirms the item, B exits (like Q/Esc). The keyboard hot keys
        // work as in the original and do not depend on the cursor.
        if (gp.up)
            main_item_ = (main_item_ + kMainItemCount - 1) % kMainItemCount;
        if (gp.down)
            main_item_ = (main_item_ + 1) % kMainItemCount;
        int item = -1;
        switch (sc) {
        case kScS:      // S)tart a new game
        case kScEnter:  // Enter
        case kScSpace:  // Space
            item = 0;
            break;
        case kScR:      // R)estore an old game (sub_10a96, M9)
            item = 1;
            break;
        case kScI:      // I)nstructions
            item = 2;
            break;
        case kScO:      // O)rdering information
            item = 3;
            break;
        case kScG:      // G)ame setup (sub_109fa) — M10
            item = 4;
            break;
        case kScH:      // H)igh scores (sub_22620) — M9
            item = 5;
            break;
        case kScP:      // P)reviews/Main Demo!
            item = 6;
            break;
        case kScV:      // V)iew user demo
            item = 7;
            break;
        case kScT:      // T)itle screen
            item = 8;
            break;
        case kScC:      // C)redits
            item = 9;
            break;
        case kScQ:      // Q)uit to DOS
        case kScEsc:
            item = 10;
            break;
        default:
            break;
        }
        if (item < 0 && gp.a)
            item = main_item_; // the selected item
        if (item < 0 && (gp.b || gp.start))
            item = 10; // exit: QuitConfirm, as Q/Esc
        if (item < 0)
            return Result{};
        return activate_main_item(item);
    }

    case Screen::Credits:
        request(Screen::Main); // loc_111cc: the fade out -> the title+the
                               // menu -> the fade in
        return Result{};

    case Screen::Story:
        // sub_20f0c: the pages 2..5 are drawn immediately, without the
        // fade.
        if (page_ + 1 < static_cast<int>(duke::data::kStoryPageCount))
            show(Screen::Story, page_ + 1);
        else
            request(Screen::Main);
        return Result{};

    case Screen::Ordering1:
        // sub_20bd4 -> sub_239f4 -> sub_20d71: the page 2 without the fade.
        show(Screen::Ordering2);
        return Result{};

    case Screen::Ordering2:
        request(Screen::Main);
        return Result{};

    case Screen::NoUserDemo:
        // sub_216f9: waits for the ENTER (0x1c; on the pad - A); the other
        // keys restart the animation of the hint (sub_23150 is called anew).
        prompt_step_ = 0;
        if (sc == kScEnter || gp.a) {
            prompt_pressed_ = true;
            request(Screen::Main); // loc_111cc
        }
        return Result{};

    case Screen::QuitConfirm:
        // sub_245fe: sub_23150 draws the final frame at any pressing;
        // 'Y' (or A on the pad) - the exit, otherwise the return to the menu.
        prompt_pressed_ = true;
        if (sc == kScY || gp.a)
            return Result{Result::Kind::Quit};
        if (under_ == Screen::Title)
            show(Screen::Main); // loc_10f46: the menu immediately over the
                                // title
        else
            request(Screen::Main); // loc_111cc: the fade out -> the
                                   // title+the menu -> the fade in
        return Result{};
    }
    return Result{};
}

// M13: the action of the main-menu item: the keyboard hot keys and the gamepad
// cursor (A) go through this one place. item - the index in the rows 9..19 of
// kMainMenuLines: 0 S)tart, 1 R)estore, 2 I)nstructions, 3 O)rdering,
// 4 G)ame setup, 5 H)igh scores, 6 P)reviews, 7 V)iew user demo, 8 T)itle,
// 9 C)redits, 10 Q)uit.
Menu::Result Menu::activate_main_item(int item)
{
    switch (item) {
    case 0:
        return Result{Result::Kind::StartGame};
    case 1:
        return Result{Result::Kind::RestoreGame};
    case 2:
        request(Screen::Story, 0);
        break;
    case 3:
        request(Screen::Ordering1);
        break;
    case 4:
        return Result{Result::Kind::GameSetup};
    case 5:
        return Result{Result::Kind::HighScores};
    case 6:
        return Result{Result::Kind::MainDemo};
    case 7:
        // sub_216f9 over the menu, without the fade.
        under_ = Screen::Main;
        if (user_demo_)
            return Result{Result::Kind::UserDemo};
        show(Screen::NoUserDemo);
        break;
    case 8:
        request(Screen::Title);
        break;
    case 9:
        request(Screen::Credits);
        break;
    case 10:
        // sub_245fe over the menu, without the fade.
        under_ = Screen::Main;
        show(Screen::QuitConfirm);
        break;
    default:
        break;
    }
    return Result{};
}

void Menu::draw_window(renderer::Renderer& r, int top_row, int rows) const
{
    // sub_2466c(rows, top_row, 7): the frame of 13 tiles, the height rows +
    // 1 tile (the top frame - the row top_row, the inner -
    // top_row+1..top_row+rows-1, the bottom frame - the row top_row +
    // rows).
    const int x0 = kWindowX;
    const int y0 = top_row * 16;
    const int x_last = x0 + (kWindowCols - 1) * 16;

    // The top frame.
    r.draw_tile(TileRef{kTileTopLeft}, x0, y0);
    for (int c = 1; c < kWindowCols - 1; ++c)
        r.draw_tile(TileRef{kTileTop}, x0 + c * 16, y0);
    r.draw_tile(TileRef{kTileTopRight}, x_last, y0);

    // The sides and the background of the inner rows.
    for (int rr = 1; rr < rows; ++rr) {
        const int y = y0 + rr * 16;
        r.draw_tile(TileRef{kTileLeftSide}, x0, y);
        for (int c = 1; c < kWindowCols - 1; ++c)
            r.draw_tile(TileRef{kTileBody}, x0 + c * 16, y);
        r.draw_tile(TileRef{kTileRightSide}, x_last, y);
    }

    // The bottom frame.
    const int yb = y0 + rows * 16;
    r.draw_tile(TileRef{kTileBottomLeft}, x0, yb);
    for (int c = 1; c < kWindowCols - 1; ++c)
        r.draw_tile(TileRef{kTileBottom}, x0 + c * 16, yb);
    r.draw_tile(TileRef{kTileBottomRight}, x_last, yb);
}

void Menu::draw_lines(renderer::Renderer& r, const duke::data::MenuTextLine* lines, size_t n) const
{
    // sub_24096: the row/column in the 8x8 character cells, the font
    // FONT1/FONT2.
    for (size_t i = 0; i < n; ++i)
        r.draw_text(FontId::Game, lines[i].text, lines[i].col * 8, lines[i].row * 8);
}

void Menu::draw_main(renderer::Renderer& r) const
{
    // sub_10e0f: first the title picture, over it - the window of the menu
    // (sub_2466c with the height=8, the top=2) and the 13 lines
    // (sub_2419e).
    r.draw_image(ScreenImageId::Title, 0, 0);
    draw_window(r, 2, 8);
    draw_lines(r, duke::data::kMainMenuLines, std::size(duke::data::kMainMenuLines));
    // M13: the gamepad cursor - the OBJECT1 16x16 blinking pointer
    // (sub_23150) to the left of the selected item.
    const int row = kMainItemFirstRow + main_item_;
    screens::draw_prompt_px(r, prompt_step_, /*pressed=*/false,
                            kMainCursorX, row * 8 + kCursorYOffset);
}

void Menu::draw_text_page(renderer::Renderer& r, const duke::data::MenuTextPage& page) const
{
    // sub_20b66(0x1710): the screen is filled with one tile-half-tile
    // 20x13.
    for (int row = 0; row * 16 < duke::renderer::kLogicalHeight; ++row) {
        for (int col = 0; col * 16 < duke::renderer::kLogicalWidth; ++col) {
            const int x = col * 16;
            const int y = row * 16;
            r.draw_tile_region(TileRef{kTilePatternTop}, SrcRect{0, 8, 16, 8}, x, y);
            r.draw_tile_region(TileRef{kTilePatternBottom}, SrcRect{0, 0, 16, 8}, x, y + 8);
        }
    }
    draw_lines(r, page.lines, page.count);
}

void Menu::draw_dialog(renderer::Renderer& r, int top_row, int rows,
                       const duke::data::MenuTextLine* lines, size_t n) const
{
    // The window is drawn over the screen-background (under it - under_).
    switch (under_) {
    case Screen::Title:
        r.draw_image(ScreenImageId::Title, 0, 0);
        break;
    case Screen::Main:
    default:
        draw_main(r);
        break;
    }
    draw_window(r, top_row, rows);
    draw_lines(r, lines, n);
}

void Menu::draw_prompt(renderer::Renderer& r) const
{
    const int frame = prompt_frame();
    if (frame < 0)
        return;
    // sub_23150: the frame 0..3 - the animation
    // (0x3520/0x35C0/0x3660/0x3700), 4 - the final 0x37A0 after the
    // pressing of the key.
    const uint16_t offset = static_cast<uint16_t>(kPromptOffset + frame * 0xA0);
    r.draw_sprite(renderer::object_bank_sprite(offset), prompt_x(), prompt_y());
}

void Menu::draw(renderer::Renderer& r) const
{
    switch (screen_) {
    case Screen::Title:
        r.draw_image(ScreenImageId::Title, 0, 0);
        break;
    case Screen::Main:
        draw_main(r);
        break;
    case Screen::Credits:
        r.draw_image(ScreenImageId::Credits, 0, 0);
        break;
    case Screen::Story:
        draw_text_page(r, duke::data::kStoryPages[size_t(page_)]);
        break;
    case Screen::Ordering1:
        draw_text_page(r, duke::data::kOrderingPages[0]);
        break;
    case Screen::Ordering2:
        draw_text_page(r, duke::data::kOrderingPages[1]);
        break;
    case Screen::NoUserDemo:
        // sub_216f9: the window sub_2466c(height=2, top=3) + the 4 lines
        // + the hint.
        draw_dialog(r, 3, 2, duke::data::kNoUserDemoLines,
                    std::size(duke::data::kNoUserDemoLines));
        draw_prompt(r);
        break;
    case Screen::QuitConfirm:
        // sub_245fe: the window sub_2466c(height=1, top=5) + the 2 lines
        // + the hint.
        draw_dialog(r, 5, 1, duke::data::kQuitConfirmLines,
                    std::size(duke::data::kQuitConfirmLines));
        draw_prompt(r);
        break;
    }
}

} // namespace duke::game
