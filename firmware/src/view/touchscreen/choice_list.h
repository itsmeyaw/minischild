#pragma once

#include <lvgl.h>

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "provider/departure_provider.h"
#include "util/job_runner.h"
#include "widgets.h"

// What a screen is made of on which any number of a looked-up list are chosen: the arrow back and
// a title, the line above the list, rows with a mark each, and Save or Retry.
class ChoiceList {
 public:
  static constexpr int32_t kRowHeight = 44;
  static constexpr int32_t kRowBaseline = 29;
  static constexpr int32_t kMarkLeft = widgets::kTextRight - widgets::kCheckSize;

  struct Actions {
    std::function<void()> back;
    // A lookup failed, wanted or not. Called even after the screen was left.
    std::function<void(const FetchError&)> failed;
  };

  // Draws onto page, which the caller empties when the screen is left.
  ChoiceList(lv_obj_t* page, JobRunner& runner, const std::string& title, Actions actions);
  ChoiceList(const ChoiceList&) = delete;
  ChoiceList& operator=(const ChoiceList&) = delete;
  ChoiceList(ChoiceList&&) = delete;
  ChoiceList& operator=(ChoiceList&&) = delete;
  // An answer still under way is no longer wanted.
  ~ChoiceList() { *open_ = false; }

  // Calls found with what ask answers, or offers to try again. ask runs on the runner's thread and
  // may outlive the screen.
  template <typename T>
  void lookUp(const std::string& loading, std::function<std::variant<T, FetchError>()> ask,
              std::function<void(const T&)> found) {
    showLoading(loading);
    runner_.run(
        [this, loading, ask, found, open = open_, failed = actions_.failed]() -> JobRunner::Apply {
          // Left while this waited its turn: there is nobody to ask for.
          if (!*open) return [] {};
          return [this, loading, ask, found, open, failed, result = ask()] {
            const auto* error = std::get_if<FetchError>(&result);
            if (error) failed(*error);
            if (!*open) return;
            if (error) {
              offerRetry([this, loading, ask, found] { lookUp(loading, ask, found); });
            } else {
              found(std::get<T>(result));
            }
          };
        });
  }

  // Where the rows and anything said among them go.
  lv_obj_t* list() { return list_; }

  // The next row, at top in the list. The caller draws what stands left of kMarkLeft.
  lv_obj_t* addRow(int32_t top, bool chosen);

  // Shows Save, and what the choice means. store gets whether each row is chosen, in the order
  // added; true from it means that the screen is gone.
  void offerSave(std::function<bool(const std::vector<bool>&)> store);

  void showStatus(const std::string& message, uint32_t color);

 private:
  void showLoading(const std::string& message);
  void offerRetry(std::function<void()> retry);
  void showChoice();
  void toggle(size_t index);
  void save();

  JobRunner& runner_;
  Actions actions_;
  lv_obj_t* button_;  // Save or Retry
  lv_obj_t* status_;  // above the list: what the choice means, or why there is no list
  lv_obj_t* list_;
  std::function<bool(const std::vector<bool>&)> store_;
  std::vector<bool> chosen_;
  std::vector<lv_obj_t*> marks_;  // of the same rows
  // Shared with the job, which may outlive the screen.
  std::shared_ptr<std::atomic<bool>> open_ = std::make_shared<std::atomic<bool>>(true);
};
