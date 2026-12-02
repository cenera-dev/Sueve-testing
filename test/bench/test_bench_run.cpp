#include <array>
#include <cstddef>
#include <cstdint>
#include <source_location>
#include <string>
#include <string_view>
#include <vector>

#include "bench/test_bench_fake_run.hpp"
#include "core/sueve_core_context_impl.hpp"
#include "core/sueve_core_runner.hpp"
#include "sueve/sueve_bench.hpp"
#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_core_registry.hpp"
#include "sueve/sueve_core_run_config.hpp"
#include "sueve/sueve_core_test_case.hpp"
#include "sueve/sueve_unit_test.hpp"
#include "unit/test_unit_result_recorder.hpp"

// The assertions come after the end of each tested run: in the run, a failed
// assertion would go to the tested context and not to the running test.

namespace {

using sueve::BenchState;
using sueve::RunConfig;
using sueve::TestCase;
using sueve::TestResult;
using sueve_test::BenchHost;

// A fault that measures without an end must fail a test and not hang it.
constexpr std::size_t MAX_CALLS = 1'000;

BenchHost* current_host = nullptr;
std::vector<int> calls;

void one_ms(BenchState& bench) {
  if (calls.size() >= MAX_CALLS) {
    FAIL() << "too many calls of the body";
  }
  int iterations = 0;
  while (bench.keep_running()) {
    ++iterations;
    if (current_host != nullptr) {
      current_host->timer().advance_ns(1'000'000);
    }
  }
  calls.push_back(iterations);
}

void run_one_ms() {
  sueve::detail::run_benchmark(&one_ms, std::source_location::current());
}

TestResult run(const RunConfig& config, sueve::RunFn body = run_one_ms) {
  const TestCase benchmark{.kind = sueve::Kind::BENCH,
                           .suite = "Bench",
                           .name = "Case",
                           .location = std::source_location::current(),
                           .run = body,
                           .suite_hooks = {}};
  BenchHost host;
  sueve_test::ResultRecorder recorder;
  const std::array<sueve::Reporter*, 1> reporters{&recorder};
  calls.clear();
  current_host = &host;
  sueve::detail::run_tests({&benchmark, 1}, config, host, reporters);
  current_host = nullptr;
  TestResult result = recorder.last_result();
  result.test_case = nullptr;
  return result;
}

TEST(RunBenchmarkTest, WithoutBenchItIsOnePass) {
  const TestResult result = run({});
  EXPECT_EQ(result.status, sueve::TestStatus::PASSED);
  EXPECT_EQ(calls, std::vector{1});
  EXPECT_FALSE(result.bench.has_value());
}

TEST(RunBenchmarkTest, WithBenchItMeasuresWithTheConfigOfTheRun) {
  const TestResult result =
      run({.bench = true, .bench_samples = 7, .bench_time_ms = 4});
  EXPECT_EQ(result.status, sueve::TestStatus::PASSED);
  const sueve::BenchResult bench = result.bench.value_or(sueve::BenchResult{});
  EXPECT_EQ(bench.samples_ns, std::vector(7, 1'000'000.0));
  EXPECT_EQ(bench.iterations, 5U);
}

TEST(RunBenchmarkTest, OutsideARunItIsOnePass) {
  calls.clear();
  {
    const sueve::detail::RunScope scope(sueve::detail::EarlierFailures::KEEP);
    run_one_ms();
  }
  EXPECT_EQ(calls, std::vector{1});
}

enum class BadLoop : std::uint8_t { NONE, MISSING, LEFT };

BadLoop bad_loop = BadLoop::NONE;

constexpr std::uint_least32_t BENCHMARK_LINE = __LINE__ + 1;
BENCHMARK(BenchRunLocation, HasABadLoopOnRequest) {
  if (bad_loop == BadLoop::MISSING) {
    return;
  }
  while (bench.keep_running()) {
    if (bad_loop == BadLoop::LEFT) {
      break;
    }
  }
}

// The test case that calls it has another location.
void run_benchmark_of_this_file() {
  for (const TestCase& test_case : sueve::registered_tests()) {
    if (test_case.suite == "BenchRunLocation") {
      test_case.run();
    }
  }
}

TEST(RunBenchmarkTest, AFailureHasTheLocationOfTheBenchmark) {
  for (const BadLoop loop : {BadLoop::MISSING, BadLoop::LEFT}) {
    for (const bool measures : {false, true}) {
      bad_loop = loop;
      const TestResult result =
          run({.bench = measures}, run_benchmark_of_this_file);
      bad_loop = BadLoop::NONE;
      ASSERT_EQ(result.failures.size(), 1U);
      EXPECT_EQ(result.failures[0].file,
                std::source_location::current().file_name());
      EXPECT_EQ(result.failures[0].line, BENCHMARK_LINE);
    }
  }
}

using Lines = std::vector<std::string>;

class RunLevelRecorder final : public sueve::Reporter {
 public:
  void on_run_level_failure(const sueve::Failure& failure) override {
    _messages.push_back(failure.message);
  }
  const Lines& messages() const { return _messages; }

