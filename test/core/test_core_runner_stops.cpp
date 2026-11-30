#include <array>
#include <list>
#include <source_location>
#include <string>
#include <string_view>
#include <vector>

#include "core/sueve_core_config.hpp"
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
using sueve::TestCase;
using Lines = std::vector<std::string>;
using Tests = std::vector<TestCase>;

constexpr const char* INVALID_FILTER_EVENT =
    "error invalid value 'a-b-c' for the filter: expected a filter with at "
    "most one '-'";
constexpr const char* DUPLICATE_EVENT =
    "error The test name 'A.1' is registered more than once.";
constexpr const char* NO_TESTS_EVENT =
    "warning No tests registered. Check that the test sources are linked into "
    "this executable.";
constexpr const char* NO_BENCHMARKS_EVENT = "warning No benchmarks registered.";
constexpr const char* NO_MATCH_EVENT =
    "warning No tests matched the filter 'None.*'.";

void report(std::string_view message) {
  sueve::report_failure(std::source_location::current(), false,
                        std::string(message));
}

class MessageFailureReporter final : public sueve::Reporter {
 public:
  void on_warning(std::string_view /*text*/) override {
    report("in on_warning");
  }
  void on_error(std::string_view /*text*/) override { report("in on_error"); }
};

class RunStartReporter final : public sueve::Reporter {
 public:
  explicit RunStartReporter(void (*action)()) : _action(action) {}
  void on_run_start(const sueve::RunInfo& /*info*/) override { _action(); }

 private:
  void (*_action)();
};

class FailingSink final : public sueve::OutputSink {
 public:
  void write(std::string_view /*text*/) override { report("in the sink"); }
};

class FailingSinkHost final : public sueve::Host {
 public:
  sueve::OutputSink& output() override { return _sink; }
  sueve::Timer& timer() override { return _timer; }

 private:
  FailingSink _sink;
  sueve_test::FakeTimer _timer;
};

struct Run {
  int exit_code = -1;
  Lines events;
  std::string output;
};

Run run(const Tests& tests, const RunConfig& config, sueve::Reporter& extra) {
  sueve_test::FakeHost host;
  sueve_test::EventRecorder recorder;
  const std::array<sueve::Reporter*, 2> reporters{&recorder, &extra};
  const int exit_code =
      sueve::detail::run_tests(tests, config, host, reporters);
  return Run{.exit_code = exit_code,
             .events = recorder.events(),
             .output = host.text()};
}

Run run(const Tests& tests, const RunConfig& config = {}) {
  sueve::Reporter no_action;
  return run(tests, config, no_action);
}

Run run_with_failing_reporter(const Tests& tests, const RunConfig& config) {
  MessageFailureReporter failing_reporter;
  return run(tests, config, failing_reporter);
}

void pass() {}
void must_not_run() { report("a test ran"); }

TestCase make_test(std::string_view suite, std::string_view name,
                   sueve::RunFn body = must_not_run) {
  return TestCase{.suite = suite, .name = name, .run = body};
}

TestCase make_fixture_test(std::string_view suite, std::string_view name,
                           const void* fixture_id) {
  TestCase test_case = make_test(suite, name, pass);
  test_case.fixture_id = fixture_id;
  return test_case;
}

Tests one_test() { return {make_test("A", "1")}; }
Tests passing_test() { return {make_test("A", "1", pass)}; }
Tests duplicate_tests() { return {make_test("A", "1"), make_test("A", "1")}; }

RunConfig invalid_filter() { return {.filter = "a-b-c"}; }
RunConfig no_match() { return {.filter = "None.*"}; }

RunConfig listed(RunConfig config = {}) {
  config.list_tests = true;
  return config;
}

struct StopRuns {
  Run invalid_filter;
  Run registration_errors;
  Run no_tests;
  Run no_match;
};

using RunStep = Run (*)(const Tests&, const RunConfig&);

StopRuns run_each_stop(RunStep run_step) {
  return StopRuns{
      .invalid_filter = run_step(one_test(), invalid_filter()),
      .registration_errors = run_step(duplicate_tests(), RunConfig{}),
      .no_tests = run_step({}, RunConfig{}),
      .no_match = run_step(one_test(), no_match())};
}

Run run_after_static_failure(const Tests& tests, const RunConfig& config) {
  report("before the run");
  return run(tests, config);
}

