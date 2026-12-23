#ifndef PROJECT_ASSET_MANIFEST_H_
#define PROJECT_ASSET_MANIFEST_H_

#include <cstdint>

enum class EmbeddedLogoId : uint8_t {
    kFollowupLogo,
    kKeepsakeLogo,
};

enum class EmbeddedIconId : uint8_t {
    kAudio,
    kBattery1,
    kBattery2,
    kBattery3,
    kBattery4,
    kBattery5,
    kBattery6,
    kCheck,
    kCheckboxChecked,
    kCheckboxUnchecked,
    kChevronLeft,
    kChevronRight,
    kSticky,
    kClose,
    kFileTranscript,
    kFile,
    kFolder,
    kHome,
    kIdea,
    kInvisible,
    kLock,
    kMicOff,
    kMicOn,
    kPin,
    kPower,
    kSdCard,
    kSelect,
    kSettings,
    kSleep,
    kStar,
    kTaskStart,
    kTime,
    kTranscribe,
    kVisible,
    kWifi1,
    kWifi2,
    kWbar2,
    kWifi3,
    kWbar3,
    kWifi4,
    kWifiConfig,
};

enum class EmbeddedFooterIconId : uint8_t {
};

enum class EmbeddedImageId : uint8_t {
    kSlide2,
    kSlideBack,
    kSlide3,
    kSlide4,
    kMascotMochiHappy,
    kMascotBookwormReading,
    kMascotDayBirthday,
    kMascotDayChristmas,
    kMascotDayNewYear,
    kMascotDayValentines,
    kMascotDayAnniversary,
    kMascotCharging,
    kMascotSleepy,
    kMascotHello,
    kMascotDayFirstDate,
    kMascotDayHalloween,
    kMascotDayCelebrate,
};

#endif  // PROJECT_ASSET_MANIFEST_H_
