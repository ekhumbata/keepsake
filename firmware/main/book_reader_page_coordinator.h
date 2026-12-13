#ifndef BOOK_READER_PAGE_COORDINATOR_H_
#define BOOK_READER_PAGE_COORDINATOR_H_

#include <cstddef>
#include <string>
#include <vector>

#include "book_formats/book_formats.h"
#include "book_reader/epub_session.h"
#include "epaper_ui/book_page.h"
#include "epaper_ui/book_reader_page.h"
#include "library/library.h"

// Paginates a .txt file for the reader screen: greedily wraps text from a byte offset to fill
// one screen's worth of lines (BookReaderContentBounds/PaginateBookText), reading the file in
// chunks off SD via text_reader_service rather than loading the whole book into RAM. Only
// page-start byte offsets are kept, as an in-memory back-stack pushed on forward / popped on
// back -- a page is re-derived from its start offset on demand rather than cached. Show()
// rebuilds the back-stack for pages already read (0 .. the saved position) by replaying
// pagination up to that point, so paging back works right after reopening a book too, not just
// for pages turned in the current session -- see docs/todo-archive.md's txt-reader entry for
// why that replay (rather than a persisted index) is enough: pagination is a pure function of
// the fixed font/screen geometry, so it always reproduces the same page-start offsets.
class BookReaderPageCoordinator {
public:
    BookReaderPageCoordinator();

    // Opens `filename`, loading its saved position (or start of file, clamped by
    // text_reader_service if the file has changed since) and building the first page.
    void Show(const std::string& filename, int portrait_width, int portrait_height);
    // delta > 0 turns to the next page; delta < 0 returns to the previous page from this
    // session's back-stack. Returns false when there's nowhere to go (delta > 0 at end of file,
    // or delta < 0 with an empty back-stack).
    bool TurnPage(int delta, int portrait_width, int portrait_height);

    // Rocker hold (#28): direction > 0 jumps to the next chapter, < 0 to the start of this
    // one (or the previous one). EPUB only; false for .txt or when there's nowhere to go.
    bool JumpChapter(int direction);

    epaper_ui::BookReaderPageState BuildState() const;
    // Persists the current place (byte offset for .txt, spine/block/offset for .epub).
    void SavePosition() const;
    // How far through the book the current page is, 0..100 (for the shelf).
    int ProgressPercent() const;

    // Reader menu (#28). Contents is EPUB-only: one label per table-of-contents entry,
    // indented by depth, at most kMaxContentsEntries.
    static constexpr size_t kMaxContentsEntries = 80;
    std::string MenuTitle() const;
    std::vector<std::string> ContentsLabels() const;
    // The TOC entry for the chapter being read (the last one at or before it), or 0.
    int CurrentContentsIndex() const;
    bool GoToContentsEntry(size_t index);

    // Lays the open book out again after the text size changed (#28), staying on the passage
    // being read.
    void Relayout(int portrait_width, int portrait_height);
    // Jumps to `percent` of the way through the book (#28): for .txt, the first word at or
    // after that byte. False when nothing is open or the book couldn't be read.
    bool GoToPercent(int percent, int portrait_width, int portrait_height);

    // Bookmarks (#28). The coordinator knows places; the runtime keeps the list and saves it.
    // The current page as a bookmark (place, percent, and a label: chapter or first words).
    library::Bookmark CurrentBookmark() const;
    // False while an EPUB that couldn't be opened is showing its message.
    bool CanBookmark() const { return OpenedOk(); }
    // A book is showing (not a "can't open this" message): only then does it count as read.
    bool OpenedOk() const { return !filename_.empty() && !(epub_ && epub_failed_); }
    // Index of a bookmark on the page showing now, or -1.
    int BookmarkOnPage(const std::vector<library::Bookmark>& bookmarks) const;
    bool GoToBookmark(const library::Bookmark& bookmark, int portrait_width, int portrait_height);

    const std::string& filename() const { return filename_; }
    size_t current_page_start() const { return page_start_offset_; }

private:
    void BuildPageAt(size_t offset, int portrait_width, int portrait_height);
    // EPUBs go through book_reader::EpubSession (laid out with the UI fonts); .txt files keep
    // the chunked PaginateBookText path above.
    void ShowEpub(int portrait_width, int portrait_height);

    bool epub_ = false;
    // .txt only: detected from the file's first bytes when it's opened (#27).
    book_formats::TextEncoding encoding_ = book_formats::TextEncoding::kUtf8;
    bool epub_failed_ = false;  // couldn't open: problem_ holds the friendly message (#29)
    book_formats::Message problem_ = {};
    epaper_ui::EpaperTextMeasurer measurer_ = {};
    book_reader::EpubSession epub_session_ = {};

    std::string filename_ = {};
    size_t page_start_offset_ = 0;
    size_t next_page_start_offset_ = 0;
    bool has_more_after_ = false;
    std::vector<size_t> back_stack_ = {};
    std::vector<std::string> page_lines_ = {};
    int page_number_ = 1;
};

#endif  // BOOK_READER_PAGE_COORDINATOR_H_
