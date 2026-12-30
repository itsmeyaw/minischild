#include "provider/mvv/departure_provider.h"

#include <ctime>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "provider/mvv/departure_parser.h"
#include "provider/mvv/departures_url.h"
#include "provider/mvv/get_json.h"
#include "provider/mvv/setup_lookups.h"
#include "provider/mvv/stop_name_parser.h"

namespace {
// MVV now and then sends just the first 5 of its 40 Departures.
constexpr size_t kShortAnswer = 5;

RouteDirectionsResult lookUpRouteDirections(HttpGet& http, const std::string& stationId) {
  const RouteDirectionListResult looked = MvvSetupLookups(http).routeDirections(stationId);
  if (const FetchError* error = std::get_if<FetchError>(&looked)) return *error;
  std::vector<std::string> ids;
  for (const RouteDirection& direction : std::get<std::vector<RouteDirection>>(looked)) {
    ids.push_back(direction.id);
  }
  return ids;
}
}  // namespace

MvvDepartureProvider::MvvDepartureProvider(HttpGet& http, std::string stationId,
                                           std::vector<std::string> routeDirectionIds)
    : http_(http),
      stationId_(std::move(stationId)),
      routeDirections_(std::move(routeDirectionIds),
                       [this] { return lookUpRouteDirections(http_, stationId_); }),
      stopName_([this] {
        return getJson<StopNameResult>(
            http_, mvvStopFinderUrl(stationId_),
            [this](const std::string& body) { return parseMvvStopName(body, stationId_); });
      }) {}

FetchResult MvvDepartureProvider::fetch() {
  FetchResult result = fetchBoard();
  // A Station with no departures has no name on its board; look it up instead.
  if (auto* board = std::get_if<DepartureBoard>(&result); board && board->stopName.empty()) {
    board->stopName = stopName_.get();
  }
  return result;
}

void MvvDepartureProvider::select(const BoardSelection& selection) {
  stationId_ = selection.stationId;
  routeDirections_.select(selection.routeDirectionIds);
  stopName_.reset();
}

FetchResult MvvDepartureProvider::fetchBoard() {
  const RouteDirectionsResult routeDirections = routeDirections_.get();
  if (const FetchError* error = std::get_if<FetchError>(&routeDirections)) return *error;
  const auto& ids = std::get<std::vector<std::string>>(routeDirections);
  const time_t now = time(nullptr);
  // MVV rejects a departures request without lines; a Station without Route Directions has none.
  if (ids.empty()) return DepartureBoard{"", now, {}};
  const std::string url = mvvDeparturesUrl(stationId_, ids, now);
  size_t sent = 0;  // stays 0 when there is no answer to count
  // The body of one answer is gone before the next is asked for.
  const auto ask = [this, &url, &sent, now] {
    sent = 0;
    return getJson<FetchResult>(http_, url, [&sent, now](const std::string& body) {
      return parseMvvDepartures(body, now, &sent);
    });
  };
  FetchResult first = ask();
  if (sent != kShortAnswer) return first;
  FetchResult second = ask();
  const bool longer = sent > kShortAnswer && std::holds_alternative<DepartureBoard>(second);
  return longer ? second : first;
}
