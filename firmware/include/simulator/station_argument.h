#pragma once

#include <optional>
#include <string>
#include <vector>

// The Station the simulator shows for one run: the only argument, or "" without one, for the saved
// one. Nothing for wrong arguments.
inline std::optional<std::string> stationArgument(const std::vector<std::string>& arguments) {
  if (arguments.empty()) return "";
  if (arguments.size() > 1 || arguments[0].empty() || arguments[0][0] == '-') return std::nullopt;
  return arguments[0];
}
