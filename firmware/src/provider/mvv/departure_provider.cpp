#include "provider/mvv/departure_provider.h"

#include <ctime>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "provider/mvv/available_lines_parser.h"
#include "provider/mvv/departure_parser.h"
#include "provider/mvv/departures_url.h"
#include "provider/mvv/stop_name_parser.h"

namespace {
// GETs url and parses the body; a failed request becomes a FetchError in Result.
template <typename Result, typename Parse>
Result getJson(HttpGet& http, const std::string& url, Parse parse) {
  const HttpResult response = http.get(url);
  if (const FetchError* error = std::get_if<FetchError>(&response)) return *error;
  return parse(std::get<std::string>(response));
}
}  // namespace

MvvDepartureProvider::MvvDepartureProvider(HttpGet& http, std::string stationId,
                                           std::vector<std::string> routeDirectionIds)
    : http_(http),
      stationId_(std::move(stationId)),
      routeDirections_(std::move(routeDirectionIds),
                       [this] {
                         return getJson<RouteDirectionsResult>(
                             http_, mvvAvailableLinesUrl(stationId_),
                             [](const std::string& body) { return parseMvvAvailableLines(body); });
                       }),
      stopName_([this] {
        return getJson<StopNameResult>(
            http_, mvvStopFinderUrl(stationId_),
            [this](const std::string& body) { return parseMvvStopName(body, stationId_); });
      }) {}

FetchResult MvvDepartureProvider::fetch() {
  FetchResult result = fetchBoard();
  // A Station with no departures has no name on its board; look it up instead.
  if (DepartureBoard* board = std::get_if<DepartureBoard>(&result);
      board && board->stopName.empty()) {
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
  return getJson<FetchResult>(
      http_, mvvDeparturesUrl(stationId_, ids, now),
      [now](const std::string& body) { return parseMvvDepartures(body, now); });
}
