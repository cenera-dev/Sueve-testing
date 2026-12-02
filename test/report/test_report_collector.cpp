#include <array>
#include <cstddef>
#include <cstdint>
#include <source_location>
#include <string>
#include <string_view>
#include <vector>

#include "core/sueve_core_context_impl.hpp"
#include "core/sueve_core_runner.hpp"
#include "core/test_core_fake_host.hpp"
#include "report/sueve_report_collector.hpp"
#include "report/sueve_report_results.hpp"
#include "sueve/sueve_core_context.hpp"
#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_core_run_config.hpp"
#include "sueve/sueve_core_test_case.hpp"
#include "sueve/sueve_host.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

using sueve::BenchResult;
using sueve::Kind;
using sueve::PropertyResult;
using sueve::RunConfig;
using sueve::TestCase;
using sueve::TestStatus;
using sueve::detail::MessageLevel;
using sueve::detail::ResultsCollector;
using sueve::detail::RunResults;
using sueve::detail::RunSettings;
using sueve::detail::StoredSkip;
using Tests = std::vector<TestCase>;

constexpr std::uint64_t CASES = 7;

template <typename T>
const T& at(const std::vector<T>& items, std::size_t index) {
  static const T MISSING{};
  EXPECT_LT(index, items.size());
  return index < items.size() ? items[index] : MISSING;
}

void report(std::string_view message, bool fatal = false) {
  sueve::report_failure(std::source_location::current(), fatal,
                        std::string(message));
}

void pass() {}
void fail() { report("failed"); }
void skip() {
  sueve::report_skip(std::source_location::current(), "no window");
}

void advance_timer_of_run() {
  const sueve::detail::CurrentRun& run = *sueve::detail::current_run();
  constexpr std::int64_t first_ns = 1'500;
  constexpr std::int64_t more_ns = 250;
  static_cast<sueve_test::FakeTimer&>(run.host.timer())
      .advance_ns(run.repeat_index == 0 ? first_ns : more_ns);
}

void attach_bench() {
  sueve::detail::attach_bench_result({.iterations = CASES, .samples_ns = {}});
}

void attach_property() {
  sueve::detail::attach_property_result({.cases = CASES, .counterexample = {}});
}

TestCase make_test(std::string_view suite, std::string_view name,
                   sueve::RunFn body) {
  return {.suite = suite,
          .name = name,
          .location = {},
          .run = body,
          .suite_hooks = {}};
}

Tests one_test(sueve::RunFn body, Kind kind = Kind::UNIT) {
  TestCase test_case = make_test("A", "1", body);
  test_case.kind = kind;
  return {test_case};
}

RunResults results_of(const Tests& tests, const RunConfig& config,
                      sueve::Reporter& extra) {
  sueve_test::FakeHost host;
  ResultsCollector collector(config);
  const std::array<sueve::Reporter*, 2> reporters{&collector, &extra};
  sueve::detail::run_tests(tests, config, host, reporters);
  return collector.take();
}

RunResults results_of(const Tests& tests, const RunConfig& config = {}) {
  sueve::Reporter no_action;
  return results_of(tests, config, no_action);
}

void expect_settings(const RunSettings& settings, const RunSettings& expected) {
  EXPECT_EQ(settings.filter, expected.filter);
  EXPECT_EQ(settings.repeat, expected.repeat);
  EXPECT_EQ(settings.shuffle, expected.shuffle);
  EXPECT_EQ(settings.seed, expected.seed);
  EXPECT_EQ(settings.bench, expected.bench);
}

void expect_one_message(const RunResults& results, MessageLevel level,
                        std::string_view text) {
  ASSERT_EQ(results.messages.size(), 1U);
  EXPECT_EQ(results.messages[0].level, level);
  EXPECT_EQ(results.messages[0].text, text);
}

