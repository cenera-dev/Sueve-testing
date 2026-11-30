#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

#include "bench/test_bench_fake_run.hpp"
#include "sueve/sueve_bench_benchmark.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

using sueve::BenchState;
using sueve_test::BenchMode;
using sueve_test::BenchOutcome;
using sueve_test::BenchRun;
using sueve_test::messages_of;

using Lines = std::vector<std::string>;

constexpr std::int64_t TEN_MS = 10'000'000;

void throw_in_the_loop(BenchState& bench) {
  while (bench.keep_running()) {
    throw std::runtime_error("broken");
  }
}

void throw_number_after_the_loop(BenchState& bench) {
  BenchRun::loop(bench, TEN_MS);
  throw 1;
}

void throw_in_a_sample(BenchState& bench) {
  BenchRun::loop(bench, TEN_MS);
  if (BenchRun::call() == 13) {
    throw std::runtime_error("late");
  }
}

void expect_one_failure(const BenchOutcome& outcome,
                        const std::string& message) {
  EXPECT_EQ(messages_of(outcome), Lines{message});
  EXPECT_FALSE(outcome.result.bench.has_value());
}

TEST(BenchMeasureExceptionsTest, AnExceptionInTheLoopIsTheOnlyFailure) {
  const std::string message =
      "fatal C++ exception with description \"broken\" thrown in body().";
  expect_one_failure(BenchRun::run(throw_in_the_loop), message);
  expect_one_failure(
      BenchRun::run(throw_in_the_loop, {.mode = BenchMode::PASS}), message);
}

TEST(BenchMeasureExceptionsTest, AnExceptionAfterTheLoopStopsTheMeasurement) {
  const BenchOutcome outcome = BenchRun::run(throw_number_after_the_loop);
  expect_one_failure(outcome, "fatal Unknown C++ exception thrown in body().");
  EXPECT_EQ(outcome.calls, 1);
}

TEST(BenchMeasureExceptionsTest, AnExceptionInASampleStopsTheMeasurement) {
  const BenchOutcome outcome = BenchRun::run(throw_in_a_sample);
  expect_one_failure(
      outcome,
      "fatal C++ exception with description \"late\" thrown in body().");
  EXPECT_EQ(outcome.calls, 13);
}

}  // namespace
