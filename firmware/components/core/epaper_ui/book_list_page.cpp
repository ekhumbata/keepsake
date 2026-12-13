#include "epaper_ui/book_list_page.h"

#include <algorithm>
#include <string>

#include "render_utils.h"

namespace epaper_ui {
namespace {

constexpr auto kTitleRole = design::TypographyRole::kHeadingH1;
constexpr int kSideInset = design::spacing::k16;
constexpr int kTopGap = design::spacing::k24;
constexpr int kHeadingBottomPadding = design::spacing::k24;
constexpr int kListFooterGap = design::spacing::k16;
// Continue-reading card, then a gap before the list.
constexpr int kCardListGap = design::spacing::k24;

int FooterTop(int portrait_height)
{
    return portrait_height - design::global_footer::kBottomPadding -
           design::global_footer::kButtonSize;
}

SelectListStyle ListStyle(int width, int panel_height)
{
    SelectListStyle style = {};
    style.width = width;
    style.panel_height = panel_height;
    return style;
}

struct Layout {
    UiRect card = {};  // empty when there's no continue-reading card
    UiRect books_list = {};
};

Layout BuildLayout(int portrait_width, int portrait_height, const BookListPageState& state)
{
    const int page_x = kSideInset;
    const int page_width = std::max(0, portrait_width - (2 * kSideInset));
    const int title_y = StatusBarHeight() + kTopGap;
    const int title_bottom = title_y + LineHeight(kTitleRole);
    int list_y = title_bottom + kHeadingBottomPadding;
    Layout layout = {};
    if (state.continue_reading.visible) {
        layout.card = {page_x, list_y, page_width,
                       ContinueReadingHeight(state.continue_reading)};
        list_y = layout.card.bottom() + kCardListGap;
    }
    const int footer_top = FooterTop(portrait_height);
    const int panel_height = std::max(0, footer_top - kListFooterGap - list_y);

    layout.books_list = SelectListPanelBounds(page_x, list_y, ListStyle(page_width, panel_height));
    return layout;
}

}  // namespace

UiRect BookListListBounds(int portrait_width, int portrait_height, const BookListPageState& state)
{
    return BuildLayout(portrait_width, portrait_height, state).books_list;
}

void DrawBookListPage(uint8_t* framebuffer,
                      int raw_width,
                      int raw_height,
                      int portrait_width,
                      int portrait_height,
                      const BookListPageState& state,
                      const StatusBarState& status_bar_state,
                      const GlobalFooterState& footer_state)
{
    if (framebuffer == nullptr) {
        return;
    }

    FillPortraitRect(framebuffer, raw_width, raw_height, portrait_width, portrait_height,
                     {0, 0, portrait_width, portrait_height}, design::color::kWhite);
    DrawStatusBar(framebuffer, raw_width, raw_height, portrait_width, portrait_height,
                  status_bar_state);

    const Layout layout = BuildLayout(portrait_width, portrait_height, state);
    const int title_x = kSideInset;
    const int title_y = StatusBarHeight() + kTopGap;
    DrawTypographyText(framebuffer, raw_width, raw_height, portrait_width, portrait_height,
                       title_x, title_y, state.title_text, kTitleRole, design::color::kBlack);

    if (state.continue_reading.visible) {
        DrawContinueReading(framebuffer, raw_width, raw_height, portrait_width, portrait_height,
                            layout.card, state.continue_reading);
    }

    DrawSelectList(framebuffer, raw_width, raw_height, portrait_width, portrait_height,
                   layout.books_list.x, layout.books_list.y, state.books_list,
                   ListStyle(layout.books_list.width, layout.books_list.height));

    DrawGlobalFooter(framebuffer, raw_width, raw_height, portrait_width, portrait_height,
                     footer_state);
}

}  // namespace epaper_ui
