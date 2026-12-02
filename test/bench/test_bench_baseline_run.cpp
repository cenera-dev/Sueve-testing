#include <algorithm>
#include <array>
#include <cstddef>
#include <limits>
#include <optional>
#include <source_location>
#include <string>
#include <string_view>
#include <vector>

#include "bench/test_bench_baseline_host.hpp"
#include "core/sueve_core_context_impl.hpp"
#include "core/sueve_core_entry_impl.hpp"
#include "core/sueve_core_ndebug.hpp"
#include "core/test_core_empty_registry.hpp"
#include "core/test_core_event_recorder.hpp"
#include "report/sueve_report_environment.hpp"
#include "report/sueve_report_results.hpp"
#include "report/sueve_report_results_output.hpp"
#include "report/sueve_report_results_text.hpp"
#include "sueve/sueve_core_context.hpp"
#include "sueve/sueve_core_entry.hpp"
#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_core_registry.hpp"
#include "sueve/sueve_core_run_config.hpp"
#include "sueve/sueve_core_test_case.hpp"
#include "sueve/sueve_unit.hpp"

// The assertions come after the end of each tested run: in the run, a failed
// assertion would go to the tested context and not to the running test.

namespace {

using sueve::BenchResult;
using sueve::BenchVerdict;
using sueve::Kind;
using sueve::RunConfig;
using sueve::TestCase;
using sueve::detail::RunPlace;
using sueve_test::MemoryHost;
using Lines = std::vector<std::string>;
using Tests = std::vector<TestCase>;

constexpr const char* BASELINE_PATH = "base.json";
constexpr const char* RESULTS_PATH = "out.json";

constexpr const char* EMPTY_PATH_EVENT =
    "error The path of the baseline file is empty.";
constexpr const char* NEEDS_BENCH_EVENT = "error A baseline needs 'bench'.";
constexpr const char* NO_FILE_SYSTEM_EVENT =
    "error The host has no file system for the baseline file.";
constexpr const char* NO_FILE_EVENT =
    "error Cannot read the baseline file 'base.json'. No test cases ran.";
constexpr const char* NO_RESULTS_EVENT =
    "error Cannot write the results file 'out.json'. No test cases ran.";
constexpr const char* OTHER_BUILD_EVENT =
    "warning The baseline has a different compiler, pointer size or NDEBUG. "
    "The benchmarks are not compared.";

BenchResult result_of(double time_ns) {
  return {.iterations = 1,
          .samples_ns = {time_ns},
          .median_ns = time_ns,
          .low_ns = time_ns,
          .high_ns = time_ns,
          .min_ns = time_ns,
          .max_ns = time_ns};
}

void measure_100_ns() { sueve::detail::attach_bench_result(result_of(100)); }

void must_not_run() {
  sueve::report_failure(std::source_location::current(), true, "a test ran");
}

TestCase test_case(Kind kind, std::string_view name, sueve::RunFn body) {
  return {.kind = kind,
          .suite = "A",
          .name = name,
          .location = {},
          .run = body,
          .suite_hooks = {}};
}

TestCase benchmark(std::string_view name = "1",
                   sueve::RunFn body = measure_100_ns) {
  return test_case(Kind::BENCH, name, body);
}

// The file of a run with one benchmark that takes the time.
std::string results_with(double time_ns,
                         std::optional<bool> ndebug = std::nullopt) {
  sueve::detail::RunResults results;
  results.environment = sueve::detail::build_environment(ndebug);
  sueve::detail::StoredResult stored;
  stored.kind = Kind::BENCH;
  stored.suite = "A";
  stored.name = "1";
  stored.bench = result_of(time_ns);
  results.iterations.push_back({.results = {stored}});
  return sueve::detail::results_text(results);
}

// The registry has only these test cases.
class RegisteredTests {
 public:
  explicit RegisteredTests(const Tests& tests) {
    for (const TestCase& test_case : tests) {
      sueve::register_test(test_case);
    }
  }

