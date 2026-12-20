#include "voice_memo_service.h"

#include <algorithm>
#include <atomic>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <dirent.h>
#include <map>
#include <memory>
#include <mutex>
#include <sys/stat.h>
#include <unistd.h>
#include <utility>

#include "chroninkle_task_config.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "gemini_service.h"
#include "net_jobs_service.h"
#include "playback_service.h"
#include "storage_service.h"
#include "system_sound_service.h"
#include "voice_notes/voice_notes.h"

namespace voice_memo_service {
namespace {

constexpr const char* kTag = "VoiceMemo";
constexpr uint32_t kWorkerStackWords = 4096;
// A transcript longer than this is not one 45 s note; don't read it all into RAM.
constexpr size_t kMaxTranscriptBytes = 16 * 1024;
// How long the transcription job waits for Gemini to authenticate on a fresh connection, and
// for one note's upload + answer.
constexpr int64_t kGeminiReadyWaitUs = 20LL * 1000 * 1000;
constexpr TickType_t kTranscribeTimeoutTicks = pdMS_TO_TICKS(120 * 1000);
constexpr uint32_t kWaitPollMs = 250;

std::mutex s_mutex;
EventHandler s_event_handler = nullptr;
void* s_event_context = nullptr;
Snapshot s_snapshot = {};
std::atomic<bool> s_owns_recorder{false};
std::atomic<bool> s_save_worker_active{false};
std::atomic<bool> s_playback_worker_active{false};
std::atomic<bool> s_transcription_queued{false};
// Failed automatic tries per note since start-up (voice_notes::kMaxTranscriptionAttempts).
std::map<std::string, int> s_failed_attempts;

void Notify(EventKind kind)
{
    EventHandler handler = nullptr;
    void* context = nullptr;
    Event event = {};
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        handler = s_event_handler;
        context = s_event_context;
        event.kind = kind;
        event.snapshot = s_snapshot;
    }
    if (handler != nullptr) {
        handler(event, context);
    }
}

void SetPhase(Phase phase, EventKind kind = EventKind::kPhaseChanged)
{
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        s_snapshot.phase = phase;
    }
    Notify(kind);
}

std::string FolderPath(const char* mount_point)
{
    return std::string(mount_point) + "/" + voice_notes::kFolderName;
}

std::string TranscriptPathFor(const std::string& wav_path)
{
    return wav_path.substr(0, wav_path.size() - 4) + ".txt";
}

// --- SD card ------------------------------------------------------------------

struct NewPathContext {
    std::string id = {};
    std::string wav_path = {};
};

// Makes the folder and picks a file name nothing else uses ("-2".. if two notes share a second).
esp_err_t PrepareNewNoteOnCard(const char* mount_point, void* arg)
{
    auto* context = static_cast<NewPathContext*>(arg);
    const std::string folder = FolderPath(mount_point);
    if (mkdir(folder.c_str(), 0775) != 0 && errno != EEXIST) {
        ESP_LOGW(kTag, "Can't make %s (errno %d)", folder.c_str(), errno);
        return ESP_FAIL;
    }
    const std::string base_id = context->id;
    for (int suffix = 1; suffix < 100; ++suffix) {
        const std::string id = suffix == 1 ? base_id : base_id + "-" + std::to_string(suffix);
        const std::string path = folder + "/" + id + ".wav";
        struct stat st = {};
        if (stat(path.c_str(), &st) != 0) {
            context->id = id;
            context->wav_path = path;
            return ESP_OK;
        }
    }
    return ESP_FAIL;
}

struct ListContext {
    std::vector<Note>* notes = nullptr;
};

esp_err_t ListNotesOnCard(const char* mount_point, void* arg)
{
    auto* context = static_cast<ListContext*>(arg);
    const std::string folder = FolderPath(mount_point);
    DIR* dir = opendir(folder.c_str());
    if (dir == nullptr) {
        return ESP_OK;  // no notes yet
    }
    while (const dirent* entry = readdir(dir)) {
        std::string id;
        if (!voice_notes::NoteIdFromWavName(entry->d_name, &id)) {
            continue;
        }
        Note note = {};
        note.id = id;
        note.wav_path = folder + "/" + entry->d_name;
        struct stat st = {};
        if (stat(note.wav_path.c_str(), &st) == 0) {
            note.duration_ms = voice_notes::WavDurationMs(static_cast<uint64_t>(st.st_size));
        }
        if (FILE* file = std::fopen(TranscriptPathFor(note.wav_path).c_str(), "rb")) {
            std::string text(kMaxTranscriptBytes, '\0');
            text.resize(std::fread(text.data(), 1, text.size(), file));
            std::fclose(file);
            note.transcript = std::move(text);
            note.has_transcript = !note.transcript.empty();
        }
        context->notes->push_back(std::move(note));
    }
    closedir(dir);
    return ESP_OK;
}

