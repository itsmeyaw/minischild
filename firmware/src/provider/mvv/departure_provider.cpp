#include "provider/mvv/departure_provider.h"

#include <ctime>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "provider/mvv/departures_url.h"
#include "provider/mvv/get_departures.h"
#include "provider/mvv/setup_lookups.h"

MvvDepartureProvider::MvvDepartureProvider(HttpGet& http, std::string stationId,
                                           std::vector<std::string> routeDirectionIds)
    : http_(http),
      stationId_(std::move(stationId)),
      routeDirections_(std::move(routeDirectionIds),
                       [this] { return mvvRouteDirectionIds(http_, stationId_); }) {}

FetchResult MvvDepartureProvider::fetch() {
  const RouteDirectionsResult routeDirections = routeDirections_.get();
  if (const FetchError* error = std::get_if<FetchError>(&routeDirections)) return *error;
  const auto& ids = std::get<std::vector<std::string>>(routeDirections);
  const time_t now = time(nullptr);
  // MVV rejects a departures request without lines; a Station without Route Directions has none.
  if (ids.empty()) return DepartureBoard{"", now, {}};
  return getMvvDepartures(http_, mvvDeparturesUrl(stationId_, ids, now), now);
}

void MvvDepartureProvider::select(const BoardSelection& selection) {
  stationId_ = selection.stationId;
  routeDirections_.select(selection.routeDirectionIds);
}
