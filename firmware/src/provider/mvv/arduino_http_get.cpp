#include "provider/mvv/arduino_http_get.h"

#include <HTTPClient.h>
#include <WiFiClientSecure.h>

#include <algorithm>
#include <cstdint>
#include <string>

namespace {
constexpr unsigned long kMaxBodyMillis = 30000;  // for a server that trickles

// Reads up to the end announced by the server, or until it closes, stops sending or takes too long.
// A body cut short is returned as it is: the parser reports it.
HttpResult readBody(HTTPClient& http) {
  // Not getStreamPtr(), which is null once the server has closed the connection.
  NetworkClient& stream = http.getStream();
  const int size = http.getSize();  // -1 without a Content-Length
  if (size > static_cast<int>(kMaxHttpBodySize)) return FetchError{kHttpBodyTooLarge};
  std::string body;
  if (size > 0) body.reserve(size);
  uint8_t chunk[512];
  const unsigned long start = millis();
  unsigned long lastData = start;
  while ((size < 0 || body.size() < static_cast<size_t>(size)) &&
         millis() - start < kMaxBodyMillis) {
    // Observed on Arduino core 3.x: TLS reads only see newly arrived data if the caller yields
    // while waiting.
    const int available = stream.available();
    if (available <= 0) {
      if (!stream.connected() || millis() - lastData >= stream.getTimeout()) break;
      delay(1);
      continue;
    }
    const int count = stream.read(chunk, std::min<size_t>(available, sizeof(chunk)));
    if (count <= 0) break;
    if (body.size() + count > kMaxHttpBodySize) return FetchError{kHttpBodyTooLarge};
    body.append(reinterpret_cast<const char*>(chunk), count);
    lastData = millis();
  }
  return body;
}
}  // namespace

HttpResult ArduinoHttpGet::get(const std::string& url) {
  WiFiClientSecure client;
  client.useBuiltinCACertBundle();
  HTTPClient http;
  // HTTP/1.0 has no chunked encoding, so the body is what arrives on the stream.
  http.useHTTP10(true);
  if (!http.begin(client, url.c_str())) return FetchError{"HTTP begin failed"};
  const int code = http.GET();
  if (code < 200 || code >= 300) {
    std::string message = "HTTP " + std::to_string(code);
    if (code < 0) message += ": " + std::string(HTTPClient::errorToString(code).c_str());
    http.end();
    return FetchError{message};
  }
  HttpResult result = readBody(http);
  http.end();
  return result;
}