struct DeleteContext {
    std::string id = {};
    bool deleted = false;
};

esp_err_t DeleteNoteOnCard(const char* mount_point, void* arg)
{
    auto* context = static_cast<DeleteContext*>(arg);
    const std::string base = FolderPath(mount_point) + "/" + context->id;
    context->deleted = unlink((base + ".wav").c_str()) == 0;
    (void)unlink((base + ".txt").c_str());
    return ESP_OK;
}

struct WriteTranscriptContext {
    std::string wav_path = {};
    const std::string* text = nullptr;
};

esp_err_t WriteTranscriptOnCard(const char*, void* arg)
{
    auto* context = static_cast<WriteTranscriptContext*>(arg);
    const std::string path = TranscriptPathFor(context->wav_path);
    FILE* file = std::fopen(path.c_str(), "wb");
    if (file == nullptr) {
        return ESP_FAIL;
    }
    const size_t written = std::fwrite(context->text->data(), 1, context->text->size(), file);
    std::fclose(file);
    return written == context->text->size() ? ESP_OK : ESP_FAIL;
}

struct LoadClipContext {
    std::string wav_path = {};
    recording_service::RecordedClipPtr clip = nullptr;
};

uint32_t ReadLe32(const uint8_t* bytes)
{
    return static_cast<uint32_t>(bytes[0]) | (static_cast<uint32_t>(bytes[1]) << 8) |
           (static_cast<uint32_t>(bytes[2]) << 16) | (static_cast<uint32_t>(bytes[3]) << 24);
}

// Reads a note's PCM16 mono WAV (as recording_service writes it) back into a clip to upload.
esp_err_t LoadClipOnCard(const char*, void* arg)
{
    auto* context = static_cast<LoadClipContext*>(arg);
    FILE* file = std::fopen(context->wav_path.c_str(), "rb");
    if (file == nullptr) {
        return ESP_ERR_NOT_FOUND;
    }
    uint8_t header[44] = {};
    if (std::fread(header, 1, sizeof(header), file) != sizeof(header) ||
        std::memcmp(header, "RIFF", 4) != 0 || std::memcmp(header + 8, "WAVE", 4) != 0) {
        std::fclose(file);
        return ESP_FAIL;
    }
    const uint32_t sample_rate = ReadLe32(header + 24) != 0 ? ReadLe32(header + 24) : 16000;
    long file_size = 0;
    if (std::fseek(file, 0, SEEK_END) == 0) {
        file_size = std::ftell(file);
    }
    const size_t available = file_size > 44 ? static_cast<size_t>(file_size) - 44 : 0;
    const size_t sample_count = std::min<size_t>(ReadLe32(header + 40), available) / 2;
    if (sample_count == 0 || std::fseek(file, 44, SEEK_SET) != 0) {
        std::fclose(file);
        return ESP_FAIL;
    }
    recording_service::RecordedClip::Chunk chunk;
    chunk.resize(sample_count);
    const size_t read = std::fread(chunk.data(), sizeof(int16_t), sample_count, file);
    std::fclose(file);
    if (read == 0) {
        return ESP_FAIL;
    }
    chunk.resize(read);
    recording_service::RecordedClip::ChunkList chunks;
    chunks.push_back(std::move(chunk));
    context->clip =
        std::make_shared<recording_service::RecordedClip>(sample_rate, read, std::move(chunks));
    return ESP_OK;
}

// --- Saving a take ----------------------------------------------------------------

void FinishTake(EventKind kind, const std::string& message, const std::string& saved_id)
{
    s_owns_recorder.store(false, std::memory_order_release);
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        s_snapshot.phase = Phase::kIdle;
        s_snapshot.last_message = message;
        if (!saved_id.empty()) {
            s_snapshot.last_saved_id = saved_id;
        }
    }
    Notify(kind);
}

