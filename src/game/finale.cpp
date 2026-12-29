#include "game/finale.hpp"

#include <algorithm>
#include <cstddef>
#include <iterator>

#include "data/finale_texts.hpp"
#include "data/menu_texts.hpp"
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

// The fade (sub_20a89 / sub_20916): 16 registers of the palette, in the
// remake - 4 steps per frame (as in the Menu/Intro).
constexpr int kFadeSteps = 16;
constexpr int kFadePerFrame = 4;

// sub_1f2b7: three loops of the drawing of the OBJECT2 sprites over the
// END.DN1:
//   52 (y = 0x7d - si, 0x5820/0x58c0), 50 (y = 0x4a), 5 (0x5960 + si*0xa0).
constexpr int kSplashLoop1 = 0x34; // 52
constexpr int kSplashLoop2 = 0x32; // 50
constexpr int kSplashLoop3 = 5;
constexpr int kSplashSprites = kSplashLoop1 + kSplashLoop2 + kSplashLoop3;

// sub_1f29e(10) per sprite: in the original 10 ticks of the PIT (~69 ms),
// which is close to the period of the game frame (9 ticks at speed = 0) -
// one sprite per frame.

// loc_1f558: the waiting of 500 ticks (ds:0x02FB) - 500 / 9 ~= 56 frames.
constexpr int kNoTilesWaitFrames = 56;

// loc_1f42a: in the original the counter grows in the busy loop by the
// odd values of ds:0x02FB (it depends on the CPU), not by the ticks. For
// the remake - the frame thresholds: ~7.5 s until the window sub_22d53
// and ~37 s until the automatic transition to the badguy.dnx.
constexpr int kIdleDialogFrames = 120;
constexpr int kIdleAutoFrames = 600;

// The background of the text screens Ordering information
// (sub_20b66(0x1710)).
constexpr uint16_t kTilePatternTop = 0x1700;
constexpr uint16_t kTilePatternBottom = 0x1720;

// The screen column of the hero of the splash: sub_10424(..., x = 0x1a,
// y).
constexpr int kSplashSpriteX = 0x1a * 8; // 208 px

void draw_text_page(renderer::Renderer& r, const data::MenuTextLine* lines,
                    size_t n)
{
    for (int row = 0; row * 16 < renderer::kLogicalHeight; ++row) {
        for (int col = 0; col * 16 < renderer::kLogicalWidth; ++col) {
            const int x = col * 16;
            const int y = row * 16;
            r.draw_tile_region(TileRef{kTilePatternTop}, SrcRect{0, 8, 16, 8},
                               x, y);
            r.draw_tile_region(TileRef{kTilePatternBottom}, SrcRect{0, 0, 16, 8},
                               x, y + 8);
        }
    }
    screens::draw_lines(r, lines, n);
}

// sub_1f2b7: the sprites of the splash animation (the steps
// 0..sprite_steps_-1).
void draw_splash_sprites(renderer::Renderer& r, int sprite_steps)
{
    for (int step = 0; step < sprite_steps && step < kSplashSprites; ++step) {
        uint16_t offset = 0;
        int y = 0;
        if (step < kSplashLoop1) {
            const int local = step;
            const int di = (local % 2 == 0) ? 1 : 0;
            offset = static_cast<uint16_t>(0x5820 + di * 0xA0);
            y = 0x7d - local;
        } else if (step < kSplashLoop1 + kSplashLoop2) {
            const int local = step - kSplashLoop1;
            const int di = (local % 2 == 0) ? 1 : 0;
            offset = static_cast<uint16_t>(0x5820 + di * 0xA0);
            y = 0x4a;
        } else {
            const int local = step - kSplashLoop1 - kSplashLoop2;
            offset = static_cast<uint16_t>(0x5960 + local * 0xA0);
            y = 0x4b - local;
        }
        r.draw_sprite(renderer::object_bank_sprite(offset), kSplashSpriteX, y);
    }
}

} // namespace

