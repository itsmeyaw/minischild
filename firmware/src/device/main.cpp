// The Device: the Departure Board on the touchscreen of the Freenove FNK0104S.
#include <Arduino.h>
#include <WiFi.h>
#include <lvgl.h>

#include <cstdlib>
#include <ctime>
#include <optional>

#include "board/board_controller.h"
#include "board/clock.h"
#include "board/connection_watchdog.h"
#include "device/arduino_wifi.h"
#include "device/backlight.h"
#include "device/keep_wifi.h"
#include "device/update.h"
#include "settings/nvs_settings_backend.h"
#include "settings/settings_store.h"
#include "setup.h"
#include "update/update_message.h"
#include "update/updater.h"
#include "update_key.h"
#include "util/thread_runner.h"
#include "util/wipe.h"
#include "view/touchscreen/setup_screens.h"
#include "view/touchscreen/touchscreen_board_view.h"

namespace {
constexpr unsigned long kLogMemoryEvery = 60UL * 1000;

class PanelBacklight : public Backlight {
 public:
  void set(int percent) override { setBacklight(percent); }
};

SystemClock systemClock;
PanelBacklight backlight;
NvsSettingsBackend settingsBackend;
std::optional<ThreadRunner> runner;  // made in setup(), its thread needs the scheduler
std::optional<ArduinoWifi> wifi;     // made in setup(), the WiFi needs it too
std::optional<BoardController> controller;
std::optional<SetupScreens> setupScreens;
ArduinoUpdateSource updateSource;
UpdateTrial trial;
std::optional<Updater> updater;  // made in setup(), it runs on the runner
std::optional<UpdateState> updateLogged;
ConnectionWatchdog watchdog;
bool timeRequested = false;
std::optional<unsigned long> memoryLoggedAt;

// Asks for the time once there is a network.
void connect() {
  // A restart would lose the Departures on screen, which stay useful without WiFi, or what the
  // owner is doing on a setup screen.
  keepWifi(watchdog, setupScreens->keepsNetwork(),
           !controller->hasBoard() && !setupScreens->isOpen());
  // Asked for only now: asked without a network, the next try can be minutes away.
  if (!timeRequested && WiFi.status() == WL_CONNECTED) {
    configTzTime(kMunichTimeZone, "pool.ntp.org", "time.nist.gov");
    timeRequested = true;
  }
}

// Looks for a newer version when it is time, and restarts into an installed one.
void runUpdates() {
  const time_t now = systemClock.now();
  // Not on trial: the version to go back to would be written over.
  const bool mayStart = clockIsSet(now) && WiFi.status() == WL_CONNECTED &&
                        !setupScreens->isOpen() && !trial.onTrial();
  updater->tick(now, mayStart, esp_random());
  const UpdateStatus status = updater->status();
  if (updateLogged != status.state) {
    updateLogged = status.state;
    const UpdateMessage message = updateMessage(status);
    if (!message.text.empty()) {
      Serial.printf("Update: %s%s%s\n", message.text.c_str(), message.detail.empty() ? "" : " - ",
                    message.detail.c_str());
    }
  }
  // Not in the middle of what the owner is doing.
  if (updater->restartDue() && setupScreens->mayRestart()) {
    Serial.println("Update: restarting");
    ESP.restart();
  }
}

// Internal memory is what runs out: TLS and the display's buffer need it.
void logMemoryEveryMinute() {
  if (memoryLoggedAt && millis() - *memoryLoggedAt < kLogMemoryEvery) return;
  memoryLoggedAt = millis();
  Serial.printf(
      "Memory: free %u, lowest %u, largest block %u, free PSRAM %u\n",
      static_cast<unsigned>(ESP.getFreeHeap()), static_cast<unsigned>(ESP.getMinFreeHeap()),
      static_cast<unsigned>(ESP.getMaxAllocHeap()), static_cast<unsigned>(ESP.getFreePsram()));
}
}  // namespace

// LVGL draws by recursion on the loop task: with 8 KB a screen's list leaves only 500 bytes.
SET_LOOP_TASK_STACK_SIZE(12 * 1024);

void setup() {
  Serial.begin(115200);
  Serial.printf("Minischild firmware %s\n", FIRMWARE_VERSION);
  Serial.printf("Public key for updates:\n%s", *kUpdatePublicKey ? kUpdatePublicKey : "none\n");
  const std::string undone = trial.begin(FIRMWARE_VERSION);
  // The clock keeps the time over a restart, the time zone does not.
  setenv("TZ", kMunichTimeZone, 1);
  tzset();
  // With nothing stored there is no default: the owner chooses everything on the screen.
  static SettingsStore settingsStore(settingsBackend, Settings{});
  Settings settings = settingsStore.load();
  TouchscreenBoardView& view = setupBoardView();
  wifi.emplace();
  wifi->use(settings.wifiSsid, settings.wifiPassword);
  wipe(settings.wifiPassword);
  runner.emplace();
  controller.emplace(setupDepartureProvider(settings.boardSelection), view, systemClock, *runner,
                     settings.boardSelection.platforms);
  updater.emplace(updateSource, *runner,
                  Firmware{FIRMWARE_VERSION, *kUpdatePublicKey != '\0', undone});
  setupScreens.emplace(SetupServices{setupLookups(), *runner, *wifi, settingsStore, systemClock,
                                     backlight, *updater},
                       *controller, view);
  // Drawn only now that the brightness and the colours are those of the time of day.
  view.renderStarting();
  lv_timer_handler();
}

void loop() {
  connect();
  if (trial.onTrial() && WiFi.status() == WL_CONNECTED) trial.confirm();
  runner->poll();
  if (clockIsSet(systemClock.now()) && !setupScreens->isFirstStart()) {
    if (const std::optional<FetchError> error = controller->tick()) {
      Serial.println(error->message.c_str());
    }
  }
  lv_timer_handler();
  if (const std::optional<FetchError> error = setupScreens->takeError()) {
    Serial.printf("Setup lookup: %s\n", error->message.c_str());
  }
  runUpdates();
  logMemoryEveryMinute();
  delay(5);
}
