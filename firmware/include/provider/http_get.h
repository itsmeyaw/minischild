#pragma once

#include <cstddef>
#include <string>
#include <variant>

#include "provider/departure_provider.h"

// The largest known answer is 89 KB; more than this is a broken server and must not fill memory.
constexpr size_t kMaxHttpBodySize = static_cast<size_t>(256) * 1024;
constexpr const char* kHttpBodyTooLarge = "HTTP body too large";

using HttpResult = std::variant<std::string, FetchError>;

class HttpGet {
 public:
  virtual ~HttpGet() = default;
  // The whole body of a successful GET; blocks until it is there or the request has failed.
  virtual HttpResult get(const std::string& url) = 0;
};
