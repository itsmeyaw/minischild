#pragma once

#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "network/wifi_radio.h"

// WiFi with made-up networks, for the tests and the simulator. Every answer is there at once
// unless silent.
class FakeWifi : public WifiRadio {
 public:
  std::vector<WifiNetwork> networks;
  std::map<std::string, std::string> passwords;  // by name, for those that need one
  std::optional<JoinResult> answer;              // instead of what networks and passwords say
  bool scanFails = false;
  bool silent = false;  // answers neither a scan nor a join
  int scans = 0;
  std::vector<std::pair<std::string, std::string>> joins;  // name and password of each
  std::string current;

  void scan() override { scans++; }

  std::optional<WifiScan> scanned() override {
    if (silent) return std::nullopt;
    if (scanFails) return WifiScan{true, {}};
    return WifiScan{false, networks};
  }

  void join(const std::string& name, const std::string& password) override {
    joins.emplace_back(name, password);
    current.clear();
  }

  std::optional<JoinResult> joinResult() override {
    if (silent || joins.empty()) return std::nullopt;
    const JoinResult result = answer.value_or(expected(joins.back().first, joins.back().second));
    if (result == JoinResult::Joined) current = joins.back().first;
    return result;
  }

  void use(const std::string& name, const std::string& password) override {
    current = expected(name, password) == JoinResult::Joined ? name : "";
  }

  std::string joined() override { return current; }

 private:
  JoinResult expected(const std::string& name, const std::string& password) const {
    for (const WifiNetwork& network : networks) {
      if (network.name != name) continue;
      const auto needed = passwords.find(name);
      const bool right = needed == passwords.end() || needed->second == password;
      return right ? JoinResult::Joined : JoinResult::WrongPassword;
    }
    return JoinResult::OutOfReach;
  }
};