TEST(ResultsCollectorTest, TheSettingsAreThoseOfTheRun) {
  expect_settings(
      results_of(one_test(pass),
                 {.filter = "A.*", .repeat = 2, .shuffle = true, .seed = 7})
          .run,
      {.filter = "A.*", .repeat = 2, .shuffle = true, .seed = 7});
  expect_settings(results_of(one_test(pass, Kind::BENCH), {.bench = true}).run,
                  {.filter = "*", .bench = true});
}

class SeedReporter final : public sueve::Reporter {
 public:
  void on_run_start(const sueve::RunInfo& info) override { _seed = info.seed; }
  std::uint64_t seed() const { return _seed; }

 private:
  std::uint64_t _seed = 0;
};

TEST(ResultsCollectorTest, TheSeedIsTheChosenOne) {
  SeedReporter reporter;
  const RunResults results =
      results_of(one_test(pass), {.shuffle = true}, reporter);
  EXPECT_NE(results.run.seed, 0U);
  EXPECT_EQ(results.run.seed, reporter.seed());
}

TEST(ResultsCollectorTest, ARepeatBelowTheMinimumIsTheMinimum) {
  const RunResults results = results_of(one_test(pass), {.repeat = -1});
  EXPECT_EQ(results.run.repeat, 1);
  EXPECT_EQ(results.iterations.size(), 1U);
}

TEST(ResultsCollectorTest, AnEarlyStopHasTheSettingsOfTheConfig) {
  const RunResults results = results_of({}, {.filter = "A.*",
                                             .repeat = 3,
                                             .shuffle = true,
                                             .seed = 7,
                                             .bench = true});
  expect_settings(results.run, {.filter = "A.*",
                                .repeat = 3,
                                .shuffle = true,
                                .seed = 7,
                                .bench = true});
  EXPECT_TRUE(results.iterations.empty());
}

TEST(ResultsCollectorTest, EachRepeatHasItsNumberAndItsResults) {
  const RunResults results = results_of(
      {make_test("A", "1", pass), make_test("B", "2", fail)}, {.repeat = 2});
  ASSERT_EQ(results.iterations.size(), 2U);
  for (std::size_t index = 0; index < 2; ++index) {
    const sueve::detail::IterationResults& iteration =
        results.iterations[index];
    EXPECT_EQ(iteration.number, static_cast<int>(index) + 1);
    ASSERT_EQ(iteration.results.size(), 2U);
    EXPECT_EQ(iteration.results[0].suite, "A");
    EXPECT_EQ(iteration.results[0].status, TestStatus::PASSED);
    EXPECT_EQ(iteration.results[1].name, "2");
    EXPECT_EQ(iteration.results[1].status, TestStatus::FAILED);
    EXPECT_EQ(at(iteration.results[1].failures, 0).message, "failed");
  }
}

