#include <algorithm>
#include <array>
#include <cstddef>
#include <source_location>
#include <string>
#include <string_view>
#include <vector>

#include "core/sueve_core_runner.hpp"
#include "core/test_core_event_recorder.hpp"
#include "core/test_core_fake_host.hpp"
#include "sueve/sueve_core_context.hpp"
#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_core_run_config.hpp"
#include "sueve/sueve_core_test_case.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

using sueve::RunConfig;
using sueve::SuiteHooks;
using sueve::TestCase;
using sueve::TestStatus;
using Lines = std::vector<std::string>;
using Tests = std::vector<TestCase>;

Lines calls;

void report(std::string_view message) {
  sueve::report_failure(std::source_location::current(), false,
                        std::string(message));
}

void report_fatal(std::string_view message) {
  sueve::report_failure(std::source_location::current(), true,
                        std::string(message));
}

class ResultRecorder final : public sueve::Reporter {
 public:
  void on_test_end(const sueve::TestResult& result) override {
    _results.push_back(result);
  }
  void on_iteration_end(int /*iteration*/,
                        const sueve::RunSummary& summary) override {
    _summaries.push_back(summary);
  }

  const std::vector<sueve::TestResult>& results() const { return _results; }
  const std::vector<sueve::RunSummary>& summaries() const { return _summaries; }

 private:
  std::vector<sueve::TestResult> _results;
  std::vector<sueve::RunSummary> _summaries;
};

class FailingReporter final : public sueve::Reporter {
 public:
  explicit FailingReporter(std::string_view event) : _event(event) {}
  void on_run_start(const sueve::RunInfo& /*info*/) override {
    fail_in("on_run_start");
  }
  void on_suite_start(const sueve::SuiteInfo& /*suite*/) override {
    fail_in("on_suite_start");
  }
  void on_test_start(const TestCase& /*test_case*/) override {
    fail_in("on_test_start");
  }
  void on_test_end(const sueve::TestResult& /*result*/) override {
    fail_in("on_test_end");
  }
  void on_suite_end(const sueve::SuiteResult& /*suite*/) override {
    fail_in("on_suite_end");
  }
  void on_assertion_failed(const TestCase& /*test_case*/,
                           const sueve::Failure& /*failure*/) override {
    fail_in("on_assertion_failed");
  }
  void on_iteration_end(int /*iteration*/,
                        const sueve::RunSummary& /*summary*/) override {
    fail_in("on_iteration_end");
  }
  void on_run_end(const sueve::RunSummary& /*summary*/) override {
    fail_in("on_run_end");
  }

 private:
  void fail_in(std::string_view event) const {
    if (event == _event) {
      report(event);
    }
  }

  std::string_view _event;
};

struct Run {
  int exit_code = -1;
  Lines events;
  std::vector<sueve::TestResult> results;
  std::vector<sueve::RunSummary> summaries;
};

Run run(const Tests& tests, const RunConfig& config, sueve::Reporter& extra) {
  calls.clear();
  sueve_test::FakeHost host;
  sueve_test::EventRecorder events;
  ResultRecorder results;
  const std::array<sueve::Reporter*, 3> reporters{&events, &results, &extra};
  const int exit_code =
      sueve::detail::run_tests(tests, config, host, reporters);
  return Run{.exit_code = exit_code,
             .events = events.events(),
             .results = results.results(),
             .summaries = results.summaries()};
}

Run run(const Tests& tests, const RunConfig& config = {}) {
  sueve::Reporter no_action;
  return run(tests, config, no_action);
}

void pass() { calls.emplace_back("pass"); }
void fail() { report("planted"); }
void record_set_up() { calls.emplace_back("set_up"); }
void record_tear_down() { calls.emplace_back("tear_down"); }
void failing_set_up() { report("in set_up"); }
void failing_tear_down() { report("in tear_down"); }
void fatal_set_up() { report_fatal("in set_up"); }
void fatal_tear_down() { report_fatal("in tear_down"); }

// A condition, because the compiler warns about code that it cannot reach.
bool skip_wanted = true;

void skip_before_call() {
  if (skip_wanted) {
    SKIP("reason");
  }
  calls.emplace_back("after SKIP()");
}