// SD writes take a moment for a 45 s take, so they run here rather than on the button or
// capture task that saw the take end.
void SaveWorker(void*)
{
    const recording_service::RecordedClipPtr clip = recording_service::GetRecordedClip();
    const uint32_t duration_ms = clip ? clip->duration_ms() : 0;
    if (!clip || clip->empty() || duration_ms < voice_notes::kMinNoteMs) {
        recording_service::DiscardClip();
        FinishTake(EventKind::kRecordingFailed, "Too short to keep", {});
    } else {
        std::time_t now = std::time(nullptr);
        std::tm local = {};
        localtime_r(&now, &local);
        if (local.tm_year + 1900 < 1970) {
            // The clock was never set (never online): it reads 1970 UTC, which west of UTC is
            // still 1969 locally, a year a note id can't hold. Name it from UTC so it saves.
            gmtime_r(&now, &local);
        }
        NewPathContext context = {};
        context.id = voice_notes::NoteIdForTime(local);
        esp_err_t err = context.id.empty()
                            ? ESP_FAIL
                            : storage_service::RunWithMountedFilesystem(PrepareNewNoteOnCard,
                                                                        &context);
        if (err == ESP_OK) {
            err = recording_service::SaveLastClipWav(context.wav_path.c_str());
        }
        recording_service::DiscardClip();
        if (err == ESP_OK) {
            ESP_LOGI(kTag, "Saved %s (%lu ms)", context.wav_path.c_str(),
                     static_cast<unsigned long>(duration_ms));
            FinishTake(EventKind::kNoteSaved, "Saved", context.id);
            QueueTranscriptions(/*user_waiting=*/true);
        } else {
            ESP_LOGW(kTag, "Saving the note failed: %s", esp_err_to_name(err));
            FinishTake(EventKind::kRecordingFailed, "Couldn't save it to the SD card", {});
        }
    }
    s_save_worker_active.store(false, std::memory_order_release);
    vTaskDelete(nullptr);
}

void StartSaveWorker()
{
    bool expected = false;
    if (!s_save_worker_active.compare_exchange_strong(expected, true)) {
        return;
    }
    SetPhase(Phase::kSaving);
    // The stop sound, so a take that hit the 45 s cap is heard to end.
    SystemSoundService::GetInstance().PlayCue(SoundCue::kInterrupt);
    if (xTaskCreatePinnedToCore(SaveWorker, "voice_note_save", kWorkerStackWords, nullptr,
                                chroninkle_task_config::kPriorityStorage, nullptr,
                                chroninkle_task_config::kAppCore) != pdPASS) {
        s_save_worker_active.store(false, std::memory_order_release);
        recording_service::DiscardClip();
        FinishTake(EventKind::kRecordingFailed, "Couldn't save it", {});
    }
}

// --- Playback -------------------------------------------------------------------

struct PlaybackArgs {
    std::string id;
    std::string wav_path;
};

void PlaybackWorker(void* arg)
{
    std::unique_ptr<PlaybackArgs> args(static_cast<PlaybackArgs*>(arg));
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        s_snapshot.playing_id = args->id;
    }
    Notify(EventKind::kPlaybackChanged);
    const esp_err_t err = playback_service::PlayFile(args->wav_path.c_str());
    if (err != ESP_OK) {
        ESP_LOGW(kTag, "Playing %s failed: %s", args->wav_path.c_str(), esp_err_to_name(err));
    }
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        s_snapshot.playing_id.clear();
    }
    s_playback_worker_active.store(false, std::memory_order_release);
    Notify(EventKind::kPlaybackChanged);
    vTaskDelete(nullptr);
}

// --- Transcription ----------------------------------------------------------------

struct TranscribeCall {
    SemaphoreHandle_t done = xSemaphoreCreateBinary();
    gemini_service::TranscriptionResult result = {};
    ~TranscribeCall()
    {
        if (done != nullptr) {
            vSemaphoreDelete(done);
        }
    }
};

