#ifndef VOICE_MEMO_SERVICE_H_
#define VOICE_MEMO_SERVICE_H_

#include <cstdint>
#include <string>
#include <vector>

#include "esp_err.h"
#include "recording_service.h"

// Simple voice notes (#207): press to record, press to stop, play back, read the transcript.
// Owns the take while one is being recorded (app_shell routes recording_service's events here
// then, and to recording_session_service otherwise), the notes on the SD card
// (voice_notes::kFolderName) and their transcription (a net_jobs job, only with a Gemini key).
// Separate from the inherited tagged notes (recording_archive_service, #193).
namespace voice_memo_service {

enum class Phase : uint8_t {
    kIdle = 0,
    kRecording,  // capturing; StopRecording() or the 45 s cap ends it
    kSaving,     // the take is being written to the SD card
};

struct Note {
    std::string id = {};
    std::string wav_path = {};
    uint32_t duration_ms = 0;
    bool has_transcript = false;
    std::string transcript = {};  // UTF-8, as Gemini returned it
};

enum class EventKind : uint8_t {
    kPhaseChanged = 0,
    kNoteSaved,       // last_saved_id is the new note
    kRecordingFailed, // too short, SD full...: last_message says why, nothing was kept
    kNotesChanged,    // a transcript arrived (or a note was deleted)
    kPlaybackChanged, // playing_id changed
};

struct Snapshot {
    Phase phase = Phase::kIdle;
    std::string last_saved_id = {};
    std::string last_message = {};
    // The note playing right now (empty when nothing is).
    std::string playing_id = {};
};

struct Event {
    EventKind kind = EventKind::kPhaseChanged;
    Snapshot snapshot = {};
};

using EventHandler = void (*)(const Event& event, void* context);

esp_err_t Init();
void SetEventHandler(EventHandler handler, void* context);
Snapshot GetSnapshot();

// True from StartRecording() until the take is saved or dropped.
bool OwnsRecorder();
// Arms the recorder (up to voice_notes::kMaxNoteMs), starts capturing and plays the start
// sound over the first moment. False when the recorder, SD card or speaker is busy.
bool StartRecording();
// Ends the take; it's saved on a worker and kNoteSaved (or kRecordingFailed) follows.
bool StopRecording();
// recording_service events while OwnsRecorder().
void HandleRecordingEvent(const recording_service::Event& event);

// Every note, newest first. SD I/O on the caller's task.
std::vector<Note> ListNotes(esp_err_t* status = nullptr);
// Deletes the note's .wav and .txt. SD I/O on the caller's task.
bool DeleteNote(const std::string& id);

// Plays the note on a worker; a second call while it plays stops it instead.
bool TogglePlayback(const std::string& id, const std::string& wav_path);
void StopPlayback();

// Failed automatic transcription tries for `id` since start-up (0 when it never failed).
int FailedTranscriptionAttempts(const std::string& id);
// With a Gemini key: queues a network job that transcribes every note still without text.
// `user_waiting` asks for the network now (a note was just recorded) rather than at the next
// batch. Does nothing without a key or while a job is already queued.
void QueueTranscriptions(bool user_waiting);

}  // namespace voice_memo_service

#endif  // VOICE_MEMO_SERVICE_H_
