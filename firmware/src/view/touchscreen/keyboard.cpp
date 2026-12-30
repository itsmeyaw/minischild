#include "keyboard.h"

#include <inter_fonts.h>

#include <utility>

#include "widgets.h"

namespace {
using namespace widgets;

constexpr int32_t kTop = 186;

// The keys of one keyboard and which of them are not characters. Another set of characters is
// another Layout.
struct Layout {
  const char* const* map;
  const lv_buttonmatrix_ctrl_t* widths;
  uint32_t space;
  uint32_t erase;
};

constexpr lv_buttonmatrix_ctrl_t keyOf(int width) {
  return static_cast<lv_buttonmatrix_ctrl_t>(width | LV_BUTTONMATRIX_CTRL_CLICK_TRIG |
                                             LV_BUTTONMATRIX_CTRL_NO_REPEAT);
}

// A row is 20 units wide: 2 for a letter, 3 for space and delete, hidden ones to centre a row.
constexpr lv_buttonmatrix_ctrl_t kKeyWidth = keyOf(2);
constexpr lv_buttonmatrix_ctrl_t kWide = keyOf(3);
constexpr lv_buttonmatrix_ctrl_t kGapWidth =
    static_cast<lv_buttonmatrix_ctrl_t>(1 | LV_BUTTONMATRIX_CTRL_HIDDEN);

const Layout& letters() {
  static const char* const map[] = {"Q",  "W", "E", "R", "T", "Z", "U", "I", "O", "P", "\n",  //
                                    " ",  "A", "S", "D", "F", "G", "H", "J", "K", "L", " ",
                                    "\n",  //
                                    " ",  "Y", "X", "C", "V", "B", "N", "M", " ", ""};
  static const lv_buttonmatrix_ctrl_t widths[] = {
      kKeyWidth, kKeyWidth, kKeyWidth, kKeyWidth, kKeyWidth,
      kKeyWidth, kKeyWidth, kKeyWidth, kKeyWidth, kKeyWidth,  //
      kGapWidth, kKeyWidth, kKeyWidth, kKeyWidth, kKeyWidth,
      kKeyWidth, kKeyWidth, kKeyWidth, kKeyWidth, kKeyWidth,
      kGapWidth,  //
      kWide,     kKeyWidth, kKeyWidth, kKeyWidth, kKeyWidth,
      kKeyWidth, kKeyWidth, kKeyWidth, kWide};
  static const Layout layout{map, widths, 21, 29};
  return layout;
}

struct Keyboard {
  const Layout* layout;
  std::function<void(const std::string&)> typed;
};

void onKey(lv_event_t* event) {
  const auto* keyboard = static_cast<const Keyboard*>(lv_event_get_user_data(event));
  lv_obj_t* matrix = lv_event_get_target_obj(event);
  const uint32_t key = lv_buttonmatrix_get_selected_button(matrix);
  if (key == LV_BUTTONMATRIX_BUTTON_NONE) return;
  if (key == keyboard->layout->space) {
    keyboard->typed(" ");
  } else if (key == keyboard->layout->erase) {
    keyboard->typed(kDeleteKey);
  } else {
    keyboard->typed(lv_buttonmatrix_get_button_text(matrix, key));
  }
}

void onDelete(lv_event_t* event) { delete static_cast<Keyboard*>(lv_event_get_user_data(event)); }

void styleKeys(lv_obj_t* matrix) {
  lv_obj_set_style_pad_all(matrix, 2, LV_PART_MAIN);
  lv_obj_set_style_pad_gap(matrix, 4, LV_PART_MAIN);
  lv_obj_set_style_radius(matrix, 5, LV_PART_ITEMS);
  lv_obj_set_style_bg_color(matrix, colorOf(kKey), LV_PART_ITEMS);
  lv_obj_set_style_bg_color(matrix, colorOf(kPressed),
                            static_cast<lv_style_selector_t>(LV_PART_ITEMS) | LV_STATE_PRESSED);
  lv_obj_set_style_bg_opa(matrix, LV_OPA_COVER, LV_PART_ITEMS);
  lv_obj_set_style_text_color(matrix, colorOf(kText), LV_PART_ITEMS);
  lv_obj_set_style_text_font(matrix, &inter_regular_22, LV_PART_ITEMS);
}
}  // namespace

void createKeyboard(lv_obj_t* parent, std::function<void(const std::string&)> typed) {
  const Layout& layout = letters();
  lv_obj_t* matrix = lv_buttonmatrix_create(parent);
  lv_obj_set_pos(matrix, 0, kTop);
  lv_obj_set_size(matrix, kWidth, 132);
  lv_buttonmatrix_set_map(matrix, layout.map);
  lv_buttonmatrix_set_ctrl_map(matrix, layout.widths);
  styleKeys(matrix);
  auto* keyboard = new Keyboard{&layout, std::move(typed)};
  lv_obj_add_event_cb(matrix, onKey, LV_EVENT_VALUE_CHANGED, keyboard);
  lv_obj_add_event_cb(matrix, onDelete, LV_EVENT_DELETE, keyboard);
  // What the font cannot show is laid over its key; touches go through to the key.
  label(parent, {&inter_regular_16, kText}, "space", 37 - textWidth("space", &inter_regular_16) / 2,
        kTop + 2 + 2 * 44 + 26);
  icon(parent, Icon::Delete, 431, kTop + 2 + 2 * 44 + 8, kText);
}
