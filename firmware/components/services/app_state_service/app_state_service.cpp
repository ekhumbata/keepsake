#include "app_state_service.h"

#include <atomic>

#include "esp_log.h"
#include "nvs.h"

namespace app_state_service {
namespace {

constexpr const char* kTag = "AppStateService";
constexpr const char* kNvsNamespace = "app_state";
constexpr const char* kOnboardingKey = "onboarded";
constexpr const char* kReaderTextSizeKey = "text_size";
constexpr uint8_t kDefaultReaderTextSize = 1;
constexpr const char* kLockScreenPhotoKey = "lock_photo";
constexpr const char* kAutoLockKey = "auto_lock";
constexpr const char* kVoiceNotesKey = "voice_notes";
constexpr uint8_t kDefaultAutoLockMinutes = 10;

bool IsAutoLockChoice(uint8_t minutes)
{
    return minutes == 0 || minutes == 5 || minutes == 10 || minutes == 30;
}
constexpr const char* kButtonSoundsKey = "btn_sounds";
constexpr const char* kSpeakerVolumeKey = "volume";
constexpr SpeakerVolume kDefaultSpeakerVolume = SpeakerVolume::kHigh;
constexpr const char* kFriendNameKey = "friend_name";
constexpr const char* kBirthdayKey = "birthday";
constexpr const char* kWelcomeKey = "welcome";
constexpr const char* kAboutKey = "about_note";
constexpr const char* kWeatherLocationKey = "weather_loc";
constexpr const char* kNoteShownKey = "note_shown";
constexpr const char* kAnniversaryKey = "anniversary";
constexpr const char* kFirstDateKey = "first_date";
constexpr const char* kHolidaysKey = "holidays";
constexpr const char* kSpecialDaysKey = "special_days";
constexpr const char* kBirthdayMessageKey = "birthday_msg";  // NVS keys: 15 characters at most
constexpr const char* kAnniversaryMessageKey = "anniv_msg";
constexpr const char* kFirstDateMessageKey = "first_date_msg";
constexpr const char* kDayCardKey = "day_card";
constexpr size_t kMaxPersonalBytes = 3000;

std::string ReadString(nvs_handle_t handle, const char* key)
{
    size_t length = 0;
    if (nvs_get_str(handle, key, nullptr, &length) != ESP_OK || length == 0 ||
        length > kMaxPersonalBytes) {
        return {};
    }
    std::string value(length, '\0');
    if (nvs_get_str(handle, key, value.data(), &length) != ESP_OK) {
        return {};
    }
    value.resize(length > 0 ? length - 1 : 0);  // drop the terminating NUL
    return value;
}

}  // namespace

bool OnboardingViewed()
{
    nvs_handle_t handle = 0;
    if (nvs_open(kNvsNamespace, NVS_READONLY, &handle) != ESP_OK) {
        return false;
    }
    uint8_t viewed = 0;
    const esp_err_t err = nvs_get_u8(handle, kOnboardingKey, &viewed);
    nvs_close(handle);
    return err == ESP_OK && viewed != 0;
}

void MarkOnboardingViewed()
{
    nvs_handle_t handle = 0;
    if (nvs_open(kNvsNamespace, NVS_READWRITE, &handle) != ESP_OK) {
        ESP_LOGW(kTag, "Onboarding flag: nvs_open failed");
        return;
    }
    if (nvs_set_u8(handle, kOnboardingKey, 1) == ESP_OK) {
        (void)nvs_commit(handle);
    }
    nvs_close(handle);
}

void ResetOnboardingViewed()
{
    nvs_handle_t handle = 0;
    if (nvs_open(kNvsNamespace, NVS_READWRITE, &handle) != ESP_OK) {
        ESP_LOGW(kTag, "Onboarding reset: nvs_open failed");
        return;
    }
    if (nvs_set_u8(handle, kOnboardingKey, 0) == ESP_OK) {
        (void)nvs_commit(handle);
    }
    nvs_close(handle);
}

uint8_t ReaderTextSize()
{
    nvs_handle_t handle = 0;
    if (nvs_open(kNvsNamespace, NVS_READONLY, &handle) != ESP_OK) {
        return kDefaultReaderTextSize;
    }
    uint8_t size = kDefaultReaderTextSize;
    if (nvs_get_u8(handle, kReaderTextSizeKey, &size) != ESP_OK || size > 2) {
        size = kDefaultReaderTextSize;
    }
    nvs_close(handle);
    return size;
}

void SetReaderTextSize(uint8_t size)
{
    nvs_handle_t handle = 0;
    if (nvs_open(kNvsNamespace, NVS_READWRITE, &handle) != ESP_OK) {
        ESP_LOGW(kTag, "Reader text size: nvs_open failed");
        return;
    }
    if (nvs_set_u8(handle, kReaderTextSizeKey, size) == ESP_OK) {
        (void)nvs_commit(handle);
    }
    nvs_close(handle);
}

LockScreenMode GetLockScreenMode()
{
    uint8_t value = 1;  // a photo by default (#193)
    nvs_handle_t handle = 0;
    if (nvs_open(kNvsNamespace, NVS_READONLY, &handle) == ESP_OK) {
        if (nvs_get_u8(handle, kLockScreenPhotoKey, &value) != ESP_OK || value > 2) {
            value = 1;
        }
        nvs_close(handle);
    }
    return static_cast<LockScreenMode>(value);
}

void SetLockScreenMode(LockScreenMode mode)
{
    nvs_handle_t handle = 0;
    if (nvs_open(kNvsNamespace, NVS_READWRITE, &handle) != ESP_OK) {
        ESP_LOGW(kTag, "Lock screen setting: nvs_open failed");
        return;
    }
    if (nvs_set_u8(handle, kLockScreenPhotoKey, static_cast<uint8_t>(mode)) == ESP_OK) {
        (void)nvs_commit(handle);
    }
    nvs_close(handle);
}

LockScreenMode NextLockScreenMode(LockScreenMode mode)
{
    switch (mode) {
        case LockScreenMode::kPhoto:
            return LockScreenMode::kClock;
        case LockScreenMode::kClock:
            return LockScreenMode::kDate;
        case LockScreenMode::kDate:
        default:
            return LockScreenMode::kPhoto;
    }
}

bool LockScreenShowsPhoto()
{
    return GetLockScreenMode() == LockScreenMode::kPhoto;
}

// Read on every footer and Home rebuild, so kept in memory after the first read.
std::atomic<int> s_voice_notes_cached{-1};

bool VoiceNotesEnabled()
{
    const int cached = s_voice_notes_cached.load();
    if (cached >= 0) {
        return cached == 1;
    }
    uint8_t value = 0;
    nvs_handle_t handle = 0;
    if (nvs_open(kNvsNamespace, NVS_READONLY, &handle) == ESP_OK) {
        if (nvs_get_u8(handle, kVoiceNotesKey, &value) != ESP_OK) {
            value = 0;
        }
        nvs_close(handle);
    }
    s_voice_notes_cached.store(value == 1 ? 1 : 0);
    return value == 1;
}

void SetVoiceNotesEnabled(bool enabled)
{
    nvs_handle_t handle = 0;
    if (nvs_open(kNvsNamespace, NVS_READWRITE, &handle) != ESP_OK) {
        ESP_LOGW(kTag, "Voice notes setting: nvs_open failed");
        return;
    }
    if (nvs_set_u8(handle, kVoiceNotesKey, enabled ? 1 : 0) == ESP_OK) {
        (void)nvs_commit(handle);
    }
    s_voice_notes_cached.store(enabled ? 1 : 0);
    nvs_close(handle);
}

uint8_t AutoLockMinutes()
{
    nvs_handle_t handle = 0;
    if (nvs_open(kNvsNamespace, NVS_READONLY, &handle) != ESP_OK) {
        return kDefaultAutoLockMinutes;
    }
    uint8_t value = kDefaultAutoLockMinutes;
    if (nvs_get_u8(handle, kAutoLockKey, &value) != ESP_OK || !IsAutoLockChoice(value)) {
        value = kDefaultAutoLockMinutes;
    }
    nvs_close(handle);
    return value;
}

void SetAutoLockMinutes(uint8_t minutes)
{
    if (!IsAutoLockChoice(minutes)) {
        return;
    }
    nvs_handle_t handle = 0;
    if (nvs_open(kNvsNamespace, NVS_READWRITE, &handle) != ESP_OK) {
        ESP_LOGW(kTag, "Auto-lock setting: nvs_open failed");
        return;
    }
    if (nvs_set_u8(handle, kAutoLockKey, minutes) == ESP_OK) {
        (void)nvs_commit(handle);
    }
    nvs_close(handle);
}

uint8_t NextAutoLockMinutes(uint8_t minutes)
{
    switch (minutes) {
        case 5:
            return 10;
        case 10:
            return 30;
        case 30:
            return 0;
        default:
            return 5;
    }
}

SpeakerVolume GetSpeakerVolume()
{
    nvs_handle_t handle = 0;
    if (nvs_open(kNvsNamespace, NVS_READONLY, &handle) != ESP_OK) {
        return kDefaultSpeakerVolume;
    }
    uint8_t value = static_cast<uint8_t>(kDefaultSpeakerVolume);
    if (nvs_get_u8(handle, kSpeakerVolumeKey, &value) != ESP_OK ||
        value > static_cast<uint8_t>(SpeakerVolume::kHigh)) {
        value = static_cast<uint8_t>(kDefaultSpeakerVolume);
    }
    nvs_close(handle);
    return static_cast<SpeakerVolume>(value);
}

void SetSpeakerVolume(SpeakerVolume volume)
{
    nvs_handle_t handle = 0;
    if (nvs_open(kNvsNamespace, NVS_READWRITE, &handle) != ESP_OK) {
        ESP_LOGW(kTag, "Volume setting: nvs_open failed");
        return;
    }
    if (nvs_set_u8(handle, kSpeakerVolumeKey, static_cast<uint8_t>(volume)) == ESP_OK) {
        (void)nvs_commit(handle);
    }
    nvs_close(handle);
}

SpeakerVolume NextSpeakerVolume(SpeakerVolume volume)
{
    switch (volume) {
        case SpeakerVolume::kLow:
            return SpeakerVolume::kMedium;
        case SpeakerVolume::kMedium:
            return SpeakerVolume::kHigh;
        case SpeakerVolume::kHigh:
        default:
            return SpeakerVolume::kLow;
    }
}

bool ButtonSoundsEnabled()
{
    nvs_handle_t handle = 0;
    if (nvs_open(kNvsNamespace, NVS_READONLY, &handle) != ESP_OK) {
        return true;
    }
    uint8_t value = 1;
    if (nvs_get_u8(handle, kButtonSoundsKey, &value) != ESP_OK) {
        value = 1;
    }
    nvs_close(handle);
    return value != 0;
}

void SetButtonSoundsEnabled(bool enabled)
{
    nvs_handle_t handle = 0;
    if (nvs_open(kNvsNamespace, NVS_READWRITE, &handle) != ESP_OK) {
        ESP_LOGW(kTag, "Button sounds setting: nvs_open failed");
        return;
    }
    if (nvs_set_u8(handle, kButtonSoundsKey, enabled ? 1 : 0) == ESP_OK) {
        (void)nvs_commit(handle);
    }
    nvs_close(handle);
}

PersonalSettings Personal()
{
    PersonalSettings settings;
    nvs_handle_t handle = 0;
    if (nvs_open(kNvsNamespace, NVS_READONLY, &handle) != ESP_OK) {
        return settings;
    }
    settings.friend_name = ReadString(handle, kFriendNameKey);
    settings.birthday = ReadString(handle, kBirthdayKey);
    settings.welcome_message = ReadString(handle, kWelcomeKey);
    settings.about_message = ReadString(handle, kAboutKey);
    settings.weather_location = ReadString(handle, kWeatherLocationKey);
    settings.anniversary = ReadString(handle, kAnniversaryKey);
    settings.first_date = ReadString(handle, kFirstDateKey);
    settings.special_days = ReadString(handle, kSpecialDaysKey);
    settings.birthday_message = ReadString(handle, kBirthdayMessageKey);
    settings.anniversary_message = ReadString(handle, kAnniversaryMessageKey);
    settings.first_date_message = ReadString(handle, kFirstDateMessageKey);
    uint8_t holidays = 0;
    if (nvs_get_u8(handle, kHolidaysKey, &holidays) == ESP_OK) {
        settings.holidays = holidays;
    }
    nvs_close(handle);
    return settings;
}

bool SavePersonal(const PersonalSettings& settings)
{
    nvs_handle_t handle = 0;
    if (nvs_open(kNvsNamespace, NVS_READWRITE, &handle) != ESP_OK) {
        ESP_LOGW(kTag, "Personal settings: nvs_open failed");
        return false;
    }
    esp_err_t err = ESP_OK;
    const auto save = [&](const char* key, const std::string& value) {
        if (err == ESP_OK && !value.empty()) {
            err = nvs_set_str(handle, key, value.c_str());
        }
    };
    save(kFriendNameKey, settings.friend_name);
    save(kBirthdayKey, settings.birthday);
    save(kWelcomeKey, settings.welcome_message);
    save(kAboutKey, settings.about_message);
    save(kWeatherLocationKey, settings.weather_location);
    save(kAnniversaryKey, settings.anniversary);
    save(kFirstDateKey, settings.first_date);
    save(kSpecialDaysKey, settings.special_days);
    save(kBirthdayMessageKey, settings.birthday_message);
    save(kAnniversaryMessageKey, settings.anniversary_message);
    save(kFirstDateMessageKey, settings.first_date_message);
    if (err == ESP_OK && settings.holidays >= 0) {
        err = nvs_set_u8(handle, kHolidaysKey, static_cast<uint8_t>(settings.holidays));
    }
    if (err == ESP_OK) {
        err = nvs_commit(handle);
    }
    nvs_close(handle);
    if (err != ESP_OK) {
        ESP_LOGW(kTag, "Personal settings: save failed (%s)", esp_err_to_name(err));
    }
    return err == ESP_OK;
}

bool ClearPersonal()
{
    nvs_handle_t handle = 0;
    if (nvs_open(kNvsNamespace, NVS_READWRITE, &handle) != ESP_OK) {
        ESP_LOGW(kTag, "Personal settings: nvs_open failed");
        return false;
    }
    esp_err_t err = ESP_OK;
    for (const char* key :
         {kFriendNameKey, kBirthdayKey, kWelcomeKey, kAboutKey, kAnniversaryKey, kFirstDateKey,
          kHolidaysKey, kSpecialDaysKey, kBirthdayMessageKey, kAnniversaryMessageKey,
          kFirstDateMessageKey, kNoteShownKey, kDayCardKey}) {
        const esp_err_t erased = nvs_erase_key(handle, key);
        if (erased != ESP_OK && erased != ESP_ERR_NVS_NOT_FOUND) {
            err = erased;
        }
    }
    const esp_err_t committed = nvs_commit(handle);
    nvs_close(handle);
    if (err != ESP_OK || committed != ESP_OK) {
        ESP_LOGW(kTag, "Personal settings: clear failed");
        return false;
    }
    return true;
}

bool WelcomeNoteShown()
{
    nvs_handle_t handle = 0;
    if (nvs_open(kNvsNamespace, NVS_READONLY, &handle) != ESP_OK) {
        return false;
    }
    uint8_t shown = 0;
    const esp_err_t err = nvs_get_u8(handle, kNoteShownKey, &shown);
    nvs_close(handle);
    return err == ESP_OK && shown != 0;
}

void MarkWelcomeNoteShown(bool shown)
{
    nvs_handle_t handle = 0;
    if (nvs_open(kNvsNamespace, NVS_READWRITE, &handle) != ESP_OK) {
        return;
    }
    if (nvs_set_u8(handle, kNoteShownKey, shown ? 1 : 0) == ESP_OK) {
        (void)nvs_commit(handle);
    }
    nvs_close(handle);
}

std::string LastDayCard()
{
    nvs_handle_t handle = 0;
    if (nvs_open(kNvsNamespace, NVS_READONLY, &handle) != ESP_OK) {
        return {};
    }
    std::string value = ReadString(handle, kDayCardKey);
    nvs_close(handle);
    return value;
}

void SetLastDayCard(const std::string& value)
{
    nvs_handle_t handle = 0;
    if (nvs_open(kNvsNamespace, NVS_READWRITE, &handle) != ESP_OK) {
        return;
    }
    if (nvs_set_str(handle, kDayCardKey, value.c_str()) == ESP_OK) {
        (void)nvs_commit(handle);
    }
    nvs_close(handle);
}

}  // namespace app_state_service
