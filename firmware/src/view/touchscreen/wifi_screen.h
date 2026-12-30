#pragma once

#include <lvgl.h>

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "network/wifi_radio.h"

// The screens on which the owner picks a WiFi network, types its password and sees it being
// joined.
class WifiScreen {
 public:
  struct Actions {
    std::function<void()> back;  // empty if there is nowhere to go back to
    // Saves the network just joined and leaves the screen; false if it could not be saved.
    std::function<bool(const std::string& name, const std::string& password)> save;
    std::function<void()> rejoin;  // goes back to the saved network after a join that was given up
  };

  // Draws onto page, which only this empties until the screen is left. Whoever leaves it goes back
  // to the saved network.
  WifiScreen(lv_obj_t* page, WifiRadio& radio, Actions actions);
  WifiScreen(const WifiScreen&) = delete;
  WifiScreen& operator=(const WifiScreen&) = delete;
  WifiScreen(WifiScreen&&) = delete;
  WifiScreen& operator=(WifiScreen&&) = delete;
  ~WifiScreen();

  // Takes up what the radio has to say; call a few times a second.
  void tick();

 private:
  enum class View { List, Password, Joining };

  void showList(const std::string& notice = "");
  void showNetworks();
  void scan();
  void pick(size_t index);
  void showPassword(const std::string& error = "");
  void typed(const std::string& key);
  void showField();
  void showEntry();
  void showMessage(const std::string& error);
  void join();
  void awaitJoin();
  void retry();
  void awaitSearch();
  void cancel();
  void joinEnded(JoinResult result);
  void failed(const std::string& why);
  bool needsPassword() const { return network_.security == WifiSecurity::Password; }

  lv_obj_t* page_;
  WifiRadio& radio_;
  Actions actions_;
  View view_ = View::List;
  lv_obj_t* list_ = nullptr;
  lv_obj_t* message_ = nullptr;
  lv_obj_t* field_ = nullptr;
  lv_obj_t* entry_ = nullptr;  // the hint and the Join button
  std::vector<WifiNetwork> networks_;
  std::string notice_;  // above the list
  std::string joinedShown_;
  bool searching_ = false;
  bool searchFailed_ = false;
  WifiNetwork network_{};  // the one picked
  std::string password_;
  bool revealed_ = false;
  uint32_t since_ = 0;                // when the search or the join began
  std::optional<uint32_t> failedAt_;  // when a try did, while the next one waits
};
