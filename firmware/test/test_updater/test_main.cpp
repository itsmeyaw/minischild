#include <unity.h>

#include <cstdlib>
#include <ctime>
#include <list>
#include <memory>
#include <string>
#include <utility>

#include "board/clock.h"
#include "simulator/fake_update_source.h"
#include "update/update_message.h"
#include "update/updater.h"

// Tue 29 Dec 2026, 14:32:00 in Munich
static const time_t NOW = 1798551120;

// Holds each job until the test runs it.
class HeldRunner : public JobRunner {
 public:
  std::list<Job> jobs;

  void run(Job job) override { jobs.push_back(std::move(job)); }
  void poll() override {}

  void next() {
    TEST_ASSERT_FALSE_MESSAGE(jobs.empty(), "no job waiting");
    const Job job = jobs.front();
    jobs.pop_front();
    job()();
  }
  void all() {
    while (!jobs.empty()) next();
  }
};

struct Fixture {
  FakeUpdateSource source;
  HeldRunner runner;
};

static std::unique_ptr<Fixture> f;

void setUp() { f = std::make_unique<Fixture>(); }

void tearDown() { f.reset(); }

static Updater made(const Firmware& firmware = {"v1.0.0", true, ""}) {
  return {f->source, f->runner, firmware};
}

static UpdateState checked(Updater updater = made()) {
  updater.check();
  f->runner.all();
  return updater.status().state;
}

static void assertRefused(UpdateState state, UpdateState expected) {
  TEST_ASSERT_EQUAL(expected, state);
  TEST_ASSERT_TRUE(f->source.installed.empty());
}

void test_installs_a_newer_version_and_asks_for_a_restart() {
  f->source.publish("v1.1.0");
  Updater updater = made();

  updater.check();
  TEST_ASSERT_EQUAL(UpdateState::Checking, updater.status().state);
  f->runner.next();
  TEST_ASSERT_EQUAL(UpdateState::Installing, updater.status().state);
  TEST_ASSERT_EQUAL_STRING("v1.1.0", updater.status().version.c_str());
  TEST_ASSERT_FALSE(updater.restartDue());
  f->runner.next();

  TEST_ASSERT_EQUAL(UpdateState::Installed, updater.status().state);
  TEST_ASSERT_TRUE(updater.restartDue());
  TEST_ASSERT_EQUAL_STRING("v1.1.0", f->source.installed.at(0).c_str());
  // Nothing more until the restart.
  updater.check();
  TEST_ASSERT_TRUE(f->runner.jobs.empty());
}

void test_without_a_release_there_is_nothing() {
  assertRefused(checked(), UpdateState::NothingPublished);
}

void test_says_when_the_release_cannot_be_reached() {
  f->source.publish("v1.1.0");
  f->source.files["manifest.json"] = {-1, ""};
  assertRefused(checked(), UpdateState::Unreachable);

  f->source.publish("v1.1.0");
  f->source.files["manifest.sig"] = {500, ""};
  assertRefused(checked(), UpdateState::Unreachable);
}

void test_refuses_a_missing_or_wrong_signature() {
  f->source.publish("v1.1.0");
  f->source.files.erase("manifest.sig");
  assertRefused(checked(), UpdateState::NotSigned);

  f->source.files["manifest.sig"] = {200, "of another key"};
  assertRefused(checked(), UpdateState::NotSigned);
}

void test_parses_nothing_before_the_signature() {
  f->source.publish("v1.1.0");
  f->source.files["manifest.json"].body = "garbage";
  f->source.files["manifest.sig"].body = "of another key";
  assertRefused(checked(), UpdateState::NotSigned);

  f->source.files["manifest.sig"].body = "good";
  assertRefused(checked(), UpdateState::Unreadable);
}

void test_installs_only_a_newer_version() {
  f->source.publish("v1.0.0");
  assertRefused(checked(), UpdateState::UpToDate);

  f->source.publish("v0.9.0");
  assertRefused(checked(), UpdateState::UpToDate);
}

// The state after the check an Updater makes by itself, the one after its start.
static UpdateState checkedByItself(Updater updater) {
  updater.tick(NOW, true, 0);
  updater.tick(NOW + 60, true, 0);
  f->runner.all();
  return updater.status().state;
}

