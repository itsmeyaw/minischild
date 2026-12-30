#pragma once

#ifdef ESP_PLATFORM
#include <esp_pthread.h>
#endif

#include <condition_variable>
#include <mutex>
#include <queue>
#include <thread>
#include <utility>
#include <vector>

#include "util/job_runner.h"

// One worker thread that runs jobs in the order given. Destroying it waits for the running job and
// drops the queued ones and all results not yet polled.
class ThreadRunner : public JobRunner {
 public:
  ThreadRunner() {
#ifdef ESP_PLATFORM
    // Room for a TLS request (the default is 2 KB), on core 0 at a low priority, so that the UI
    // loop on core 1 keeps drawing.
    esp_pthread_cfg_t config = esp_pthread_get_default_config();
    config.stack_size = 16 * 1024;
    config.pin_to_core = 0;
    config.prio = 1;
    esp_pthread_set_cfg(&config);
#endif
    worker_ = std::thread([this] { work(); });
  }
  ThreadRunner(const ThreadRunner&) = delete;
  ThreadRunner& operator=(const ThreadRunner&) = delete;
  ThreadRunner(ThreadRunner&&) = delete;
  ThreadRunner& operator=(ThreadRunner&&) = delete;

  ~ThreadRunner() override {
    {
      const std::scoped_lock lock(mutex_);
      stopping_ = true;
    }
    wake_.notify_one();
    worker_.join();
  }

  void run(Job job) override {
    {
      const std::scoped_lock lock(mutex_);
      jobs_.push(std::move(job));
    }
    wake_.notify_one();
  }

  void poll() override {
    std::vector<Apply> finished;
    {
      const std::scoped_lock lock(mutex_);
      finished.swap(finished_);
    }
    // Unlocked, so that applying may run the next job.
    for (const Apply& apply : finished) apply();
  }

 private:
  void work() {
    std::unique_lock<std::mutex> lock(mutex_);
    while (true) {
      wake_.wait(lock, [this] { return stopping_ || !jobs_.empty(); });
      if (stopping_) return;
      const Job job = std::move(jobs_.front());
      jobs_.pop();
      lock.unlock();
      Apply apply = job();
      lock.lock();
      finished_.push_back(std::move(apply));
    }
  }

  std::mutex mutex_;
  std::condition_variable wake_;
  std::queue<Job> jobs_;
  std::vector<Apply> finished_;
  bool stopping_ = false;
  std::thread worker_;
};
