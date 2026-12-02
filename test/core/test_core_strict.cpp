#include <algorithm>
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

#include "bench/test_bench_baseline_host.hpp"
#include "core/sueve_core_entry_impl.hpp"
#include "core/sueve_core_runner.hpp"
#include "core/test_core_empty_registry.hpp"
#include "core/test_core_event_recorder.hpp"
#include "core/test_core_fake_host.hpp"
#include "report/sueve_report_results_output.hpp"
#include "sueve/sueve_core_entry.hpp"
#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_core_registry.hpp"
#include "sueve/sueve_core_run_config.hpp"
#include "sueve/sueve_core_test_case.hpp"
#include "sueve/sueve_host.hpp"
#include "sueve/sueve_unit.hpp"

// The assertions come after the end of each tested run: in the run, an
// assertion counts for the tested test case.

namespace {

using sueve::RunConfig;
using sueve::TestCase;
using sueve::detail::RunPlace;
using sueve_test::MemoryHost;
using Lines = std::vector<std::string>;
using Tests = std::vector<TestCase>;

struct Run {
  int exit_code = -1;
  Lines events;
};

Run run_on(MemoryHost& host, const Tests& tests, const RunConfig& config,
           RunPlace place = RunPlace::OUTERMOST) {
  const sueve_test::EmptyRegistry registry;
  for (const TestCase& test_case : tests) {
    sueve::register_test(test_case);
  }
  sueve_test::EventRecorder recorder;
  const std::vector<sueve::Reporter*> reporters{&recorder};
  const int exit_code =
      sueve::detail::run_and_write_results(config, host, reporters, place);
  return {.exit_code = exit_code, .events = recorder.events()};
}

Run run(const Tests& tests, const RunConfig& config) {
  MemoryHost host;
  return run_on(host, tests, config);
}

void do_nothing() {}
void check() { EXPECT_EQ(1, 1); }

TestCase make_test(std::string_view name, sueve::RunFn body) {
  return {.suite = "A",
          .name = name,
          .location = {},
          .run = body,
          .suite_hooks = {}};
}

Tests one_test(sueve::RunFn body) { return {make_test("1", body)}; }

TEST(StrictTest, AStrictRunFailsForAReason) {
  EXPECT_EQ(run(one_test(do_nothing), {.strict = true}).exit_code, 1);
  EXPECT_EQ(
      run(one_test(check), {.filter = "None.*", .strict = true}).exit_code, 1);
  EXPECT_EQ(run(one_test(check), {.strict = true}).exit_code, 0);
}

TEST(StrictTest, ARunThatIsNotStrictPasses) {
  EXPECT_EQ(run(one_test(do_nothing), {}).exit_code, 0);
  EXPECT_EQ(run(one_test(check), {.filter = "None.*"}).exit_code, 0);
}

TEST(StrictTest, StrictHasNoEffectOnAList) {
  EXPECT_EQ(
      run(one_test(do_nothing), {.list_tests = true, .strict = true}).exit_code,
      0);
  EXPECT_EQ(run(one_test(check),
                {.filter = "None.*", .list_tests = true, .strict = true})
                .exit_code,
            0);
}

TEST(StrictTest, AnEarlyStopOfAStrictRunKeepsItsExitCode) {
  EXPECT_EQ(run({}, {.strict = true}).exit_code, 3);
  EXPECT_EQ(
      run(one_test(check), {.results_path = "", .strict = true}).exit_code, 2);
}

TEST(StrictTest, TheWarningOfANoMatchIsTheOnlyEvent) {
  EXPECT_EQ(run(one_test(check), {.filter = "None.*", .strict = true}).events,
            Lines{"warning No tests matched the filter 'None.*'."});
}

std::string console_of(const Tests& tests, const RunConfig& config) {
  MemoryHost host;
  run_on(host, tests, config);
  return host.text();
}

TEST(StrictConsoleTest, TheGateComesAfterTheSummaryOneTime) {
  const std::string text =
      console_of(one_test(do_nothing), {.repeat = 2, .strict = true});
  EXPECT_TRUE(
      text.ends_with("ran. (0 ms total)\n[  PASSED  ] 1 test.\n"
                     "\ngate: no_checks: A.1\n GATE FAILED\n"))
      << text;
  EXPECT_EQ(text.find("GATE FAILED"), text.rfind("GATE FAILED")) << text;
}

TEST(StrictConsoleTest, AGoodRunAndAUsualRunHaveNoGate) {
  EXPECT_TRUE(console_of(one_test(check), {.strict = true})
                  .ends_with("[  PASSED  ] 1 test.\n"));
  EXPECT_TRUE(
      console_of(one_test(do_nothing), {}).ends_with("[  PASSED  ] 1 test.\n"));
}

TEST(StrictConsoleTest, TheGateUsesTheColorOfTheRun) {
  EXPECT_TRUE(console_of(one_test(do_nothing),
                         {.color = sueve::ColorMode::ALWAYS, .strict = true})
                  .ends_with("\x1b[31m GATE FAILED\x1b[0m\n"));
}

TEST(StrictConsoleTest, TheGateComesAfterTheMessageOfAnEarlyStop) {
  EXPECT_EQ(console_of(one_test(check), {.filter = "None.*", .strict = true}),
            "No tests matched the filter 'None.*'.\n"
            "\ngate: no_match\n GATE FAILED\n");
  EXPECT_EQ(console_of({}, {.strict = true}),
            "No tests registered. Check that the test sources are linked into "
            "this executable.\n\n GATE FAILED\n");
  EXPECT_EQ(console_of(one_test(check), {.results_path = "", .strict = true}),
            "The path of the results file is empty.\n\n GATE FAILED\n");
}

TEST(StrictConsoleTest, AListHasNoGate) {
  EXPECT_EQ(
      console_of(one_test(do_nothing), {.list_tests = true, .strict = true}),
      "A.1\n");
  EXPECT_EQ(
      console_of(one_test(do_nothing),
                 {.filter = "None.*", .list_tests = true, .strict = true}),
      "");
}

// Checks its text while the console prints the gate.
class CheckingSink final : public sueve::OutputSink {
 public:
  explicit CheckingSink(bool passes) : _passes(passes) {}

