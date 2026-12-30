#pragma once

#include <functional>
#include <string>

#include "view/board_view.h"

// The Departure Board on the 480x320 touchscreen, drawn with LVGL onto the active screen.
// LVGL and a display must be up, and every call made from LVGL's thread.
class TouchscreenBoardView : public BoardView {
 public:
  size_t rows() const override { return 6; }
  // What shows until the clock is set: no time, as it would be wrong.
  void renderStarting();
  void render(const DepartureBoard& board, time_t now, std::optional<time_t> staleSince) override;
  void renderLoading(time_t now) override;
  void renderNoConnection(time_t now) override;

  // The Station's name in the header: the one set, else the first a board brought; "" before both.
  const std::string& stationName() const { return stationName_; }
  // For another Station than shown before; "" takes the name from its next board.
  void setStationName(const std::string& name) { stationName_ = name; }

  // Shows the board in the night colours, or in those of the day. What shows is drawn again.
  void setNight(bool night);

 private:
  // Keeps how to draw what now shows, for a change of colours, and draws it.
  void show(std::function<void()> draw);

  std::string stationName_;
  std::function<void()> draw_;
  bool night_ = false;
};
