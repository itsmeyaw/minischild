#include "setup.h"

#include "provider/mvv/arduino_http_get.h"
#include "provider/mvv/departure_provider.h"
#include "provider/mvv/setup_lookups.h"

namespace {
ArduinoHttpGet http;
}  // namespace

DepartureProvider& setupDepartureProvider(const BoardSelection& selection) {
  static MvvDepartureProvider provider(http, selection.stationId, selection.routeDirectionIds);
  return provider;
}

SetupLookups& setupLookups() {
  static MvvSetupLookups lookups(http);
  return lookups;
}
