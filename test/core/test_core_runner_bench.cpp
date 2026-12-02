#include <algorithm>
#include <array>
#include <cstddef>
#include <source_location>
#include <string>
#include <string_view>
#include <vector>

#include "core/sueve_core_context_impl.hpp"
#include "core/sueve_core_ndebug.hpp"
#include "core/sueve_core_runner.hpp"
#include "core/test_core_event_recorder.hpp"
#include "core/test_core_fake_host.hpp"
#include "sueve/sueve_core_context.hpp"
#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_core_run_config.hpp"
#include "sueve/sueve_core_test_case.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

using sueve::Kind;
using sueve::RunConfig;
using sueve::TestCase;
using Lines = std::vector<std::string>;

struct Run {
  int exit_code = -1;
  Lines events;
  std::string output;
};

Run run(const std::vector<TestCase>& tests, const RunConfig& config,
        sueve::Reporter* extra = nullptr) {
  sueve_test::FakeHost host;
  sueve_test::EventRecorder recorder;
  sueve::Reporter no_action;
  const std::array<sueve::Reporter*, 2> reporters{
      &recorder, extra == nullptr ? &no_action : extra};
  const int exit_code =
      sueve::detail::run_tests(tests, config, host, reporters);
  return {.exit_code = exit_code,
          .events = recorder.events(),
          .output = host.text()};
}

TestCase make_test(Kind kind, std::string_view suite, std::string_view name,
                   sueve::RunFn body) {
  return {.kind = kind,
          .suite = suite,
          .name = name,
          .location = {},
          .run = body,
          .suite_hooks = {}};
}

void pass() {}

std::vector<TestCase> one_test_of_each_kind() {
  return {make_test(Kind::UNIT, "Unit", "1", pass),
          make_test(Kind::BENCH, "Mixed", "1", pass),
          make_test(Kind::UNIT, "Mixed", "2", pass),
          make_test(Kind::PROPERTY, "Other", "1", pass),
          make_test(Kind::CHAOS, "Other", "2", pass),
          make_test(Kind::FUZZ, "Other", "3", pass),
          make_test(Kind::IMAGE, "Other", "4", pass),
          make_test(Kind::BENCH, "Bench", "1", pass)};
}

TEST(RunnerBenchTest, BenchRunsOnlyTheBenchmarks) {
  const Run result = run(one_test_of_each_kind(), {.bench = true});
  EXPECT_EQ(result.exit_code, 0);
  EXPECT_EQ(result.events,
            (Lines{"run_start 2", "iteration_start 1", "suite_start Mixed",
                   "test_start Mixed.1", "test_end Mixed.1 PASSED",
                   "suite_end Mixed", "suite_start Bench", "test_start Bench.1",
                   "test_end Bench.1 PASSED", "suite_end Bench",
                   "iteration_end 1", "run_end 0"}));
}

TEST(RunnerBenchTest, BenchAndTheFilterSelectTogether) {
  const RunConfig config{
      .filter = "*.1-Bench.*", .list_tests = true, .bench = true};
  EXPECT_EQ(run(one_test_of_each_kind(), config).output, "Mixed.1\n");
}

TEST(RunnerBenchTest, AListHasTheTestsThatTheSameFlagsRun) {
  EXPECT_EQ(
      run(one_test_of_each_kind(), {.list_tests = true, .bench = true}).output,
      "Mixed.1\nBench.1\n");
  EXPECT_EQ(run(one_test_of_each_kind(), {.list_tests = true}).output,
            "Unit.1\nMixed.1\nMixed.2\nOther.1\nOther.2\nOther.3\nOther.4\n"
            "Bench.1\n");
}

void attach_result() {
  sueve::detail::attach_bench_result({.iterations = 4, .samples_ns = {1.5}});
}

void fail() {
  sueve::report_failure(std::source_location::current(), true, "planted");
}

std::vector<TestCase> one_benchmark(sueve::RunFn body) {
  return {make_test(Kind::BENCH, "Bench", "1", body)};
}

