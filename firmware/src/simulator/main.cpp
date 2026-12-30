// The Departure Board in a window on the Mac, with live MVV Departures of one Station.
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
#include "simulator/curl_http_get.h"
#include "simulator/station_argument.h"
#include "util/thread_runner.h"
#include "view/touchscreen/touchscreen_board_view.h"

namespace {
// Keeps closing the window from LVGL, whose driver would end the program then and there.
int catchClose(void* closed, SDL_Event* event) {
  const bool close = event->type == SDL_QUIT || (event->type == SDL_WINDOWEVENT &&
                                                 event->window.event == SDL_WINDOWEVENT_CLOSE);
  if (close) *static_cast<bool*>(closed) = true;
  return close ? 0 : 1;
}

void run(const std::string& stationId) {
  lv_init();
  lv_display_t* window = lv_sdl_window_create(480, 320);
  lv_sdl_window_set_zoom(window, 2.0F);
  lv_sdl_window_set_title(window, "Minischild");
  bool closed = false;
  SDL_SetEventFilter(catchClose, &closed);

  CurlHttpGet http;
  MvvDepartureProvider provider(http, stationId, {});
  TouchscreenBoardView view;
  SystemClock clock;
  ThreadRunner runner;  // after what its jobs use, so that it is destroyed before them
  BoardController controller(provider, view, clock, runner, {});
  while (!closed) {
    runner.poll();
    if (const std::optional<FetchError> error = controller.tick()) {
      std::fprintf(stderr, "%s\n", error->message.c_str());
    }
    lv_timer_handler();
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
          "Without -a it shows de:09162:2, Marienplatz.\n",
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
