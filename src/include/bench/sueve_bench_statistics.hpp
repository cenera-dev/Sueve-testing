#ifndef SUEVE_BENCH_STATISTICS_HPP
#define SUEVE_BENCH_STATISTICS_HPP

#include <cstddef>

#include "sueve/sueve_core_events.hpp"

namespace sueve::detail {

// Positions in the sorted samples, counted from 1.
struct SampleInterval {
  std::size_t low = 0;
  std::size_t high = 0;
};

// Without samples, the interval is empty: low is 1 and high is 0.
[[nodiscard]] SampleInterval median_interval(std::size_t sample_count);

// Without samples, or with a sample that is not finite, the result stays the
// same and the function returns false.
[[nodiscard]] bool fill_statistics(BenchResult& result);

}  // namespace sueve::detail

#endif  // SUEVE_BENCH_STATISTICS_HPP
