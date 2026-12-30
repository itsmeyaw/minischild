#pragma once

#include <lvgl.h>

#include <functional>
#include <string>

// What the delete key types.
constexpr const char* kDeleteKey = "\b";

// The on-screen keyboard of design A, across the bottom of the screen. typed gets the character on
// each tapped key, " " for space, or kDeleteKey.
void createKeyboard(lv_obj_t* parent, std::function<void(const std::string&)> typed);

// The same with a fourth row and keys that change to capitals, digits and symbols: every printable
// ASCII character can be typed.
void createPasswordKeyboard(lv_obj_t* parent, std::function<void(const std::string&)> typed);
