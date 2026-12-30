#include "route_directions_screen.h"

#include <inter_fonts.h>

#include <algorithm>
#include <utility>
#include <variant>

#include "widgets.h"

namespace {
using namespace widgets;

constexpr int32_t kStatusTop = 52;
constexpr int32_t kStatusHeight = 32;
constexpr int32_t kListTop = kStatusTop + kStatusHeight;
constexpr int32_t kRowHeight = 44;
constexpr int32_t kRowBaseline = 29;
// The Route's column and the space after it, as on the Departure Board.
constexpr int32_t kRouteWidth = 52;
constexpr int32_t kMaxRouteWidth = 160;
constexpr int32_t kRouteGap = 8;
constexpr int32_t kMarkLeft = kTextRight - kCheckSize;
constexpr int32_t kGoneHeight = 56;

// A saved ID may still end in the timetable's part, which the listed one leaves out.
bool isSavedAs(const RouteDirection& listed, const std::string& saved) {
  return saved == listed.id || saved.rfind(listed.id + ":", 0) == 0;
}
}  // namespace

RouteDirectionsScreen::RouteDirectionsScreen(lv_obj_t* page, SetupLookups& lookups,
                                             JobRunner& runner, BoardSelection saved,
                                             Actions actions)
    : lookups_(lookups),
      runner_(runner),
      saved_(std::move(saved)),
      actions_(std::move(actions)),
      button_(box(page, areaOf(kTextRight - 120, 4, 120, 44))),
      status_(box(page, areaOf(0, kStatusTop, kWidth, kStatusHeight))),
      list_(scrollList(page, areaOf(0, kListTop, kWidth, kHeight - kListTop))) {
  backButton(page, actions_.back);
  label(page, {&inter_semibold_22, kText}, "Route Directions", kTextLeft, 34);
  load();
}

void RouteDirectionsScreen::load() {
  lv_obj_clean(button_);
  showStatus("Loading Route Directions\u2026", kDim);
  runner_.run([this, &lookups = lookups_, station = saved_.stationId, open = open_,
               failed = actions_.failed]() -> JobRunner::Apply {
    // Left while this waited its turn: there is nobody to ask for.
    if (!*open) return [] {};
    return [this, open, failed, result = lookups.routeDirections(station)] {
      if (const auto* error = std::get_if<FetchError>(&result)) failed(*error);
      if (*open) found(result);
    };
  });
}

void RouteDirectionsScreen::found(const RouteDirectionListResult& result) {
  if (std::holds_alternative<FetchError>(result)) {
    showStatus("No connection, tap Retry to try again", kWarn);
    textButton(button_, {0, 0}, {&inter_regular_20, kText}, "Retry", [this] { load(); });
    return;
  }
  listed_ = std::get<std::vector<RouteDirection>>(result);
  if (listed_.empty()) {
    showStatus("No Route Directions at this Station", kDim);
    return;
  }
  textButton(button_, {0, 0}, {&inter_regular_20, kText}, "Save", [this] { save(); });
  showList();
}

void RouteDirectionsScreen::showList() {
  const std::vector<std::string>& saved = saved_.routeDirectionIds;
  for (const RouteDirection& direction : listed_) {
    chosen_.push_back(std::any_of(saved.begin(), saved.end(), [&direction](const std::string& id) {
      return isSavedAs(direction, id);
    }));
  }
  int32_t top = showGone();
  for (size_t i = 0; i < listed_.size(); i++) {
    addRow(i, top);
    top += kRowHeight;
  }
  showChoice();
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
  label(list_, warn, "MVV no longer lists " + std::to_string(gone) + " of those you chose.",
        kMargin, 22);
  label(list_, warn, gone == 1 ? "Save removes it." : "Save removes them.", kMargin, 46);
  return kGoneHeight;
}

void RouteDirectionsScreen::addRow(size_t index, int32_t top) {
  const RouteDirection& direction = listed_[index];
  lv_obj_t* row =
      tappable(list_, areaOf(0, top, kWidth, kRowHeight), [this, index] { toggle(index); });
  const Style route{&inter_semibold_22, kText};
  const int32_t headsign = std::max(
      kMargin + kRouteWidth,
      kMargin + std::min(textWidth(direction.route, route.font), kMaxRouteWidth) + kRouteGap);
  fittedLabel(row, route, direction.route, {kMargin, kMargin + kMaxRouteWidth, kRowBaseline});
  fittedLabel(row, {&inter_regular_22, kText}, direction.headsign,
              {headsign, kMarkLeft - kMargin, kRowBaseline});
  // A shorter line between the two directions of a Route keeps them together.
  const bool sameRoute = index > 0 && listed_[index - 1].route == direction.route;
  const int32_t line = sameRoute ? headsign : kMargin;
  if (top > 0) fill(box(row, areaOf(line, 0, kTextRight - line, 1)), kLine);
  marks_.push_back(
      box(row, areaOf(kMarkLeft, (kRowHeight - kCheckSize) / 2, kCheckSize, kCheckSize)));
  showCheck(marks_.back(), chosen_[index]);
}

void RouteDirectionsScreen::showStatus(const std::string& message, uint32_t color) {
  lv_obj_clean(status_);
  label(status_, {&inter_regular_20, color}, message, kMargin, 22);
}

void RouteDirectionsScreen::showChoice() {
  const auto count = std::count(chosen_.begin(), chosen_.end(), true);
  if (count == 0) {
    showStatus("None chosen, so the board shows all", kDim);
  } else {
    showStatus(std::to_string(count) + " chosen, the board shows only " +
                   (count == 1 ? "that one" : "these"),
               kDim);
  }
}

void RouteDirectionsScreen::toggle(size_t index) {
  chosen_[index] = !chosen_[index];
  showCheck(marks_[index], chosen_[index]);
  showChoice();
}

void RouteDirectionsScreen::save() {
  std::vector<std::string> ids;
  for (size_t i = 0; i < listed_.size(); i++) {
    if (chosen_[i]) ids.push_back(listed_[i].id);
  }
  // A copy: a successful save destroys this screen.
  const auto store = actions_.save;
  if (!store(ids)) showStatus("Could not save, the choice is unchanged", kWarn);
}