 private:
  Lines _messages;
};

void fail_fatally_in_the_loop(BenchState& bench) {
  while (bench.keep_running()) {
    calls.push_back(1);
    FAIL();
  }
}

void skip_in_the_loop(BenchState& bench) {
  while (bench.keep_running()) {
    calls.push_back(1);
    SKIP("reason");
  }
}

void fail_before_the_loop(BenchState& bench) {
  ADD_FAILURE();
  one_ms(bench);
}

void leave_the_loop(BenchState& bench) {
  if (calls.size() < MAX_CALLS && bench.keep_running()) {
    calls.push_back(1);
  }
}

void run_body(sueve::detail::BenchBody body) {
  sueve::detail::run_benchmark(body, std::source_location::current());
}

Lines failures_outside_a_run(sueve::detail::BenchBody body) {
  RunLevelRecorder recorder;
  const std::array<sueve::Reporter*, 1> reporters{&recorder};
  calls.clear();
  {
    const sueve::detail::RunScope scope(sueve::detail::EarlierFailures::KEEP);
    run_body(body);
    sueve::detail::send_run_level_failures(reporters);
  }
  return recorder.messages();
}

constexpr const char* FATAL_FAILURE = "Failed";
constexpr const char* SKIP_FAILURE =
    "SKIP() was called outside a test case: reason";
constexpr const char* LEFT_LOOP =
    "The benchmark left the loop before keep_running() returned false.";

TEST(RunBenchmarkTest, OutsideARunAFatalFailureOrASkipIsTheOnlyFailure) {
  EXPECT_EQ(failures_outside_a_run(fail_fatally_in_the_loop),
            Lines{FATAL_FAILURE});
  EXPECT_EQ(failures_outside_a_run(skip_in_the_loop), Lines{SKIP_FAILURE});
  EXPECT_EQ(failures_outside_a_run(leave_the_loop), Lines{LEFT_LOOP});
}

class CallingReporter final : public sueve::Reporter {
 public:
  explicit CallingReporter(sueve::detail::BenchBody body) : _body(body) {}
  void on_iteration_start(int /*iteration*/,
                          const sueve::RunInfo& /*info*/) override {
    calls.clear();
    run_body(_body);
    _calls = calls.size();
  }
  std::size_t calls_of_body() const { return _calls; }

 private:
  sueve::detail::BenchBody _body;
  std::size_t _calls = 0;
};

// One measurement in an event: the test case itself does nothing.
void expect_stops_in_an_event(sueve::detail::BenchBody body,
                              const std::string& message) {
  const TestCase nothing{.kind = sueve::Kind::BENCH,
                         .suite = "Bench",
                         .name = "Nothing",
                         .location = {},
                         .run = [] {},
                         .suite_hooks = {}};
  BenchHost host;
  RunLevelRecorder recorder;
  CallingReporter calling(body);
  const std::array<sueve::Reporter*, 2> reporters{&recorder, &calling};
  current_host = &host;
  sueve::detail::run_tests({&nothing, 1}, {.bench = true}, host, reporters);
  current_host = nullptr;
  EXPECT_EQ(recorder.messages(), Lines{message});
  EXPECT_EQ(calling.calls_of_body(), 1U);
}

TEST(RunBenchmarkTest, InAnEventTheFirstFailureStopsTheMeasurement) {
  expect_stops_in_an_event(fail_fatally_in_the_loop, FATAL_FAILURE);
  expect_stops_in_an_event(skip_in_the_loop, SKIP_FAILURE);
  expect_stops_in_an_event(fail_before_the_loop, FATAL_FAILURE);
  expect_stops_in_an_event(leave_the_loop, LEFT_LOOP);
}

}  // namespace
