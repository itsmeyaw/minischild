#pragma once

#include <algorithm>
#include <string>

// A Station's name as shown: without "München, " and repeated spaces. Other towns stay.
inline std::string mvvStationName(std::string name) {
  name.erase(
      std::unique(name.begin(), name.end(), [](char a, char b) { return a == ' ' && b == ' '; }),
      name.end());
  static const std::string munich = "M\u00fcnchen, ";
  if (name.compare(0, munich.size(), munich) == 0) name.erase(0, munich.size());
  return name;
}
