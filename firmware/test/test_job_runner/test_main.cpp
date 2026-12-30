#include <unity.h>

#include <chrono>
#include <future>
#include <thread>
#include <vector>

#include "util/thread_runner.h"

void setUp() {}
void tearDown() {}

// Long enough for a loaded CI machine; only a broken runner waits this long.
constexpr auto kPatience = std::chrono::seconds(10);

// Polls until done() is true, and fails instead of hanging.
template <typename Done>
static void pollUntil(JobRunner& runner, Done done) {
  const auto deadline = std::chrono::steady_clock::now() + kPatience;
  while (!done()) {
    TEST_ASSERT_TRUE_MESSAGE(std::chrono::steady_clock::now() < deadline, "no result");
    runner.poll();
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
  }
}

template <typename T>
static bool arrives(const std::future<T>& signal) {
  return signal.wait_for(kPatience) == std::future_status::ready;
}

void test_immediate_runner_runs_and_applies_at_once() {
  ImmediateRunner runner;
  int applied = 0;

  runner.run([&applied] { return [&applied] { applied = 7; }; });

  TEST_ASSERT_EQUAL(7, applied);
}

void test_job_runs_on_another_thread_and_its_result_is_applied_only_by_poll() {
  std::promise<std::thread::id> worker;
  std::thread::id appliedOn;
  ThreadRunner runner;

  runner.run([&] {
    worker.set_value(std::this_thread::get_id());
    return [&appliedOn] { appliedOn = std::this_thread::get_id(); };
  });
  auto ran = worker.get_future();
  TEST_ASSERT_TRUE(arrives(ran));
  TEST_ASSERT_TRUE(ran.get() != std::this_thread::get_id());
  TEST_ASSERT_TRUE(appliedOn == std::thread::id{});

  pollUntil(runner, [&] { return appliedOn == std::this_thread::get_id(); });
}

void test_run_does_not_wait_and_jobs_run_one_after_another_in_order() {
  std::promise<void> release;
  std::shared_future<void> released = release.get_future().share();
  std::vector<int> order;
  ThreadRunner runner;

  runner.run([released] {
    released.wait_for(kPatience);
    return [] {};
  });
  for (int i = 1; i <= 3; i++) {
    runner.run([&order, i] { return [&order, i] { order.push_back(i); }; });
  }
  runner.poll();
  TEST_ASSERT_EQUAL(0, order.size());

  release.set_value();
  pollUntil(runner, [&] { return order.size() == 3; });
  TEST_ASSERT_EQUAL(1, order[0]);
  TEST_ASSERT_EQUAL(2, order[1]);
  TEST_ASSERT_EQUAL(3, order[2]);
}

void test_destroying_the_runner_waits_for_the_running_job_and_drops_the_rest() {
  std::promise<void> started;
  bool finished = false;
  bool secondRan = false;
  {
    ThreadRunner runner;
    runner.run([&] {
      started.set_value();
      std::this_thread::sleep_for(std::chrono::milliseconds(50));
      finished = true;
      return [] {};
    });
    auto running = started.get_future();
    TEST_ASSERT_TRUE(arrives(running));
    runner.run([&] {
      secondRan = true;
      return [] {};
    });
  }
  TEST_ASSERT_TRUE(finished);
  TEST_ASSERT_FALSE(secondRan);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_immediate_runner_runs_and_applies_at_once);
  RUN_TEST(test_job_runs_on_another_thread_and_its_result_is_applied_only_by_poll);
  RUN_TEST(test_run_does_not_wait_and_jobs_run_one_after_another_in_order);
  RUN_TEST(test_destroying_the_runner_waits_for_the_running_job_and_drops_the_rest);
  return UNITY_END();
}
