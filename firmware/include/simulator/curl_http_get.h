#pragma once

#include <atomic>
#include <string>

#include "provider/http_get.h"

// HTTPS with libcurl, checking certificates, for the simulator. curl_global_init comes first.
class CurlHttpGet : public HttpGet {
 public:
  HttpResult get(const std::string& url) override;
  // Makes the running request and every later one fail soon; may be called from any thread.
  void cancel() { cancelled_ = true; }

 private:
  std::atomic<bool> cancelled_{false};
};
