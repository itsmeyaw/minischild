#include "keyboard.h"

#include <inter_fonts.h>

#include <utility>

#include "widgets.h"

namespace {
using namespace widgets;

constexpr int32_t kRowStep = 44;
constexpr int32_t kBottom = 318;

// The keys of one keyboard and which of them are not characters. Another set of characters is
// another Layout. A key with more than one letter on it changes to another.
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

// The layouts of the password keyboard. Each has delete at the end of the third row and space at
// the end of the fourth.
constexpr lv_buttonmatrix_ctrl_t kShift = kWide;
constexpr lv_buttonmatrix_ctrl_t kPage = keyOf(5);
constexpr lv_buttonmatrix_ctrl_t kSpace = keyOf(15);
constexpr lv_buttonmatrix_ctrl_t kWideGap =
    static_cast<lv_buttonmatrix_ctrl_t>(5 | LV_BUTTONMATRIX_CTRL_HIDDEN);

const lv_buttonmatrix_ctrl_t* passwordLetterWidths() {
  static const lv_buttonmatrix_ctrl_t widths[] = {
      kKeyWidth, kKeyWidth, kKeyWidth, kKeyWidth, kKeyWidth,
      kKeyWidth, kKeyWidth, kKeyWidth, kKeyWidth, kKeyWidth,  //
      kGapWidth, kKeyWidth, kKeyWidth, kKeyWidth, kKeyWidth,
      kKeyWidth, kKeyWidth, kKeyWidth, kKeyWidth, kKeyWidth,
      kGapWidth,  //
      kShift,    kKeyWidth, kKeyWidth, kKeyWidth, kKeyWidth,
      kKeyWidth, kKeyWidth, kKeyWidth, kWide,  //
      kPage,     kSpace};
  return widths;
}

const Layout& lowerCase() {
  static const char* const map[] = {"q",   "w",   "e", "r", "t", "z", "u", "i", "o", "p", "\n",  //
                                    " ",   "a",   "s", "d", "f", "g", "h", "j", "k", "l", " ",
                                    "\n",  "ABC", "y", "x", "c", "v", "b", "n", "m", " ", "\n",  //
                                    "123", " ",   ""};
  static const Layout layout{map, passwordLetterWidths(), 31, 29};
  return layout;
}

const Layout& upperCase() {
  static const char* const map[] = {"Q",   "W",   "E", "R", "T", "Z", "U", "I", "O", "P", "\n",  //
                                    " ",   "A",   "S", "D", "F", "G", "H", "J", "K", "L", " ",
                                    "\n",  "abc", "Y", "X", "C", "V", "B", "N", "M", " ", "\n",  //
                                    "123", " ",   ""};
  static const Layout layout{map, passwordLetterWidths(), 31, 29};
  return layout;
}

const Layout& digits() {
  static const char* const map[] = {"1",   "2", "3", "4", "5", "6", "7", "8", "9",  "0",  "\n",  //
                                    "-",   "/", ":", ";", "(", ")", "&", "@", "\"", "$",  "\n",  //
                                    "#+=", ".", ",", "?", "!", "'", "#", "%", " ",  "\n",        //
                                    "abc", " ", ""};
  static const lv_buttonmatrix_ctrl_t widths[] = {
      kKeyWidth, kKeyWidth, kKeyWidth, kKeyWidth, kKeyWidth,
      kKeyWidth, kKeyWidth, kKeyWidth, kKeyWidth, kKeyWidth,  //
      kKeyWidth, kKeyWidth, kKeyWidth, kKeyWidth, kKeyWidth,
      kKeyWidth, kKeyWidth, kKeyWidth, kKeyWidth, kKeyWidth,  //
      kShift,    kKeyWidth, kKeyWidth, kKeyWidth, kKeyWidth,
      kKeyWidth, kKeyWidth, kKeyWidth, kWide,  //
      kPage,     kSpace};
  static const Layout layout{map, widths, 30, 28};
  return layout;
}

const Layout& symbols() {
  static const char* const map[] = {"[",   "]",  "{", "}", "^", "*", "+", "=",  "<", ">",  "\n",  //
                                    " ",   "\\", "_", "|", "~", "`", " ", "\n",                   //
                                    "123", ".",  ",", "?", "!", "'", "#", "%",  " ", "\n",        //
                                    "abc", " ",  ""};
  static const lv_buttonmatrix_ctrl_t widths[] = {
      kKeyWidth, kKeyWidth, kKeyWidth, kKeyWidth, kKeyWidth, kKeyWidth, kKeyWidth,
      kKeyWidth, kKeyWidth, kKeyWidth,                                             //
      kWideGap,  kKeyWidth, kKeyWidth, kKeyWidth, kKeyWidth, kKeyWidth, kWideGap,  //
      kShift,    kKeyWidth, kKeyWidth, kKeyWidth, kKeyWidth, kKeyWidth, kKeyWidth,
      kKeyWidth, kWide,  //
      kPage,     kSpace};
  static const Layout layout{map, widths, 27, 25};
  return layout;
}

// The layout that the key with this text changes to.
const Layout& layoutFor(const std::string& key) {
  if (key == "ABC") return upperCase();
  if (key == "abc") return lowerCase();
  return key == "123" ? digits() : symbols();
}

struct Keyboard {
  const Layout* layout;
  std::function<void(const std::string&)> typed;
};

void show(lv_obj_t* matrix, const Layout& layout) {
  lv_buttonmatrix_set_map(matrix, layout.map);
  lv_buttonmatrix_set_ctrl_map(matrix, layout.widths);
}

void onKey(lv_event_t* event) {
  auto* keyboard = static_cast<Keyboard*>(lv_event_get_user_data(event));
  lv_obj_t* matrix = lv_event_get_target_obj(event);
  const uint32_t key = lv_buttonmatrix_get_selected_button(matrix);
  if (key == LV_BUTTONMATRIX_BUTTON_NONE) return;
  if (key == keyboard->layout->space) {
    keyboard->typed(" ");
  } else if (key == keyboard->layout->erase) {
    keyboard->typed(kDeleteKey);
  } else {
    const std::string text = lv_buttonmatrix_get_button_text(matrix, key);
    if (text.size() == 1) {
      keyboard->typed(text);
    } else {
      keyboard->layout = &layoutFor(text);
      show(matrix, *keyboard->layout);
    }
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

// Where the keys that need something laid over them are.
struct Overlay {
  int32_t rows;
  int32_t spaceCentre;  // of the space key, which is in spaceRow
  int32_t spaceRow;
};

void create(lv_obj_t* parent, const Layout& layout, const Overlay& overlay,
            std::function<void(const std::string&)> typed) {
  const int32_t height = overlay.rows * kRowStep;
  const int32_t top = kBottom - height;
  lv_obj_t* matrix = lv_buttonmatrix_create(parent);
  lv_obj_set_pos(matrix, 0, top);
  lv_obj_set_size(matrix, kWidth, height);
  show(matrix, layout);
  styleKeys(matrix);
  auto* keyboard = new Keyboard{&layout, std::move(typed)};
  lv_obj_add_event_cb(matrix, onKey, LV_EVENT_VALUE_CHANGED, keyboard);
  lv_obj_add_event_cb(matrix, onDelete, LV_EVENT_DELETE, keyboard);
  // What the font cannot show is laid over its key; touches go through to the key.
  label(parent, {&inter_regular_16, kText}, "space",
        overlay.spaceCentre - textWidth("space", &inter_regular_16) / 2,
        top + 2 + overlay.spaceRow * kRowStep + 26);
  icon(parent, Icon::Delete, 431, top + 2 + 2 * kRowStep + 8, kText);
}
}  // namespace

void createKeyboard(lv_obj_t* parent, std::function<void(const std::string&)> typed) {
  create(parent, letters(), {3, 37, 2}, std::move(typed));
}

void createPasswordKeyboard(lv_obj_t* parent, std::function<void(const std::string&)> typed) {
  create(parent, lowerCase(), {4, 299, 3}, std::move(typed));
}
