#include "voice_notes/voice_notes.h"

#include <array>
#include <cstdio>

namespace voice_notes {
namespace {

constexpr uint64_t kWavHeaderBytes = 44;
constexpr std::array<const char*, 12> kMonths = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                                 "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
constexpr std::array<const char*, 7> kWeekdays = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};

bool ReadDigits(std::string_view text, size_t offset, size_t count, int* out)
{
    if (offset + count > text.size()) {
        return false;
    }
    int value = 0;
    for (size_t i = offset; i < offset + count; ++i) {
        const char c = text[i];
        if (c < '0' || c > '9') {
            return false;
        }
        value = value * 10 + (c - '0');
    }
    *out = value;
    return true;
}

// Days since 1970-01-01 for a civil date (Howard Hinnant's algorithm): lets "today",
// "yesterday" and "this week" be worked out without mktime/timezones.
int64_t DaysFromCivil(int year, int month, int day)
{
    year -= month <= 2 ? 1 : 0;
    const int64_t era = (year >= 0 ? year : year - 399) / 400;
    const int64_t yoe = year - era * 400;
    const int64_t doy = (153 * (month + (month > 2 ? -3 : 9)) + 2) / 5 + day - 1;
    const int64_t doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
}

int64_t DayNumber(const std::tm& t)
{
    return DaysFromCivil(t.tm_year + 1900, t.tm_mon + 1, t.tm_mday);
}

std::string FormatClock(const std::tm& t)
{
    char buffer[32];
    std::snprintf(buffer, sizeof(buffer), "%d:%02d", t.tm_hour, t.tm_min);
    return buffer;
}

}  // namespace

std::string NoteIdForTime(const std::tm& local)
{
    const int year = local.tm_year + 1900;
    if (year < 1970 || year > 9999 || local.tm_mon < 0 || local.tm_mon > 11 ||
        local.tm_mday < 1 || local.tm_mday > 31 || local.tm_hour < 0 || local.tm_hour > 23 ||
        local.tm_min < 0 || local.tm_min > 59 || local.tm_sec < 0 || local.tm_sec > 60) {
        return {};
    }
    char buffer[64];
    std::snprintf(buffer, sizeof(buffer), "%04d%02d%02d-%02d%02d%02d", year, local.tm_mon + 1,
                  local.tm_mday, local.tm_hour, local.tm_min, local.tm_sec);
    return buffer;
}

bool ParseNoteId(std::string_view id, std::tm* out)
{
    if (id.size() < 15 || id[8] != '-') {
        return false;
    }
    if (id.size() > 15) {
        // A collision suffix: "-2" .. "-99".
        int suffix = 0;
        if (id[15] != '-' || id.size() < 17 || id.size() > 18 || !ReadDigits(id, 16, id.size() - 16, &suffix)) {
            return false;
        }
    }
    int year = 0, month = 0, day = 0, hour = 0, minute = 0, second = 0;
    if (!ReadDigits(id, 0, 4, &year) || !ReadDigits(id, 4, 2, &month) ||
        !ReadDigits(id, 6, 2, &day) || !ReadDigits(id, 9, 2, &hour) ||
        !ReadDigits(id, 11, 2, &minute) || !ReadDigits(id, 13, 2, &second)) {
        return false;
    }
    if (month < 1 || month > 12 || day < 1 || day > 31 || hour > 23 || minute > 59 ||
        second > 60) {
        return false;
    }
    if (out != nullptr) {
        *out = {};
        out->tm_year = year - 1900;
        out->tm_mon = month - 1;
        out->tm_mday = day;
        out->tm_hour = hour;
        out->tm_min = minute;
        out->tm_sec = second;
        // Weekday from the date itself (1970-01-01 was a Thursday).
        const int64_t days = DaysFromCivil(year, month, day);
        out->tm_wday = static_cast<int>(((days % 7) + 11) % 7);
    }
    return true;
}

bool NoteIdFromWavName(std::string_view file_name, std::string* id)
{
    constexpr std::string_view kExtension = ".wav";
    if (file_name.size() <= kExtension.size() ||
        file_name.substr(file_name.size() - kExtension.size()) != kExtension) {
        return false;
    }
    const std::string_view stem = file_name.substr(0, file_name.size() - kExtension.size());
    if (!ParseNoteId(stem, nullptr)) {
        return false;
    }
    if (id != nullptr) {
        *id = std::string(stem);
    }
    return true;
}

uint32_t WavDurationMs(uint64_t file_size, uint32_t sample_rate_hz)
{
    if (file_size <= kWavHeaderBytes || sample_rate_hz == 0) {
        return 0;
    }
    const uint64_t samples = (file_size - kWavHeaderBytes) / 2;
    return static_cast<uint32_t>((samples * 1000) / sample_rate_hz);
}

std::string FormatDuration(uint32_t duration_ms)
{
    // Round to the nearest second, but never show a real note as 0:00.
    uint32_t seconds = (duration_ms + 500) / 1000;
    if (seconds == 0 && duration_ms > 0) {
        seconds = 1;
    }
    char buffer[16];
    std::snprintf(buffer, sizeof(buffer), "%u:%02u", static_cast<unsigned>(seconds / 60),
                  static_cast<unsigned>(seconds % 60));
    return buffer;
}

std::string FormatWhen(const std::tm& when, const std::tm& now)
{
    const int64_t days_ago = DayNumber(now) - DayNumber(when);
    std::string day;
    if (days_ago == 0) {
        day = "Today";
    } else if (days_ago == 1) {
        day = "Yesterday";
    } else if (days_ago > 1 && days_ago < 7 && when.tm_wday >= 0 && when.tm_wday < 7) {
        day = kWeekdays[static_cast<size_t>(when.tm_wday)];
    } else {
        const int month = when.tm_mon >= 0 && when.tm_mon < 12 ? when.tm_mon : 0;
        char buffer[48];
        if (when.tm_year == now.tm_year) {
            std::snprintf(buffer, sizeof(buffer), "%s %d", kMonths[static_cast<size_t>(month)],
                          when.tm_mday);
        } else {
            std::snprintf(buffer, sizeof(buffer), "%s %d %d", kMonths[static_cast<size_t>(month)],
                          when.tm_mday, when.tm_year + 1900);
        }
        day = buffer;
    }
    return day + ", " + FormatClock(when);
}

std::string RowLabel(std::string_view id, uint32_t duration_ms, const std::tm& now)
{
    std::tm when = {};
    const std::string head = ParseNoteId(id, &when) ? FormatWhen(when, now) : "Voice note";
    return head + " (" + FormatDuration(duration_ms) + ")";
}

TranscriptView ViewFor(bool has_transcript, bool ai_enabled, int failed_attempts)
{
    if (has_transcript) {
        return TranscriptView::kText;
    }
    if (!ai_enabled) {
        return TranscriptView::kNothing;
    }
    return failed_attempts >= kMaxTranscriptionAttempts ? TranscriptView::kCouldNotTranscribe
                                                        : TranscriptView::kTranscribing;
}

std::string_view ViewMessage(TranscriptView view)
{
    switch (view) {
        case TranscriptView::kTranscribing:
            return "Transcribing...";
        case TranscriptView::kCouldNotTranscribe:
            return "Couldn't transcribe this one. I'll try again next time I start.";
        case TranscriptView::kText:
        case TranscriptView::kNothing:
        default:
            return {};
    }
}

}  // namespace voice_notes