Run next_run_after_failing_reporter(const Tests& tests,
                                    const RunConfig& config) {
  run_with_failing_reporter(tests, config);
  return run(passing_test());
}

Run run_listed(const Tests& tests, const RunConfig& config) {
  return run(tests, listed(config));
}

Run next_run_after_listing_with_failing_reporter(const Tests& tests,
                                                 const RunConfig& config) {
  return next_run_after_failing_reporter(tests, listed(config));
}

struct ListRuns {
  StopRuns stops;
  Run list;
  Run next;
};

ListRuns run_lists_after_static_failure() {
  report("before the list");
  return ListRuns{.stops = run_each_stop(run_listed),
                  .list = run_listed(one_test(), RunConfig{}),
                  .next = run(passing_test())};
}

int list_with_failing_sink() {
  FailingSinkHost host;
  return sueve::detail::run_tests(one_test(), listed(), host, {});
}

struct FailingSinkRuns {
  int list_exit_code = -1;
  Run next;
};

FailingSinkRuns run_after_failing_sink() {
  const int list_exit_code = list_with_failing_sink();
  return FailingSinkRuns{.list_exit_code = list_exit_code,
                         .next = run(passing_test())};
}

class EarlierFailureRecorder final : public sueve::Reporter {
 public:
  void on_run_level_failure(const sueve::Failure& failure) override {
    _failures.push_back(failure);
  }

  const std::list<sueve::Failure>& failures() const { return _failures; }

 private:
  std::list<sueve::Failure> _failures;
};

struct RunsBeforeMain {
  StopRuns after_static_failure;
  StopRuns after_failing_reporter;
  StopRuns after_listing_with_failing_reporter;
  ListRuns lists;
  FailingSinkRuns failing_sink;
  Run normal_after_static_failure;
};

// The test executable is a run, so a run in a test case is nested. Only a run
// before main() can get the failures from static initialization. The earlier
// failures of other files are put back for the run of the test executable.
RunsBeforeMain make_runs_before_main() {
  EarlierFailureRecorder earlier;
  const std::array<sueve::Reporter*, 1> reporters{&earlier};
  sueve::detail::send_run_level_failures(reporters);
  RunsBeforeMain runs{
      .after_static_failure = run_each_stop(run_after_static_failure),
      .after_failing_reporter = run_each_stop(next_run_after_failing_reporter),
      .after_listing_with_failing_reporter =
          run_each_stop(next_run_after_listing_with_failing_reporter),
      .lists = run_lists_after_static_failure(),
      .failing_sink = run_after_failing_sink(),
      .normal_after_static_failure =
          run_after_static_failure(passing_test(), RunConfig{})};
  sueve::detail::record_failures(earlier.failures());
  return runs;
}

const RunsBeforeMain& runs_before_main() {
  static const RunsBeforeMain RUNS = make_runs_before_main();
  return RUNS;
}

#ifdef SUEVE_HAS_EXCEPTIONS

// An exception before main() would end the process before it shows a test.
bool run_before_main() noexcept {
  try {
    runs_before_main();
    return true;
  } catch (...) {
    return false;
  }
}

#else

bool run_before_main() noexcept {
  runs_before_main();
  return true;
}

#endif

const bool RAN_BEFORE_MAIN = run_before_main();

Lines passing_run_events() {
  return {"run_start 1",         "iteration_start 1",
          "suite_start A",       "test_start A.1",
          "test_end A.1 PASSED", "suite_end A",
          "iteration_end 1",     "run_end 0"};
}

Lines run_events_with_earlier_failure(const std::string& message) {
  return {"run_start 1",       "run_level_failure " + message,
          "iteration_start 1", "suite_start A",
          "test_start A.1",    "test_end A.1 PASSED",
          "suite_end A",       "iteration_end 1",
          "run_end 1"};
}

TEST(RunnerStopsTest, TheRunsBeforeMainEndWithoutAnException) {
  EXPECT_TRUE(RAN_BEFORE_MAIN);
}

TEST(RunnerStopsTest, AnInvalidFilterIsAUsageError) {
  const Run result = run(one_test(), invalid_filter());
  EXPECT_EQ(result.exit_code, 2);
  EXPECT_EQ(result.events, Lines{INVALID_FILTER_EVENT});
}