void Finale::start(bool with_tiles, bool cancel)
{
    with_tiles_ = with_tiles;
    cancel_ = cancel;
    switching_ = with_tiles;
    fade_ = 0;
    after_fade_ = Stage::Splash;
    stage_ = with_tiles ? Stage::InitialFadeOut : Stage::NoTilesWait;
    phase_ = with_tiles ? Phase::Fade : Phase::WaitTicks;
    reset_prompt();
    sprite_steps_ = 0;
    idle_counter_ = 0;
    idle_dialog_ = false;
    wait_frames_ = 0;
    sound_request_ = -1;
}

void Finale::debug_set_stage(Stage s)
{
    with_tiles_ = true;
    cancel_ = false;
    switching_ = false;
    fade_ = 0;
    after_fade_ = s;
    stage_ = s;
    reset_prompt();
    sprite_steps_ = kSplashSprites;
    idle_counter_ = 0;
    idle_dialog_ = false;
    wait_frames_ = 0;
    sound_request_ = -1;

    switch (s) {
    case Stage::Splash:
        phase_ = Phase::Idle;
        break;
    case Stage::Badguy1:
    case Stage::Duke1:
    case Stage::Badguy2:
    case Stage::Duke2:
    case Stage::NoTilesDuke:
        phase_ = Phase::WaitRelease;
        break;
    case Stage::BadguyDialog1:
    case Stage::DukeDialog1:
    case Stage::BadguyDialog2:
    case Stage::DukeDialog2:
    case Stage::NoTilesDialog:
    case Stage::ToBeContinued:
    case Stage::Ordering1:
        phase_ = Phase::Prompt;
        break;
    case Stage::Ordering2:
        phase_ = Phase::Ordering2Prompt1;
        break;
    case Stage::NoTilesWait:
        phase_ = Phase::WaitTicks;
        break;
    default:
        phase_ = Phase::Fade;
        break;
    }
}

void Finale::reset_prompt()
{
    prompt_step_ = 0;
    prompt_pressed_ = false;
}

void Finale::begin_fade_out(Stage after)
{
    after_fade_ = after;
    switching_ = true;
    fade_ = 0;
}

void Finale::enter_after_fade_out()
{
    switching_ = false;
    stage_ = after_fade_;
    phase_ = Phase::Fade;
    fade_ = kFadeSteps; // the new screen appears from the black (sub_20916)
    reset_prompt();
    if (stage_ == Stage::Splash) {
        sprite_steps_ = 0;
        idle_counter_ = 0;
        idle_dialog_ = false;
    }
    if (stage_ == Stage::ToBeContinued)
        sound_request_ = 0x2c; // sub_109b2(0x2c) in the sub_24e0b
}

void Finale::on_fade_in_complete()
{
    switch (stage_) {
    case Stage::Splash:
        phase_ = Phase::SplashAnim;
        sprite_steps_ = 0;
        break;
    case Stage::Badguy1:
    case Stage::Duke1:
    case Stage::Badguy2:
    case Stage::Duke2:
    case Stage::NoTilesDuke:
    case Stage::ToBeContinued:
        phase_ = Phase::WaitRelease;
        break;
    case Stage::Ordering1:
        phase_ = Phase::Prompt;
        reset_prompt();
        break;
    default:
        break;
    }
}

void Finale::begin_dialog(Stage dialog)
{
    stage_ = dialog;
    phase_ = Phase::Prompt;
    reset_prompt();
}

bool Finale::check_prompt(uint8_t sc, bool button)
{
    if (!prompt_pressed_)
        ++prompt_step_;
    if (prompt_pressed_ || (sc == 0 && !button))
        return false;
    prompt_pressed_ = true;
    return true;
}

