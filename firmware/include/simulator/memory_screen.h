#pragma once

#include <cstdint>
#include <string>
#include <vector>

// A 480x320 LVGL display drawn into memory, for whole-screen tests. No lvgl.h here.
// Starts LVGL when made and stops it when destroyed, so keep one at a time.
class MemoryScreen {
 public:
  MemoryScreen();
  ~MemoryScreen();
  MemoryScreen(const MemoryScreen&) = delete;
  MemoryScreen& operator=(const MemoryScreen&) = delete;
  MemoryScreen(MemoryScreen&&) = delete;
  MemoryScreen& operator=(MemoryScreen&&) = delete;

  // The text of every label the owner can see, in drawing order.
  static std::vector<std::string> texts();

  // Touches as a finger would, then lets the screen react.
  static void tap(int x, int y);
  static void drag(int x, int fromY, int toY);
  // Lets time pass for LVGL.
  static void wait(uint32_t ms);
  // The height of the lowest area of the top layer that reacts to a touch.
  static int smallestTouchHeight();

  // Draws and compares with test/<reference>. A mismatch leaves the drawn image in .pio/.
  static bool matches(const std::string& reference);

 private:
  std::vector<uint16_t> frame_;
};
