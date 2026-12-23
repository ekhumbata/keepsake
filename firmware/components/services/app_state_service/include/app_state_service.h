#ifndef APP_STATE_SERVICE_H_
#define APP_STATE_SERVICE_H_

#include <cstdint>
#include <string>

namespace app_state_service {

// Persisted first-run flag. Device/firmware state (not tied to the SD card), so it
// survives an SD format; a future Settings action can clear it to replay onboarding.
bool OnboardingViewed();
void MarkOnboardingViewed();
// Forget it (#161): the introduction shows again on the next start.
void ResetOnboardingViewed();

// Reader text size (#28): 0 small, 1 medium (the default), 2 large. Kept on the device rather
// than the SD card, like the onboarding flag.
uint8_t ReaderTextSize();
void SetReaderTextSize(uint8_t size);

// True when the lock screen is on Photo (#148, the default since #193): a random photo from
// /photos, falling back to the date (plus pending todos with the tagged voice notes on) when
// there are none. Shorthand for GetLockScreenMode() == LockScreenMode::kPhoto.
bool LockScreenShowsPhoto();
// What the lock screen shows, as Settings -> Display & sound -> Lock screen steps through it:
// a photo (the default), the clock (#38: clock, date, weather, indoors, this month; kept up to
// date while asleep), or the date. Stored as 0 date, 1 photo, 2 clock in the key the older
// photo on/off switch used, so older settings carry over.
enum class LockScreenMode : uint8_t { kDate = 0, kPhoto = 1, kClock = 2 };
LockScreenMode GetLockScreenMode();
void SetLockScreenMode(LockScreenMode mode);
LockScreenMode NextLockScreenMode(LockScreenMode mode);  // photo -> clock -> date -> photo

// Button sounds (#163): the clicks on menu presses. On by default.
bool ButtonSoundsEnabled();
void SetButtonSoundsEnabled(bool enabled);

// The tagged voice notes inherited from Chroninkle (#193): hold-Record recording, Notes, Todos,
// Follow up, Topics and the lock screen's todos. Off by default (the person this is for won't
// use them); the setup file's "voice_notes" turns them on or off. The simple Voice notes page
// (#207, voice_memo_service) doesn't depend on this: it's always on Home.
bool VoiceNotesEnabled();
void SetVoiceNotesEnabled(bool enabled);

// Auto-lock (#190): minutes with no buttons and no motion before Keepsake locks itself.
// 5, 10 (the default), 30, or 0 for never. NextAutoLockMinutes() is the next choice in that
// order (5 -> 10 -> 30 -> never -> 5), for the Settings row that changes it in place.
uint8_t AutoLockMinutes();
void SetAutoLockMinutes(uint8_t minutes);
uint8_t NextAutoLockMinutes(uint8_t minutes);

// Speaker volume (#205): Low, Medium or High (the default, the full level it always played at).
// NextSpeakerVolume() steps Low -> Medium -> High -> Low, for the Settings row that changes it in
// place. feedback_service::SetVolume() turns it into a codec level.
enum class SpeakerVolume : uint8_t { kLow = 0, kMedium = 1, kHigh = 2 };
SpeakerVolume GetSpeakerVolume();
void SetSpeakerVolume(SpeakerVolume volume);
SpeakerVolume NextSpeakerVolume(SpeakerVolume volume);

// Personal touches (#42, #85, #86), from the provisioning file. On the device only (NVS), never
// in the repo. Empty when not set.
struct PersonalSettings {
    std::string friend_name;
    std::string birthday;          // "MM-DD"
    std::string welcome_message;
    std::string about_message;     // the note on Settings -> About (#149)
    std::string weather_location;
    std::string anniversary;   // "MM-DD" or "YYYY-MM-DD"
    std::string first_date;    // "MM-DD" or "YYYY-MM-DD"
    int holidays = -1;         // greeting::Holiday bits; -1 = not set (all of them)
    std::string special_days;  // greeting::SerializeCustomDays text
    std::string birthday_message;     // the day's card in Eric's words (#229), else built in
    std::string anniversary_message;
    std::string first_date_message;
};
PersonalSettings Personal();
// Saves the non-empty fields of `settings` (an empty field leaves the saved one alone;
// holidays >= 0 is saved).
bool SavePersonal(const PersonalSettings& settings);
// Forgets the names, dates, messages, holidays choice and special days (#229), and which cards
// were shown. Keeps the weather place: it's about where the device is, not who it's for.
bool ClearPersonal();
// The welcome note (#85/#86) is shown once; a new welcome message (provisioning) shows again.
bool WelcomeNoteShown();
void MarkWelcomeNoteShown(bool shown);
// The special-day card (#85) is shown once per day: the last "YYYY-MM-DD key" shown.
std::string LastDayCard();
void SetLastDayCard(const std::string& value);

}  // namespace app_state_service

#endif  // APP_STATE_SERVICE_H_
