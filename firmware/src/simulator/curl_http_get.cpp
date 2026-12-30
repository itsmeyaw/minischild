#include "simulator/curl_http_get.h"

#include <curl/curl.h>

#include <atomic>
#include <memory>
#include <string>
#include <utility>

namespace {
constexpr long kTimeoutSeconds = 10;

struct Body {
  std::string text;
  bool tooLarge = false;
};

size_t append(char* data, size_t size, size_t count, void* target) {
  Body& body = *static_cast<Body*>(target);
  if (body.text.size() + size * count > kMaxHttpBodySize) {
    body.tooLarge = true;
    return 0;  // ends the transfer
  }
  body.text.append(data, size * count);
  return size * count;
}

int isCancelled(void* cancelled, curl_off_t /*downTotal*/, curl_off_t /*down*/,
                curl_off_t /*upTotal*/, curl_off_t /*up*/) {
  return *static_cast<std::atomic<bool>*>(cancelled) ? 1 : 0;
}
}  // namespace

HttpResult CurlHttpGet::get(const std::string& url) {
  const std::unique_ptr<CURL, decltype(&curl_easy_cleanup)> handle(curl_easy_init(),
                                                                   curl_easy_cleanup);
  CURL* curl = handle.get();
  if (!curl) return FetchError{"HTTP begin failed"};
  Body body;
  curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
  curl_easy_setopt(curl, CURLOPT_PROTOCOLS_STR, "https");
  curl_easy_setopt(curl, CURLOPT_REDIR_PROTOCOLS_STR, "https");
  curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
  curl_easy_setopt(curl, CURLOPT_TIMEOUT, kTimeoutSeconds);
  curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);  // signals and threads do not mix
  curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, append);
  curl_easy_setopt(curl, CURLOPT_WRITEDATA, &body);
  curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);
  curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, isCancelled);
  curl_easy_setopt(curl, CURLOPT_XFERINFODATA, &cancelled_);
  const CURLcode code = curl_easy_perform(curl);
  if (body.tooLarge) return FetchError{kHttpBodyTooLarge};
  if (code != CURLE_OK) return FetchError{std::string("HTTP: ") + curl_easy_strerror(code)};
  long status = 0;
  curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status);
  if (status < 200 || status >= 300) return FetchError{"HTTP " + std::to_string(status)};
  return std::move(body.text);
}
