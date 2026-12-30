#pragma once

#include <string>
#include <vector>

#include "provider/departure_provider.h"
#include "provider/http_get.h"
#include "provider/mvv/route_directions.h"

class MvvDepartureProvider : public DepartureProvider {
 public:
  // An empty routeDirectionIds shows all Routes at the Station.
  MvvDepartureProvider(HttpGet& http, std::string stationId,
                       std::vector<std::string> routeDirectionIds);
  // Not copyable or movable: the lookups capture this.
  MvvDepartureProvider(const MvvDepartureProvider&) = delete;
  MvvDepartureProvider& operator=(const MvvDepartureProvider&) = delete;

  FetchResult fetch() override;
  void select(const BoardSelection& selection) override;

 private:
  HttpGet& http_;
  std::string stationId_;
  RouteDirections routeDirections_;
};