TestCase make_test(std::string_view suite, std::string_view name,
                   sueve::RunFn body = pass, SuiteHooks hooks = {}) {
  return TestCase{.suite = suite,
                  .name = name,
                  .location = {},
                  .run = body,
                  .suite_hooks = hooks};
}

Run run_with_failure_in(std::string_view event) {
  FailingReporter failing_reporter(event);
  return run({make_test("A", "1")}, {}, failing_reporter);
}

Lines events_of_failed_test(const std::string& failure) {
  return {
      "run_start 1", "iteration_start 1",   "suite_start A", "test_start A.1",
      failure,       "test_end A.1 FAILED", "suite_end A",   "iteration_end 1",
      "run_end 1"};
}

TEST(RunnerFailuresTest, SkipStopsTheBody) {
  const Run result = run({make_test("A", "1", skip_before_call)});
  ASSERT_EQ(result.results.size(), 1U);
  EXPECT_TRUE(result.results[0].status == TestStatus::SKIPPED);
  EXPECT_EQ(result.results[0].skip_reason, "reason");
  EXPECT_NE(result.results[0].skip_line, 0U);
  EXPECT_EQ(calls, Lines{});
}

TEST(RunnerFailuresTest, SuiteHooksRunOneTimeInEachIteration) {
  const SuiteHooks hooks{.set_up = record_set_up,
                         .tear_down = record_tear_down};
  const Run result =
      run({make_test("A", "1", pass, hooks), make_test("A", "2", pass, hooks)},
          {.repeat = 2});
  EXPECT_EQ(result.exit_code, 0);
  EXPECT_EQ(calls, (Lines{"set_up", "pass", "pass", "tear_down", "set_up",
                          "pass", "pass", "tear_down"}));
}

TEST(RunnerFailuresTest, ASuiteCanHaveOneHook) {
  run({make_test("A", "1", pass, {.set_up = record_set_up}),
       make_test("B", "1", pass, {.tear_down = record_tear_down})});
  EXPECT_EQ(calls, (Lines{"set_up", "pass", "pass", "tear_down"}));
}

TEST(RunnerFailuresTest, ASuiteWithoutASelectedTestRunsNoHooks) {
  run({make_test("A", "1", pass,
                 {.set_up = record_set_up, .tear_down = record_tear_down}),
       make_test("B", "1")},
      {.filter = "B.*"});
  EXPECT_EQ(calls, Lines{"pass"});
}

TEST(RunnerFailuresTest, HookFailuresGoToRunLevelFailureInTheirSuite) {
  const Run result = run(
      {make_test("A", "1", pass,
                 {.set_up = failing_set_up, .tear_down = failing_tear_down}),
       make_test("B", "1")});
  EXPECT_EQ(result.exit_code, 1);
  EXPECT_EQ(result.events,
            (Lines{"run_start 2", "iteration_start 1", "suite_start A",
                   "run_level_failure in set_up", "test_start A.1",
                   "test_end A.1 PASSED", "run_level_failure in tear_down",
                   "suite_end A", "suite_start B", "test_start B.1",
                   "test_end B.1 PASSED", "suite_end B", "iteration_end 1",
                   "run_end 1"}));
}

int exit_code_with_hooks(const SuiteHooks& hooks) {
  return run({make_test("A", "1", pass, hooks)}).exit_code;
}

TEST(RunnerFailuresTest, EachHookFailureAloneFailsTheRun) {
  EXPECT_EQ(exit_code_with_hooks({.set_up = failing_set_up}), 1);
  EXPECT_EQ(exit_code_with_hooks({.tear_down = failing_tear_down}), 1);
  EXPECT_EQ(exit_code_with_hooks({.tear_down = fatal_tear_down}), 1);
}

TEST(RunnerFailuresTest, AHookFailureStaysInTheExitCodeOfLaterSuites) {
  const Run result =
      run({make_test("A", "1", pass, {.set_up = failing_set_up}),
           make_test("B", "1", pass, {.set_up = record_set_up})});
  ASSERT_EQ(result.summaries.size(), 1U);
  EXPECT_EQ(result.summaries[0].exit_code, 1);
  EXPECT_EQ(result.summaries[0].passed, 2U);
  EXPECT_EQ(result.exit_code, 1);
}