Lines events_of_one(const Lines& events_of_body, const std::string& status,
                    const std::string& exit_code) {
  Lines events{"run_start 1", "iteration_start 1", "suite_start Bench",
               "test_start Bench.1"};
  events.insert(events.end(), events_of_body.begin(), events_of_body.end());
  const Lines end{"test_end Bench.1 " + status, "suite_end Bench",
                  "iteration_end 1", "run_end " + exit_code};
  events.insert(events.end(), end.begin(), end.end());
  return events;
}

TEST(RunnerBenchTest, TheResultComesBeforeTheEndOfTheTest) {
  EXPECT_EQ(run(one_benchmark(attach_result), {.bench = true}).events,
            events_of_one({"bench_result Bench.1 4"}, "PASSED", "0"));
}

TEST(RunnerBenchTest, EachRepeatSendsItsResult) {
  const Run result =
      run(one_benchmark(attach_result), {.repeat = 2, .bench = true});
  EXPECT_EQ(std::ranges::count(result.events, "bench_result Bench.1 4"), 2);
}

TEST(RunnerBenchTest, WithoutBenchThereIsNoResultEvent) {
  EXPECT_EQ(run(one_benchmark(attach_result), {}).events,
            events_of_one({}, "PASSED", "0"));
}

TEST(RunnerBenchTest, ABenchmarkWithoutAResultSendsNoResultEvent) {
  EXPECT_EQ(run(one_benchmark(fail), {.bench = true}).events,
            events_of_one({"fatal_failure planted"}, "FAILED", "1"));
}

TEST(RunnerBenchTest, AResultOfABenchmarkThatFailsLaterIsNotKept) {
  EXPECT_EQ(run(one_benchmark([] {
                  attach_result();
                  fail();
                }),
                {.bench = true})
                .events,
            events_of_one({"fatal_failure planted"}, "FAILED", "1"));
}

TEST(RunnerBenchTest, AResultOfABenchmarkThatSkipsLaterIsNotKept) {
  EXPECT_EQ(run(one_benchmark([] {
                  attach_result();
                  SKIP("planted");
                }),
                {.bench = true})
                .events,
            events_of_one({}, "SKIPPED", "0"));
}

constexpr const char* NDEBUG_EVENT =
    "warning A benchmark is built without NDEBUG: its times can be longer than "
    "in a release build.";

std::vector<TestCase> benchmarks_with_records() {
  const std::vector<TestCase> tests{
      make_test(Kind::BENCH, "RunnerBenchRecord", "Yes", pass),
      make_test(Kind::BENCH, "RunnerBenchRecord", "No", pass),
      make_test(Kind::BENCH, "RunnerBenchRecord", "NoToo", pass)};
  sueve::detail::record_ndebug(tests[0], true);
  sueve::detail::record_ndebug(tests[1], false);
  sueve::detail::record_ndebug(tests[2], false);
  return tests;
}

std::ptrdiff_t ndebug_warnings(const RunConfig& config) {
  return std::ranges::count(run(benchmarks_with_records(), config).events,
                            NDEBUG_EVENT);
}

TEST(RunnerBenchTest, ARunWithABenchmarkWithoutNdebugHasOneWarning) {
  const Run result =
      run(benchmarks_with_records(), {.repeat = 2, .bench = true});
  EXPECT_EQ(std::ranges::count(result.events, NDEBUG_EVENT), 1);
  ASSERT_GE(result.events.size(), 2U);
  EXPECT_EQ(result.events[1], NDEBUG_EVENT);
  EXPECT_EQ(result.exit_code, 0);
}

TEST(RunnerBenchTest, TheWarningNeedsBenchAndASelectedBenchmark) {
  EXPECT_EQ(ndebug_warnings({.filter = "*.No", .bench = true}), 1);
  EXPECT_EQ(ndebug_warnings({.filter = "*.Yes", .bench = true}), 0);
  EXPECT_EQ(ndebug_warnings({}), 0);
  EXPECT_EQ(ndebug_warnings({.list_tests = true, .bench = true}), 0);
}

