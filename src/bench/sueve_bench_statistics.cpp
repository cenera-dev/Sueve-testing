#include "bench/sueve_bench_statistics.hpp"

#include <algorithm>
#include <bit>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <numeric>
#include <vector>

#include "sueve/sueve_core_events.hpp"

namespace sueve::detail {

namespace {

constexpr double COVERAGE = 0.95;
constexpr double NEGLIGIBLE_WEIGHT = 1e-18;

// The lower half of the binomial distribution with the probability 1/2, from
// the middle down. The weights are relative to the largest one: a probability
// would underflow for a large count.
class LowerHalf {
 public:
  explicit LowerHalf(std::size_t count)
      : _count(count),
        _position(count / 2),
        _sum(count % 2 == 0 ? 0.5 : 1.0) {}  // the other half is the mirror

  std::size_t position() const { return _position; }
  double sum() const { return _sum; }
  bool has_next() const { return _position > 0 && _weight > NEGLIGIBLE_WEIGHT; }

  void add_next() {
    _weight *= static_cast<double>(_position) /
               static_cast<double>(_count - _position + 1);
    --_position;
    _sum += _weight;
  }

 private:
  std::size_t _count;
  std::size_t _position;
  double _weight = 1.0;
  double _sum;
};

double complete_sum(LowerHalf half) {
  while (half.has_next()) {
    half.add_next();
  }
  return half.sum();
}

// Fast math lets the compiler remove std::isfinite(), so only the bits tell.
bool is_finite(const double& value) {
  constexpr std::uint64_t exponent_mask = 0x7FF0'0000'0000'0000;
  return (std::bit_cast<std::uint64_t>(value) & exponent_mask) != exponent_mask;
}

// With operator<, the order of 0.0 and -0.0 depends on the library.
bool is_less(double a, double b) { return std::is_lt(std::strong_order(a, b)); }

double median_of_sorted(const std::vector<double>& sorted) {
  const std::size_t middle = sorted.size() / 2;
  return sorted.size() % 2 == 0
             ? std::midpoint(sorted[middle - 1], sorted[middle])
             : sorted[middle];
}

}  // namespace

SampleInterval median_interval(std::size_t sample_count) {
  LowerHalf half(sample_count);
  const double necessary_sum = COVERAGE * complete_sum(half);
  while (half.sum() < necessary_sum && half.has_next()) {
    half.add_next();
  }
  const std::size_t low = std::max<std::size_t>(half.position(), 1);
  return {.low = low, .high = sample_count + 1 - low};
}

bool fill_statistics(BenchResult& result) {
  const std::vector<double>& samples = result.samples_ns;
  if (samples.empty() || !std::ranges::all_of(samples, is_finite)) {
    return false;
  }
  std::vector<double> sorted = samples;
  std::ranges::sort(sorted, is_less);
  const SampleInterval interval = median_interval(sorted.size());
  result.median_ns = median_of_sorted(sorted);
  result.low_ns = sorted[interval.low - 1];
  result.high_ns = sorted[interval.high - 1];
  result.min_ns = sorted.front();
  result.max_ns = sorted.back();
  return true;
}

}  // namespace sueve::detail
