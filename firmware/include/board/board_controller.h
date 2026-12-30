#pragma once

#include <ctime>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "board/board_selection.h"
#include "board/clock.h"
#include "provider/departure_provider.h"
#include "util/job_runner.h"
#include "view/board_view.h"

constexpr int kFullRefreshEvery = 30;  // every 30th render is Refresh::Full
constexpr time_t kStaleAfter =
    3 * 60;  // failed fetches up to this long after the last good one show nothing new

class BoardController {
 public:
  // Only the runner's jobs use the provider, so that nothing changes it under a running fetch.
  BoardController(DepartureProvider& provider, BoardView& view, Clock& clock, JobRunner& runner,
                  std::vector<std::string> platforms)
      : provider_(provider),
        view_(view),
        clock_(clock),
        runner_(runner),
        platforms_(std::move(platforms)) {}

  // On the first tick of each minute (hh:mm:00), starts a fetch unless one is still running and
  // renders what is known, without waiting. The answer renders again when the runner applies it.
  // Call from loop(). Returns the error of a fetch that failed since the last tick, for logging.
  std::optional<FetchError> tick() {
    const time_t now = clock_.now();
    if (!lastTickAt_ || now / 60 != *lastTickAt_ / 60) {
      lastTickAt_ = now;
      if (!fetching_) startFetch();
      // Still false if the runner has already applied the answer, which rendered it.
      if (fetching_) render(now);
    }
    return std::exchange(error_, std::nullopt);
  }

  // Shows the new Board Selection from the next tick on, fetching it even within the same minute.
  // Call from loop(), like tick().
  void select(const BoardSelection& selection) {
    runner_.run([&provider = provider_, chosen = selection] {
      provider.select(chosen);
      return [] {};
    });
    platforms_ = selection.platforms;
    selections_++;  // makes the answer of a running fetch count for nothing
    fetching_ = false;
    failed_ = false;
    lastTickAt_.reset();
    lastGood_.reset();
    lastGoodAt_ = 0;
  }

 private:
  void startFetch() {
    fetching_ = true;
    runner_.run([this, &provider = provider_, selection = selections_]() -> JobRunner::Apply {
      return [this, selection, result = provider.fetch()]() mutable {
        if (selection == selections_) apply(std::move(result));
      };
    });
  }

  void apply(FetchResult result) {
    const time_t now = clock_.now();
    fetching_ = false;
    const FetchError* error = std::get_if<FetchError>(&result);
    failed_ = error != nullptr;
    if (error) {
      error_ = *error;
    } else {
      lastGood_ = std::get<DepartureBoard>(std::move(result));
      lastGoodAt_ = now;
    }
    render(now);
  }

  // Shows the last good board, however old, while any of its Departures are still upcoming.
  void render(time_t now) {
    const Refresh refresh = renders_ % kFullRefreshEvery == 0 ? Refresh::Full : Refresh::Partial;
    renders_++;
    if (lastGood_ && now < lastGoodAt_) lastGood_.reset();
    if (!lastGood_) {
      renderWithoutBoard(now, refresh);
      return;
    }
    DepartureBoard board{lastGood_->stopName, lastGood_->timestamp,
                         selectDepartures(lastGood_->departures, platforms_, now, view_.rows())};
    // Also without a failure: a fetch can hang, and the Mac can sleep.
    const bool old = now - lastGoodAt_ > kStaleAfter;
    if ((failed_ || old) && board.departures.empty() && !mayStayEmpty(*lastGood_, now)) {
      lastGood_.reset();
      renderWithoutBoard(now, refresh);
      return;
    }
    std::optional<time_t> staleSince;
    if (old) staleSince = lastGoodAt_;
    view_.render(board, now, staleSince, refresh);
  }

  void renderWithoutBoard(time_t now, Refresh refresh) {
    if (failed_) {
      view_.renderNoConnection(now, refresh);
    } else {
      view_.renderLoading(now, refresh);
    }
  }

  // A board that was empty when fetched has no Departures to run out of: it waits like any other.
  bool mayStayEmpty(const DepartureBoard& board, time_t now) const {
    return now - lastGoodAt_ <= kStaleAfter &&
           selectDepartures(board.departures, platforms_, lastGoodAt_, 1).empty();
  }

  DepartureProvider& provider_;
  BoardView& view_;
  Clock& clock_;
  JobRunner& runner_;
  std::vector<std::string> platforms_;
  std::optional<time_t> lastTickAt_;
  bool fetching_ = false;
  bool failed_ = false;  // the last answer was an error
  std::optional<FetchError> error_;
  unsigned selections_ = 0;
  std::optional<DepartureBoard> lastGood_;
  time_t lastGoodAt_ = 0;
  int renders_ = 0;
};
