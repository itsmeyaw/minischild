#pragma once

#include <algorithm>
#include <string>

// Overwrites a password before its memory is given back.
inline void wipe(std::string& secret) {
  std::fill(secret.begin(), secret.end(), '\0');
  secret.clear();
}
