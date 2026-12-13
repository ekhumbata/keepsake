#ifndef EPAPER_UI_SETTINGS_DISPLAY_PAGE_H_
#define EPAPER_UI_SETTINGS_DISPLAY_PAGE_H_

#include <cstdint>
#include <string_view>

#include "epaper_ui/button.h"
#include "epaper_ui/global_footer.h"
#include "epaper_ui/menu_toggle.h"
#include "epaper_ui/status_bar.h"

namespace epaper_ui {

enum class SettingsDisplayPageItemId : uint8_t {
    kNone = 0,
    kLockScreenValue,
    kAutoLockValue,
    kVolumeValue,
    kButtonSoundsToggle,
    kBack,
};

// A row with a value on the right ("Auto-lock   10 min") that steps to the next choice in
// place when selected. The value sits in a pill, filled black while the row has focus.
struct SettingsValueRowState {
    std::string_view label_text = {};
    std::string_view value_text = {};
    bool focused = false;
    bool operator==(const SettingsValueRowState& other) const = default;
};

struct SettingsDisplayPageState {
    int navigation_focus_index = -1;
    std::string_view title_text = "Display & sound";
    // Two on/off switches that flip in place when selected (#179): a random photo on the lock
    // screen instead of the todos (#148), and the button click sounds (#163).
    // What the lock screen shows (#148, #38): Photo, Clock or Date, stepped in place.
    SettingsValueRowState lock_screen = {};
    // How long left alone before it locks itself (#190): 5 / 10 / 30 min / Never.
    SettingsValueRowState auto_lock = {};
    // Speaker volume (#205): Low / Medium / High.
    SettingsValueRowState volume = {};
    MenuToggleState button_sounds_toggle = {};
    // Returns to the Settings hub -- this page is reached only from there.
    ButtonState back = {};
};

UiRect SettingsDisplayPageItemBounds(int portrait_width,
                                   int portrait_height,
                                   const SettingsDisplayPageState& state,
                                   SettingsDisplayPageItemId item);
bool HitTestSettingsDisplayPageItem(int portrait_width,
                                  int portrait_height,
                                  const SettingsDisplayPageState& state,
                                  int x,
                                  int y,
                                  SettingsDisplayPageItemId* item);
void DrawSettingsDisplayPage(uint8_t* framebuffer,
                           int raw_width,
                           int raw_height,
                           int portrait_width,
                           int portrait_height,
                           const SettingsDisplayPageState& state,
                           const StatusBarState& status_bar_state,
                           const GlobalFooterState& footer_state);

}  // namespace epaper_ui

#endif  // EPAPER_UI_SETTINGS_DISPLAY_PAGE_H_
