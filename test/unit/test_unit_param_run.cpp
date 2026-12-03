#include <algorithm>
#include <array>
#include <iterator>
#include <string>
#include <string_view>
#include <vector>

#include "core/sueve_core_runner.hpp"
#include "core/test_core_event_recorder.hpp"
#include "core/test_core_fake_host.hpp"
#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_core_registry.hpp"
#include "sueve/sueve_core_run_config.hpp"
#include "sueve/sueve_core_test_case.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

using Lines = std::vector<std::string>;

Lines& step_log() {
  static Lines log;
  return log;
}

bool fail_for_two = false;

class ParamRun : public sueve::TestWithParam<int> {
 public:
  static void set_up_test_suite() { step_log().emplace_back("set_up"); }
  static void tear_down_test_suite() { step_log().emplace_back("tear_down"); }
};

TEST_P(ParamRun, Logs) {
  step_log().push_back("Logs " + std::to_string(get_param()));
  EXPECT_GT(get_param(), 0);
}

TEST_P(ParamRun, FailsForTwo) {
  EXPECT_FALSE(fail_for_two && get_param() == 2);
}

INSTANTIATE_TEST_SUITE_P(First, ParamRun, sueve::values(1, 2));
INSTANTIATE_TEST_SUITE_P(Second, ParamRun, sueve::values(3));

std::vector<sueve::TestCase> param_run_cases() {
  std::vector<sueve::TestCase> cases;
  std::ranges::copy_if(sueve::registered_tests(), std::back_inserter(cases),
                       [](const sueve::TestCase& test_case) {
                         return test_case.suite.ends_with("/ParamRun");
                       });
  return cases;
}

struct NestedRun {
  int exit_code = 0;
  Lines events;
  Lines steps;
};

NestedRun run_cases(const std::vector<sueve::TestCase>& cases,
                    const sueve::RunConfig& config) {
  step_log().clear();
  sueve_test::EventRecorder recorder;
  sueve_test::FakeHost host;
  const std::array<sueve::Reporter*, 1> reporters{&recorder};
  const int exit_code =
      sueve::detail::run_tests(cases, config, host, reporters);
  return {
      .exit_code = exit_code, .events = recorder.events(), .steps = step_log()};
}

NestedRun run_param_cases(const sueve::RunConfig& config) {
  return run_cases(param_run_cases(), config);
}

Lines events_starting_with(const Lines& events, std::string_view start) {
  Lines found;
  std::ranges::copy_if(
      events, std::back_inserter(found),
      [start](const std::string& event) { return event.starts_with(start); });
  return found;
}

TEST(ParamRunTest, EachInstantiationIsASuiteWithItsHooks) {
  const NestedRun run = run_param_cases({});
  EXPECT_EQ(run.exit_code, 0);
  EXPECT_EQ(run.steps, (Lines{"set_up", "Logs 1", "Logs 2", "tear_down",
                              "set_up", "Logs 3", "tear_down"}));
  EXPECT_EQ(
      events_starting_with(run.events, "suite_start"),
      (Lines{"suite_start First/ParamRun", "suite_start Second/ParamRun"}));
}

TEST(ParamRunTest, AFilterSelectsByPrefixNameAndIndex) {
  EXPECT_EQ(run_param_cases({.filter = "Second/*"}).steps,
            (Lines{"set_up", "Logs 3", "tear_down"}));
  EXPECT_EQ(run_param_cases({.filter = "*/ParamRun.Logs/1"}).steps,
            (Lines{"set_up", "Logs 2", "tear_down"}));
  EXPECT_EQ(run_param_cases({.filter = "*.Logs/*-*/0"}).steps,
            (Lines{"set_up", "Logs 2", "tear_down"}));
}

TEST(ParamRunTest, AListHasTheFullNames) {
  sueve_test::FakeHost host;
  const std::vector<sueve::TestCase> cases = param_run_cases();
  EXPECT_EQ(sueve::detail::run_tests(cases, {.list_tests = true}, host, {}), 0);
  EXPECT_EQ(host.text(),
            "First/ParamRun.Logs/0\nFirst/ParamRun.Logs/1\n"
            "First/ParamRun.FailsForTwo/0\nFirst/ParamRun.FailsForTwo/1\n"
            "Second/ParamRun.Logs/0\nSecond/ParamRun.FailsForTwo/0\n");
}

TEST(ParamRunTest, RepeatRunsEachValueAgain) {
  const NestedRun run = run_param_cases({.filter = "*.Logs/*", .repeat = 2});
  EXPECT_EQ(std::ranges::count(run.steps, "Logs 2"), 2);
  EXPECT_EQ(std::ranges::count(run.steps, "set_up"), 4);
}

TEST(ParamRunTest, ShuffleKeepsTheTestCasesOfAnInstantiationTogether) {
  const NestedRun run = run_param_cases({.shuffle = true, .seed = 3});
  EXPECT_EQ(run.exit_code, 0);
  std::string suite;
  for (const std::string& event : run.events) {
    if (event.starts_with("suite_start ")) {
      suite = event.substr(std::string_view("suite_start ").size());
    } else if (event.starts_with("test_start ")) {
      EXPECT_TRUE(event.starts_with("test_start " + suite + ".")) << event;
    }
  }
  EXPECT_EQ(std::ranges::count(run.steps, "set_up"), 2);
}

TEST(ParamRunTest, FailFastSkipsTheValuesAfterAFailure) {
  fail_for_two = true;
  const NestedRun run = run_param_cases({.fail_fast = true});
  fail_for_two = false;
  EXPECT_EQ(run.exit_code, 1);
  EXPECT_EQ(events_starting_with(run.events, "test_end"),
            (Lines{"test_end First/ParamRun.Logs/0 PASSED",
                   "test_end First/ParamRun.Logs/1 PASSED",
                   "test_end First/ParamRun.FailsForTwo/0 PASSED",
                   "test_end First/ParamRun.FailsForTwo/1 FAILED",
                   "test_end Second/ParamRun.Logs/0 SKIPPED",
                   "test_end Second/ParamRun.FailsForTwo/0 SKIPPED"}));
}

TEST(ParamRunTest, ATestCaseWithoutItsInstanceFails) {
  std::vector<sueve::TestCase> cases = param_run_cases();
  ASSERT_FALSE(cases.empty());
  cases.resize(1);
  cases.front().instance = nullptr;
  const NestedRun run = run_cases(cases, {});
  EXPECT_EQ(run.exit_code, 1);
  EXPECT_EQ(events_starting_with(run.events, "fatal_failure"),
            (Lines{"fatal_failure A parameterized test runs only as a test "
                   "case of its instantiation."}));
  EXPECT_EQ(run.steps, (Lines{"set_up", "tear_down"}));
}

class AnotherParamFixture : public ParamRun {};

TEST(ParamRunTest, ATestCaseWithTheFixtureIdOfAnotherFixtureFails) {
  std::vector<sueve::TestCase> cases = param_run_cases();
  ASSERT_FALSE(cases.empty());
  cases.resize(1);
  cases.front().fixture_id =
      sueve::detail::fixture_id_of<AnotherParamFixture>();
  const NestedRun run = run_cases(cases, {});
  EXPECT_EQ(run.exit_code, 1);
  EXPECT_EQ(events_starting_with(run.events, "fatal_failure"),
            (Lines{"fatal_failure A parameterized test runs only as a test "
                   "case of its instantiation."}));
  EXPECT_EQ(run.steps, (Lines{"set_up", "tear_down"}));
}

}  // namespace
