#include <doctest/doctest.h>

#include "epaper_ui/dashboard_page.h"
#include "page_navigation/navigation_model.h"

using page_navigation::BuildDashboardPageNavigationModel;
using page_navigation::NavigationItemRole;
using page_navigation::NavigationItemSection;

namespace {

int CountMenuItems(const page_navigation::NavigationModel& model)
{
    int count = 0;
    for (const auto& item : model.items) {
        if (item.role == NavigationItemRole::kDashboardMenuItem) {
            ++count;
        }
    }
    return count;
}

}  // namespace

TEST_CASE("Home's navigation model reaches every menu row")
{
    // With the tagged voice notes on, all seven rows, Topics last, are focusable.
    const auto full = BuildDashboardPageNavigationModel(epaper_ui::kDashboardMenuItemCount, true);
    CHECK(CountMenuItems(full) == epaper_ui::kDashboardMenuItemCount);

    // Off (#193): Books, Photos and Voice notes.
    const auto reading =
        BuildDashboardPageNavigationModel(epaper_ui::kDashboardReadingItemCount, false);
    CHECK(CountMenuItems(reading) == epaper_ui::kDashboardReadingItemCount);

    // The Continue reading card comes first (#23) and doesn't take a menu slot.
    const auto with_card = BuildDashboardPageNavigationModel(
        epaper_ui::kDashboardReadingItemCount, false, /*continue_reading=*/true);
    REQUIRE(with_card.ItemAt(0) != nullptr);
    CHECK(with_card.ItemAt(0)->role == NavigationItemRole::kDashboardContinueReading);
    CHECK(CountMenuItems(with_card) == epaper_ui::kDashboardReadingItemCount);
}
