#include "device/update.h"

#include <HTTPClient.h>
#include <NetworkClientSecure.h>
#include <Preferences.h>
#include <Update.h>
#include <esp_ota_ops.h>
#include <mbedtls/pk.h>
#include <mbedtls/sha256.h>

#include <algorithm>
#include <functional>

#include "board/connection_watchdog.h"
#include "update/trial.h"
#include "update_key.h"

// The core would confirm a new version as soon as it starts.
extern "C" bool verifyRollbackLater() { return true; }

namespace {
constexpr const char* kReleaseUrl =
    "https://github.com/itsmeyaw/minischild/releases/latest/download/";
constexpr uint32_t kConnectTime = 10 * 1000;           // ms
constexpr uint16_t kSilenceTime = 15 * 1000;           // ms without a byte ends a download
constexpr uint32_t kLongestDownload = 10 * 60 * 1000;  // ms, for a server that trickles
constexpr int kTooLong = -100;                         // below HTTPClient's own errors
constexpr const char* kNamespace = "update";

// Takes a downloaded piece; false stops the download.
using Sink = std::function<bool(uint8_t*, size_t)>;

// The whole body of an answer, at most this long. Returns 200, or why it did not arrive whole.
int readBody(HTTPClient& http, size_t most, const Sink& sink) {
  NetworkClient& stream = http.getStream();
  const int length = http.getSize();  // -1 without a Content-Length
  if (length >= 0 && static_cast<size_t>(length) > most) return kTooLong;
  uint8_t chunk[1024];
  size_t received = 0;
  const uint32_t start = millis();
  uint32_t lastData = start;
  while (length < 0 || received < static_cast<size_t>(length)) {
    if (millis() - lastData >= kSilenceTime || millis() - start >= kLongestDownload) return -1;
    const int available = stream.available();
    if (available <= 0) {
      if (!stream.connected()) break;
      delay(2);
      continue;
    }
    const int count = stream.read(chunk, std::min<size_t>(available, sizeof(chunk)));
    if (count <= 0) break;
    if (received + count > most) return kTooLong;
    if (!sink(chunk, count)) return -1;
    received += count;
    lastData = millis();
    // Without a pause a fast download starves the idle task of this core, and its watchdog fires.
    delay(1);
  }
  return length < 0 || received == static_cast<size_t>(length) ? HTTP_CODE_OK : -1;
}

// GET of a file of the latest Release, over HTTPS only: HTTPClient refuses a redirect to http.
int download(const char* name, size_t most, const Sink& sink) {
  NetworkClientSecure client;
  client.useBuiltinCACertBundle();
  client.setHandshakeTimeout(kConnectTime / 1000);
  HTTPClient http;
  // HTTP/1.0 has no chunked encoding, so the body is what arrives on the stream.
  http.useHTTP10(true);
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  http.setConnectTimeout(kConnectTime);
  http.setTimeout(kSilenceTime);
  const String url = String(kReleaseUrl) + name;
  if (!http.begin(client, url)) return -1;
  int status = http.GET();
  if (status == HTTP_CODE_OK) status = readBody(http, most, sink);
  Serial.printf("Update: %s: %d\n", name, status);
  http.end();
  return status;
}

TrialRecord loadTrial() {
  TrialRecord record;
  Preferences prefs;
  // Fails until the first update.
  if (!prefs.begin(kNamespace, /*readOnly=*/true)) return record;
  if (prefs.isKey("trying")) record.trying = prefs.getString("trying").c_str();
  if (prefs.isKey("failed")) record.failed = prefs.getString("failed").c_str();
  prefs.end();
  return record;
}

void saveTrial(const TrialRecord& record) {
  const TrialRecord stored = loadTrial();
  if (stored.trying == record.trying && stored.failed == record.failed) return;
  Preferences prefs;
  if (!prefs.begin(kNamespace)) return;
  // The failed one first, and "trying" stays until it is stored: then a start after a power cut or
  // a failed write comes to the same record again. Empty is removed: putString() returns 0 for "",
  // as it does for a failure.
  if (record.failed == stored.failed ||
      (record.failed.empty()
           ? prefs.remove("failed")
           : prefs.putString("failed", record.failed.c_str()) == record.failed.size())) {
    prefs.putString("trying", record.trying.c_str());
  }
  prefs.end();
}

void undo(void* /*unused*/) {
  Serial.println("Update: not confirmed within 10 minutes, going back");
  esp_ota_mark_app_invalid_rollback_and_reboot();
  Serial.println("Update: there is nothing to go back to");
}
}  // namespace

