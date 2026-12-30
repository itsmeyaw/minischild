#include "provider/mvv/setup_lookups.h"

#include <algorithm>
#include <ctime>
#include <string>
#include <variant>
#include <vector>

#include "provider/mvv/available_lines_parser.h"
#include "provider/mvv/departures_url.h"
#include "provider/mvv/get_departures.h"
#include "provider/mvv/get_json.h"
#include "provider/mvv/station_search_parser.h"

StationSearchResult MvvSetupLookups::searchStations(const std::string& text) {
  return getJson<StationSearchResult>(
      http_, mvvStationSearchUrl(text),
      [](const std::string& body) { return parseMvvStationSearch(body); });
}

RouteDirectionListResult MvvSetupLookups::routeDirections(const std::string& stationId) {
  return getJson<RouteDirectionListResult>(
      http_, mvvAvailableLinesUrl(stationId),
      [](const std::string& body) { return parseMvvAvailableLines(body); });
}

RouteDirectionsResult mvvRouteDirectionIds(HttpGet& http, const std::string& stationId) {
  const RouteDirectionListResult looked = MvvSetupLookups(http).routeDirections(stationId);
  if (const FetchError* error = std::get_if<FetchError>(&looked)) return *error;
  std::vector<std::string> ids;
  for (const RouteDirection& direction : std::get<std::vector<RouteDirection>>(looked)) {
    ids.push_back(direction.id);
  }
  return ids;
}

PlatformListResult MvvSetupLookups::platforms(const BoardSelection& selection) {
  std::vector<std::string> ids = selection.routeDirectionIds;
  if (ids.empty()) {
    const RouteDirectionsResult all = mvvRouteDirectionIds(http_, selection.stationId);
    if (const FetchError* error = std::get_if<FetchError>(&all)) return *error;
    ids = std::get<std::vector<std::string>>(all);
  }
  StationPlatforms platforms;
  // MVV rejects a departures request without lines.
  if (ids.empty()) return platforms;
  const time_t now = time(nullptr);
  const FetchResult board =
      getMvvDepartures(http_, mvvDeparturesUrl(selection.stationId, ids, now), now);
  if (const FetchError* error = std::get_if<FetchError>(&board)) return *error;
  for (const Departure& departure : std::get<DepartureBoard>(board).departures) {
    const std::string& name = departure.platformCode;
    if (name.empty()) {
      platforms.someWithout = true;
    } else if (std::find(platforms.names.begin(), platforms.names.end(), name) ==
               platforms.names.end()) {
      platforms.names.push_back(name);
    }
  }
  return platforms;
}
