#ifndef SUEVE_BENCH_MEASURE_HPP
#define SUEVE_BENCH_MEASURE_HPP

#include <cstdint>

#include "bench/sueve_bench_sample.hpp"
#include "core/sueve_core_context_impl.hpp"

namespace sueve::detail {

inline constexpr std::uint64_t MAX_BENCH_ITERATIONS = 1'000'000'000;

// One iteration, without a result.
void run_bench_pass(BenchBody body, const CurrentRun& run);

// Attaches a BenchResult to the test case, but only when each sample is
// complete and the test case has no failure and no skip.
void measure_bench(BenchBody body, const CurrentRun& run,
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
