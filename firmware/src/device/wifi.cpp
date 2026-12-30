#include <WiFi.h>

#include "device/arduino_wifi.h"

// Posted before each try to the loop that delivers the WiFi's events, in order.
ESP_EVENT_DEFINE_BASE(MINISCHILD_JOIN);

namespace {
constexpr unsigned long kLeaveWithin = 1000;  // ms

WifiSecurity securityOf(wifi_auth_mode_t mode) {
  switch (mode) {
    case WIFI_AUTH_OPEN:
      return WifiSecurity::Open;
    case WIFI_AUTH_WPA_PSK:
    case WIFI_AUTH_WPA2_PSK:
    case WIFI_AUTH_WPA_WPA2_PSK:
    case WIFI_AUTH_WPA3_PSK:
    case WIFI_AUTH_WPA2_WPA3_PSK:
      return WifiSecurity::Password;
    default:
      return WifiSecurity::Unsupported;
  }
}

// Leaves the network and stops trying to get back to it.
void leave() {
  WiFi.setAutoReconnect(false);
  WiFi.disconnect(false, false, kLeaveWithin);
}

void begin(const std::string& name, const std::string& password) {
  WiFi.begin(name.c_str(), password.empty() ? nullptr : password.c_str());
}
}  // namespace

ArduinoWifi::ArduinoWifi() {
  // By itself the core stores every network it is given, but only a joined one may be kept.
  WiFi.persistent(false);
  WiFi.setMinSecurity(WIFI_AUTH_WPA_PSK);
  WiFi.mode(WIFI_STA);
  const esp_event_handler_t handler = [](void* self, esp_event_base_t base, int32_t event,
                                         void* data) {
    static_cast<ArduinoWifi*>(self)->heard(base, event, data);
  };
  esp_event_handler_register(MINISCHILD_JOIN, ESP_EVENT_ANY_ID, handler, this);
  esp_event_handler_register(WIFI_EVENT, WIFI_EVENT_STA_DISCONNECTED, handler, this);
  esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, handler, this);
}

// Events of the network that was left can still be on their way, also for the same name: nothing
// counts until the mark of this try has come by.
void ArduinoWifi::heard(esp_event_base_t base, int32_t event, const void* data) {
  const std::scoped_lock lock(mutex_);
  if (base == MINISCHILD_JOIN) {
    counting_ = true;
  } else if (!counting_) {
    return;
  } else if (base == IP_EVENT) {
    addressed_ = true;
  } else if (event == WIFI_EVENT_STA_DISCONNECTED) {
    const auto& lost = *static_cast<const wifi_event_sta_disconnected_t*>(data);
    const std::string name(reinterpret_cast<const char*>(lost.ssid), lost.ssid_len);
    if (!failure_ && name == joining_) failure_ = joinFailure(lost.reason);
  }
}

void ArduinoWifi::scan() {
  // A scan cannot start while the core is trying to connect.
  if (!WiFi.isConnected()) leave();
  WiFi.scanDelete();
  startScan_ = WiFi.scanNetworks(true) == WIFI_SCAN_FAILED;
}

std::optional<WifiScan> ArduinoWifi::scanned() {
  if (startScan_) {
    // Left to whoever waits to give up.
    startScan_ = WiFi.scanNetworks(true) == WIFI_SCAN_FAILED;
    return std::nullopt;
  }
  const int16_t found = WiFi.scanComplete();
  if (found == WIFI_SCAN_RUNNING) return std::nullopt;
  WifiScan scan{found < 0, {}};
  for (int16_t i = 0; i < found; i++) {
    scan.networks.push_back(
        {WiFi.SSID(i).c_str(), static_cast<int>(WiFi.RSSI(i)), securityOf(WiFi.encryptionType(i))});
  }
  WiFi.scanDelete();
  return scan;
}

void ArduinoWifi::join(const std::string& name, const std::string& password) {
  leave();
  {
    const std::scoped_lock lock(mutex_);
    joining_ = name;
    counting_ = false;
    addressed_ = false;
    failure_.reset();
  }
  unsettled_ = true;
  // Still connected, the driver may refuse the new network and would pass for having joined it.
  // Not WiFi.begin(), whose answer can be the status of an earlier try.
  if (WiFi.isConnected() ||
      esp_event_post(MINISCHILD_JOIN, 0, nullptr, 0, portMAX_DELAY) != ESP_OK ||
      !WiFi.STA.connect(name.c_str(), password.empty() ? nullptr : password.c_str())) {
    const std::scoped_lock lock(mutex_);
    failure_ = JoinResult::Failed;
  }
}

std::optional<JoinResult> ArduinoWifi::joinResult() {
  const std::string now = joined();
  const std::scoped_lock lock(mutex_);
  if (addressed_ && now == joining_) {
    unsettled_ = false;
    WiFi.setAutoReconnect(true);
    return JoinResult::Joined;
  }
  return failure_;
}

void ArduinoWifi::use(const std::string& name, const std::string& password) {
  {
    const std::scoped_lock lock(mutex_);
    joining_.clear();
  }
  // After a join that did not succeed, what is connected may be gone soon or be the one tried.
  if (!unsettled_ && !name.empty() && joined() == name) {
    WiFi.setAutoReconnect(true);
    return;
  }
  leave();
  unsettled_ = false;
  if (name.empty()) return;
  WiFi.setAutoReconnect(true);
  begin(name, password);
}

std::string ArduinoWifi::joined() { return WiFi.isConnected() ? WiFi.SSID().c_str() : ""; }
