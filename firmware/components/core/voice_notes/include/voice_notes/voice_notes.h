#ifndef VOICE_NOTES_VOICE_NOTES_H_
#define VOICE_NOTES_VOICE_NOTES_H_

#include <cstdint>
#include <ctime>
#include <string>
#include <string_view>

// Simple voice notes (#207): press to record, press to stop, play it back, read the transcript.
// Separate from the inherited tagged notes (recording_archive_service), which stay behind the
// setup file's "voice_notes" switch (#193). Each note is `<id>.wav` (16 kHz mono PCM16) plus,
// once transcribed, `<id>.txt`, in the SD card's `voice-notes` folder. The id is the local time
// it was recorded, so ids sort oldest to newest.
namespace voice_notes {

inline constexpr const char* kFolderName = "voice-notes";
inline constexpr uint32_t kMaxNoteMs = 45000;
// Shorter takes are a slip of the finger, not a note.
inline constexpr uint32_t kMinNoteMs = 1000;
// Automatic transcription tries per note per start-up.
inline constexpr int kMaxTranscriptionAttempts = 3;

// "20261218-091205". Empty when `local` is out of range.
std::string NoteIdForTime(const std::tm& local);
// Reads an id back into a local time. False for anything NoteIdForTime wouldn't make (a
// collision suffix, "-2", is allowed and ignored).
bool ParseNoteId(std::string_view id, std::tm* out);
// "20261218-091205.wav" -> id. False for other files (the .txt, stray files, other cases).
bool NoteIdFromWavName(std::string_view file_name, std::string* id);

// Length of a 44-byte-header PCM16 mono WAV of `file_size` bytes.
uint32_t WavDurationMs(uint64_t file_size, uint32_t sample_rate_hz = 16000);
// "0:07", "0:45", "1:02".
std::string FormatDuration(uint32_t duration_ms);
// "Today, 9:12", "Yesterday, 18:05", "Mon, 9:12" (this week), "Nov 11, 9:12", "Nov 11 2025, 9:12".
std::string FormatWhen(const std::tm& when, const std::tm& now);
// A list row: "Today, 9:12 (0:23)". `id` that doesn't parse shows as "Voice note".
std::string RowLabel(std::string_view id, uint32_t duration_ms, const std::tm& now);

// What a note shows under Play/Delete.
enum class TranscriptView : uint8_t {
    kText,           // the transcript
    kNothing,        // no Gemini key: it's a voice note, nothing reads as missing (#44)
    kTranscribing,   // key set, not done yet: "Transcribing..."
    kCouldNotTranscribe,  // key set, every try this start-up failed
};
TranscriptView ViewFor(bool has_transcript, bool ai_enabled, int failed_attempts);
// The message for the non-text views (empty for kText and kNothing).
std::string_view ViewMessage(TranscriptView view);

}  // namespace voice_notes

#endif  // VOICE_NOTES_VOICE_NOTES_H_
