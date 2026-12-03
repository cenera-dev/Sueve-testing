#include <algorithm>
#include <array>
#include <source_location>
#include <string>
#include <string_view>
#include <vector>

#include "core/sueve_core_context_impl.hpp"
#include "core/sueve_core_runner.hpp"
#include "core/test_core_event_recorder.hpp"
#include "core/test_core_fake_host.hpp"
#include "sueve/sueve_core_context.hpp"
#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_core_run_config.hpp"
#include "sueve/sueve_core_test_case.hpp"
#include "sueve/sueve_host.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

using sueve::RunConfig;
using sueve::SuiteHooks;
using sueve::TestCase;
using sueve_test::EventRecorder;
using Lines = std::vector<std::string>;
using Tests = std::vector<TestCase>;

class BreakingHost final : public sueve::Host {
 public:
  explicit BreakingHost(const EventRecorder& events) : _events(events) {}

  sueve_test::FakeSink& output() override { return _sink; }
  sueve_test::FakeTimer& timer() override { return _timer; }
  void break_into_debugger() override {
    const Lines& events = _events.events();
    _last_events_at_breaks.push_back(events.empty() ? std::string()
                                                    : events.back());
    _flushed_output_at_breaks.emplace_back(_sink.flushed_text());
  }

  const Lines& last_events_at_breaks() const { return _last_events_at_breaks; }
  const Lines& flushed_output_at_breaks() const {
    return _flushed_output_at_breaks;
  }

 private:
  const EventRecorder& _events;
  sueve_test::FakeSink _sink;
  sueve_test::FakeTimer _timer;
  Lines _last_events_at_breaks;
  Lines _flushed_output_at_breaks;
};

// The limit keeps a recursion through the host finite.
class HostThatFailsInTheBreak final : public sueve::Host {
 public:
  sueve_test::FakeSink& output() override { return _sink; }
  sueve_test::FakeTimer& timer() override { return _timer; }
  void break_into_debugger() override {
    constexpr int max_breaks = 3;
    ++_breaks;
    if (_breaks < max_breaks) {
      sueve::report_failure(std::source_location::current(), false,
                            "in the break");
    }
  }

  int breaks() const { return _breaks; }

 private:
  sueve_test::FakeSink _sink;
  sueve_test::FakeTimer _timer;
  int _breaks = 0;
};

class FailureWriter final : public sueve::Reporter {
 public:
  explicit FailureWriter(sueve::OutputSink& sink) : _sink(sink) {}
  void on_assertion_failed(const TestCase& /*test_case*/,
                           const sueve::Failure& failure) override {
    _sink.write(failure.message + "\n");
  }

 private:
  sueve::OutputSink& _sink;
};

RunConfig with_the_option() { return {.break_on_failure = true}; }

Lines breaks_of(const Tests& tests, const RunConfig& config,
                sueve::Reporter& extra) {
  EventRecorder events;
  BreakingHost host(events);
  const std::array<sueve::Reporter*, 2> reporters{&events, &extra};
  sueve::detail::run_tests(tests, config, host, reporters);
  return host.last_events_at_breaks();
}

Lines breaks_of(const Tests& tests,
                const RunConfig& config = with_the_option()) {
  sueve::Reporter no_action;
  return breaks_of(tests, config, no_action);
}

void report(std::string_view message) {
  sueve::report_failure(std::source_location::current(), false,
                        std::string(message));
}

class RunStartFailure final : public sueve::Reporter {
 public:
  void on_run_start(const sueve::RunInfo& /*info*/) override {
    report("in on_run_start");
  }
};

class WarningFailure final : public sueve::Reporter {
 public:
  void on_warning(std::string_view /*text*/) override {
    report("in on_warning");
  }
};

class AssertionEventFailure final : public sueve::Reporter {
 public:
  void on_assertion_failed(const TestCase& /*test_case*/,
                           const sueve::Failure& /*failure*/) override {
    report("in on_assertion_failed");
  }
};

void pass() {}
void fail_once() { report("once"); }
void fail_two_times() {
  report("first");
  report("second");
}
void failing_set_up() { report("in set_up"); }
void fatal_set_up() {
  sueve::report_failure(std::source_location::current(), true, "fatal");
}
void fail_in_a_trial() {
  sueve::detail::TrialScope trial;
  report("in a trial");
  sueve::detail::record_failures(trial.end());
}

TestCase make_test(sueve::RunFn body, SuiteHooks hooks = {},
                   std::string_view name = "1") {
  return TestCase{.suite = "A",
                  .name = name,
                  .location = {},
                  .run = body,
                  .suite_hooks = hooks};
}

