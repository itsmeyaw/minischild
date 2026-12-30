#pragma once

#include <functional>

// Runs work that may block, such as network requests, away from the UI loop.
class JobRunner {
 public:
  // Changes what the UI thread owns.
  using Apply = std::function<void()>;
  // Does the slow work and returns what to apply; must not touch what the UI thread owns.
  using Job = std::function<Apply()>;

  virtual ~JobRunner() = default;
  virtual void run(Job job) = 0;
  // Applies the results of finished jobs; call from the UI loop.
  virtual void poll() = 0;
};
