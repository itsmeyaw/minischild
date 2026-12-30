#include <lvgl.h>
#include <unity.h>

#include <memory>
#include <string>

#include "simulator/memory_screen.h"
#include "view/touchscreen/touch_queue.h"

struct Fixture {
  MemoryScreen screen;
  TouchQueue touches;
  std::string clicked;
  lv_indev_t* input = nullptr;
};

static std::unique_ptr<Fixture> f;

void setUp() {
  f = std::make_unique<Fixture>();
  f->input = f->touches.addInput();
}

void tearDown() { f.reset(); }

static lv_obj_t* button(const char* name, int32_t x, lv_event_code_t code = LV_EVENT_CLICKED) {
  lv_obj_t* object = lv_obj_create(lv_screen_active());
  lv_obj_set_pos(object, x, 0);
  lv_obj_set_size(object, 100, 100);
  lv_obj_add_event_cb(
      object,
      [](lv_event_t* event) {
        f->clicked += static_cast<const char*>(lv_event_get_user_data(event));
      },
      code, const_cast<char*>(name));
  return object;
}

static void press(int32_t x, int32_t y = 50) { f->touches.sample(true, x, y, lv_tick_get()); }
static void read(bool touched, uint32_t time, int32_t x = 50) {
  f->touches.sample(touched, x, 50, time);
}
static void release() {
  read(false, lv_tick_get());
  read(false, lv_tick_get());
}
static void tap(int32_t x) {
  press(x);
  release();
}

// What LVGL misses while it draws: whole taps between two of its reads, in order.
void test_hands_over_every_tap_made_while_nothing_was_read() {
  button("a", 0);
  button("b", 200);
  MemoryScreen::wait(50);

  tap(50);
  tap(250);
  tap(50);
  MemoryScreen::wait(50);

  TEST_ASSERT_EQUAL_STRING("aba", f->clicked.c_str());
}

// A release lost between two keys would read as one finger sliding, which types neither.
void test_a_release_between_two_keys_is_kept() {
  static const char* const map[] = {"Q", "W", ""};
  lv_obj_t* keys = lv_buttonmatrix_create(lv_screen_active());
  lv_buttonmatrix_set_map(keys, map);
  lv_obj_set_pos(keys, 0, 0);
  lv_obj_set_size(keys, 200, 100);
  lv_obj_add_event_cb(
      keys,
      [](lv_event_t* event) {
        lv_obj_t* matrix = lv_event_get_target_obj(event);
        f->clicked +=
            lv_buttonmatrix_get_button_text(matrix, lv_buttonmatrix_get_selected_button(matrix));
      },
      LV_EVENT_VALUE_CHANGED, nullptr);
  MemoryScreen::wait(50);

  press(50);
  MemoryScreen::wait(50);
  release();
  press(150);
  MemoryScreen::wait(50);
  release();
  MemoryScreen::wait(50);

  TEST_ASSERT_EQUAL_STRING("QW", f->clicked.c_str());
}

void test_a_tap_finds_what_the_tap_before_it_made() {
  lv_obj_t* first = button("a", 0);
  lv_obj_add_event_cb(
      first, [](lv_event_t* /*event*/) { button("b", 200); }, LV_EVENT_CLICKED, nullptr);
  MemoryScreen::wait(50);

  tap(50);
  tap(250);
  MemoryScreen::wait(50);

  TEST_ASSERT_EQUAL_STRING("ab", f->clicked.c_str());
}

// The driver answers "no touch" for a failed read too.
void test_one_read_without_a_touch_is_not_a_release() {
  button("a", 0);
  MemoryScreen::wait(50);

  press(50);
  read(false, lv_tick_get());
  press(50);
  MemoryScreen::wait(50);
  release();
  MemoryScreen::wait(50);

  TEST_ASSERT_EQUAL_STRING("a", f->clicked.c_str());
}

// Two short clicks count as a double click by the time between their releases.
void test_a_release_is_timed_by_the_first_read_without_a_touch() {
  button("", 0);
  MemoryScreen::wait(50);
  const uint32_t start = lv_tick_get();

  read(true, start);
  read(false, start + 50);
  read(false, start + 60);
  read(true, start + 100);
  read(false, start + 300);
  read(false, start + 900);
  MemoryScreen::wait(100);

  TEST_ASSERT_EQUAL(2, lv_indev_get_short_click_streak(f->input));
}

void test_a_finger_that_stays_down_is_a_long_press() {
  button("long ", 0, LV_EVENT_LONG_PRESSED);
  MemoryScreen::wait(50);

  press(50);
  MemoryScreen::wait(600);

  TEST_ASSERT_EQUAL_STRING("long ", f->clicked.c_str());
}

static lv_obj_t* tallList() {
  lv_obj_t* list = lv_obj_create(lv_screen_active());
  lv_obj_set_size(list, 200, 200);
  lv_obj_t* content = lv_obj_create(list);
  lv_obj_set_size(content, 100, 600);
  MemoryScreen::wait(50);
  return list;
}

void test_a_drag_scrolls() {
  lv_obj_t* list = tallList();

  for (int32_t y = 150; y >= 50; y -= 10) {
    press(50, y);
    MemoryScreen::wait(30);
  }
  release();
  MemoryScreen::wait(500);

  TEST_ASSERT_GREATER_THAN(60, lv_obj_get_scroll_y(list));
}

void test_a_drag_made_while_nothing_was_read_still_scrolls() {
  lv_obj_t* list = tallList();

  for (int32_t y = 150; y >= 50; y -= 10) press(50, y);
  release();
  MemoryScreen::wait(500);

  TEST_ASSERT_GREATER_THAN(60, lv_obj_get_scroll_y(list));
}

// A finger held through a long redraw must not leave hundreds of places to work through.
void test_keeps_only_the_latest_of_the_moves_in_between() {
  button("p", 0, LV_EVENT_PRESSING);
  MemoryScreen::wait(50);

  for (int32_t x = 10; x < 90; x++) press(x);
  release();
  MemoryScreen::wait(100);

  TEST_ASSERT_LESS_THAN(4, f->clicked.size());
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_hands_over_every_tap_made_while_nothing_was_read);
  RUN_TEST(test_a_release_between_two_keys_is_kept);
  RUN_TEST(test_a_tap_finds_what_the_tap_before_it_made);
  RUN_TEST(test_one_read_without_a_touch_is_not_a_release);
  RUN_TEST(test_a_release_is_timed_by_the_first_read_without_a_touch);
  RUN_TEST(test_a_finger_that_stays_down_is_a_long_press);
  RUN_TEST(test_a_drag_scrolls);
  RUN_TEST(test_a_drag_made_while_nothing_was_read_still_scrolls);
  RUN_TEST(test_keeps_only_the_latest_of_the_moves_in_between);
  return UNITY_END();
}
