#include "bench/sueve_bench_compare.hpp"

#include <algorithm>

#include "sueve/sueve_core_events.hpp"

namespace sueve::detail {

namespace {

constexpr double PERCENT = 100.0;

double change_of(double time_ns, double baseline_ns) {
  if (baseline_ns == 0) {
    return time_ns > 0 ? MAX_BENCH_CHANGE : 0;
  }
  return std::min((time_ns - baseline_ns) / baseline_ns, MAX_BENCH_CHANGE);
}

BenchVerdict verdict_of(const BenchResult& result, const BenchTimes& baseline,
                        double limit) {
  const double min_change = change_of(result.min_ns, baseline.min_ns);
  if (result.low_ns > baseline.high_ns &&
      std::min(result.change, min_change) > limit) {
    return BenchVerdict::REGRESSION;
  }
  if (result.high_ns < baseline.low_ns &&
      std::max(result.change, min_change) < -limit) {
    return BenchVerdict::FASTER;
  }
  return BenchVerdict::SAME;
}

}  // namespace

void compare_bench(BenchResult& result, const BenchTimes& baseline,
                   double threshold) {
  result.baseline_median_ns = baseline.median_ns;
  result.change = change_of(result.median_ns, baseline.median_ns);
  result.verdict = verdict_of(result, baseline, threshold / PERCENT);
}

}  // namespace sueve::detail