TEST(ResultsCollectorTest, TheDurationsAreNanosecondsOfTheHostTimer) {
  const RunResults results =
      results_of(one_test(advance_timer_of_run), {.repeat = 2});
  ASSERT_EQ(results.iterations.size(), 2U);
  EXPECT_EQ(results.iterations[0].duration_ns, 1'500);
  EXPECT_EQ(at(results.iterations[0].results, 0).duration_ns, 1'500);
  EXPECT_EQ(results.iterations[1].duration_ns, 250);
  EXPECT_EQ(at(results.iterations[1].results, 0).duration_ns, 250);
}

TEST(ResultsCollectorTest, TheDurationOfARepeatIsTheOneOfTheSummary) {
  constexpr std::int64_t duration_ns = 7;
  ResultsCollector collector(RunConfig{});
  collector.on_iteration_start(1, {});
  collector.on_iteration_end(1, {.failed = {},
                                 .skipped = {},
                                 .duration_ms = 9,
                                 .duration_ns = duration_ns});
  EXPECT_EQ(at(collector.take().iterations, 0).duration_ns, duration_ns);
}

TEST(ResultsCollectorTest, TheSkipKeepsItsReason) {
  const RunResults results = results_of(one_test(skip));
  const sueve::detail::StoredResult& result =
      at(at(results.iterations, 0).results, 0);
  EXPECT_EQ(result.skip.value_or(StoredSkip{}).reason, "no window");
}

TEST(ResultsCollectorTest, FailFastKeepsTheSkippedResultsAndOneRepeat) {
  const RunResults results =
      results_of({make_test("A", "1", fail), make_test("A", "2", pass)},
                 {.repeat = 2, .fail_fast = true});
  ASSERT_EQ(results.iterations.size(), 1U);
  EXPECT_EQ(at(results.iterations[0].results, 1).status, TestStatus::SKIPPED);
  EXPECT_EQ(results.run.repeat, 2);
}

TEST(ResultsCollectorTest, TheBenchResultIsThePayload) {
  const RunResults results =
      results_of(one_test(attach_bench, Kind::BENCH), {.bench = true});
  const sueve::detail::StoredResult& result =
      at(at(results.iterations, 0).results, 0);
  EXPECT_FALSE(result.property.has_value());
  EXPECT_EQ(result.bench.value_or(BenchResult{}).iterations, CASES);
}

TEST(ResultsCollectorTest, ThePropertyResultIsThePayload) {
  const RunResults results =
      results_of(one_test(attach_property, Kind::PROPERTY));
  const sueve::detail::StoredResult& result =
      at(at(results.iterations, 0).results, 0);
  EXPECT_FALSE(result.bench.has_value());
  EXPECT_EQ(result.property.value_or(PropertyResult{}).cases, CASES);
}

TEST(ResultsCollectorTest, TheArtifactsStay) {
  const TestCase test_case = make_test("A", "1", pass);
  ResultsCollector collector(RunConfig{});
  collector.on_iteration_start(1, {});
  sueve::TestResult with_artifact;
  with_artifact.test_case = &test_case;
  with_artifact.artifacts = {{.path = "a.png", .label = "A"}};
  collector.on_test_end(with_artifact);
  const RunResults results = collector.take();
  const sueve::detail::StoredResult& result =
      at(at(results.iterations, 0).results, 0);
  ASSERT_EQ(result.artifacts.size(), 1U);
  EXPECT_EQ(result.artifacts[0].path, "a.png");
  EXPECT_EQ(result.artifacts[0].label, "A");
}

TEST(ResultsCollectorTest, AFailureOfASuiteHookIsARunLevelFailure) {
  TestCase test_case = make_test("A", "1", pass);
  test_case.suite_hooks.tear_down = [] { report("in the hook", true); };
  const RunResults results = results_of({test_case});
  EXPECT_TRUE(at(at(results.iterations, 0).results, 0).failures.empty());
  ASSERT_EQ(results.run_level_failures.size(), 1U);
  EXPECT_EQ(results.run_level_failures[0].message, "in the hook");
  EXPECT_TRUE(results.run_level_failures[0].fatal);
  EXPECT_GT(results.run_level_failures[0].line, 0U);
}

class RunEndFailureReporter final : public sueve::Reporter {
 public:
  void on_run_end(const sueve::RunSummary& /*summary*/) override {
    report("in on_run_end");
  }
};

TEST(ResultsCollectorTest, AFailureAfterTheLastRepeatIsARunLevelFailure) {
  RunEndFailureReporter reporter;
  const RunResults results = results_of(one_test(pass), {}, reporter);
  EXPECT_EQ(at(results.run_level_failures, 0).message, "in on_run_end");
}

TEST(ResultsCollectorTest, AWarningIsAMessage) {
  expect_one_message(results_of(one_test(pass), {.filter = "None.*"}),
                     MessageLevel::WARNING,
                     "No tests matched the filter 'None.*'.");
}

TEST(ResultsCollectorTest, AnErrorIsAMessage) {
  expect_one_message(
      results_of({make_test("A", "1", pass), make_test("A", "1", pass)}),
      MessageLevel::FAILURE,
      "The test name 'A.1' is registered more than once.");
}

}  // namespace
