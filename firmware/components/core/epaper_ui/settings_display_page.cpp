#include "epaper_ui/settings_display_page.h"

#include <algorithm>

#include "epaper_ui/font_renderer.h"
#include "render_utils.h"

namespace epaper_ui {
namespace {

constexpr auto kTitleRole = design::TypographyRole::kHeadingH1;
constexpr int kSideInset = design::spacing::k16;
constexpr int kTopGap = design::spacing::k24;
constexpr int kHeadingBottomPadding = design::spacing::k24;
constexpr int kBackButtonGap = design::spacing::k24;

constexpr auto kValueRole = design::TypographyRole::kLabelLargeBlack;
constexpr int kValuePillHeight = design::toggle::kHeight;
constexpr int kValuePillPadding = design::spacing::k16;
constexpr int kValuePillBorder = design::toggle::kThumbBorderThickness;

struct Layout {
    UiRect lock_screen = {};
    UiRect auto_lock = {};
    UiRect volume = {};
    UiRect button_sounds_toggle = {};
    UiRect back = {};
};

Layout BuildLayout(int portrait_width, int portrait_height, const SettingsDisplayPageState& state)
{
    (void)portrait_height;
    const int page_x = kSideInset;
    const int page_width = std::max(0, portrait_width - (2 * kSideInset));
    const int title_y = StatusBarHeight() + kTopGap;
    const int title_bottom = title_y + LineHeight(kTitleRole);

    (void)state;
    MenuToggleStyle toggle_style = {};
    toggle_style.width = page_width;
    const UiRect lock_screen =
        MenuToggleBounds(page_x, title_bottom + kHeadingBottomPadding, toggle_style);
    // Same row height as the switches, so the rows line up.
    const UiRect auto_lock = MenuToggleBounds(page_x, lock_screen.bottom(), toggle_style);
    const UiRect volume = MenuToggleBounds(page_x, auto_lock.bottom(), toggle_style);
    const UiRect button_sounds_toggle = MenuToggleBounds(page_x, volume.bottom(), toggle_style);

    ButtonStyle back_style = {};
    back_style.width = page_width;
    back_style.center_label = true;
    const UiRect back =
        ButtonBounds(page_x, button_sounds_toggle.bottom() + kBackButtonGap, state.back, back_style);

    return {
        .lock_screen = lock_screen,
        .auto_lock = auto_lock,
        .volume = volume,
        .button_sounds_toggle = button_sounds_toggle,
        .back = back,
    };
}

void DrawValueRow(uint8_t* framebuffer,
                  int raw_width,
                  int raw_height,
                  int portrait_width,
                  int portrait_height,
                  const UiRect& bounds,
                  const SettingsValueRowState& state)
{
    if (bounds.IsEmpty()) {
        return;
    }
    const MenuToggleStyle row_style = {};
    FillPortraitRect(framebuffer, raw_width, raw_height, portrait_width, portrait_height, bounds,
                     row_style.background_color);
    const int border = ClampPositive(row_style.bottom_border_thickness);
    FillPortraitRect(framebuffer, raw_width, raw_height, portrait_width, portrait_height,
                     {bounds.x, bounds.bottom() - border, bounds.width, border},
                     row_style.border_color);

    const int value_width = MeasureText(kValueRole, state.value_text);
    const UiRect pill = {bounds.right() - (2 * kValuePillPadding) - value_width,
                         bounds.y + CenterOffset(bounds.height, kValuePillHeight),
                         (2 * kValuePillPadding) + value_width, kValuePillHeight};
    const int radius = kValuePillHeight / 2;
    if (state.focused) {
        FillRoundedPortraitRect(framebuffer, raw_width, raw_height, portrait_width,
                                portrait_height, pill, radius, design::color::kBlack);
    } else {
        DrawRoundedPortraitBorder(framebuffer, raw_width, raw_height, portrait_width,
                                  portrait_height, pill, radius, kValuePillBorder,
                                  design::color::kBlack);
    }
    DrawTypographyText(framebuffer, raw_width, raw_height, portrait_width, portrait_height,
                       pill.x + kValuePillPadding,
                       pill.y + CenterOffset(pill.height, LineHeight(kValueRole)),
                       state.value_text, kValueRole,
                       state.focused ? design::color::kWhite : design::color::kBlack);

    DrawTypographyText(framebuffer, raw_width, raw_height, portrait_width, portrait_height,
                       bounds.x + ClampPositive(row_style.horizontal_padding),
                       bounds.y + CenterOffset(bounds.height, LineHeight(row_style.role)),
                       state.label_text, row_style.role, row_style.text_color);
}

}  // namespace

UiRect SettingsDisplayPageItemBounds(int portrait_width,
                                   int portrait_height,
                                   const SettingsDisplayPageState& state,
                                   SettingsDisplayPageItemId item)
{
    const Layout layout = BuildLayout(portrait_width, portrait_height, state);
    switch (item) {
        case SettingsDisplayPageItemId::kLockScreenValue:
            return layout.lock_screen;
        case SettingsDisplayPageItemId::kAutoLockValue:
            return layout.auto_lock;
        case SettingsDisplayPageItemId::kVolumeValue:
            return layout.volume;
        case SettingsDisplayPageItemId::kButtonSoundsToggle:
            return layout.button_sounds_toggle;
        case SettingsDisplayPageItemId::kBack:
            return layout.back;
        case SettingsDisplayPageItemId::kNone:
        default:
            return {};
    }
}

bool HitTestSettingsDisplayPageItem(int portrait_width,
                                  int portrait_height,
                                  const SettingsDisplayPageState& state,
                                  int x,
                                  int y,
                                  SettingsDisplayPageItemId* item)
{
    if (item != nullptr) {
        *item = SettingsDisplayPageItemId::kNone;
    }

    constexpr SettingsDisplayPageItemId kItems[] = {
        SettingsDisplayPageItemId::kLockScreenValue,
        SettingsDisplayPageItemId::kAutoLockValue,
        SettingsDisplayPageItemId::kVolumeValue,
        SettingsDisplayPageItemId::kButtonSoundsToggle,
        SettingsDisplayPageItemId::kBack,
    };
    for (SettingsDisplayPageItemId candidate : kItems) {
        const UiRect bounds =
            SettingsDisplayPageItemBounds(portrait_width, portrait_height, state, candidate);
        if (!bounds.IsEmpty() && bounds.Contains(x, y)) {
            if (item != nullptr) {
                *item = candidate;
            }
            return true;
        }
    }
    return false;
}

void DrawSettingsDisplayPage(uint8_t* framebuffer,
                           int raw_width,
                           int raw_height,
                           int portrait_width,
                           int portrait_height,
                           const SettingsDisplayPageState& state,
                           const StatusBarState& status_bar_state,
                           const GlobalFooterState& footer_state)
{
    if (framebuffer == nullptr) {
        return;
    }

    FillPortraitRect(framebuffer, raw_width, raw_height, portrait_width, portrait_height,
                     {0, 0, portrait_width, portrait_height}, design::color::kWhite);
    DrawStatusBar(framebuffer, raw_width, raw_height, portrait_width, portrait_height,
                  status_bar_state);

    const Layout layout = BuildLayout(portrait_width, portrait_height, state);
    const int title_x = kSideInset;
    const int title_y = StatusBarHeight() + kTopGap;
    DrawTypographyText(framebuffer, raw_width, raw_height, portrait_width, portrait_height,
                       title_x, title_y, state.title_text, kTitleRole, design::color::kBlack);

    MenuToggleStyle toggle_style = {};
    toggle_style.width = layout.lock_screen.width;
    DrawValueRow(framebuffer, raw_width, raw_height, portrait_width, portrait_height,
                 layout.lock_screen, state.lock_screen);
    DrawValueRow(framebuffer, raw_width, raw_height, portrait_width, portrait_height,
                 layout.auto_lock, state.auto_lock);
    DrawValueRow(framebuffer, raw_width, raw_height, portrait_width, portrait_height,
                 layout.volume, state.volume);
    DrawMenuToggle(framebuffer, raw_width, raw_height, portrait_width, portrait_height,
                   layout.button_sounds_toggle.x, layout.button_sounds_toggle.y,
                   state.button_sounds_toggle, toggle_style);

    DrawButton(framebuffer, raw_width, raw_height, portrait_width, portrait_height, layout.back.x,
              layout.back.y, state.back,
              {.width = layout.back.width, .center_label = true});

    DrawGlobalFooter(framebuffer, raw_width, raw_height, portrait_width, portrait_height,
                     footer_state);
}

}  // namespace epaper_ui