 private:
  sueve_test::EmptyRegistry _registry;
};

class ResultReporter final : public sueve::Reporter {
 public:
  void on_bench_result(const TestCase& /*test_case*/,
                       const BenchResult& result) override {
    _results.push_back(result);
  }
  const std::vector<BenchResult>& results() const { return _results; }

 private:
  std::vector<BenchResult> _results;
};

struct Run {
  int exit_code = -1;
  Lines events;
  std::vector<BenchResult> results;
};

Run run_on(MemoryHost& host, const Tests& tests, const RunConfig& config,
           RunPlace place = RunPlace::OUTERMOST) {
  const RegisteredTests registered(tests);
  sueve_test::EventRecorder recorder;
  ResultReporter reporter;
  const std::array<sueve::Reporter*, 2> reporters{&recorder, &reporter};
  const int exit_code =
      sueve::detail::run_and_write_results(config, host, reporters, place);
  return {.exit_code = exit_code,
          .events = recorder.events(),
          .results = reporter.results()};
}

RunConfig with_baseline(RunConfig config = {}) {
  config.bench = true;
  config.baseline_path = BASELINE_PATH;
  return config;
}

// One benchmark of 100 ns.
Run run_after(double baseline_ns, const RunConfig& config = with_baseline()) {
  MemoryHost host;
  host.files().set_file(BASELINE_PATH, results_with(baseline_ns));
  return run_on(host, {benchmark()}, config);
}

BenchVerdict verdict_after(double baseline_ns) {
  const Run result = run_after(baseline_ns);
  return result.results.size() == 1 ? result.results[0].verdict
                                    : BenchVerdict::NONE;
}

std::ptrdiff_t count_of(const Run& result, const std::string& event) {
  return std::ranges::count(result.events, event);
}

void expect_stop(const Run& result, const Lines& events) {
  EXPECT_EQ(result.exit_code, 2);
  EXPECT_EQ(result.events, events);
}

bool contains(std::string_view text, std::string_view part) {
  return text.find(part) != std::string_view::npos;
}

// The expected part is written with single quotes.
void expect_json(std::string_view text, std::string part) {
  std::ranges::replace(part, '\'', '"');
  EXPECT_TRUE(contains(text, part)) << part << " is not in " << text;
}

TEST(BenchBaselineRunTest, TheResultEventHasTheComparison) {
  EXPECT_EQ(verdict_after(50), BenchVerdict::REGRESSION);
  EXPECT_EQ(verdict_after(100), BenchVerdict::SAME);
  EXPECT_EQ(verdict_after(200), BenchVerdict::FASTER);
  const Run result = run_after(50);
  ASSERT_EQ(result.results.size(), 1U);
  EXPECT_EQ(result.results[0].baseline_median_ns, 50.0);
  EXPECT_EQ(result.results[0].change, 1.0);
}

TEST(BenchBaselineRunTest, TheThresholdOfTheConfigCounts) {
  const Run same = run_after(50, with_baseline({.bench_threshold = 100}));
  ASSERT_EQ(same.results.size(), 1U);
  EXPECT_EQ(same.results[0].verdict, BenchVerdict::SAME);
}

TEST(BenchBaselineRunTest, AThresholdBelowZeroIsZero) {
  for (const double threshold : {-1.0, -std::numeric_limits<double>::max(),
                                 -std::numeric_limits<double>::infinity()}) {
    const RunConfig config = with_baseline({.bench_threshold = threshold});
    const Run equal = run_after(100, config);
    ASSERT_EQ(equal.results.size(), 1U);
    EXPECT_EQ(equal.results[0].verdict, BenchVerdict::SAME);
    const Run slower = run_after(99, config);
    ASSERT_EQ(slower.results.size(), 1U);
    EXPECT_EQ(slower.results[0].verdict, BenchVerdict::REGRESSION);
  }
}

TEST(BenchBaselineRunTest, AThresholdThatIsNotFiniteIsAnErrorAndNothingRuns) {
  for (const double threshold : {std::numeric_limits<double>::infinity(),
                                 std::numeric_limits<double>::quiet_NaN()}) {
    MemoryHost host;
    expect_stop(run_on(host, {benchmark("1", must_not_run)},
                       with_baseline({.bench_threshold = threshold})),
                {"error The benchmark threshold is not a finite number."});
    EXPECT_TRUE(host.files().calls().empty());
  }
}

TEST(BenchBaselineRunTest, WithoutABaselineThereIsNoVerdict) {
  MemoryHost host;
  const Run result = run_on(host, {benchmark()}, {.bench = true});
  ASSERT_EQ(result.results.size(), 1U);
  EXPECT_EQ(result.results[0].verdict, BenchVerdict::NONE);
  EXPECT_TRUE(host.files().calls().empty());
}

TEST(BenchBaselineRunTest, ARegressionDoesNotFailTheTestOrTheRun) {
  const Run result = run_after(50);
  EXPECT_EQ(result.exit_code, 0);
  EXPECT_EQ(count_of(result, "test_end A.1 PASSED"), 1);
  EXPECT_EQ(count_of(result, "run_end 0"), 1);
}

TEST(BenchBaselineRunTest, TheConsoleShowsTheRegression) {
  MemoryHost host;
  host.files().set_file(BASELINE_PATH, results_with(80));
  run_on(host, {benchmark()}, with_baseline());
  EXPECT_TRUE(
      contains(host.text(),
               "[ RUN      ] A.1\n"
               "[    BENCH ] A.1: median 100 ns [100 ns, 100 ns], 1 x 1\n"
               "[    BENCH ] A.1: regression +25% (baseline median 80 ns)\n"
               "[       OK ] A.1 (0 ms)\n"))
      << host.text();
}

TEST(BenchBaselineRunTest, EachRepeatIsCompared) {
  const Run result = run_after(50, with_baseline({.repeat = 2}));
  ASSERT_EQ(result.results.size(), 2U);
  EXPECT_EQ(result.results[0].verdict, BenchVerdict::REGRESSION);
  EXPECT_EQ(result.results[1].verdict, BenchVerdict::REGRESSION);
}

void measure_and_fail() {
  measure_100_ns();
  must_not_run();
}

TEST(BenchBaselineRunTest, ABenchmarkThatFailsIsNotCompared) {
  MemoryHost host;
  host.files().set_file(BASELINE_PATH, results_with(50));
  const Run result = run_on(host, {benchmark("1", measure_and_fail)},
                            with_baseline({.results_path = RESULTS_PATH}));
  EXPECT_EQ(result.exit_code, 1);
  EXPECT_TRUE(result.results.empty());
  expect_json(host.files().file(RESULTS_PATH), "'payload':null");
}

TEST(BenchBaselineRunTest, TheResultsFileHasTheComparison) {
  MemoryHost host;
  host.files().set_file(BASELINE_PATH, results_with(50));
  run_on(host, {benchmark("1"), benchmark("2")},
         with_baseline({.results_path = RESULTS_PATH}));
  const std::string results = host.files().file(RESULTS_PATH);
  expect_json(results,
              "'baseline':{'median_ns':50,'change':1,'verdict':'regression'}");
  expect_json(results,
              "'baseline':{'median_ns':null,'change':null,'verdict':'new'}");
}

TEST(BenchBaselineRunTest, TheBaselineIsReadBeforeTheResultsAreWritten) {
  MemoryHost host;
  host.files().set_file(BASELINE_PATH, results_with(50));
  const Run result = run_on(host, {benchmark()},
                            with_baseline({.results_path = BASELINE_PATH}));
  EXPECT_EQ(host.files().calls(),
            (Lines{"read base.json", "write base.json", "write base.json"}));
  ASSERT_EQ(result.results.size(), 1U);
  EXPECT_EQ(result.results[0].verdict, BenchVerdict::REGRESSION);
  expect_json(host.files().file(BASELINE_PATH), "'median_ns':100");
}

TEST(BenchBaselineRunTest, AnEmptyPathIsAnErrorAndNothingRuns) {
  MemoryHost host;
  expect_stop(run_on(host, {benchmark("1", must_not_run)},
                     {.bench = true, .baseline_path = ""}),
              {EMPTY_PATH_EVENT});
  EXPECT_TRUE(host.files().calls().empty());
}

TEST(BenchBaselineRunTest, ABaselineNeedsBench) {
  MemoryHost host;
  expect_stop(run_on(host, {benchmark("1", must_not_run)},
                     {.baseline_path = BASELINE_PATH}),
              {NEEDS_BENCH_EVENT});
  EXPECT_TRUE(host.files().calls().empty());
}

TEST(BenchBaselineRunTest, AllErrorsOfTheConfigAreReported) {
  MemoryHost host;
  expect_stop(
      run_on(host, {benchmark("1", must_not_run)}, {.baseline_path = ""}),
      {EMPTY_PATH_EVENT, NEEDS_BENCH_EVENT});
}

TEST(BenchBaselineRunTest, AMissingFileIsAnErrorAndNothingRuns) {
  MemoryHost host;
  expect_stop(run_on(host, {benchmark("1", must_not_run)}, with_baseline()),
              {NO_FILE_EVENT});
}

TEST(BenchBaselineRunTest, ADamagedFileIsAnErrorAndNothingRuns) {
  MemoryHost host;
  host.files().set_file(BASELINE_PATH, "x");
  expect_stop(
      run_on(host, {benchmark("1", must_not_run)}, with_baseline()),
      {"error Cannot use the baseline file 'base.json': invalid JSON at offset "
       "0 (unexpected character). No test cases ran."});
}

TEST(BenchBaselineRunTest, AHostWithoutAFileSystemIsAnErrorAndNothingRuns) {
  MemoryHost host;
  host.remove_file_system();
  expect_stop(run_on(host, {benchmark("1", must_not_run)}, with_baseline()),
              {NO_FILE_SYSTEM_EVENT});
}

TEST(BenchBaselineRunTest, AnErrorOfTheBaselineComesBeforeTheOthers) {
  MemoryHost host;
  host.files().fail_writes();
  expect_stop(
      run_on(host, {benchmark("1", must_not_run)},
             with_baseline({.filter = "None.*", .results_path = RESULTS_PATH})),
      {NO_FILE_EVENT, NO_RESULTS_EVENT,
       "warning No tests matched the filter 'None.*'."});
}

TEST(BenchBaselineRunTest, AnErrorOfTheBaselineIsInTheResultsFile) {
  MemoryHost host;
  run_on(host, {benchmark("1", must_not_run)},
         with_baseline({.results_path = RESULTS_PATH}));
  const std::string results = host.files().file(RESULTS_PATH);
  expect_json(results, "'state':'complete','exit_code':2,");
  expect_json(results, "Cannot read the baseline file");
}

TEST(BenchBaselineRunTest, AListDoesNotReadTheBaseline) {
  MemoryHost host;
  host.remove_file_system();
  const Run result =
      run_on(host, {benchmark()}, with_baseline({.list_tests = true}));
  EXPECT_EQ(result.exit_code, 0);
  EXPECT_EQ(host.text(), "A.1\n");
}

TEST(BenchBaselineRunTest, AListWithAnErrorOfTheConfigIsAnError) {
  MemoryHost host;
  expect_stop(run_on(host, {benchmark()},
                     {.list_tests = true, .baseline_path = BASELINE_PATH}),
              {NEEDS_BENCH_EVENT});
}

TEST(BenchBaselineRunTest, ANestedRunIsCompared) {
  MemoryHost host;
  host.files().set_file(BASELINE_PATH, results_with(50));
  const Run result =
      run_on(host, {benchmark()}, with_baseline(), RunPlace::NESTED);
  ASSERT_EQ(result.results.size(), 1U);
  EXPECT_EQ(result.results[0].verdict, BenchVerdict::REGRESSION);
}

// No benchmark of these tests has a record of NDEBUG.
Run run_after_other_build(const RunConfig& config) {
  MemoryHost host;
  host.files().set_file(BASELINE_PATH, results_with(50, true));
  return run_on(host, {benchmark()}, config);
}

TEST(BenchBaselineRunTest, ADifferentBuildGivesOneWarningAndNoVerdict) {
  const Run result = run_after_other_build(with_baseline({.repeat = 2}));
  EXPECT_EQ(result.exit_code, 0);
  EXPECT_EQ(count_of(result, OTHER_BUILD_EVENT), 1);
  ASSERT_GE(result.events.size(), 2U);
  EXPECT_EQ(result.events[1], OTHER_BUILD_EVENT);
  ASSERT_EQ(result.results.size(), 2U);
  EXPECT_EQ(result.results[0].verdict, BenchVerdict::NONE);
}

TEST(BenchBaselineRunTest, TheSameBuildGivesNoWarning) {
  EXPECT_EQ(count_of(run_after(50), OTHER_BUILD_EVENT), 0);
}

RunConfig with_failing_regression(RunConfig config = {}) {
  config.fail_on_regression = true;
  return with_baseline(config);
}

TEST(BenchBaselineRunTest, WithFailOnRegressionARegressionFailsTheRun) {
  const Run result = run_after(50, with_failing_regression());
  EXPECT_EQ(result.exit_code, 1);
  EXPECT_EQ(count_of(result, "test_end A.1 PASSED"), 1);
  EXPECT_EQ(count_of(result, "run_end 1"), 1);
}

TEST(BenchBaselineRunTest, WithFailOnRegressionTheOtherVerdictsPass) {
  EXPECT_EQ(run_after(100, with_failing_regression()).exit_code, 0);
  EXPECT_EQ(run_after(200, with_failing_regression()).exit_code, 0);
  MemoryHost host;
  host.files().set_file(BASELINE_PATH, results_with(50));
  EXPECT_EQ(
      run_on(host, {benchmark("New")}, with_failing_regression()).exit_code, 0);
}

int measured_runs = 0;

// Slow in the first repeat only.
void measure_slow_then_fast() {
  ++measured_runs;
  sueve::detail::attach_bench_result(result_of(measured_runs == 1 ? 100 : 50));
}

TEST(BenchBaselineRunTest, ARegressionInAnyRepeatFailsTheRun) {
  MemoryHost host;
  host.files().set_file(BASELINE_PATH, results_with(50));
  measured_runs = 0;
  const Run result = run_on(host, {benchmark("1", measure_slow_then_fast)},
                            with_failing_regression({.repeat = 2}));
  EXPECT_EQ(result.exit_code, 1);
  ASSERT_EQ(result.results.size(), 2U);
  EXPECT_EQ(result.results[0].verdict, BenchVerdict::REGRESSION);
  EXPECT_EQ(result.results[1].verdict, BenchVerdict::SAME);
}

TEST(BenchBaselineRunTest, ARegressionDoesNotStopAFailFastRun) {
  MemoryHost host;
  host.files().set_file(BASELINE_PATH, results_with(50));
  const Run result = run_on(host, {benchmark("1"), benchmark("2")},
                            with_failing_regression({.fail_fast = true}));
  EXPECT_EQ(result.exit_code, 1);
  EXPECT_EQ(count_of(result, "test_end A.2 PASSED"), 1);
}

TEST(BenchBaselineRunTest, TheExitCodeOfARegressionIsInTheResultsFile) {
  MemoryHost host;
  host.files().set_file(BASELINE_PATH, results_with(50));
  run_on(host, {benchmark()},
         with_failing_regression({.results_path = RESULTS_PATH}));
  const std::string results = host.files().file(RESULTS_PATH);
  expect_json(results, "'state':'complete','exit_code':1,");
  expect_json(results, "'name':'1','status':'passed'");
}

TEST(BenchBaselineRunTest, FailOnRegressionNeedsBenchAndABaseline) {
  MemoryHost host;
  const Tests tests{benchmark("1", must_not_run)};
  expect_stop(run_on(host, tests, {.bench = true, .fail_on_regression = true}),
              {"error 'fail_on_regression' needs a baseline."});
  expect_stop(
      run_on(host, tests,
             {.fail_on_regression = true, .baseline_path = BASELINE_PATH}),
      {NEEDS_BENCH_EVENT, "error 'fail_on_regression' needs 'bench'."});
  expect_stop(run_on(host, tests, {.fail_on_regression = true}),
              {"error 'fail_on_regression' needs 'bench'.",
               "error 'fail_on_regression' needs a baseline."});
  EXPECT_TRUE(host.files().calls().empty());
}

constexpr const char* ONE_FILE_EVENT =
    "error The results file and the baseline file are the same file.";

TEST(BenchBaselineRunTest, WithFailOnRegressionOneFileIsAnError) {
  MemoryHost host;
  const std::string baseline = results_with(50);
  host.files().set_file(BASELINE_PATH, baseline);
  expect_stop(run_on(host, {benchmark("1", must_not_run)},
                     with_failing_regression({.results_path = BASELINE_PATH})),
              {ONE_FILE_EVENT});
  EXPECT_TRUE(host.files().calls().empty());
  EXPECT_EQ(host.files().file(BASELINE_PATH), baseline);
}

TEST(BenchBaselineRunTest, AnotherErrorDoesNotHideTheErrorOfOneFile) {
  MemoryHost host;
  expect_stop(run_on(host, {benchmark("1", must_not_run)},
                     {.fail_on_regression = true,
                      .results_path = BASELINE_PATH,
                      .baseline_path = BASELINE_PATH}),
              {NEEDS_BENCH_EVENT, "error 'fail_on_regression' needs 'bench'.",
               ONE_FILE_EVENT});
  EXPECT_TRUE(host.files().calls().empty());
}

TEST(BenchBaselineRunTest, TwoEmptyPathsAreNotOneFile) {
  MemoryHost host;
  expect_stop(
      run_on(host, {benchmark("1", must_not_run)},
             {.bench = true,
              .fail_on_regression = true,
              .results_path = "",
              .baseline_path = ""}),
      {EMPTY_PATH_EVENT, "error The path of the results file is empty."});
}

constexpr const char* OTHER_BUILD_ERROR_EVENT =
    "error The baseline has a different compiler, pointer size or NDEBUG. No "
    "test cases ran.";

TEST(BenchBaselineRunTest, WithFailOnRegressionADifferentBuildIsAnError) {
  MemoryHost host;
  host.files().set_file(BASELINE_PATH, results_with(50, true));
  expect_stop(run_on(host, {benchmark("1", must_not_run)},
                     with_failing_regression({.results_path = RESULTS_PATH})),
              {OTHER_BUILD_ERROR_EVENT});
  expect_json(host.files().file(RESULTS_PATH),
              "'state':'complete','exit_code':2,");
}

TEST(BenchBaselineRunTest, WithoutABenchmarkTheBaselineIsNotChecked) {
  const TestCase unit = test_case(Kind::UNIT, "1", must_not_run);
  MemoryHost host;
  host.files().set_file(BASELINE_PATH, results_with(50, true));
  const Run result = run_on(host, {unit}, with_failing_regression());
  EXPECT_EQ(result.exit_code, 3);
  EXPECT_EQ(result.events, Lines{"warning No benchmarks registered."});
}

// The bytes of a run of these benchmarks.
std::string results_of_run(const Tests& tests, const RunConfig& config) {
  MemoryHost host;
  RunConfig with_results = config;
  with_results.results_path = RESULTS_PATH;
  run_on(host, tests, with_results);
  return host.files().file(RESULTS_PATH);
}

void attach_infinite_time() {
  BenchResult result = result_of(100);
  result.max_ns = std::numeric_limits<double>::infinity();
  sueve::detail::attach_bench_result(result);
}

std::vector<std::string> results_without_a_usable_benchmark() {
  return {
      results_of_run({benchmark("1", [] {})}, {}),
      results_of_run({benchmark()}, {.filter = "None.*", .bench = true}),
      results_of_run({benchmark(), benchmark()}, {.bench = true}),
      results_of_run({benchmark("1", attach_infinite_time)}, {.bench = true}),
      results_of_run({}, {.bench = true})};
}

constexpr const char* EMPTY_BASELINE_EVENT =
    "error The baseline file 'base.json' has no benchmarks. No test cases ran.";

TEST(BenchBaselineRunTest, WithFailOnRegressionAnEmptyBaselineIsAnError) {
  for (const std::string& results : results_without_a_usable_benchmark()) {
    MemoryHost host;
    host.files().set_file(BASELINE_PATH, results);
    expect_stop(
        run_on(host, {benchmark("1", must_not_run)}, with_failing_regression()),
        {EMPTY_BASELINE_EVENT});
  }
}

TEST(BenchBaselineRunTest, WithoutFailOnRegressionAnEmptyBaselineIsNoError) {
  for (const std::string& results : results_without_a_usable_benchmark()) {
    MemoryHost host;
    host.files().set_file(BASELINE_PATH, results);
    const Run result = run_on(host, {benchmark()}, with_baseline());
    EXPECT_EQ(result.exit_code, 0);
    ASSERT_EQ(result.results.size(), 1U);
    EXPECT_EQ(result.results[0].verdict, BenchVerdict::NEW);
  }
}

TEST(BenchBaselineRunTest, AnEmptyBaselineOfADifferentBuildHasOneError) {
  std::string results = results_of_run({benchmark("1", [] {})}, {});
  const std::string compiler =
      sueve::detail::build_environment(std::nullopt).compiler;
  results.insert(results.find(compiler), "Other ");
  MemoryHost host;
  host.files().set_file(BASELINE_PATH, results);
  expect_stop(
      run_on(host, {benchmark("1", must_not_run)}, with_failing_regression()),
      {EMPTY_BASELINE_EVENT});
}

TEST(BenchBaselineRunTest, AListWithFailOnRegressionDoesNotCheckTheBuild) {
  MemoryHost host;
  host.files().set_file(BASELINE_PATH, results_with(50, true));
  EXPECT_EQ(
      run_on(host, {benchmark()}, with_failing_regression({.list_tests = true}))
          .exit_code,
      0);
  EXPECT_EQ(host.text(), "A.1\n");
}

TEST(BenchBaselineRunTest, TwoRunningBenchmarksWithOneReplacedNameAreNone) {
  const std::string results =
      results_of_run({benchmark("\xFE")}, {.bench = true});
  MemoryHost host;
  host.files().set_file(BASELINE_PATH, results);
  const Run result =
      run_on(host, {benchmark("\xFE"), benchmark("\xFF")}, with_baseline());
  ASSERT_EQ(result.results.size(), 2U);
  EXPECT_EQ(result.results[0].verdict, BenchVerdict::NONE);
  EXPECT_EQ(result.results[1].verdict, BenchVerdict::NONE);
}

void register_benchmark_with_ndebug() {
  const TestCase test_case = benchmark("BaselineWithNdebug");
  sueve::detail::record_ndebug(test_case, true);
  sueve::register_test(test_case);
}

TEST(BenchBaselineRunTest, TheTestsThatTheFileSystemRegistersCount) {
  MemoryHost host;
  host.files().set_file(BASELINE_PATH, results_with(50, true));
  host.set_on_file_system(register_benchmark_with_ndebug);
  const Run result = run_on(host, {benchmark()}, with_baseline());
  EXPECT_EQ(count_of(result, OTHER_BUILD_EVENT), 0);
  EXPECT_EQ(result.results.size(), 2U);
}

}  // namespace