// gemini_service::Transcribe needs the Gemini worker's big stack, so it runs there; this waits
// for it on the network job's task (never the Gemini worker itself).
bool TranscribeOnGeminiWorker(const recording_service::RecordedClipPtr& clip, std::string* text)
{
    auto call = std::make_shared<TranscribeCall>();
    if (call->done == nullptr) {
        return false;
    }
    gemini_service::RunOnWorker([call, clip]() {
        call->result = gemini_service::Transcribe(*clip);
        xSemaphoreGive(call->done);
    });
    if (xSemaphoreTake(call->done, kTranscribeTimeoutTicks) != pdTRUE) {
        ESP_LOGW(kTag, "Transcription timed out");
        return false;
    }
    if (!call->result.success || call->result.transcript.empty()) {
        ESP_LOGW(kTag, "Transcription failed: %s", call->result.error_message.c_str());
        return false;
    }
    *text = call->result.transcript;
    return true;
}

bool GeminiReady()
{
    return gemini_service::GetSnapshot().runtime.ready;
}

void RecordFailure(const std::string& id)
{
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        ++s_failed_attempts[id];
    }
    Notify(EventKind::kNotesChanged);
}

// A network job (#17): true when done, false to try again on a later connection.
bool TranscriptionJob()
{
    if (!gemini_service::HasApiKey()) {
        s_transcription_queued.store(false);
        return true;
    }
    const int64_t deadline = esp_timer_get_time() + kGeminiReadyWaitUs;
    while (!GeminiReady()) {
        if (esp_timer_get_time() > deadline) {
            ESP_LOGW(kTag, "Gemini not ready; voice notes wait for the next connection");
            return false;
        }
        vTaskDelay(pdMS_TO_TICKS(kWaitPollMs));
    }
    // Cleared before the pass, so a note saved while it runs queues another job.
    s_transcription_queued.store(false);

    for (const Note& note : ListNotes()) {
        if (note.has_transcript ||
            FailedTranscriptionAttempts(note.id) >= voice_notes::kMaxTranscriptionAttempts) {
            continue;
        }
        LoadClipContext load = {};
        load.wav_path = note.wav_path;
        if (storage_service::RunWithMountedFilesystem(LoadClipOnCard, &load) != ESP_OK ||
            !load.clip) {
            RecordFailure(note.id);
            continue;
        }
        std::string text;
        if (!TranscribeOnGeminiWorker(load.clip, &text)) {
            RecordFailure(note.id);
            continue;
        }
        WriteTranscriptContext write = {};
        write.wav_path = note.wav_path;
        write.text = &text;
        if (storage_service::RunWithMountedFilesystem(WriteTranscriptOnCard, &write) != ESP_OK) {
            RecordFailure(note.id);
            continue;
        }
        ESP_LOGI(kTag, "Transcribed %s (%u chars)", note.id.c_str(),
                 static_cast<unsigned>(text.size()));
        Notify(EventKind::kNotesChanged);
    }
    return true;
}

}  // namespace

esp_err_t Init()
{
    return ESP_OK;
}

void SetEventHandler(EventHandler handler, void* context)
{
    std::lock_guard<std::mutex> lock(s_mutex);
    s_event_handler = handler;
    s_event_context = context;
}

Snapshot GetSnapshot()
{
    std::lock_guard<std::mutex> lock(s_mutex);
    return s_snapshot;
}

bool OwnsRecorder()
{
    return s_owns_recorder.load(std::memory_order_acquire);
}

bool StartRecording()
{
    if (OwnsRecorder()) {
        return false;  // already recording one
    }
    const recording_service::UiState recorder = recording_service::GetUiState();
    const char* refusal = nullptr;
    if (!storage_service::IsMounted()) {
        refusal = "Put the SD card back in to record";
    } else if (s_save_worker_active.load() || playback_service::IsPlaying() ||
               storage_service::IsWriteBusy() || !recording_service::IsInitialized() ||
               recorder.armed || recorder.recording || recorder.has_clip) {
        // Busy: saving, playing, the SD card in use, or the other recording flow has a take.
        refusal = "Can't record right now. Try again in a moment.";
    }
    if (refusal != nullptr) {
        {
            std::lock_guard<std::mutex> lock(s_mutex);
            s_snapshot.last_message = refusal;
        }
        Notify(EventKind::kRecordingFailed);
        return false;
    }

    s_owns_recorder.store(true, std::memory_order_release);
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        s_snapshot.phase = Phase::kRecording;
        s_snapshot.last_message.clear();
    }
    esp_err_t err = recording_service::Arm(voice_notes::kMaxNoteMs);
    if (err == ESP_OK) {
        // Capture starts with the sound rather than after it, so the first word isn't lost.
        err = recording_service::Start(recording_service::StartMode::kFresh);
    }
    if (err != ESP_OK) {
        ESP_LOGW(kTag, "Recording didn't start: %s", esp_err_to_name(err));
        // Released first, so the cancel's own event doesn't end the take a second time.
        s_owns_recorder.store(false, std::memory_order_release);
        (void)recording_service::Cancel();
        FinishTake(EventKind::kRecordingFailed, "Couldn't start recording", {});
        return false;
    }
    Notify(EventKind::kPhaseChanged);
    SystemSoundService::GetInstance().PlayCue(SoundCue::kSpeaking);
    return true;
}

