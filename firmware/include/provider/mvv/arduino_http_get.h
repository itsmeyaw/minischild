#pragma once

#include <string>

#include "provider/http_get.h"

// HTTPS to MVV with the Arduino core, trusting the core's bundle of root certificates.
class ArduinoHttpGet : public HttpGet {
 public:
  HttpResult get(const std::string& url) override;
};
