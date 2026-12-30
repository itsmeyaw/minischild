// The Departure Board in a window on the Mac, with sample Departures. Space shows the next state.
#include <SDL.h>
#include <lvgl.h>

#include <cstdio>
#include <ctime>
#include <string>
#include <vector>

#include "board/board_selection.h"
#include "view/touchscreen/touchscreen_board_view.h"

namespace {
enum class State { Departures, OldData, NoDepartures, NoConnection };
constexpr unsigned kStates = 4;

struct Sample {
  const char* route;
  const char* headsign;
  int minutes;
  int delayMinutes;
  ScheduleRelationship relationship;
};

constexpr ScheduleRelationship kLive = ScheduleRelationship::Scheduled;
constexpr Sample kSamples[] = {
    {"U3", "Moosach", 2, 0, kLive},
    {"S1", "Flughafen/Freising", 4, 3, kLive},
    {"U6", "Garching-Forschungszentrum", 6, 0, kLive},
    {"S8", "Herrsching", 9, 0, ScheduleRelationship::Skipped},
    {"U3", "Fürstenried West", 9, 0, kLive},
    {"19", "Pasing Bf", 12, 0, kLive},
    {"N272", "Garching-Forschungszentrum über Studentenstadt", 14, -1, kLive},
};
// Each sample comes round again, so that the countdown never runs out.
constexpr time_t kRepeat = static_cast<time_t>(15 * 60);

std::vector<Departure> sampleDepartures(time_t start, time_t now) {
  std::vector<Departure> departures;
  for (const Sample& s : kSamples) {
    time_t at = start + static_cast<time_t>(s.minutes) * 60;
    while (at < now - now % 60) at += kRepeat;
    Departure d{s.route, s.headsign, "1", at - s.delayMinutes * 60, s.relationship, std::nullopt};
    if (s.relationship == kLive) d.departure = StopTimeEvent{at, s.delayMinutes * 60};
    departures.push_back(d);
  }
  return selectDepartures(departures, {}, now, TouchscreenBoardView{}.rows());
}

void show(State state, time_t start, time_t now) {
  TouchscreenBoardView view;
  if (state == State::NoConnection) {
    view.renderNoConnection(now, Refresh::Partial);
    return;
  }
  DepartureBoard board{"Marienplatz", now, {}};
  if (state != State::NoDepartures) board.departures = sampleDepartures(start, now);
  std::optional<time_t> staleSince;
  if (state == State::OldData) staleSince = now - static_cast<time_t>(11 * 60);
  view.render(board, now, staleSince, Refresh::Partial);
}

int countSpace(void* presses, SDL_Event* event) {
  if (event->type == SDL_KEYDOWN && event->key.keysym.sym == SDLK_SPACE) {
    ++*static_cast<unsigned*>(presses);
  }
  return 0;
}
[[noreturn]] void run() {
  lv_init();
  lv_display_t* window = lv_sdl_window_create(480, 320);
  lv_sdl_window_set_zoom(window, 2.0F);
  lv_sdl_window_set_title(window, "Minischild, space: next state");
  unsigned presses = 0;
  SDL_AddEventWatch(countSpace, &presses);

  const time_t start = std::time(nullptr);
  unsigned shownPresses = 0;
  time_t shownMinute = 0;  // no real minute, so the first pass draws
  // Closing the window ends the program inside LVGL's SDL driver.
  while (true) {
    const time_t now = std::time(nullptr);
    if (presses != shownPresses || now / 60 != shownMinute) {
      shownPresses = presses;
      shownMinute = now / 60;
      show(static_cast<State>(presses % kStates), start, now);
    }
    lv_timer_handler();
    SDL_Delay(5);
  }
}
}  // namespace

int main() {
  try {
    run();
  } catch (...) {
    std::fputs("The simulator stopped on an unexpected error.\n", stderr);
    return 1;
  }
}
