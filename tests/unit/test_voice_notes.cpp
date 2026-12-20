// voice_notes: file names, lengths, labels and the transcript area of a simple voice note (#207).
#include <doctest/doctest.h>

#include "voice_notes/voice_notes.h"

namespace {

std::tm At(int year, int month, int day, int hour, int minute, int second = 0)
{
    std::tm t = {};
    t.tm_year = year - 1900;
    t.tm_mon = month - 1;
    t.tm_mday = day;
    t.tm_hour = hour;
    t.tm_min = minute;
    t.tm_sec = second;
    return t;
}

}  // namespace

TEST_CASE("note ids round-trip through the local time")
{
    const std::string id = voice_notes::NoteIdForTime(At(2026, 12, 18, 9, 12, 5));
    CHECK(id == "20261218-091205");
    std::tm parsed = {};
    REQUIRE(voice_notes::ParseNoteId(id, &parsed));
    CHECK(parsed.tm_year == 126);
    CHECK(parsed.tm_mon == 11);
    CHECK(parsed.tm_mday == 18);
    CHECK(parsed.tm_hour == 9);
    CHECK(parsed.tm_min == 12);
    CHECK(parsed.tm_sec == 5);
    CHECK(parsed.tm_wday == 5);  // a Friday

    CHECK(voice_notes::ParseNoteId("20261218-091205-2", nullptr));
    CHECK_FALSE(voice_notes::ParseNoteId("20261218-091205-", nullptr));
    CHECK_FALSE(voice_notes::ParseNoteId("20261318-091205", nullptr));
    CHECK_FALSE(voice_notes::ParseNoteId("20261218_091205", nullptr));
    CHECK_FALSE(voice_notes::ParseNoteId("hello", nullptr));
    CHECK(voice_notes::NoteIdForTime(At(1969, 12, 31, 23, 59)).empty());
}

TEST_CASE("only note recordings are listed")
{
    std::string id;
    CHECK(voice_notes::NoteIdFromWavName("20261218-091205.wav", &id));
    CHECK(id == "20261218-091205");
    CHECK_FALSE(voice_notes::NoteIdFromWavName("20261218-091205.txt", &id));
    CHECK_FALSE(voice_notes::NoteIdFromWavName("song.wav", &id));
    CHECK_FALSE(voice_notes::NoteIdFromWavName(".wav", &id));
}

TEST_CASE("lengths come from the file size and read as m:ss")
{
    CHECK(voice_notes::WavDurationMs(44 + 32000) == 1000);
    CHECK(voice_notes::WavDurationMs(44 + 32000 * 45) == 45000);
    CHECK(voice_notes::WavDurationMs(44) == 0);
    CHECK(voice_notes::WavDurationMs(10) == 0);
    CHECK(voice_notes::FormatDuration(0) == "0:00");
    CHECK(voice_notes::FormatDuration(300) == "0:01");
    CHECK(voice_notes::FormatDuration(7400) == "0:07");
    CHECK(voice_notes::FormatDuration(45000) == "0:45");
    CHECK(voice_notes::FormatDuration(62000) == "1:02");
}

TEST_CASE("when a note was recorded reads naturally")
{
    const std::tm now = At(2026, 12, 18, 14, 0);  // Friday
    CHECK(voice_notes::FormatWhen(At(2026, 12, 18, 9, 12), now) == "Today, 9:12");
    CHECK(voice_notes::FormatWhen(At(2026, 12, 17, 18, 5), now) == "Yesterday, 18:05");
    std::tm monday = {};
    REQUIRE(voice_notes::ParseNoteId("20261214-090000", &monday));
    CHECK(voice_notes::FormatWhen(monday, now) == "Mon, 9:00");
    CHECK(voice_notes::FormatWhen(At(2026, 11, 11, 9, 0), now) == "Nov 11, 9:00");
    CHECK(voice_notes::FormatWhen(At(2025, 11, 11, 9, 0), now) == "Nov 11 2025, 9:00");
    // Across a year end, yesterday is still yesterday.
    CHECK(voice_notes::FormatWhen(At(2026, 12, 31, 23, 0), At(2027, 1, 1, 8, 0)) ==
          "Yesterday, 23:00");

    CHECK(voice_notes::RowLabel("20261218-091205", 23000, now) == "Today, 9:12 (0:23)");
    CHECK(voice_notes::RowLabel("odd", 23000, now) == "Voice note (0:23)");
}

TEST_CASE("the transcript area never mentions AI without a key")
{
    using voice_notes::TranscriptView;
    CHECK(voice_notes::ViewFor(true, false, 0) == TranscriptView::kText);
    CHECK(voice_notes::ViewFor(true, true, 3) == TranscriptView::kText);
    CHECK(voice_notes::ViewFor(false, false, 0) == TranscriptView::kNothing);
    CHECK(voice_notes::ViewFor(false, false, 5) == TranscriptView::kNothing);
    CHECK(voice_notes::ViewFor(false, true, 0) == TranscriptView::kTranscribing);
    CHECK(voice_notes::ViewFor(false, true, 2) == TranscriptView::kTranscribing);
    CHECK(voice_notes::ViewFor(false, true, 3) == TranscriptView::kCouldNotTranscribe);
    CHECK(voice_notes::ViewMessage(TranscriptView::kNothing).empty());
    CHECK(voice_notes::ViewMessage(TranscriptView::kTranscribing) == "Transcribing...");
}
