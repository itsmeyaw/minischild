#pragma once

#include <string>

#include "provider/http_get.h"
#include "provider/mvv/route_directions.h"
#include "provider/setup_lookups.h"

// The IDs of all of a Station's Route Directions.
RouteDirectionsResult mvvRouteDirectionIds(HttpGet& http, const std::string& stationId);

class MvvSetupLookups : public SetupLookups {
 public:
  explicit MvvSetupLookups(HttpGet& http) : http_(http) {}

  StationSearchResult searchStations(const std::string& text) override;
  RouteDirectionListResult routeDirections(const std::string& stationId) override;
  PlatformListResult platforms(const BoardSelection& selection) override;

 private:
  HttpGet& http_;
};
