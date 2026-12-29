#include "game/intro.hpp"

#include <algorithm>
#include <iterator>

#include "game/screens.hpp"
#include "renderer/palette.hpp"
#include "renderer/renderer.hpp"
#include "renderer/types.hpp"

namespace duke::game {

namespace {

// The fade (sub_20a89 / sub_20916 / sub_208e9): the 16 registers of the
// palette one by one; in the remake - 4 steps per frame (as in the menu).
constexpr int kFadeSteps = 16;
constexpr int kFadePerFrame = 4;

// sub_208e9: all the 16 registers of the palette receive the color 0x17
// (EGA 0x17 - kPalette[15]), the frame is filled with it more and more
// densely.
constexpr int kFlashColorIndex = 15;

} // namespace

void Intro::reset()
{
    stage_ = Stage::BadguyImage;
    pending_ = Stage::BadguyImage;
    switching_ = true; // sub_20a89: the fade out of the screen of the menu
    menu_fading_ = true;
    fade_ = 0;
    reset_prompt();
    flash_ = 0;
}

void Intro::debug_set_stage(Stage s)
{
    stage_ = s;
    pending_ = s;
    switching_ = false;
    menu_fading_ = false;
    fade_ = 0;
    flash_ = 0;
    reset_prompt();
}

void Intro::reset_prompt()
{
    prompt_step_ = 0;
    prompt_pressed_ = false;
}

bool Intro::update(uint8_t sc, bool released, bool pad_key)
{
    if (stage_ == Stage::Done)
        return true;
    const bool key = sc != 0 || pad_key; // "any key" (the keyboard or the pad)

    // The fades: the fade out -> the change of the stage -> the fade in
    // (sub_20a89 -> sub_20916).
    if (switching_) {
        fade_ = std::min(kFadeSteps, fade_ + kFadePerFrame);
        if (fade_ >= kFadeSteps) {
            switching_ = false;
            menu_fading_ = false; // the screen of the menu is extinguished,
                                  // further - the picture of the intro
            stage_ = pending_;
            fade_ = kFadeSteps; // further the fade in from the completely
                                // black frame
            reset_prompt();
        }
        return false;
    }
    if (fade_ > 0) {
        fade_ = std::max(0, fade_ - kFadePerFrame);
        return false;
    }

    switch (stage_) {
    case Stage::BadguyImage:
        // loc_20711: we wait for the release of the key (ds:0xA0FA & 0x80) -
        // it extinguishes the key, by which the menu item was chosen; then
        // sub_244b7.
        if (!released)
            return false;
        stage_ = Stage::BadguyDialog;
        reset_prompt();
        return false;

    case Stage::BadguyDialog:
        // sub_23150: the animation of the hint and the waiting for the key.
        if (!prompt_pressed_)
            ++prompt_step_;
        if (key) {
            prompt_pressed_ = true; // the final frame 0x37A0
            // sub_20a89 -> sub_23e48 (duke.dnx) -> sub_20916.
            switching_ = true;
            pending_ = Stage::DukeImage;
            fade_ = 0;
        }
        return false;

    case Stage::DukeImage:
        // loc_2073b: we wait for the release of the key, then sub_24518.
        if (!released)
            return false;
        stage_ = Stage::DukeDialog;
        reset_prompt();
        return false;

    case Stage::DukeDialog:
        if (!prompt_pressed_)
            ++prompt_step_;
        if (key) {
            prompt_pressed_ = true;
            stage_ = Stage::Flash; // sub_208e9(0x14)
            flash_ = 0;
        }
        return false;

    case Stage::Flash:
        // sub_208e9: 16 steps of the fade of the palette to the color 0x17.
        if (flash_ < kFadeSteps) {
            flash_ += kFadePerFrame;
            return false;
        }
        stage_ = Stage::Done;
        return true;

    case Stage::Done:
        return true;
    }
    return false;
}

uint16_t Intro::palette_mask() const
{
    if (switching_)
        return renderer::fade_out_mask(fade_); // sub_20a89: the registers
                                               // 0..fade_-1
    if (fade_ > 0)
        return renderer::fade_in_mask(kFadeSteps - fade_); // sub_20916
    return 0;
}

int Intro::prompt_frame() const
{
    if (stage_ != Stage::BadguyDialog && stage_ != Stage::DukeDialog
        && stage_ != Stage::Flash)
        return -1;
    return screens::prompt_frame(prompt_step_, prompt_pressed_);
}

int Intro::prompt_x() const
{
    if (stage_ == Stage::BadguyDialog)
        return data::kIntroBadguyPromptCol * 8;
    if (stage_ == Stage::DukeDialog || stage_ == Stage::Flash)
        return data::kIntroDukePromptCol * 8;
    return -1;
}

int Intro::prompt_y() const
{
    return prompt_x() < 0 ? -1 : data::kIntroPromptRow * 8;
}

void Intro::draw_dialog(renderer::Renderer& r, int page,
                        const data::MenuTextLine* lines, size_t n,
                        int prompt_col) const
{
    // sub_2466c(rows=2, top_row=9, page) -> x = page * 8; sub_24096 - the
    // lines rows 0x13..0x16 (the column from the data: 1 in the sub_244b7,
    // 0x0b in the sub_24518); sub_23150 - the hint (col, row 0x16).
    screens::draw_window(r, page * 8, data::kIntroWindowTopRow, data::kIntroWindowRows);
    for (size_t i = 0; i < n; ++i) {
        r.draw_text(renderer::FontId::Game, lines[i].text,
                    int(lines[i].col) * 8, int(lines[i].row) * 8);
    }
    screens::draw_prompt(r, prompt_step_, prompt_pressed_, prompt_col,
                         data::kIntroPromptRow);
}

void Intro::draw(renderer::Renderer& r) const
{
    using renderer::ScreenImageId;

    switch (stage_) {
    case Stage::BadguyImage:
        r.draw_image(ScreenImageId::BadGuy, 0, 0);
        break;

    case Stage::BadguyDialog:
        r.draw_image(ScreenImageId::BadGuy, 0, 0);
        draw_dialog(r, data::kIntroBadguyPage, data::kIntroBadguyLines,
                    std::size(data::kIntroBadguyLines), data::kIntroBadguyPromptCol);
        break;

    case Stage::DukeImage:
        r.draw_image(ScreenImageId::Duke, 0, 0);
        break;

    case Stage::DukeDialog:
    case Stage::Flash:
        r.draw_image(ScreenImageId::Duke, 0, 0);
        draw_dialog(r, data::kIntroDukePage, data::kIntroDukeLines,
                    std::size(data::kIntroDukeLines), data::kIntroDukePromptCol);
        if (stage_ == Stage::Flash) {
            // sub_208e9: the frame is filled with the color 0x17 (the
            // registers 15->0x17).
            const uint8_t alpha = static_cast<uint8_t>(
                (std::min(flash_, kFadeSteps) * 255 + kFadeSteps / 2) / kFadeSteps);
            r.fill_rect(renderer::ScreenRect{0, 0, renderer::kLogicalWidth,
                                             renderer::kLogicalHeight},
                        renderer::kPalette[kFlashColorIndex], alpha);
        }
        break;

    case Stage::Done:
        r.draw_image(ScreenImageId::Duke, 0, 0);
        break;
    }
}

} // namespace duke::game