bool Finale::update(uint8_t sc, bool released, uint8_t last_sc, bool button)
{
    if (stage_ == Stage::Done)
        return true;

    // Fade out: the current screen fades out, then enter_after_fade_out().
    if (switching_) {
        fade_ = std::min(kFadeSteps, fade_ + kFadePerFrame);
        if (fade_ >= kFadeSteps) {
            switching_ = false;
            enter_after_fade_out();
        }
        return false;
    }

    // sub_248c1: the screen is already extinguished (the fade out 0x0f),
    // we wait until ds:0x0AFA stops being 0x18 ('O'), then sub_239f4 +
    // sub_20bd4.
    if (stage_ == Stage::WaitKeyNotO) {
        if (last_sc != 0x18) {
            stage_ = Stage::Ordering1;
            phase_ = Phase::Fade;
            fade_ = kFadeSteps;
            switching_ = false;
            reset_prompt();
        }
        return false;
    }

    // Fade in: the screen appears, the input is not read at this time.
    if (fade_ > 0) {
        fade_ = std::max(0, fade_ - kFadePerFrame);
        if (fade_ == 0)
            on_fade_in_complete();
        return false;
    }

    switch (stage_) {
    case Stage::Splash:
        if (phase_ == Phase::SplashAnim) {
            if (sprite_steps_ < kSplashSprites)
                ++sprite_steps_;
            if (sprite_steps_ >= kSplashSprites) {
                phase_ = Phase::Idle;
                idle_counter_ = 0;
            }
            return false;
        }
        if (phase_ == Phase::Idle) {
            // loc_1f403/loc_1f42a: the timers of the splash waiting.
            ++idle_counter_;
            if (!idle_dialog_ && idle_counter_ >= kIdleDialogFrames)
                idle_dialog_ = true;
            if (idle_counter_ >= kIdleAutoFrames) {
                begin_fade_out(Stage::Badguy1);
                return false;
            }
            // loc_1f477: the key (ds:0xA0FA) or the joystick button ->
            // the scene.
            if (sc != 0 || button)
                begin_fade_out(Stage::Badguy1);
            return false;
        }
        return false;

    case Stage::Badguy1:
    case Stage::Duke1:
    case Stage::Badguy2:
    case Stage::Duke2:
    case Stage::NoTilesDuke:
        // The waiting for the release of the key (ds:0xA0FA & 0x80).
        if (phase_ == Phase::WaitRelease && (cancel_ || released)) {
            switch (stage_) {
            case Stage::Badguy1: begin_dialog(Stage::BadguyDialog1); break;
            case Stage::Duke1:   begin_dialog(Stage::DukeDialog1); break;
            case Stage::Badguy2: begin_dialog(Stage::BadguyDialog2); break;
            case Stage::Duke2:   begin_dialog(Stage::DukeDialog2); break;
            case Stage::NoTilesDuke: begin_dialog(Stage::NoTilesDialog); break;
            default: break;
            }
        }
        return false;

    case Stage::NoTilesWait:
        // loc_1f558: we wait 500 ticks on the game frame.
        ++wait_frames_;
        if (wait_frames_ >= kNoTilesWaitFrames) {
            // loc_1f583: sub_20a89(0x14) -> sub_239f4 -> duke.dnx.
            begin_fade_out(Stage::NoTilesDuke);
        }
        return false;

    case Stage::BadguyDialog1:
        if (check_prompt(sc, button))
            begin_fade_out(Stage::Duke1);
        return false;

    case Stage::DukeDialog1:
        if (check_prompt(sc, button))
            begin_fade_out(Stage::Badguy2);
        return false;

    case Stage::BadguyDialog2:
        if (check_prompt(sc, button))
            begin_fade_out(Stage::Duke2);
        return false;

    case Stage::DukeDialog2:
        if (check_prompt(sc, button))
            begin_fade_out(Stage::ToBeContinued);
        return false;

    case Stage::NoTilesDialog:
        if (check_prompt(sc, button))
            begin_fade_out(Stage::ToBeContinued);
        return false;

    case Stage::ToBeContinued:
        // sub_24e0b: after the fade in - the waiting for the release, then
        // the hint.
        if (phase_ == Phase::WaitRelease) {
            if (!(cancel_ || released))
                return false;
            phase_ = Phase::Prompt;
            reset_prompt();
            return false;
        }
        if (phase_ == Phase::Prompt && check_prompt(sc, button))
            begin_fade_out(Stage::WaitKeyNotO);
        return false;

    case Stage::Ordering1:
        if (phase_ == Phase::Prompt && check_prompt(sc, button)) {
            // sub_239f4 + sub_20d71: the second page without the fade.
            stage_ = Stage::Ordering2;
            phase_ = Phase::WaitRelease;
            fade_ = 0;
            switching_ = false;
            reset_prompt();
        }
        return false;

    case Stage::Ordering2:
        if (phase_ == Phase::WaitRelease) {
            if (!(cancel_ || released))
                return false;
            phase_ = Phase::Ordering2Prompt1;
            reset_prompt();
            return false;
        }
        if (phase_ == Phase::Ordering2Prompt1) {
            if (check_prompt(sc, button)) {
                phase_ = Phase::Ordering2Prompt2;
                reset_prompt();
            }
            return false;
        }
        if (phase_ == Phase::Ordering2Prompt2) {
            if (check_prompt(sc, button)) {
                stage_ = Stage::Done;
                phase_ = Phase::Done;
                return true;
            }
            return false;
        }
        return false;

    case Stage::InitialFadeOut:
    case Stage::WaitKeyNotO:
    case Stage::Done:
        return stage_ == Stage::Done;
    }
    return false;
}

