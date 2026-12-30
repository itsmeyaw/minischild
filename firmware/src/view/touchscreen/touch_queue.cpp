#include "view/touchscreen/touch_queue.h"

lv_indev_t* TouchQueue::addInput() {
  lv_indev_t* input = lv_indev_create();
  lv_indev_set_type(input, LV_INDEV_TYPE_POINTER);
  lv_indev_set_user_data(input, this);
  lv_indev_set_read_cb(input, [](lv_indev_t* indev, lv_indev_data_t* data) {
    static_cast<TouchQueue*>(lv_indev_get_user_data(indev))->read(data);
  });
  return input;
}

void TouchQueue::sample(bool touched, int32_t x, int32_t y, uint32_t time) {
  const std::scoped_lock lock(mutex_);
  if (touched) {
    lifted_.reset();
  } else {
    if (!sampled_.pressed) return;
    // The driver says "no touch" for a failed read too: only two in a row are a release.
    if (!lifted_) {
      lifted_ = time;
      return;
    }
    time = *lifted_;
    lifted_.reset();
  }
  const bool move = touched && sampled_.pressed;
  if (move && x == sampled_.x && y == sampled_.y) return;
  // A release says nothing about where: it is where the finger was last.
  sampled_ = {touched, move, touched ? x : sampled_.x, touched ? y : sampled_.y, time};
  if (move && !waiting_.empty() && waiting_.back().move) {
    waiting_.back() = sampled_;
  } else {
    waiting_.push_back(sampled_);
  }
}

void TouchQueue::read(lv_indev_data_t* data) {
  // What the touch before this one made is not placed yet, and this one must hit it.
  lv_obj_update_layout(lv_screen_active());
  lv_obj_update_layout(lv_layer_top());
  const std::scoped_lock lock(mutex_);
  if (!waiting_.empty()) {
    current_ = waiting_.front();
    waiting_.pop_front();
    data->timestamp = current_.time;  // so that a tap handled late is not a long press
  }
  data->state = current_.pressed ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
  data->point = {current_.x, current_.y};
  data->continue_reading = !waiting_.empty();
}