TEST(RunnerStopsTest, TheInvalidFilterComesBeforeTheOtherStops) {
  const std::vector<Run> results{run({}, invalid_filter()),
                                 run(duplicate_tests(), invalid_filter()),
                                 run(one_test(), listed(invalid_filter()))};
  for (const Run& result : results) {
    EXPECT_EQ(result.exit_code, 2);
    EXPECT_EQ(result.events, Lines{INVALID_FILTER_EVENT});
    EXPECT_EQ(result.output, "");
  }
}

TEST(RunnerStopsTest, EachDuplicateNameIsOneError) {
  const Run result =
      run({make_test("A", "1"), make_test("B", "1"), make_test("A", "2"),
           make_test("B", "1"), make_test("A", "1"), make_test("A", "1")});
  EXPECT_EQ(result.exit_code, 2);
  EXPECT_EQ(result.events,
            (Lines{"error The test name 'B.1' is registered more than once.",
                   DUPLICATE_EVENT}));
}

TEST(RunnerStopsTest, EachSuiteWithMoreThanOneBaseClassIsOneError) {
  const int first = 0;
  const int second = 0;
  const Run result = run({make_fixture_test("A", "1", &first),
                          make_fixture_test("B", "1", &first),
                          make_fixture_test("A", "2", &second),
                          make_fixture_test("A", "3", &second),
                          make_fixture_test("B", "2", nullptr)});
  EXPECT_EQ(result.exit_code, 2);
  EXPECT_EQ(result.events,
            (Lines{"error The test suite 'A' uses more than one base class.",
                   "error The test suite 'B' uses more than one base class."}));
}

TEST(RunnerStopsTest, TwoSuitesCanHaveDifferentBaseClasses) {
  const int first = 0;
  const int second = 0;
  EXPECT_EQ(run({make_fixture_test("A", "1", &first),
                 make_fixture_test("A", "2", &first),
                 make_fixture_test("B", "1", &second)})
                .exit_code,
            0);
}

TEST(RunnerStopsTest, EachNullRunFunctionIsOneError) {
  const Run result = run({make_test("A", "1", nullptr), make_test("A", "2"),
                          make_test("A", "3", nullptr)});
  EXPECT_EQ(result.exit_code, 2);
  EXPECT_EQ(result.events,
            (Lines{"error The test 'A.1' has no run function.",
                   "error The test 'A.3' has no run function."}));
}

TEST(RunnerStopsTest, TheRegistrationErrorsHaveAFixedOrder) {
  const int fixture = 0;
  const Run result =
      run({make_test("A", "0", nullptr), make_fixture_test("B", "1", &fixture),
           make_test("B", "2"), make_test("A", "1"), make_test("A", "1")});
  EXPECT_EQ(result.events,
            (Lines{DUPLICATE_EVENT,
                   "error The test suite 'B' uses more than one base class.",
                   "error The test 'A.0' has no run function."}));
}

TEST(RunnerStopsTest, TheRegistrationErrorsComeBeforeTheFilterAndTheList) {
  const std::vector<Run> results{run(duplicate_tests(), no_match()),
                                 run(duplicate_tests(), listed())};
  for (const Run& result : results) {
    EXPECT_EQ(result.exit_code, 2);
    EXPECT_EQ(result.events, Lines{DUPLICATE_EVENT});
    EXPECT_EQ(result.output, "");
  }
}

TEST(RunnerStopsTest, NoTestsIsAWarningAndExitCodeThree) {
  const std::vector<Run> results{run({}), run({}, no_match()),
                                 run({}, listed())};
  for (const Run& result : results) {
    EXPECT_EQ(result.exit_code, 3);
    EXPECT_EQ(result.events, Lines{NO_TESTS_EVENT});
    EXPECT_EQ(result.output, "");
  }
}

TestCase make_kind(sueve::Kind kind, std::string_view name) {
  TestCase test_case = make_test("A", name);
  test_case.kind = kind;
  return test_case;
}

RunConfig with_bench(RunConfig config = {}) {
  config.bench = true;
  return config;
}

