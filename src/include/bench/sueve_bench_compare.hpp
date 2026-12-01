#ifndef SUEVE_BENCH_COMPARE_HPP
#define SUEVE_BENCH_COMPARE_HPP

#include "sueve/sueve_core_events.hpp"

namespace sueve::detail {

// The largest change of a result. Each slower time of a baseline time 0 has it.
inline constexpr double MAX_BENCH_CHANGE = 1e300;

struct BenchTimes {
  double median_ns = 0;
  double low_ns = 0;
  double high_ns = 0;
  double min_ns = 0;
};

// Sets the change, the verdict and the median of the baseline. The threshold is
// in percent. A change that is equal to the threshold is SAME. Intervals that
// touch overlap.
void compare_bench(BenchResult& result, const BenchTimes& baseline,
                   double threshold);

}  // namespace sueve::detail

#endif  // SUEVE_BENCH_COMPARE_HPP