TEST(RunnerFailuresTest, AFatalSetUpFailsEachTestOfTheSuiteWithoutARun) {
  const std::string failure =
      "fatal_failure Not run: set_up_test_suite() has a fatal failure.";
  const SuiteHooks hooks{.set_up = fatal_set_up, .tear_down = record_tear_down};
  const Run result =
      run({make_test("A", "1", fail, hooks), make_test("A", "2", fail, hooks),
           make_test("B", "1", pass)});
  EXPECT_EQ(result.exit_code, 1);
  EXPECT_EQ(calls, (Lines{"tear_down", "pass"}));
  EXPECT_EQ(result.events,
            (Lines{"run_start 3", "iteration_start 1", "suite_start A",
                   "fatal_run_level_failure in set_up", "test_start A.1",
                   failure, "test_end A.1 FAILED", "test_start A.2", failure,
                   "test_end A.2 FAILED", "suite_end A", "suite_start B",
                   "test_start B.1", "test_end B.1 PASSED", "suite_end B",
                   "iteration_end 1", "run_end 1"}));
}

TEST(RunnerFailuresTest, TheFailureOfATestThatDoesNotRunHasNoLocation) {
  const Run result = run({make_test("A", "1", pass, {.set_up = fatal_set_up})});
  ASSERT_EQ(result.results.size(), 1U);
  ASSERT_EQ(result.results[0].failures.size(), 1U);
  EXPECT_EQ(result.results[0].failures[0].file, "");
  EXPECT_EQ(result.results[0].failures[0].line, 0U);
}

void set_up_with_one_fatal_failure() {
  report("first");
  report_fatal("second");
  report("third");
}

TEST(RunnerFailuresTest, OneFatalFailureOfSetUpIsEnough) {
  const Run result = run(
      {make_test("A", "1", pass, {.set_up = set_up_with_one_fatal_failure})});
  EXPECT_EQ(result.exit_code, 1);
  EXPECT_EQ(calls, Lines{});
}

TEST(RunnerFailuresTest, FailFastSkipsTheTestsAfterTheFirstFailedTest) {
  const Run result = run({make_test("A", "1"), make_test("A", "2", fail),
                          make_test("A", "3"), make_test("B", "1")},
                         {.fail_fast = true});
  EXPECT_EQ(result.exit_code, 1);
  EXPECT_EQ(calls, Lines{"pass"});
  EXPECT_EQ(result.events,
            (Lines{"run_start 4", "iteration_start 1", "suite_start A",
                   "test_start A.1", "test_end A.1 PASSED", "test_start A.2",
                   "failure planted", "test_end A.2 FAILED", "test_start A.3",
                   "test_end A.3 SKIPPED", "suite_end A", "suite_start B",
                   "test_start B.1", "test_end B.1 SKIPPED", "suite_end B",
                   "iteration_end 1", "run_end 1"}));
}

TEST(RunnerFailuresTest, AFailFastSkipHasItsReasonAndNoLocation) {
  const Run result = run({make_test("A", "1", fail), make_test("A", "2")},
                         {.fail_fast = true});
  ASSERT_EQ(result.results.size(), 2U);
  EXPECT_TRUE(result.results[1].status == TestStatus::SKIPPED);
  EXPECT_EQ(result.results[1].skip_reason, "fail-fast");
  EXPECT_EQ(result.results[1].skip_file, "");
  EXPECT_EQ(result.results[1].skip_line, 0U);
}

TEST(RunnerFailuresTest, WithoutFailFastTheTestsAfterAFailureRun) {
  run({make_test("A", "1", fail), make_test("A", "2"), make_test("B", "1")},
      {.repeat = 2});
  EXPECT_EQ(calls, (Lines{"pass", "pass", "pass", "pass"}));
}

TEST(RunnerFailuresTest, FailFastRunsTheTearDownOfTheStartedSuiteOnly) {
  const SuiteHooks hooks{.set_up = record_set_up,
                         .tear_down = record_tear_down};
  run({make_test("A", "1", fail, hooks), make_test("B", "1", pass, hooks)},
      {.fail_fast = true});
  EXPECT_EQ(calls, (Lines{"set_up", "tear_down"}));
}