TEST(RunnerStopsTest, NoBenchmarkIsAWarningAndExitCodeThreeWithBench) {
  const Tests tests{make_kind(sueve::Kind::UNIT, "1"),
                    make_kind(sueve::Kind::PROPERTY, "2")};
  const std::vector<Run> results{run(tests, with_bench()),
                                 run(tests, with_bench(no_match()))};
  for (const Run& result : results) {
    EXPECT_EQ(result.exit_code, 3);
    EXPECT_EQ(result.events, Lines{NO_BENCHMARKS_EVENT});
    EXPECT_EQ(result.output, "");
  }
}

TEST(RunnerStopsTest, TheOtherStopsComeBeforeNoBenchmark) {
  EXPECT_EQ(run(one_test(), with_bench(invalid_filter())).events,
            Lines{INVALID_FILTER_EVENT});
  EXPECT_EQ(run(duplicate_tests(), with_bench()).events,
            Lines{DUPLICATE_EVENT});
  EXPECT_EQ(run({}, with_bench()).events, Lines{NO_TESTS_EVENT});
}

TEST(RunnerStopsTest, AListWithoutABenchmarkIsEmptyWithBench) {
  const Run result = run(one_test(), listed(with_bench()));
  EXPECT_EQ(result.exit_code, 0);
  EXPECT_EQ(result.events, Lines{});
  EXPECT_EQ(result.output, "");
}

TEST(RunnerStopsTest, ABenchmarkWithoutAMatchIsNoMatch) {
  const Run result =
      run({make_kind(sueve::Kind::BENCH, "1")}, with_bench(no_match()));
  EXPECT_EQ(result.exit_code, 0);
  EXPECT_EQ(result.events, Lines{NO_MATCH_EVENT});
}

TEST(RunnerStopsTest, NoMatchIsAWarningAndExitCodeZero) {
  const Run result = run(one_test(), no_match());
  EXPECT_EQ(result.exit_code, 0);
  EXPECT_EQ(result.events, Lines{NO_MATCH_EVENT});
  EXPECT_EQ(result.output, "");
}

TEST(RunnerStopsTest, AListWithoutAMatchWritesNothing) {
  const Run result = run(one_test(), listed(no_match()));
  EXPECT_EQ(result.exit_code, 0);
  EXPECT_EQ(result.events, Lines{});
  EXPECT_EQ(result.output, "");
}

TEST(RunnerStopsTest, AStaticFailureComesBeforeTheMessageOfEachStop) {
  const std::string failure = "run_level_failure before the run";
  const StopRuns& runs = runs_before_main().after_static_failure;
  EXPECT_EQ(runs.invalid_filter.events, (Lines{failure, INVALID_FILTER_EVENT}));
  EXPECT_EQ(runs.registration_errors.events, (Lines{failure, DUPLICATE_EVENT}));
  EXPECT_EQ(runs.no_tests.events, (Lines{failure, NO_TESTS_EVENT}));
  EXPECT_EQ(runs.no_match.events, (Lines{failure, NO_MATCH_EVENT}));
}

TEST(RunnerStopsTest, AStaticFailureChangesOnlyTheExitCodeOfNoMatch) {
  const StopRuns& runs = runs_before_main().after_static_failure;
  EXPECT_EQ(runs.invalid_filter.exit_code, 2);
  EXPECT_EQ(runs.registration_errors.exit_code, 2);
  EXPECT_EQ(runs.no_tests.exit_code, 3);
  EXPECT_EQ(runs.no_match.exit_code, 1);
}

TEST(RunnerStopsTest, AStaticFailureComesAfterRunStartAndFailsTheRun) {
  const Run& result = runs_before_main().normal_after_static_failure;
  EXPECT_EQ(result.exit_code, 1);
  EXPECT_EQ(result.events, run_events_with_earlier_failure("before the run"));
}

TEST(RunnerStopsTest, AListSendsNoStaticFailure) {
  const ListRuns& runs = runs_before_main().lists;
  EXPECT_EQ(runs.stops.invalid_filter.events, Lines{INVALID_FILTER_EVENT});
  EXPECT_EQ(runs.stops.registration_errors.events, Lines{DUPLICATE_EVENT});
  EXPECT_EQ(runs.stops.no_tests.events, Lines{NO_TESTS_EVENT});
  EXPECT_EQ(runs.stops.no_match.events, Lines{});
  EXPECT_EQ(runs.list.events, Lines{});
}