UpdateSource::File ArduinoUpdateSource::fetch(const char* name, size_t most) {
  File file{0, ""};
  file.status = download(name, most, [&file](uint8_t* data, size_t length) {
    file.body.append(reinterpret_cast<const char*>(data), length);
    return true;
  });
  return file;
}

bool ArduinoUpdateSource::isSigned(const std::string& document, const std::string& signature) {
  unsigned char hash[32];
  mbedtls_pk_context key;
  mbedtls_pk_init(&key);
  const bool good =
      mbedtls_sha256(reinterpret_cast<const unsigned char*>(document.data()), document.size(), hash,
                     0) == 0 &&
      // The length of a PEM counts its final zero.
      mbedtls_pk_parse_public_key(&key, reinterpret_cast<const unsigned char*>(kUpdatePublicKey),
                                  sizeof(kUpdatePublicKey)) == 0 &&
      mbedtls_pk_verify(&key, MBEDTLS_MD_SHA256, hash, sizeof(hash),
                        reinterpret_cast<const unsigned char*>(signature.data()),
                        signature.size()) == 0;
  mbedtls_pk_free(&key);
  return good;
}

size_t ArduinoUpdateSource::slotSize() {
  const esp_partition_t* slot = esp_ota_get_next_update_partition(nullptr);
  return slot != nullptr ? slot->size : 0;
}

// Update writes the first bytes of the image last and checks the SHA-256 before it makes the slot
// the one that starts, so a download cut off anywhere leaves this version running.
UpdateState ArduinoUpdateSource::install(const Manifest& manifest) {
  if (!Update.begin(manifest.size) || !Update.setSHA256(manifest.sha256.c_str())) {
    Update.abort();
    return UpdateState::NotSaved;
  }
  const int status = download("firmware.bin", manifest.size, [](uint8_t* data, size_t length) {
    return Update.write(data, length) == length;
  });
  if (status != HTTP_CODE_OK || !Update.isFinished()) {
    const bool unsaved = Update.hasError();
    Update.abort();
    if (unsaved) return UpdateState::NotSaved;
    const bool otherSize = status == kTooLong || status == HTTP_CODE_OK;
    return otherSize ? UpdateState::Damaged : UpdateState::Interrupted;
  }
  if (!Update.end()) {
    Serial.printf("Update: %s\n", Update.errorString());
    return Update.getError() == UPDATE_ERROR_SHA256 ? UpdateState::Damaged : UpdateState::NotSaved;
  }
  TrialRecord record = loadTrial();
  record.trying = manifest.version;
  saveTrial(record);
  return UpdateState::Installed;
}

std::string UpdateTrial::begin(const std::string& running) {
  running_ = running;
  esp_ota_img_states_t state = ESP_OTA_IMG_UNDEFINED;
  onTrial_ = esp_ota_get_state_partition(esp_ota_get_running_partition(), &state) == ESP_OK &&
             state == ESP_OTA_IMG_PENDING_VERIFY;
  if (onTrial_) {
    // A timer of its own, so that a version whose loop() hangs is undone too. As long as
    // ConnectionWatchdog waits before it restarts, which on trial undoes the version as well.
    const esp_timer_create_args_t args{undo, nullptr, ESP_TIMER_TASK, "undo", false};
    ESP_ERROR_CHECK(esp_timer_create(&args, &undo_));
    ESP_ERROR_CHECK(esp_timer_start_once(undo_, kRestartAfter * 1000ULL - esp_timer_get_time()));
  }
  const TrialRecord record = atStart(loadTrial(), running, onTrial_);
  saveTrial(record);
  return record.failed;
}

bool UpdateTrial::tick(bool onWifi) {
  return onTrial_ && clock_.keeps(millis(), onWifi) && confirm();
}

bool UpdateTrial::confirm() {
  // The timer stops only once the version is kept: if this fails, the undo still comes.
  if (esp_ota_mark_app_valid_cancel_rollback() != ESP_OK) return false;
  esp_timer_stop(undo_);
  onTrial_ = false;
  saveTrial(atStart(loadTrial(), running_, /*onTrial=*/false));
  Serial.println("Update: this version is confirmed");
  return true;
}