void test_never_installs_an_undone_version_by_itself() {
  f->source.publish("v1.1.0");

  assertRefused(checkedByItself(made({"v1.0.0", true, "v1.1.0"})), UpdateState::Undone);

  f->source.publish("v1.2.0");
  TEST_ASSERT_EQUAL(UpdateState::Installed, checkedByItself(made({"v1.0.0", true, "v1.1.0"})));
}

void test_installs_an_undone_version_when_asked() {
  f->source.publish("v1.1.0");

  TEST_ASSERT_EQUAL(UpdateState::Installed, checked(made({"v1.0.0", true, "v1.1.0"})));
  TEST_ASSERT_EQUAL_STRING("v1.1.0", f->source.installed.at(0).c_str());
}

void test_shows_an_undone_version_before_any_check() {
  const Updater updater = made({"v1.0.0", true, "v1.1.0"});

  TEST_ASSERT_EQUAL(UpdateState::Undone, updater.status().state);
  TEST_ASSERT_EQUAL_STRING("v1.1.0", updater.status().version.c_str());
  // Not once a later version runs.
  TEST_ASSERT_EQUAL(UpdateState::Idle, made({"v1.2.0", true, "v1.1.0"}).status().state);
}

void test_refuses_one_that_does_not_fit_the_slot() {
  f->source.publish("v1.1.0", f->source.slot + 1);
  assertRefused(checked(), UpdateState::TooBig);
}

void test_passes_on_how_an_install_failed() {
  f->source.publish("v1.1.0");
  f->source.result = UpdateState::Damaged;
  Updater updater = made();

  updater.check();
  f->runner.all();

  TEST_ASSERT_EQUAL(UpdateState::Damaged, updater.status().state);
  TEST_ASSERT_FALSE(updater.restartDue());
}

void test_development_builds_and_builds_without_a_key_never_check() {
  f->source.publish("v9.0.0");
  Updater development = made({"v1.0.0-3-g95b546a", true, ""});
  Updater keyless = made({"v1.0.0", false, ""});
  for (Updater* updater : {&development, &keyless}) {
    updater->check();
    updater->tick(NOW, true, 0);
    updater->tick(NOW + 24 * 60 * 60, true, 0);
  }

  TEST_ASSERT_TRUE(f->runner.jobs.empty());
  TEST_ASSERT_EQUAL(UpdateState::Development, development.status().state);
  TEST_ASSERT_EQUAL(UpdateState::NoKey, keyless.status().state);
}

void test_installs_nothing_while_the_running_version_is_on_trial() {
  f->source.publish("v1.2.0");
  Updater updater = made({"v1.1.0", true, "", true});

  updater.check();
  updater.tick(NOW, true, 0);
  updater.tick(NOW + 24 * 60 * 60, true, 0);

  TEST_ASSERT_TRUE(f->runner.jobs.empty());
  TEST_ASSERT_FALSE(updater.canCheck());
  TEST_ASSERT_EQUAL(UpdateState::OnTrial, updater.status().state);
  TEST_ASSERT_EQUAL_STRING("v1.1.0", updater.status().version.c_str());
}

void test_the_check_after_a_start_comes_after_the_trial() {
  Updater updater = made({"v1.1.0", true, "", true});
  updater.tick(NOW, true, 30);
  updater.tick(NOW + 120, true, 30);

  updater.kept();

  TEST_ASSERT_EQUAL(UpdateState::Idle, updater.status().state);
  TEST_ASSERT_TRUE(updater.canCheck());
  updater.tick(NOW + 121, true, 30);
  TEST_ASSERT_TRUE(f->runner.jobs.empty());
  updater.tick(NOW + 181, true, 30);
  TEST_ASSERT_EQUAL(1, f->runner.jobs.size());
}

void test_checks_by_itself_when_due_and_allowed() {
  Updater updater = made();

  updater.tick(NOW, true, 30);
  updater.tick(NOW + 60, false, 30);  // a setup screen is open
  TEST_ASSERT_TRUE(f->runner.jobs.empty());
  updater.tick(NOW + 600, true, 30);
  updater.tick(NOW + 700, true, 30);  // one at a time
  TEST_ASSERT_EQUAL(1, f->runner.jobs.size());
  f->runner.all();
  // A failure is not repeated before the next night.
  updater.tick(NOW + 800, true, 30);
  TEST_ASSERT_TRUE(f->runner.jobs.empty());
  updater.tick(NOW + 13 * 60 * 60, true, 30);  // 03:32
  TEST_ASSERT_EQUAL(1, f->runner.jobs.size());
}