TEST(BreakOnFailureTest, EachFailureBreaksAfterItsEvent) {
  EXPECT_EQ(breaks_of({make_test(fail_two_times)}),
            (Lines{"failure first", "failure second"}));
}

TEST(BreakOnFailureTest, TheOutputOfTheFailureIsFlushedAtTheBreak) {
  EventRecorder events;
  BreakingHost host(events);
  FailureWriter writer(host.output());
  const std::array<sueve::Reporter*, 2> reporters{&events, &writer};
  const Tests tests{make_test(fail_two_times)};
  sueve::detail::run_tests(tests, with_the_option(), host, reporters);
  EXPECT_EQ(host.flushed_output_at_breaks(),
            (Lines{"first\n", "first\nsecond\n"}));
}

TEST(BreakOnFailureTest, AFailureThatTheHostCausesInTheBreakDoesNotBreak) {
  HostThatFailsInTheBreak host;
  EventRecorder events;
  const std::array<sueve::Reporter*, 1> reporters{&events};
  const Tests tests{make_test(fail_once)};
  const int exit_code =
      sueve::detail::run_tests(tests, with_the_option(), host, reporters);
  const std::string host_failure = "failure in the break";
  EXPECT_EQ(exit_code, 1);
  EXPECT_EQ(host.breaks(), 1);
  EXPECT_EQ(std::ranges::count(events.events(), host_failure), 1);
}

TEST(BreakOnFailureTest, WithoutTheOptionAFailureDoesNotBreak) {
  EXPECT_EQ(breaks_of({make_test(fail_two_times)}, {}), Lines{});
}

TEST(BreakOnFailureTest, APassedTestCaseDoesNotBreak) {
  EXPECT_EQ(breaks_of({make_test(pass)}), Lines{});
}

TEST(BreakOnFailureTest, AFailureOfASuiteHookBreaks) {
  EXPECT_EQ(breaks_of({make_test(pass, {.set_up = failing_set_up})}),
            Lines{"run_level_failure in set_up"});
}

TEST(BreakOnFailureTest, AFatalSuiteSetUpBreaksOneTimeForAllItsTestCases) {
  const SuiteHooks hooks{.set_up = fatal_set_up};
  EXPECT_EQ(breaks_of({make_test(pass, hooks), make_test(pass, hooks, "2")}),
            Lines{"fatal_run_level_failure fatal"});
}

TEST(BreakOnFailureTest, AFailureInATrialBreaksOnlyWhenTheTestCaseGetsIt) {
  EXPECT_EQ(breaks_of({make_test(fail_in_a_trial)}),
            Lines{"failure in a trial"});
}

TEST(BreakOnFailureTest, ARunLevelFailureBreaksBeforeItsEvent) {
  RunStartFailure failing;
  EXPECT_EQ(breaks_of({make_test(pass)}, with_the_option(), failing),
            Lines{"run_start 1"});
}

Lines nested_breaks;

void fail_in_a_nested_run_with_a_failing_reporter() {
  AssertionEventFailure failing;
  nested_breaks =
      breaks_of({make_test(fail_two_times)}, with_the_option(), failing);
}

TEST(BreakOnFailureTest, AFailureThatAReporterCausesDoesNotBreak) {
  nested_breaks.clear();
  const Lines outer_breaks =
      breaks_of({make_test(fail_in_a_nested_run_with_a_failing_reporter)});
  EXPECT_EQ(nested_breaks, (Lines{"failure first", "failure second"}));
  EXPECT_EQ(outer_breaks, Lines{});
}

void fail_at_a_warning_of_a_nested_run() {
  WarningFailure failing;
  RunConfig config = with_the_option();
  config.filter = "None.*";
  nested_breaks = breaks_of({make_test(pass)}, config, failing);
}

TEST(BreakOnFailureTest, AFailureOfANestedRunBreaksOnlyInTheNestedRun) {
  nested_breaks.clear();
  const Lines outer_breaks =
      breaks_of({make_test(fail_at_a_warning_of_a_nested_run)});
  EXPECT_EQ(nested_breaks.size(), 1U);
  EXPECT_EQ(outer_breaks, Lines{});
}

void fail_at_a_warning_of_a_nested_run_without_the_option() {
  WarningFailure failing;
  nested_breaks = breaks_of({make_test(pass)}, {.filter = "None.*"}, failing);
}

TEST(BreakOnFailureTest, AFailureOfANestedRunWithoutTheOptionBreaksOutside) {
  nested_breaks.clear();
  const Lines outer_breaks = breaks_of(
      {make_test(fail_at_a_warning_of_a_nested_run_without_the_option)});
  EXPECT_EQ(nested_breaks, Lines{});
  EXPECT_EQ(outer_breaks, Lines{"failure in on_warning"});
}

}  // namespace