uint16_t Finale::palette_mask() const
{
    if (switching_)
        return renderer::fade_out_mask(fade_); // sub_20a89
    if (fade_ > 0)
        return renderer::fade_in_mask(kFadeSteps - fade_); // sub_20916
    return 0;
}

bool Finale::prompt_visible() const
{
    switch (stage_) {
    case Stage::BadguyDialog1:
    case Stage::DukeDialog1:
    case Stage::BadguyDialog2:
    case Stage::DukeDialog2:
    case Stage::NoTilesDialog:
        return true;
    case Stage::ToBeContinued:
    case Stage::Ordering1:
        return phase_ == Phase::Prompt;
    case Stage::Ordering2:
        return phase_ == Phase::Ordering2Prompt1
            || phase_ == Phase::Ordering2Prompt2;
    default:
        return false;
    }
}

int Finale::prompt_frame() const
{
    if (!prompt_visible())
        return -1;
    if (prompt_pressed_)
        return 4; // OBJECT1 №39 (0x37A0)
    return prompt_step_ % 4;
}

int Finale::prompt_x() const
{
    if (!prompt_visible())
        return -1;
    switch (stage_) {
    case Stage::BadguyDialog1:
    case Stage::BadguyDialog2:
        return data::kFinaleBadguyPromptCol * 8;
    case Stage::DukeDialog1:
    case Stage::DukeDialog2:
    case Stage::NoTilesDialog:
        return data::kFinaleDukePromptCol * 8;
    case Stage::ToBeContinued:
        return data::kFinaleFinalPromptCol * 8;
    case Stage::Ordering1:
    case Stage::Ordering2:
        return data::kFinaleOrderingPromptCol * 8;
    default:
        return -1;
    }
}

int Finale::prompt_y() const
{
    if (!prompt_visible())
        return -1;
    switch (stage_) {
    case Stage::BadguyDialog1:
    case Stage::DukeDialog1:
    case Stage::BadguyDialog2:
    case Stage::DukeDialog2:
    case Stage::NoTilesDialog:
        return data::kFinalePromptRow * 8;
    case Stage::ToBeContinued:
        return data::kFinaleFinalPromptRow * 8;
    case Stage::Ordering1:
    case Stage::Ordering2:
        return data::kFinaleOrderingPromptRow * 8;
    default:
        return -1;
    }
}

int Finale::take_sound_request()
{
    const int s = sound_request_;
    sound_request_ = -1;
    return s;
}

