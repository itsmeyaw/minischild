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
#include "view/board_view.h"

constexpr int kFullRefreshEvery = 30;  // every 30th render is Refresh::Full
constexpr time_t kStaleAfter =
    3 * 60;  // failed fetches up to this long after the last good one show nothing new

class BoardController {
 public:
  BoardController(DepartureProvider& provider, BoardView& view, Clock& clock,
                  std::vector<std::string> platforms)
      : provider_(provider), view_(view), clock_(clock), platforms_(std::move(platforms)) {}

  // Fetches and renders on the first tick of each minute (hh:mm:00); call from loop().
  // Returns the fetch error, if this tick fetched and the fetch failed, so the caller can log it.
  std::optional<FetchError> tick() {
    const time_t now = clock_.now();
    if (lastFetchAt_ && now / 60 == *lastFetchAt_ / 60) {
      return std::nullopt;
    }
    lastFetchAt_ = now;
    FetchResult result = provider_.fetch();
    const FetchError* error = std::get_if<FetchError>(&result);
    if (!error) {
      lastGood_ = std::get<DepartureBoard>(std::move(result));
      lastGoodAt_ = now;
    }
    Refresh refresh = renders_ % kFullRefreshEvery == 0 ? Refresh::Full : Refresh::Partial;
    renders_++;
    render(now, error != nullptr, refresh);
    return error ? std::optional<FetchError>(*error) : std::nullopt;
  }

  // Shows the new Board Selection from the next tick on, fetching it even within the same minute.
  // Call between ticks, from loop(), so the new Platforms are allocated while no fetch's TLS
  // buffers are live.
  void select(const BoardSelection& selection) {
    provider_.select(selection);
    platforms_ = selection.platforms;
    lastFetchAt_.reset();
    lastGood_.reset();
    lastGoodAt_ = 0;
  }

 private:
  // Shows the last good board on a failed fetch while any of its Departures are still upcoming.
  void render(time_t now, bool failed, Refresh refresh) {
    if (!lastGood_ || now < lastGoodAt_) {
      lastGood_.reset();
      view_.renderNoConnection(now, refresh);
      return;
    }
    DepartureBoard board{lastGood_->stopName, lastGood_->timestamp,
                         selectDepartures(lastGood_->departures, platforms_, now, view_.rows())};
    if (failed && board.departures.empty() && !mayStayEmpty(*lastGood_, now)) {
      lastGood_.reset();
      view_.renderNoConnection(now, refresh);
      return;
    }
    std::optional<time_t> staleSince;
    if (failed && now - lastGoodAt_ > kStaleAfter) staleSince = lastGoodAt_;
    view_.render(board, now, staleSince, refresh);
  }

  // A board that was empty when fetched has no Departures to run out of: it waits like any other.
  bool mayStayEmpty(const DepartureBoard& board, time_t now) const {
    return now - lastGoodAt_ <= kStaleAfter &&
           selectDepartures(board.departures, platforms_, lastGoodAt_, 1).empty();
  }

  DepartureProvider& provider_;
  BoardView& view_;
  Clock& clock_;
  std::vector<std::string> platforms_;
  std::optional<time_t> lastFetchAt_;
  std::optional<DepartureBoard> lastGood_;
  time_t lastGoodAt_ = 0;
  int renders_ = 0;
};
