#pragma once

#include <string>

// A Route's name as riders know it. MVV spells a few out that are too long for the board.
inline std::string mvvRouteName(std::string number) {
  struct ShortForm {
    std::string name;
    std::string known;
  };
  static const ShortForm shortForms[] = {
      {"Schienenersatzverkehr", "SEV"},
      {"Lufthansa Express Bus", "LH-Bus"},
      {"Zugspitzbahn RB64", "RB64"},
  };
  for (const ShortForm& form : shortForms) {
    const size_t at = number.find(form.name);
    if (at != std::string::npos) number.replace(at, form.name.size(), form.known);
  }
  return number;
}
