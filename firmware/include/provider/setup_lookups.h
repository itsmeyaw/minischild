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

// What setting up a Device looks up at the provider. Each call blocks, like a fetch.
class SetupLookups {
 public:
  virtual ~SetupLookups() = default;
  // The Stations whose name matches the typed text, best match first.
  virtual StationSearchResult searchStations(const std::string& text) = 0;
};