void Finale::draw(renderer::Renderer& r) const
{
    const auto draw_dialog = [&](ScreenImageId image, int page,
                                 const data::MenuTextLine* lines, size_t n,
                                 int prompt_col, int prompt_row) {
        r.draw_image(image, 0, 0);
        screens::draw_window(r, page * 8, data::kFinaleWindowTopRow,
                             data::kFinaleWindowRows);
        screens::draw_lines(r, lines, n);
        screens::draw_prompt(r, prompt_step_, prompt_pressed_, prompt_col,
                             prompt_row);
    };

    switch (stage_) {
    case Stage::InitialFadeOut:
    case Stage::NoTilesWait:
    case Stage::WaitKeyNotO:
    case Stage::Done:
        // The background for the first two - the game frame
        // (Game::draw_frame); the WaitKeyNotO - the black screen after the
        // fade out and the sub_239f4.
        break;

    case Stage::Splash:
        r.draw_image(ScreenImageId::End, 0, 0);
        draw_splash_sprites(r, sprite_steps_);
        if (idle_dialog_) {
            // sub_22d53: the window sub_2466c(1, 0, 7), the line row 1
            // col 7.
            screens::draw_window(r, data::kFinaleIdlePage * 8,
                                 data::kFinaleIdleTopRow, data::kFinaleIdleRows);
            r.draw_text(FontId::Game,
                        cancel_ ? data::kFinaleIdleButtonText
                                : data::kFinaleIdleKeyText,
                        data::kFinaleIdleTextCol * 8,
                        data::kFinaleIdleTextRow * 8);
        }
        break;

    case Stage::Badguy1:
        r.draw_image(ScreenImageId::BadGuy, 0, 0);
        break;

    case Stage::BadguyDialog1:
        draw_dialog(ScreenImageId::BadGuy, data::kFinaleBadguyPage,
                    data::kFinaleBadguyLines1, std::size(data::kFinaleBadguyLines1),
                    data::kFinaleBadguyPromptCol, data::kFinalePromptRow);
        break;

    case Stage::Duke1:
        r.draw_image(ScreenImageId::Duke, 0, 0);
        break;

    case Stage::DukeDialog1:
        draw_dialog(ScreenImageId::Duke, data::kFinaleDukePage,
                    data::kFinaleDukeLines1, std::size(data::kFinaleDukeLines1),
                    data::kFinaleDukePromptCol, data::kFinalePromptRow);
        break;

    case Stage::Badguy2:
        r.draw_image(ScreenImageId::BadGuy, 0, 0);
        break;

    case Stage::BadguyDialog2:
        draw_dialog(ScreenImageId::BadGuy, data::kFinaleBadguyPage,
                    data::kFinaleBadguyLines2, std::size(data::kFinaleBadguyLines2),
                    data::kFinaleBadguyPromptCol, data::kFinalePromptRow);
        break;

    case Stage::Duke2:
        r.draw_image(ScreenImageId::Duke, 0, 0);
        break;

    case Stage::DukeDialog2:
        draw_dialog(ScreenImageId::Duke, data::kFinaleDukePage,
                    data::kFinaleDukeLines2, std::size(data::kFinaleDukeLines2),
                    data::kFinaleDukePromptCol, data::kFinalePromptRow);
        break;

    case Stage::NoTilesDuke:
        r.draw_image(ScreenImageId::Duke, 0, 0);
        break;

    case Stage::NoTilesDialog:
        draw_dialog(ScreenImageId::Duke, data::kFinaleDukePage,
                    data::kFinaleWonLines, std::size(data::kFinaleWonLines),
                    data::kFinaleDukePromptCol, data::kFinalePromptRow);
        break;

    case Stage::ToBeContinued:
        screens::draw_window(r, data::kFinaleFinalPage * 8,
                             data::kFinaleFinalTopRow,
                             data::kFinaleFinalRows);
        screens::draw_lines(r, data::kFinaleFinalLines,
                            std::size(data::kFinaleFinalLines));
        if (prompt_visible()) {
            screens::draw_prompt(r, prompt_step_, prompt_pressed_,
                                 data::kFinaleFinalPromptCol,
                                 data::kFinaleFinalPromptRow);
        }
        break;

    case Stage::Ordering1:
        draw_text_page(r, data::kOrderingPage1, std::size(data::kOrderingPage1));
        if (prompt_visible()) {
            screens::draw_prompt(r, prompt_step_, prompt_pressed_,
                                 data::kFinaleOrderingPromptCol,
                                 data::kFinaleOrderingPromptRow);
        }
        break;

    case Stage::Ordering2:
        draw_text_page(r, data::kOrderingPage2, std::size(data::kOrderingPage2));
        if (prompt_visible()) {
            screens::draw_prompt(r, prompt_step_, prompt_pressed_,
                                 data::kFinaleOrderingPromptCol,
                                 data::kFinaleOrderingPromptRow);
        }
        break;
    }
}

} // namespace duke::game
