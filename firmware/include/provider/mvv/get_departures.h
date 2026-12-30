#pragma once

#include <cstddef>
#include <ctime>
#include <string>
#include <variant>

#include "provider/http_get.h"
#include "provider/mvv/departure_parser.h"
#include "provider/mvv/get_json.h"

// MVV now and then sends just the first 5 of its 40 Departures: ask for those once more.
inline FetchResult getMvvDepartures(HttpGet& http, const std::string& url, time_t now) {
  constexpr size_t kShortAnswer = 5;
  size_t sent = 0;  // stays 0 when there is no answer to count
  // The body of one answer is gone before the next is asked for.
  const auto ask = [&http, &url, &sent, now] {
    sent = 0;
    return getJson<FetchResult>(http, url, [&sent, now](const std::string& body) {
      return parseMvvDepartures(body, now, &sent);
    });
  };
  FetchResult first = ask();
  if (sent != kShortAnswer) return first;
  FetchResult second = ask();
  const bool longer = sent > kShortAnswer && std::holds_alternative<DepartureBoard>(second);
  return longer ? second : first;
}
