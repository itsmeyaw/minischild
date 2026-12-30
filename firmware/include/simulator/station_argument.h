#pragma once

#include <optional>
#include <string>
#include <vector>

// The Station the simulator shows: the only argument, or Marienplatz. Nothing for wrong arguments.
inline std::optional<std::string> stationArgument(const std::vector<std::string>& arguments) {
  if (arguments.empty()) return "de:09162:2";
  if (arguments.size() > 1 || arguments[0].empty() || arguments[0][0] == '-') return std::nullopt;
  return arguments[0];
}
