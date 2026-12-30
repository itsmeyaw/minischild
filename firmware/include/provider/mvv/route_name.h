#pragma once

#include <string>

// A Route's name as riders know it: rail replacement buses are "SEV".
inline std::string mvvRouteName(std::string number) {
  static const std::string replacement = "Schienenersatzverkehr";
  const size_t at = number.find(replacement);
  if (at != std::string::npos) number.replace(at, replacement.size(), "SEV");
  return number;
}
