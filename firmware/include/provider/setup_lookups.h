#pragma once

#include <string>
#include <variant>
#include <vector>

#include "provider/departure_provider.h"

struct Station {
  std::string id;
  std::string name;  // as shown to riders
};

using StationSearchResult = std::variant<std::vector<Station>, FetchError>;

struct RouteDirection {
  std::string id;  // as it is saved in a Board Selection
  std::string route;
  std::string headsign;
};

using RouteDirectionListResult = std::variant<std::vector<RouteDirection>, FetchError>;

// What setting up a Device looks up at the provider. Each call blocks, like a fetch.
class SetupLookups {
 public:
  virtual ~SetupLookups() = default;
  // The Stations whose name matches the typed text, best match first.
  virtual StationSearchResult searchStations(const std::string& text) = 0;
  // The Route Directions of a Station, those of one Route next to each other.
  virtual RouteDirectionListResult routeDirections(const std::string& stationId) = 0;
};
