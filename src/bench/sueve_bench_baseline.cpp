#include "bench/sueve_bench_baseline.hpp"

#include <iterator>
#include <optional>

#include "bench/sueve_bench_compare.hpp"
#include "report/sueve_report_results.hpp"
#include "report/sueve_report_results_reader.hpp"
#include "report/sueve_report_utf8.hpp"
#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_core_test_case.hpp"

namespace sueve::detail {

namespace {

bool are_comparable(const BuildEnvironment& left,
                    const BuildEnvironment& right) {
  return left.compiler == right.compiler &&
         left.pointer_bits == right.pointer_bits && left.ndebug == right.ndebug;
}

// Empty when a number of the benchmark was not finite.
std::optional<BenchTimes> times_of(const RecordedBench& bench) {
  if (!bench.median_ns || !bench.low_ns || !bench.high_ns || !bench.min_ns ||
      !bench.max_ns) {
    return std::nullopt;
  }
  return BenchTimes{.median_ns = *bench.median_ns,
                    .low_ns = *bench.low_ns,
                    .high_ns = *bench.high_ns,
                    .min_ns = *bench.min_ns};
}

}  // namespace

Baseline::Baseline(const RecordedResults& recorded,
                   const BuildEnvironment& environment, double threshold)
    : _comparable(are_comparable(recorded.environment, environment)),
      _threshold(threshold) {
  for (const RecordedBench& bench : recorded.benches) {
    _benches.emplace(FullName(bench.suite, bench.name), bench);
  }
}

// The file has the names with U+FFFD, so the name that runs gets it too.
void Baseline::compare(const TestCase& test_case, BenchResult& result) const {
  const auto [first, last] = _benches.equal_range(
      FullName(valid_utf8(test_case.suite), valid_utf8(test_case.name)));
  if (!_comparable || std::distance(first, last) > 1) {
    return;
  }
  const std::optional<BenchTimes> times =
      first == last ? std::nullopt : times_of(first->second);
  if (times.has_value()) {
    compare_bench(result, *times, _threshold);
  } else {
    result.verdict = BenchVerdict::NEW;
  }
}

}  // namespace sueve::detail
