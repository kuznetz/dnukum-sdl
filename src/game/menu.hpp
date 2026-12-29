#pragma once
// ============================================================================
// menu.hpp - the frontend: the title screen and the main menu (M8, the
// contour 2).
//
// The correspondence to the original:
//   sub_10e0f  the frontend: the title screen + the text menu + the
//              sub-screens -> Menu::update/Menu::draw
//   sub_20685  the choice of the item and the transitions ->
//              Game::update_menu
//   sub_23b96  the title screen (dn.dnx)            -> draw_image(Title)
//   sub_23a3d  credits (credits.dnx)                -> draw_image(Credits)
//   sub_2466c  the frame of the window from the border tiles 0x3220..0x3320
//   sub_2419e  the 13 lines of the menu (kMainMenuLines) -> draw_lines
//   sub_20f0c  Instructions/The Story, 5 pages      -> Screen::Story
//   sub_20bd4  Ordering information, the pages 1/2  -> Screen::Ordering1/2
//   sub_245fe  the dialog "Are you sure..." (Y/N)   -> Screen::QuitConfirm
//   sub_216f9  "This option will be available..."   -> Screen::NoUserDemo
//   sub_23150  the blinking cursor-hint (OBJECT1 No.35..39) -> draw_prompt
//   sub_20a89/sub_20916  the fades of the palette (16 registers) ->
//              palette_mask
//   sub_20b66  the background of the text screens: the tile 0x1710 of the
//              bank back3 (the half-tile)
//
// In the original the menu is not a list with the cursor: on the title
// screen any key opens the window with the list of the hot keys
// (S/R/I/O/G/H/P/V/T/C/Q), each of which immediately performs the item.
// Enter/Space = to start the game.
//
// The navigation (the scan codes of the PC set 1, as the ds:0xA0FA of the
// original):
//   Title       : any key -> Main; Q(0x10)/Esc(0x01) -> QuitConfirm
//   Main        : S(0x1F)/Enter(0x1C)/Space(0x39) -> the start of the game
//                 (return 1)
//                 R(0x13) -> Restore (return 3, M9)
//                 I(0x17) -> Story, O(0x18) -> Ordering, C(0x2E) -> Credits
//                 T(0x14) -> Title, P(0x19) -> the main demo (return 5)
//                 V(0x2F) -> the demo of the user (return 2) or the message
//                 Q(0x10)/Esc(0x01) -> QuitConfirm
//                 G(0x22) -> outside M8/M9 (Game Setup - sub_109fa, M10)
//                 H(0x23) -> the table of the high scores (sub_22620, M9)
//                 -> HighScores
//   Credits/Story/Ordering: any key - the next page/the return to the Main.
//   NoUserDemo  : waits for the ENTER (sub_216f9), then the return to the
//                 Main.
//   QuitConfirm : 'Y' -> the exit (return 0), any other key -> Main.
//
// The fades of the palette (sub_20a89 fade out / sub_20916 fade in): 16
// steps, in the remake - 4 steps per frame; the extinguishing/
// restoration of the registers 0..15 goes one by one, as the INT 10h
// AX=1000h in the original (fade_out_mask/fade_in_mask); the renderer
// receives the mask of the extinguished indexes (palette_mask()). During
// the fade the input is not read. The screens, which the original draws
// without the fade (the dialogs sub_245fe/sub_216f9, the pages of the
// Story, the Ordering1 -> Ordering2, the Title -> Main), are switched
// immediately (show()).
// ============================================================================

#include <cstddef>
#include <cstdint>

#include "data/menu_texts.hpp"
#include "platform/gamepad.hpp"

namespace duke::renderer {
class Renderer;
}

namespace duke::game {

class Menu {
public:
    // The screen of the frontend.
    enum class Screen : uint8_t {
        Title,        // the title picture dn.dnx (sub_23b96)
        Main,         // dn.dnx + the window + the 13 lines (sub_2466c +
                      // sub_2419e)
        Credits,      // credits.dnx (sub_23a3d)
        Story,        // Instructions/The Story, 5 pages (sub_20f0c)
        Ordering1,    // Ordering information, the page 1 (sub_20bd4)
        Ordering2,    // Ordering information, the page 2 (sub_20d71)
        NoUserDemo,   // the message sub_216f9 (the USERDEMO is absent)
        QuitConfirm,  // the dialog "Are you sure..." (sub_245fe)
    };