  void write(std::string_view text) override {
    if (text.find("GATE FAILED") != std::string_view::npos) {
      EXPECT_TRUE(_passes) << "in the sink";
    }
  }

 private:
  bool _passes;
};

class CheckingHost final : public sueve::Host {
 public:
  explicit CheckingHost(bool passes) : _sink(passes) {}

  sueve::OutputSink& output() override { return _sink; }
  sueve_test::FakeTimer& timer() override { return _timer; }

 private:
  CheckingSink _sink;
  sueve_test::FakeTimer _timer;
};

class CheckCounter final : public sueve::Reporter {
 public:
  void on_test_end(const sueve::TestResult& result) override {
    _status = result.status;
    _checks = result.checks;
  }
  sueve::TestStatus status() const { return _status; }
  std::size_t checks() const { return _checks; }

 private:
  sueve::TestStatus _status = sueve::TestStatus::SKIPPED;
  std::size_t _checks = 999;
};

Lines events_of_the_nested_run;
bool sink_passes = true;

void run_nested_with_a_checking_sink() {
  CheckingHost host(sink_passes);
  sueve_test::EventRecorder recorder;
  const std::vector<sueve::Reporter*> reporters{&recorder};
  sueve::run_all({.filter = "None.*", .strict = true}, host, reporters);
  events_of_the_nested_run = recorder.events();
}

TEST(StrictConsoleTest, TheChecksOfTheSinkDoNotCountForTheOuterTestCase) {
  MemoryHost host;
  CheckCounter counter;
  const std::vector<sueve::Reporter*> reporters{&counter};
  const std::vector<TestCase> tests = one_test(run_nested_with_a_checking_sink);
  sink_passes = true;
  sueve::detail::run_tests(tests, {}, host, reporters);
  EXPECT_EQ(counter.status(), sueve::TestStatus::PASSED);
  EXPECT_EQ(counter.checks(), 0U);
}

TEST(StrictConsoleTest, BothRunsGetAFailureOfTheSink) {
  MemoryHost host;
  CheckCounter counter;
  sueve_test::EventRecorder recorder;
  const std::vector<sueve::Reporter*> reporters{&counter, &recorder};
  const std::vector<TestCase> tests = one_test(run_nested_with_a_checking_sink);
  sink_passes = false;
  const int exit_code = sueve::detail::run_tests(tests, {}, host, reporters);
  EXPECT_EQ(exit_code, 1);
  EXPECT_EQ(counter.status(), sueve::TestStatus::FAILED);
  EXPECT_EQ(std::ranges::count_if(recorder.events(),
                                  [](const std::string& event) {
                                    return event.starts_with("failure Value");
                                  }),
            1);
  ASSERT_EQ(events_of_the_nested_run.size(), 2U);
  EXPECT_TRUE(
      events_of_the_nested_run[1].starts_with("run_level_failure Value of"))
      << events_of_the_nested_run[1];
}

class FailingReporter final : public sueve::Reporter {
 public:
  void on_run_level_failure(const sueve::Failure& /*failure*/) override {
    ADD_FAILURE() << "in the reporter";
  }
};

TEST(StrictConsoleTest, AFailureOfAReporterAfterTheGateReachesTheOuterTest) {
  MemoryHost host;
  sueve_test::EventRecorder recorder;
  const std::vector<sueve::Reporter*> reporters{&recorder};
  const std::vector<TestCase> tests = one_test([] {
    CheckingHost nested_host(false);
    FailingReporter reporter;
    const std::vector<sueve::Reporter*> nested_reporters{&reporter};
    sueve::run_all({.filter = "None.*", .strict = true}, nested_host,
                   nested_reporters);
  });
  const int exit_code = sueve::detail::run_tests(tests, {}, host, reporters);
  EXPECT_EQ(exit_code, 1);
  EXPECT_EQ(
      std::ranges::count(recorder.events(), "failure Failed\nin the reporter"),
      1);
}

bool in_nested_run = false;

TEST(StrictTarget, HasNoCheckInANestedRun) {
  if (!in_nested_run) {
    check();
  }
}

// This test case is in a run, so this run_all() is nested.
int nested_run(bool strict) {
  MemoryHost host;
  in_nested_run = true;
  const int exit_code =
      sueve::run_all({.filter = "StrictTarget.*", .strict = strict}, host);
  in_nested_run = false;
  return exit_code;
}

TEST(StrictTest, ANestedRunHasItsOwnGate) {
  EXPECT_EQ(nested_run(true), 1);
  EXPECT_EQ(nested_run(false), 0);
}

TEST(StrictTest, TheGateOfANestedRunDoesNotChangeTheOuterRun) {
  static int nested_exit_code = -1;
  const Run outer = run(one_test([] {
                          MemoryHost host;
                          nested_exit_code = sueve::run_all(
                              {.filter = "None.*", .strict = true}, host);
                          check();
                        }),
                        {.strict = true});
  EXPECT_EQ(nested_exit_code, 1);
  EXPECT_EQ(outer.exit_code, 0);
}

TEST(StrictTest, TheOuterGateDoesNotJudgeANestedRun) {
  static int nested_exit_code = -1;
  const Run outer = run({make_test("1",
                                   [] {
                                     MemoryHost host;
                                     nested_exit_code = sueve::run_all(
                                         {.filter = "A.2"}, host);
                                     check();
                                   }),
                         make_test("2", do_nothing)},
                        {.filter = "A.1", .strict = true});
  EXPECT_EQ(nested_exit_code, 0);
  EXPECT_EQ(outer.exit_code, 0);
}

}  // namespace
