#include "provider/mvv/setup_lookups.h"

#include <string>

#include "provider/mvv/departures_url.h"
#include "provider/mvv/get_json.h"
#include "provider/mvv/station_search_parser.h"

StationSearchResult MvvSetupLookups::searchStations(const std::string& text) {
  return getJson<StationSearchResult>(
      http_, mvvStationSearchUrl(text),
      [](const std::string& body) { return parseMvvStationSearch(body); });
}