    // The result of the frame of the menu (the values correspond to the
    // return of sub_10e0f).
    struct Result {
        enum class Kind {
            None,
            StartGame,    // return 1 (sub_20685 loc_206d9)
            UserDemo,     // return 2 (the playback of the buffer A)
            RestoreGame,  // return 3 (sub_10a96, M10)
            MainDemo,     // return 5 (the playback of the buffer B)
            Quit,         // return 0 (sub_2060c, the exit)
            HighScores,   // 'H' -> sub_22620 (the table of the high scores,
                          // M9)
            GameSetup,    // 'G' -> sub_109fa (GAME SETUP, M10)
        } kind = Kind::None;
    };

    Menu() = default;

    // The reset to the title screen (the context of sub_10e0f: si = 7)
    // with the fade in.
    void reset();

    // Whether there is the loaded USERDEMO (ds:0x530E == 0 in the
    // original).
    void set_user_demo_available(bool on) { user_demo_ = on; }

    // Process the frame of the menu. sc - the make scan code of the PC
    // set 1 (0 - no event); gp - the gamepad press edges (M13, an
    // independent channel: the pad is not turned into scan codes).
    // The dimming moves independently of the input; the input during the
    // fade is ignored (the original waits for the completion of the
    // sub_20a89/sub_20916).
    Result update(uint8_t sc, const platform::GamepadState& gp = {});

    // Draw the current screen (the logical coordinates 320x200).
    void draw(renderer::Renderer& r) const;

    // M9: go to the main menu (Main). fade_in - with the fade (sub_20916):
    // the exit from the table of the high scores (loc_111cc: sub_23b96 ->
    // sub_2466c -> the fade in).
    void set_main_screen(bool fade_in = false);

    // Diagnostics/golden tests: go directly to the screen without the
    // fade.
    // dialog_background - the background under the dialog
    // (QuitConfirm/NoUserDemo).
    void debug_set_screen(Screen s, int page = 0, Screen dialog_background = Screen::Main);

    // The mask of the extinguished indexes of the palette for the current
    // step of the fade (sub_20a89/sub_20916): the bit i = 1 - the color of
    // the palette i is black.
    // 0 - without the fade, 0xFFFF - the whole frame is black.
    uint16_t palette_mask() const;

    // true - the fade is going (the input is not read).
    bool fading() const { return switching_ || fade_ > 0; }

    // The frame of the blinking cursor-hint sub_23150 (0..3 - the
    // animation OBJECT1 No.35..38, 4 - the final No.39 after the pressing;
    // -1 - there is no hint).
    int prompt_frame() const;

    // The position of the cursor-hint in the logical pixels (-1 - there is
    // no hint).
    int prompt_x() const;
    int prompt_y() const;

    // M13: the selected item of the main menu (0..kMainItemCount-1, the
    // rows 9..19 of kMainMenuLines). The cursor sprite is drawn to the left
    // of the item text: the OBJECT1 16x16 blinking pointer (sub_23150).
    int main_item() const { return main_item_; }

    Screen screen() const { return screen_; }
    int page() const { return page_; }

private:
    void request(Screen s, int page = 0); // fade out -> the change of the
                                          // screen -> fade in
    void show(Screen s, int page = 0);    // immediately, without the fade
    void reset_prompt();
    bool has_prompt() const;
    // M13: perform the main-menu item: the keyboard hot keys and the gamepad
    // cursor call it (item = the index in the rows 9..19 of kMainMenuLines).
    Result activate_main_item(int item);
    void draw_window(renderer::Renderer& r, int top_row, int rows) const;
    void draw_lines(renderer::Renderer& r, const data::MenuTextLine* lines, size_t n) const;
    void draw_main(renderer::Renderer& r) const;
    void draw_text_page(renderer::Renderer& r, const data::MenuTextPage& page) const;
    void draw_dialog(renderer::Renderer& r, int top_row, int rows,
                     const data::MenuTextLine* lines, size_t n) const;
    void draw_prompt(renderer::Renderer& r) const;

    Screen screen_ = Screen::Title;         // the current screen
    Screen pending_ = Screen::Title;        // the screen after the fade
    Screen under_ = Screen::Title;          // the background under the
                                            // dialog
    int page_ = 0;                          // the page of the Story
    int pending_page_ = 0;
    bool switching_ = false;                // fade out -> the change of
                                            // the screen
    int fade_ = 16;                         // 16 = black, 0 = normal
    bool user_demo_ = false;                // the USERDEMO is loaded
    int prompt_step_ = 0;                   // the counter of the animation
                                            // sub_23150
    bool prompt_pressed_ = false;           // the key is pressed -> the
                                            // frame 4
    int main_item_ = 0;                     // M13: the cursor of the main
                                            // menu (rows 9..19)
};

} // namespace duke::game
