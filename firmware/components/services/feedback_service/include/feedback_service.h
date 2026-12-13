#ifndef FEEDBACK_SERVICE_H_
#define FEEDBACK_SERVICE_H_

#include "app_state_service.h"
#include "esp_err.h"

namespace feedback_service {

enum class FeedbackEvent {
    kStartup,
    kGeminiConnected,
    kLock,
    kUnlock,
    kRecordingStart,
    kModalOpen,
    kButtonClick,
    kButtonDoubleClick,
    kButtonLongPress,
    kShutdown,
    kError,
    // The new level after Settings -> Volume changes (#205). Plays even with button sounds off.
    kVolume,
};

esp_err_t Init();
esp_err_t Play(FeedbackEvent event);
// Button sounds (#163): when off, menu clicks and the picker cue are silent; other sounds play.
void SetButtonSoundsEnabled(bool enabled);
// Speaker volume (#205), applied to the codec at once: a single register write, light enough for
// the input task. The codec keeps it across light sleep. Low -12 dB, Medium -6 dB, High full
// scale (0 dB, the level it always played at).
void SetVolume(app_state_service::SpeakerVolume volume);

}  // namespace feedback_service

#endif  // FEEDBACK_SERVICE_H_