void test_every_state_says_what_the_owner_can_understand() {
  const auto says = [](UpdateState state) {
    const UpdateMessage message = updateMessage({state, "v1.0.0", "v1.1.0"});
    return message.text + "|" + message.detail + (message.warn ? "|!" : "");
  };

  TEST_ASSERT_EQUAL_STRING("|", says(UpdateState::Idle).c_str());
  TEST_ASSERT_EQUAL_STRING("Checking\u2026|", says(UpdateState::Checking).c_str());
  TEST_ASSERT_EQUAL_STRING("Up to date|", says(UpdateState::UpToDate).c_str());
  TEST_ASSERT_EQUAL_STRING("No update published yet|", says(UpdateState::NothingPublished).c_str());
  TEST_ASSERT_EQUAL_STRING("Installing v1.1.0\u2026|The Device restarts by itself",
                           says(UpdateState::Installing).c_str());
  TEST_ASSERT_EQUAL_STRING("Installing v1.1.0\u2026|The Device restarts by itself",
                           says(UpdateState::Installed).c_str());
  TEST_ASSERT_EQUAL_STRING("v1.1.0 didn't work and was undone|Check tries it again|!",
                           says(UpdateState::Undone).c_str());
  TEST_ASSERT_EQUAL_STRING("Could not check|No connection to the update server|!",
                           says(UpdateState::Unreachable).c_str());
  TEST_ASSERT_EQUAL_STRING("Update refused|It is not signed by the maker|!",
                           says(UpdateState::NotSigned).c_str());
  TEST_ASSERT_EQUAL_STRING("Update refused|This version cannot read it|!",
                           says(UpdateState::Unreadable).c_str());
  TEST_ASSERT_EQUAL_STRING("Update refused|It is too large for this Device|!",
                           says(UpdateState::TooBig).c_str());
  TEST_ASSERT_EQUAL_STRING("Update failed|The download stopped|!",
                           says(UpdateState::Interrupted).c_str());
  TEST_ASSERT_EQUAL_STRING("Update failed|The download was damaged|!",
                           says(UpdateState::Damaged).c_str());
  TEST_ASSERT_EQUAL_STRING("Update failed|It could not be saved|!",
                           says(UpdateState::NotSaved).c_str());
  TEST_ASSERT_EQUAL_STRING("Trying out v1.1.0|It is kept after 2 minutes on WiFi",
                           says(UpdateState::OnTrial).c_str());
  TEST_ASSERT_EQUAL_STRING("Development build|It does not update over WiFi",
                           says(UpdateState::Development).c_str());
  TEST_ASSERT_EQUAL_STRING("Built without an update key|It does not update over WiFi",
                           says(UpdateState::NoKey).c_str());
}

int main() {
  setenv("TZ", kMunichTimeZone, 1);
  tzset();
  UNITY_BEGIN();
  RUN_TEST(test_installs_a_newer_version_and_asks_for_a_restart);
  RUN_TEST(test_without_a_release_there_is_nothing);
  RUN_TEST(test_says_when_the_release_cannot_be_reached);
  RUN_TEST(test_refuses_a_missing_or_wrong_signature);
  RUN_TEST(test_parses_nothing_before_the_signature);
  RUN_TEST(test_installs_only_a_newer_version);
  RUN_TEST(test_never_installs_an_undone_version_by_itself);
  RUN_TEST(test_installs_an_undone_version_when_asked);
  RUN_TEST(test_shows_an_undone_version_before_any_check);
  RUN_TEST(test_refuses_one_that_does_not_fit_the_slot);
  RUN_TEST(test_passes_on_how_an_install_failed);
  RUN_TEST(test_development_builds_and_builds_without_a_key_never_check);
  RUN_TEST(test_installs_nothing_while_the_running_version_is_on_trial);
  RUN_TEST(test_the_check_after_a_start_comes_after_the_trial);
  RUN_TEST(test_checks_by_itself_when_due_and_allowed);
  RUN_TEST(test_every_state_says_what_the_owner_can_understand);
  return UNITY_END();
}
