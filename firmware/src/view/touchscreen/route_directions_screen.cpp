#include "route_directions_screen.h"

#include <inter_fonts.h>

#include <algorithm>
#include <utility>

#include "widgets.h"

namespace {
using namespace widgets;

// The Route's column and the space after it, as on the Departure Board.
constexpr int32_t kRouteWidth = 52;
constexpr int32_t kMaxRouteWidth = 160;
constexpr int32_t kRouteGap = 8;
constexpr int32_t kGoneHeight = 56;

// A saved ID may still end in the timetable's part, which the listed one leaves out.
bool isSavedAs(const RouteDirection& listed, const std::string& saved) {
  return saved == listed.id || saved.rfind(listed.id + ":", 0) == 0;
}
}  // namespace

RouteDirectionsScreen::RouteDirectionsScreen(lv_obj_t* page, SetupLookups& lookups,
                                             JobRunner& runner, BoardSelection saved,
                                             Actions actions)
    : saved_(std::move(saved)),
      save_(std::move(actions.save)),
      choices_(page, runner, "Route Directions", {actions.back, actions.failed}) {
  choices_.lookUp<std::vector<RouteDirection>>(
      "Loading Route Directions\u2026",
      [&lookups, station = saved_.stationId] { return lookups.routeDirections(station); },
      [this](const std::vector<RouteDirection>& listed) { found(listed); });
}

void RouteDirectionsScreen::found(const std::vector<RouteDirection>& listed) {
  listed_ = listed;
  if (listed_.empty()) {
    choices_.showStatus("No Route Directions at this Station", kDim);
    return;
  }
  int32_t top = showGone();
  for (size_t i = 0; i < listed_.size(); i++) {
    addRow(i, top);
    top += ChoiceList::kRowHeight;
  }
  choices_.offerSave([this](const std::vector<bool>& chosen) { return store(chosen); });
}

// Says how many saved ones MVV does not list: they have no name to show, and saving drops them.
// Returns the height this takes.
int32_t RouteDirectionsScreen::showGone() {
  const std::vector<std::string>& saved = saved_.routeDirectionIds;
  const auto gone = std::count_if(saved.begin(), saved.end(), [this](const std::string& id) {
    return std::none_of(listed_.begin(), listed_.end(), [&id](const RouteDirection& direction) {
      return isSavedAs(direction, id);
    });
  });
  if (gone == 0) return 0;
  const Style warn{&inter_regular_20, kWarn};
  label(choices_.list(), warn,
        "MVV no longer lists " + std::to_string(gone) + " of those you chose.", kMargin, 22);
  label(choices_.list(), warn, gone == 1 ? "Save removes it." : "Save removes them.", kMargin, 46);
  return kGoneHeight;
}

void RouteDirectionsScreen::addRow(size_t index, int32_t top) {
  const RouteDirection& direction = listed_[index];
  const std::vector<std::string>& saved = saved_.routeDirectionIds;
  lv_obj_t* row = choices_.addRow(
      top, std::any_of(saved.begin(), saved.end(),
                       [&direction](const std::string& id) { return isSavedAs(direction, id); }));
  const Style route{&inter_semibold_22, kText};
  const int32_t headsign = std::max(
      kMargin + kRouteWidth,
      kMargin + std::min(textWidth(direction.route, route.font), kMaxRouteWidth) + kRouteGap);
  fittedLabel(row, route, direction.route,
              {kMargin, kMargin + kMaxRouteWidth, ChoiceList::kRowBaseline});
  fittedLabel(row, {&inter_regular_22, kText}, direction.headsign,
              {headsign, ChoiceList::kMarkLeft - kMargin, ChoiceList::kRowBaseline});
  // A shorter line between the two directions of a Route keeps them together.
  const bool sameRoute = index > 0 && listed_[index - 1].route == direction.route;
  const int32_t line = sameRoute ? headsign : kMargin;
  if (top > 0) fill(box(row, areaOf(line, 0, kTextRight - line, 1)), kLine);
}

bool RouteDirectionsScreen::store(const std::vector<bool>& chosen) {
  std::vector<std::string> ids;
  for (size_t i = 0; i < listed_.size(); i++) {
    if (chosen[i]) ids.push_back(listed_[i].id);
  }
  // A copy: a successful save destroys this screen.
  const auto save = save_;
  return save(ids);
}