TEST(RunnerFailuresTest, FailFastSkipsTheTestsAfterAFatalSetUp) {
  const SuiteHooks hooks{.set_up = fatal_set_up, .tear_down = record_tear_down};
  const Run result =
      run({make_test("A", "1", pass, hooks), make_test("A", "2", pass, hooks)},
          {.fail_fast = true});
  EXPECT_EQ(calls, Lines{"tear_down"});
  ASSERT_EQ(result.results.size(), 2U);
  EXPECT_TRUE(result.results[0].status == TestStatus::FAILED);
  EXPECT_TRUE(result.results[1].status == TestStatus::SKIPPED);
}

void fail_in_second_iteration() {
  calls.emplace_back("A.1");
  if (std::ranges::count(calls, "A.1") == 2) {
    fail();
  }
}

TEST(RunnerFailuresTest, FailFastStopsTheRepeatLoopAfterTheFailedIteration) {
  const Run result =
      run({make_test("A", "1", fail_in_second_iteration), make_test("A", "2")},
          {.repeat = 4, .fail_fast = true});
  EXPECT_EQ(calls, (Lines{"A.1", "pass", "A.1"}));
  ASSERT_EQ(result.summaries.size(), 2U);
  EXPECT_EQ(result.summaries[1].failed.size(), 1U);
  EXPECT_EQ(result.summaries[1].skipped.size(), 1U);
}

TEST(RunnerFailuresTest, FailFastIgnoresSkippedTestsAndHookFailures) {
  run({make_test("A", "1", skip_before_call, {.set_up = failing_set_up}),
       make_test("A", "2")},
      {.repeat = 2, .fail_fast = true});
  EXPECT_EQ(calls, (Lines{"pass", "pass"}));
}

TEST(RunnerFailuresTest, FailFastIgnoresRunLevelFailures) {
  for (const std::string_view event : {"on_run_start", "on_suite_start"}) {
    FailingReporter failing_reporter(event);
    run({make_test("A", "1"), make_test("B", "1")},
        {.repeat = 2, .fail_fast = true}, failing_reporter);
    EXPECT_EQ(calls, (Lines{"pass", "pass", "pass", "pass"}));
  }
}

TEST(RunnerFailuresTest, AFailureInRunStartComesBeforeTheFirstIteration) {
  const Run result = run_with_failure_in("on_run_start");
  EXPECT_EQ(result.exit_code, 1);
  EXPECT_EQ(result.events,
            (Lines{"run_start 1", "run_level_failure on_run_start",
                   "iteration_start 1", "suite_start A", "test_start A.1",
                   "test_end A.1 PASSED", "suite_end A", "iteration_end 1",
                   "run_end 1"}));
}

TEST(RunnerFailuresTest, AFailureInAnIterationComesBeforeItsEnd) {
  const Run result = run_with_failure_in("on_suite_start");
  EXPECT_EQ(result.exit_code, 1);
  ASSERT_EQ(result.summaries.size(), 1U);
  EXPECT_EQ(result.summaries[0].exit_code, 1);
  const auto failure =
      std::ranges::find(result.events, "run_level_failure on_suite_start");
  const auto iteration_end =
      std::ranges::find(result.events, "iteration_end 1");
  EXPECT_TRUE(failure < iteration_end);
  EXPECT_TRUE(iteration_end != result.events.end());
  EXPECT_EQ(
      std::ranges::count(result.events, "run_level_failure on_suite_start"), 1);
}

void expect_run_level_failure_in(const std::string& event) {
  const Run result = run_with_failure_in(event);
  EXPECT_EQ(result.exit_code, 1);
  EXPECT_EQ(std::ranges::count(result.events, "run_level_failure " + event), 1);
  EXPECT_EQ(std::ranges::count(result.events, "test_end A.1 PASSED"), 1);
}

TEST(RunnerFailuresTest, AFailureInATestEventDoesNotFailTheTest) {
  expect_run_level_failure_in("on_test_start");
  expect_run_level_failure_in("on_test_end");
  expect_run_level_failure_in("on_suite_end");
}