bool StopRecording()
{
    if (!OwnsRecorder() || GetSnapshot().phase != Phase::kRecording) {
        return false;
    }
    return recording_service::Finish() == ESP_OK;
}

void HandleRecordingEvent(const recording_service::Event& event)
{
    if (!OwnsRecorder()) {
        return;
    }
    if (event.state == recording_service::State::kClipReady && event.ui_state.has_clip) {
        StartSaveWorker();
    } else if (event.state == recording_service::State::kIdle &&
               event.ui_state.stop_reason != recording_service::StopReason::kNone &&
               GetSnapshot().phase == Phase::kRecording) {
        // Cancelled, or stopped with nothing captured.
        FinishTake(EventKind::kRecordingFailed, "Too short to keep", {});
    }
}

std::vector<Note> ListNotes(esp_err_t* status)
{
    std::vector<Note> notes;
    ListContext context = {};
    context.notes = &notes;
    const esp_err_t err = storage_service::RunWithMountedFilesystem(ListNotesOnCard, &context);
    if (status != nullptr) {
        *status = err;
    }
    std::sort(notes.begin(), notes.end(),
              [](const Note& a, const Note& b) { return a.id > b.id; });
    return notes;
}

bool DeleteNote(const std::string& id)
{
    if (id.empty()) {
        return false;
    }
    if (GetSnapshot().playing_id == id) {
        playback_service::Stop();
        // Let the player close the file before it goes.
        for (int i = 0; i < 20 && s_playback_worker_active.load(); ++i) {
            vTaskDelay(pdMS_TO_TICKS(50));
        }
    }
    DeleteContext context = {};
    context.id = id;
    (void)storage_service::RunWithMountedFilesystem(DeleteNoteOnCard, &context);
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        s_failed_attempts.erase(id);
    }
    Notify(EventKind::kNotesChanged);
    return context.deleted;
}

bool TogglePlayback(const std::string& id, const std::string& wav_path)
{
    if (id.empty() || wav_path.empty() || OwnsRecorder()) {
        return false;
    }
    if (s_playback_worker_active.load()) {
        if (GetSnapshot().playing_id == id) {
            playback_service::Stop();
            return true;
        }
        return false;
    }
    if (playback_service::IsPlaying()) {
        return false;  // something else is using the speaker
    }
    bool expected = false;
    if (!s_playback_worker_active.compare_exchange_strong(expected, true)) {
        return false;
    }
    auto* args = new PlaybackArgs{id, wav_path};
    if (xTaskCreatePinnedToCore(PlaybackWorker, "voice_note_play", kWorkerStackWords, args,
                                chroninkle_task_config::kPriorityRecordCapture, nullptr,
                                chroninkle_task_config::kAppCore) != pdPASS) {
        delete args;
        s_playback_worker_active.store(false, std::memory_order_release);
        return false;
    }
    return true;
}

void StopPlayback()
{
    if (s_playback_worker_active.load()) {
        playback_service::Stop();
    }
}

int FailedTranscriptionAttempts(const std::string& id)
{
    std::lock_guard<std::mutex> lock(s_mutex);
    const auto it = s_failed_attempts.find(id);
    return it == s_failed_attempts.end() ? 0 : it->second;
}

void QueueTranscriptions(bool user_waiting)
{
    if (!gemini_service::HasApiKey()) {
        return;
    }
    // A background pass already queued is enough, unless someone is waiting on a new note:
    // then ask for the network now (a second pass finds nothing left to do).
    const bool already_queued = s_transcription_queued.exchange(true);
    if (already_queued && !user_waiting) {
        return;
    }
    net_jobs_service::Submit(user_waiting ? net_jobs::Urgency::kUser
                                          : net_jobs::Urgency::kBackground,
                             "voice note transcription", TranscriptionJob);
}

}  // namespace voice_memo_service