TEST(RunnerStopsTest, AStaticFailureDoesNotChangeTheExitCodesOfAList) {
  const ListRuns& runs = runs_before_main().lists;
  EXPECT_EQ(runs.stops.invalid_filter.exit_code, 2);
  EXPECT_EQ(runs.stops.registration_errors.exit_code, 2);
  EXPECT_EQ(runs.stops.no_tests.exit_code, 3);
  EXPECT_EQ(runs.stops.no_match.exit_code, 0);
  EXPECT_EQ(runs.list.exit_code, 0);
}

TEST(RunnerStopsTest, AListWritesTheNamesAlsoWithAStaticFailure) {
  const ListRuns& runs = runs_before_main().lists;
  EXPECT_EQ(runs.stops.no_match.output, "");
  EXPECT_EQ(runs.list.output, "A.1\n");
}

TEST(RunnerStopsTest, AListKeepsTheStaticFailureForTheNextRun) {
  EXPECT_EQ(runs_before_main().lists.next.exit_code, 1);
  EXPECT_EQ(runs_before_main().lists.next.events,
            run_events_with_earlier_failure("before the list"));
}

StopRuns nested_stops;

void run_each_stop_with_failing_reporter() {
  nested_stops = run_each_stop(run_with_failing_reporter);
}

// The failures of the stops would fail the test case that starts them, so
// they run in a test case of their own run.
Run run_nested_stops() {
  nested_stops = {};
  return run({make_test("A", "1", run_each_stop_with_failing_reporter)});
}

TEST(RunnerStopsTest, AReporterFailureComesAfterTheMessageOfEachStop) {
  const std::string in_error = "run_level_failure in on_error";
  const std::string in_warning = "run_level_failure in on_warning";
  run_nested_stops();
  EXPECT_EQ(nested_stops.invalid_filter.events,
            (Lines{INVALID_FILTER_EVENT, in_error}));
  EXPECT_EQ(nested_stops.registration_errors.events,
            (Lines{DUPLICATE_EVENT, in_error}));
  EXPECT_EQ(nested_stops.no_tests.events, (Lines{NO_TESTS_EVENT, in_warning}));
  EXPECT_EQ(nested_stops.no_match.events, (Lines{NO_MATCH_EVENT, in_warning}));
}

TEST(RunnerStopsTest, AReporterFailureChangesOnlyTheExitCodeOfNoMatch) {
  run_nested_stops();
  EXPECT_EQ(nested_stops.invalid_filter.exit_code, 2);
  EXPECT_EQ(nested_stops.registration_errors.exit_code, 2);
  EXPECT_EQ(nested_stops.no_tests.exit_code, 3);
  EXPECT_EQ(nested_stops.no_match.exit_code, 1);
}

TEST(RunnerStopsTest, TheOuterTestGetsTheReporterFailureOfEachStopOneTime) {
  const Run outer = run_nested_stops();
  EXPECT_EQ(outer.exit_code, 1);
  EXPECT_EQ(outer.events,
            (Lines{"run_start 1", "iteration_start 1", "suite_start A",
                   "test_start A.1", "failure in on_error",
                   "failure in on_error", "failure in on_warning",
                   "failure in on_warning", "test_end A.1 FAILED",
                   "suite_end A", "iteration_end 1", "run_end 1"}));
}

Run nested_errors;

void run_errors_with_failing_reporter() {
  nested_errors = run_with_failing_reporter(
      {make_test("A", "1", nullptr), make_test("A", "2", nullptr)}, {});
}

TEST(RunnerStopsTest, AReporterFailureFollowsTheErrorThatCausesIt) {
  nested_errors = {};
  run({make_test("Outer", "1", run_errors_with_failing_reporter)});
  EXPECT_EQ(nested_errors.exit_code, 2);
  EXPECT_EQ(nested_errors.events,
            (Lines{"error The test 'A.1' has no run function.",
                   "run_level_failure in on_error",
                   "error The test 'A.2' has no run function.",
                   "run_level_failure in on_error"}));
}

TEST(RunnerStopsTest, AReporterFailureDoesNotGoToTheNextRun) {
  const StopRuns& next = runs_before_main().after_failing_reporter;
  EXPECT_EQ(next.invalid_filter.events, passing_run_events());
  EXPECT_EQ(next.registration_errors.events, passing_run_events());
  EXPECT_EQ(next.no_tests.events, passing_run_events());
  EXPECT_EQ(next.no_match.events, passing_run_events());
}

