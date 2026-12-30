#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

// Unsupported: it needs a username, or uses a method too old to be safe.
enum class WifiSecurity { Open, Password, Unsupported };

struct WifiNetwork {
  std::string name;  // any 1 to 32 bytes, not necessarily text
  int rssi;
  WifiSecurity security;
};

struct WifiScan {
  bool failed = false;
  std::vector<WifiNetwork> networks;  // every one heard, in no order
};

enum class JoinResult { Joined, WrongPassword, OutOfReach, Failed };

// The Device's WiFi. Nothing here waits for an answer, and it stores no network by itself.
class WifiRadio {
 public:
  virtual ~WifiRadio() = default;
  // Starts looking for networks.
  virtual void scan() = 0;
  // What the last scan found, or nullopt while it is still looking.
  virtual std::optional<WifiScan> scanned() = 0;
  // Leaves the current network and tries this one once. An empty password: an open network.
  virtual void join(const std::string& name, const std::string& password) = 0;
  // How the last join went, or nullopt while it is still trying.
  virtual std::optional<JoinResult> joinResult() = 0;
  // Goes to a network that was joined before and stays with it. An empty name: to none.
  virtual void use(const std::string& name, const std::string& password) = 0;
  // The name of the network joined now, or "".
  virtual std::string joined() = 0;
};

// The networks to choose from: strongest first, each name once as its strongest entry.
inline std::vector<WifiNetwork> listedNetworks(std::vector<WifiNetwork> heard) {
  std::stable_sort(heard.begin(), heard.end(),
                   [](const WifiNetwork& a, const WifiNetwork& b) { return a.rssi > b.rssi; });
  std::vector<std::string> seen;
  std::vector<WifiNetwork> listed;
  for (WifiNetwork& network : heard) {
    if (network.name.empty() || std::find(seen.begin(), seen.end(), network.name) != seen.end()) {
      continue;
    }
    seen.push_back(network.name);
    if (network.security != WifiSecurity::Unsupported) listed.push_back(std::move(network));
  }
  return listed;
}

namespace wifi_name {

// How many bytes the character has that starts with first, or 0 if none starts with it.
inline size_t lengthOf(uint8_t first) {
  if (first < 0x80) return 1;
  if (first < 0xc2 || first > 0xf4) return 0;
  if (first >= 0xf0) return 4;
  return first >= 0xe0 ? 3 : 2;
}

// Whether a character of this many bytes may stand for code: not a control character, not written
// longer than needed, and not half of a surrogate pair.
inline bool canShow(uint32_t code, size_t length) {
  static constexpr uint32_t kSmallest[] = {0x20, 0xa0, 0x800, 0x10000};
  const bool surrogate = code >= 0xd800 && code <= 0xdfff;
  return code >= kSmallest[length - 1] && code <= 0x10ffff && code != 0x7f && !surrogate;
}

// The length of the character starting at text[at], or 0 if there is none that can be shown.
inline size_t shownLength(const std::string& text, size_t at) {
  const auto first = static_cast<uint8_t>(text[at]);
  const size_t length = lengthOf(first);
  if (length == 0 || at + length > text.size()) return 0;
  uint32_t code = length == 1 ? first : first & (0x7fU >> length);
  for (size_t i = at + 1; i < at + length; i++) {
    const auto next = static_cast<uint8_t>(text[i]);
    if ((next & 0xc0) != 0x80) return 0;
    code = (code << 6U) | (next & 0x3fU);
  }
  return canShow(code, length) ? length : 0;
}

}  // namespace wifi_name

// A network's name as one line of valid UTF-8, with "?" for every byte that is none.
inline std::string printableName(const std::string& name) {
  std::string shown;
  for (size_t at = 0; at < name.size();) {
    const size_t length = wifi_name::shownLength(name, at);
    if (length == 0) {
      shown += '?';
      at++;
    } else {
      shown.append(name, at, length);
      at += length;
    }
  }
  return shown;
}

// What a disconnect reason of the ESP32 means for a join, or nullopt if it means nothing.
inline std::optional<JoinResult> joinFailure(uint8_t reason) {
  switch (reason) {
    case 8:  // the Device left a network itself
      return std::nullopt;
    case 201:
      return JoinResult::OutOfReach;
    case 15:
    case 202:
    case 204:
      return JoinResult::WrongPassword;
    default:
      return JoinResult::Failed;
  }
}