TEST(RunnerFailuresTest, AFailureInIterationEndComesBeforeRunEnd) {
  const Run result = run_with_failure_in("on_iteration_end");
  EXPECT_EQ(result.exit_code, 1);
  EXPECT_EQ(result.events,
            (Lines{"run_start 1", "iteration_start 1", "suite_start A",
                   "test_start A.1", "test_end A.1 PASSED", "suite_end A",
                   "iteration_end 1", "run_level_failure on_iteration_end",
                   "run_end 1"}));
}

TEST(RunnerFailuresTest, AFailureInRunEndComesAfterItAndFailsTheRun) {
  const Run result = run_with_failure_in("on_run_end");
  EXPECT_EQ(result.exit_code, 1);
  EXPECT_EQ(
      result.events,
      (Lines{"run_start 1", "iteration_start 1", "suite_start A",
             "test_start A.1", "test_end A.1 PASSED", "suite_end A",
             "iteration_end 1", "run_end 0", "run_level_failure on_run_end"}));
}

std::size_t fatal_count_after_nested_run = 0;
std::size_t failures_in_nested_run = 0;
TestStatus status_in_nested_run = TestStatus::PASSED;

void run_failing_tests_in_a_nested_run() {
  report_fatal("outer");
  const Run inner = run({make_test("Inner", "1", [] { report_fatal("inner"); },
                                   {.set_up = failing_set_up}),
                         make_test("Inner", "2", skip_before_call)});
  if (!inner.summaries.empty()) {
    failures_in_nested_run = inner.summaries.back().failed.size();
  }
  fatal_count_after_nested_run = sueve::fatal_failure_count();
}

TEST(RunnerFailuresTest, ANestedRunDoesNotChangeTheOuterTest) {
  fatal_count_after_nested_run = 0;
  failures_in_nested_run = 0;
  const Run result =
      run({make_test("A", "1", run_failing_tests_in_a_nested_run)});
  EXPECT_EQ(failures_in_nested_run, 1U);
  EXPECT_EQ(fatal_count_after_nested_run, 1U);
  EXPECT_EQ(result.events, events_of_failed_test("fatal_failure outer"));
}

void skip_in_a_nested_run() {
  const Run inner = run({make_test("Inner", "1", skip_before_call)});
  if (!inner.results.empty()) {
    status_in_nested_run = inner.results.back().status;
  }
}

TEST(RunnerFailuresTest, ASkipInANestedRunDoesNotSkipTheOuterTest) {
  status_in_nested_run = TestStatus::PASSED;
  const Run result = run({make_test("A", "1", skip_in_a_nested_run)});
  EXPECT_TRUE(status_in_nested_run == TestStatus::SKIPPED);
  ASSERT_EQ(result.results.size(), 1U);
  EXPECT_TRUE(result.results[0].status == TestStatus::PASSED);
}

void run_with_failing_assertion_event() {
  FailingReporter failing_reporter("on_assertion_failed");
  run({make_test("Inner", "1", fail)}, {}, failing_reporter);
}

TEST(RunnerFailuresTest, TheOuterTestGetsTheSuppressedFailures) {
  EXPECT_EQ(run({make_test("A", "1", run_with_failing_assertion_event)}).events,
            events_of_failed_test("failure on_assertion_failed"));
}

// The second failure comes after the last event that the runner can send.
class LastEventFailureReporter final : public sueve::Reporter {
 public:
  void on_run_level_failure(const sueve::Failure& /*failure*/) override {
    report("in on_run_level_failure");
  }
  void on_run_end(const sueve::RunSummary& /*summary*/) override {
    report("in on_run_end");
  }
};

void run_with_failing_last_event() {
  LastEventFailureReporter failing_reporter;
  run({make_test("Inner", "1")}, {}, failing_reporter);
}

TEST(RunnerFailuresTest, TheOuterTestGetsAFailureOfTheLastEvent) {
  EXPECT_EQ(run({make_test("A", "1", run_with_failing_last_event)}).events,
            events_of_failed_test("failure in on_run_level_failure"));
}

}  // namespace
