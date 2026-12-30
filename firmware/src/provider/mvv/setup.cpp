#include "setup.h"

#include "provider/mvv/arduino_http_get.h"
#include "provider/mvv/departure_provider.h"

DepartureProvider& setupDepartureProvider(const BoardSelection& selection) {
  static ArduinoHttpGet http;
  static MvvDepartureProvider provider(http, selection.stationId, selection.routeDirectionIds);
  return provider;
}
