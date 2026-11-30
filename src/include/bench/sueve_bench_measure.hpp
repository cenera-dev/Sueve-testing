#ifndef SUEVE_BENCH_MEASURE_HPP
#define SUEVE_BENCH_MEASURE_HPP

#include <cstdint>
#include <source_location>

#include "bench/sueve_bench_sample.hpp"
#include "core/sueve_core_context_impl.hpp"

namespace sueve::detail {

inline constexpr std::uint64_t MAX_BENCH_ITERATIONS = 1'000'000'000;

// The failures of a benchmark have the location where it is written.
struct Benchmark {
  BenchBody body = nullptr;
  std::source_location location;
};

// One iteration, without a result.
void run_bench_pass(const Benchmark& benchmark, const CurrentRun& run);

// Attaches a BenchResult to the test case, but only when each sample is
// complete and the test case has no failure and no skip.
void measure_bench(const Benchmark& benchmark, const CurrentRun& run,
                   std::uint64_t max_iterations = MAX_BENCH_ITERATIONS);

// The goal of the scaling. It stops at max_iterations.
struct BenchScale {
  std::uint64_t target_ns = 0;
  std::uint64_t max_iterations = MAX_BENCH_ITERATIONS;
};

// The iterations that follow a sample that is shorter than the target.
std::uint64_t next_bench_iterations(const BenchScale& scale,
                                    std::uint64_t iterations,
                                    std::uint64_t elapsed_ns);

}  // namespace sueve::detail

#endif  // SUEVE_BENCH_MEASURE_HPP