TEST(RunnerStopsTest, AReporterFailureOfAListDoesNotGoToTheNextRun) {
  const StopRuns& next = runs_before_main().after_listing_with_failing_reporter;
  EXPECT_EQ(next.invalid_filter.events, passing_run_events());
  EXPECT_EQ(next.registration_errors.events, passing_run_events());
  EXPECT_EQ(next.no_tests.events, passing_run_events());
}

TEST(RunnerStopsTest, AListFailureThatIsNotNestedGoesToTheNextRun) {
  EXPECT_EQ(runs_before_main().failing_sink.list_exit_code, 0);
  EXPECT_EQ(runs_before_main().failing_sink.next.exit_code, 1);
  EXPECT_EQ(runs_before_main().failing_sink.next.events,
            run_events_with_earlier_failure("in the sink"));
}

int list_exit_code = -1;

void list_in_outer_context() { list_exit_code = list_with_failing_sink(); }

TEST(RunnerStopsTest, AListFailureGoesToTheOuterTest) {
  list_exit_code = -1;
  const Run outer = run({make_test("A", "1", list_in_outer_context)});
  EXPECT_EQ(list_exit_code, 0);
  EXPECT_EQ(
      outer.events,
      (Lines{"run_start 1", "iteration_start 1", "suite_start A",
             "test_start A.1", "failure in the sink", "test_end A.1 FAILED",
             "suite_end A", "iteration_end 1", "run_end 1"}));
}

TEST(RunnerStopsTest, AListFailureGoesToTheOuterSuiteScope) {
  TestCase test_case = make_test("A", "1", pass);
  test_case.suite_hooks.set_up = list_in_outer_context;
  EXPECT_EQ(run({test_case}).events,
            (Lines{"run_start 1", "iteration_start 1", "suite_start A",
                   "run_level_failure in the sink", "test_start A.1",
                   "test_end A.1 PASSED", "suite_end A", "iteration_end 1",
                   "run_end 1"}));
}

TEST(RunnerStopsTest, AListFailureGoesToTheOuterRunLevel) {
  RunStartReporter listing(list_in_outer_context);
  EXPECT_EQ(run(passing_test(), {}, listing).events,
            run_events_with_earlier_failure("in the sink"));
}

RunConfig* callers_config = nullptr;

void change_callers_config() {
  *callers_config = RunConfig{.filter = "None.*",
                              .repeat = 5,
                              .shuffle = true,
                              .seed = 7,
                              .fail_fast = true,
                              .list_tests = true};
}

void change_callers_config_and_fail() {
  change_callers_config();
  report("planted");
}

TEST(RunnerStopsTest, ATestCannotChangeTheConfigOfItsRun) {
  RunConfig config{.repeat = 2};
  callers_config = &config;
  const Run result = run({make_test("A", "1", change_callers_config_and_fail),
                          make_test("A", "2", pass)},
                         config);
  callers_config = nullptr;
  EXPECT_EQ(config.repeat, 5);
  EXPECT_EQ(result.events, (Lines{"run_start 2",         "iteration_start 1",
                                  "suite_start A",       "test_start A.1",
                                  "failure planted",     "test_end A.1 FAILED",
                                  "test_start A.2",      "test_end A.2 PASSED",
                                  "suite_end A",         "iteration_end 1",
                                  "iteration_start 2",   "suite_start A",
                                  "test_start A.1",      "failure planted",
                                  "test_end A.1 FAILED", "test_start A.2",
                                  "test_end A.2 PASSED", "suite_end A",
                                  "iteration_end 2",     "run_end 1"}));
}

TEST(RunnerStopsTest, AReporterCannotChangeTheConfigOfTheRun) {
  RunConfig config;
  callers_config = &config;
  RunStartReporter changing(change_callers_config);
  const Run result = run({make_test("A", "1", pass), make_test("A", "2", pass)},
                         config, changing);
  callers_config = nullptr;
  EXPECT_EQ(config.repeat, 5);
  EXPECT_EQ(result.events,
            (Lines{"run_start 2", "iteration_start 1", "suite_start A",
                   "test_start A.1", "test_end A.1 PASSED", "test_start A.2",
                   "test_end A.2 PASSED", "suite_end A", "iteration_end 1",
                   "run_end 0"}));
}

}  // namespace
