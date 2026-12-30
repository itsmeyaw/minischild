#pragma once

#include "view/board_view.h"

// The Departure Board on the 480x320 touchscreen, drawn with LVGL onto the active screen.
// LVGL and a display must be up, and every call made from LVGL's thread.
class TouchscreenBoardView : public BoardView {
 public:
  size_t rows() const override { return 6; }
  // What shows until the clock is set: no time, as it would be wrong.
  static void renderStarting();
  void render(const DepartureBoard& board, time_t now, std::optional<time_t> staleSince,
              Refresh refresh) override;
  void renderLoading(time_t now, Refresh refresh) override;
  void renderNoConnection(time_t now, Refresh refresh) override;
};
