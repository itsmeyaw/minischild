#pragma once

#include <string>
#include <variant>
#include <vector>

#include "board/board_selection.h"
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

// The Platforms of the Departures that are due soon: one without any is not among them.
struct StationPlatforms {
  std::vector<std::string> names;  // each once, none empty
  bool someWithout = false;        // a Departure names no Platform
};

using PlatformListResult = std::variant<StationPlatforms, FetchError>;

// What setting up a Device looks up at the provider. Each call blocks, like a fetch.
class SetupLookups {
 public:
  virtual ~SetupLookups() = default;
  // The Stations whose name matches the typed text, best match first.
  virtual StationSearchResult searchStations(const std::string& text) = 0;
  // The Route Directions of a Station, those of one Route next to each other.
  virtual RouteDirectionListResult routeDirections(const std::string& stationId) = 0;
  // Those of the Board Selection's Station and Route Directions, whatever its Platforms.
  virtual PlatformListResult platforms(const BoardSelection& selection) = 0;
};
