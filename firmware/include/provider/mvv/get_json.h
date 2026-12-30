#pragma once

#include <string>
#include <variant>

#include "provider/http_get.h"

// GETs url and parses the body; a failed request becomes a FetchError in Result.
template <typename Result, typename Parse>
Result getJson(HttpGet& http, const std::string& url, Parse parse) {
  const HttpResult response = http.get(url);
  if (const FetchError* error = std::get_if<FetchError>(&response)) return *error;
  return parse(std::get<std::string>(response));
}