class WarningReporter final : public sueve::Reporter {
 public:
  void on_warning(std::string_view /*text*/) override { fail(); }
};

int nested_exit_code = -1;

void run_with_failing_warning() {
  WarningReporter failing;
  nested_exit_code =
      run(benchmarks_with_records(), {.bench = true}, &failing).exit_code;
}

TEST(RunnerBenchTest, AReporterFailureInTheWarningFailsBothRuns) {
  nested_exit_code = -1;
  const Run outer = run(one_benchmark(run_with_failing_warning), {});
  EXPECT_EQ(nested_exit_code, 1);
  EXPECT_EQ(outer.events,
            events_of_one({"fatal_failure planted"}, "FAILED", "1"));
}

class RunStartReporter final : public sueve::Reporter {
 public:
  void on_run_start(const sueve::RunInfo& /*info*/) override { fail(); }
};

void run_with_failing_run_start() {
  RunStartReporter failing;
  nested_exit_code =
      run(benchmarks_with_records(), {.bench = true}, &failing).exit_code;
}

TEST(RunnerBenchTest, AFailureBeforeTheWarningFailsOnlyTheNestedRun) {
  nested_exit_code = -1;
  const Run outer = run(one_benchmark(run_with_failing_run_start), {});
  EXPECT_EQ(nested_exit_code, 1);
  EXPECT_EQ(outer.events, events_of_one({}, "PASSED", "0"));
}

void report(std::string_view message) {
  sueve::report_failure(std::source_location::current(), false,
                        std::string(message));
}

class StartAndWarningReporter final : public sueve::Reporter {
 public:
  void on_run_start(const sueve::RunInfo& /*info*/) override {
    report("in on_run_start");
  }
  void on_warning(std::string_view /*text*/) override {
    report("in on_warning");
  }
};

Lines nested_events;

void run_with_failing_start_and_warning() {
  StartAndWarningReporter failing;
  nested_events = run(benchmarks_with_records(),
                      {.filter = "*.No", .bench = true}, &failing)
                      .events;
}

TEST(RunnerBenchTest, TheWarningComesBeforeAFailureThatWaits) {
  nested_events.clear();
  const Run outer = run(one_benchmark(run_with_failing_start_and_warning), {});
  EXPECT_EQ(
      nested_events,
      (Lines{"run_start 1", NDEBUG_EVENT, "run_level_failure in on_run_start",
             "run_level_failure in on_warning", "iteration_start 1",
             "suite_start RunnerBenchRecord", "test_start RunnerBenchRecord.No",
             "test_end RunnerBenchRecord.No PASSED",
             "suite_end RunnerBenchRecord", "iteration_end 1", "run_end 1"}));
  EXPECT_EQ(outer.events,
            events_of_one({"failure in on_warning"}, "FAILED", "1"));
}

class ResultReporter final : public sueve::Reporter {
 public:
  void on_bench_result(const TestCase& test_case,
                       const sueve::BenchResult& result) override {
    _name = test_case.name;
    _samples_ns = result.samples_ns;
    fail();
  }
  std::string_view name() const { return _name; }
  const std::vector<double>& samples_ns() const { return _samples_ns; }

 private:
  std::string_view _name;
  std::vector<double> _samples_ns;
};

TEST(RunnerBenchTest, AReporterGetsTheResultAndItsFailureIsARunLevelFailure) {
  ResultReporter results;
  const Run run_result =
      run(one_benchmark(attach_result), {.bench = true}, &results);
  EXPECT_EQ(results.name(), "1");
  EXPECT_EQ(results.samples_ns(), std::vector{1.5});
  EXPECT_EQ(run_result.exit_code, 1);
  EXPECT_EQ(std::ranges::count(run_result.events, "test_end Bench.1 PASSED"),
            1);
}

}  // namespace
