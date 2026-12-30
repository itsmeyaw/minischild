#pragma once

#include <string>

#include "provider/http_get.h"
#include "provider/setup_lookups.h"

class MvvSetupLookups : public SetupLookups {
 public:
  explicit MvvSetupLookups(HttpGet& http) : http_(http) {}

  StationSearchResult searchStations(const std::string& text) override;

 private:
  HttpGet& http_;
};
