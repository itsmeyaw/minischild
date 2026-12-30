// The Device's screens in a window on the Mac, with live MVV Departures and Station search, and
// made-up WiFi networks. The mouse is the finger.
#include <SDL.h>
#include <curl/curl.h>
#include <lvgl.h>

#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <optional>
#include <string>
#include <vector>

#include "board/board_controller.h"
#include "board/clock.h"
#include "provider/mvv/departure_provider.h"
#include "provider/mvv/setup_lookups.h"
#include "settings/settings_store.h"
#include "simulator/curl_http_get.h"
#include "simulator/fake_update_source.h"
#include "simulator/fake_wifi.h"
#include "simulator/file_settings_backend.h"
#include "simulator/station_argument.h"
#include "util/thread_runner.h"
#include "view/touchscreen/setup_screens.h"
#include "view/touchscreen/touchscreen_board_view.h"

namespace {
// Keeps closing the window from LVGL, whose driver would end the program then and there.
int catchClose(void* closed, SDL_Event* event) {
  const bool close = event->type == SDL_QUIT || (event->type == SDL_WINDOWEVENT &&
                                                 event->window.event == SDL_WINDOWEVENT_CLOSE);
  if (close) *static_cast<bool*>(closed) = true;
  return close ? 0 : 1;
}

// The networks of the WiFi screens. None is real: the requests use the Mac's own connection.
void addNetworks(FakeWifi& wifi) {
  wifi.networks = {{"Home", -45, WifiSecurity::Password},
                   {"Cafe", -60, WifiSecurity::Open},
                   {"Neighbour", -75, WifiSecurity::Password}};
  wifi.passwords = {{"Home", "mypassword"}, {"Neighbour", "not-yours"}};
}

// The window cannot dim, so it says how bright the screen would be.
class TitleBacklight : public Backlight {
 public:
  explicit TitleBacklight(lv_display_t* window) : window_(window) {}
  void set(int percent) override {
    lv_sdl_window_set_title(window_,
                            ("Minischild, backlight " + std::to_string(percent) + "%").c_str());
  }

 private:
  lv_display_t* window_;
};

// argument is the Station for this run only; "" shows the saved one, or starts the first setup.
void run(const std::string& argument) {
  FileSettingsBackend file("simulator-settings.json");
  // With a Station given, an empty file counts as set up.
  const Settings givenStation{{argument, {}, {}}, "Home", "mypassword", {}, ""};
  SettingsStore settings(file, argument.empty() ? Settings{} : givenStation);
  const Settings stored = settings.load();
  BoardSelection selection = stored.boardSelection;
  if (!argument.empty()) selection = {argument, {}, {}};

  lv_init();
  lv_display_t* window = lv_sdl_window_create(480, 320);
  lv_sdl_window_set_zoom(window, 2.0F);
  lv_sdl_mouse_create();
  bool closed = false;
  SDL_SetEventFilter(catchClose, &closed);

  CurlHttpGet http;
  MvvDepartureProvider provider(http, selection.stationId, selection.routeDirectionIds);
  MvvSetupLookups lookups(http);
  TouchscreenBoardView view;
  SystemClock clock;
  FakeWifi wifi;
  addNetworks(wifi);
  FakeUpdateSource updates;
  updates.publish("v1.1.0");  // there to be found with Check in the settings
  wifi.use(stored.wifiSsid, stored.wifiPassword);
  ThreadRunner runner;  // after what its jobs use, so that it is destroyed before them
  BoardController controller(provider, view, clock, runner, selection.platforms);
  TitleBacklight backlight(window);
  Updater updater(updates, runner, {"v1.0.0", true, ""});
  SetupScreens setup({lookups, runner, wifi, settings, clock, backlight, updater}, controller,
                     view);
  // The saved name is another Station's than the one given.
  if (selection.stationId != stored.boardSelection.stationId) view.setStationName("");
  while (!closed) {
    runner.poll();
    if (!setup.isFirstStart()) {
      if (const std::optional<FetchError> error = controller.tick()) {
        std::fprintf(stderr, "%s\n", error->message.c_str());
      }
    }
    lv_timer_handler();
    if (const std::optional<FetchError> error = setup.takeError()) {
      std::fprintf(stderr, "Setup lookup: %s\n", error->message.c_str());
    }
    SDL_Delay(5);
  }
  // The window goes first; the runner then waits for a request that is giving up.
  http.cancel();
  lv_deinit();
  SDL_Quit();
}
}  // namespace

int main(int argc, char** argv) {
  try {
    const std::optional<std::string> stationId =
        stationArgument(std::vector<std::string>(argv + 1, argv + argc));
    if (!stationId) {
      std::fputs(
          "Usage: pio run -e simulator -t exec [-a <Station ID>]\n"
          "Without -a it shows the Station last chosen, or starts with the first setup.\n",
          stderr);
      return 2;
    }
    setenv("TZ", kMunichTimeZone, 1);
    tzset();
    curl_global_init(CURL_GLOBAL_DEFAULT);
    run(*stationId);
    curl_global_cleanup();
  } catch (...) {
    std::fputs("The simulator stopped on an unexpected error.\n", stderr);
    return 1;
  }
}
