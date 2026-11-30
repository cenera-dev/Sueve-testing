#include <array>
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

#include "bench/test_bench_fake_run.hpp"
#include "core/sueve_core_context_impl.hpp"
#include "core/sueve_core_runner.hpp"
#include "sueve/sueve_bench.hpp"
#include "sueve/sueve_core_events.hpp"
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

TestResult run(const RunConfig& config) {
  constexpr TestCase benchmark{
      .kind = sueve::Kind::BENCH, .suite = "Bench", .name = "Case", .run = [] {
        sueve::detail::run_benchmark(&one_ms);
      }};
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
    sueve::detail::run_benchmark(&one_ms);
  }
  EXPECT_EQ(calls, std::vector{1});
}

}  // namespace
