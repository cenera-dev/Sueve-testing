#include "bench/sueve_bench_baseline.hpp"

#include <algorithm>
#include <optional>
#include <span>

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
                   const BuildEnvironment& environment, double threshold,
                   std::span<const TestCase> registered)
    : _comparable(are_comparable(recorded.environment, environment)),
      _threshold(threshold) {
  for (const RecordedBench& bench : recorded.benches) {
    _benches.emplace(FullName(bench.suite, bench.name), times_of(bench));
  }
  for (const TestCase& test_case : registered) {
    if (test_case.kind == Kind::BENCH) {
      _registered.insert(recorded_name(test_case));
    }
  }
}

Baseline::FullName Baseline::recorded_name(const TestCase& test_case) {
  return {valid_utf8(test_case.suite), valid_utf8(test_case.name)};
}

bool Baseline::is_ambiguous(const FullName& name) const {
  return _benches.count(name) > 1 || _registered.count(name) > 1;
}

bool Baseline::has_usable_benchmark() const {
  return std::ranges::any_of(_benches, [this](const auto& bench) {
    return bench.second.has_value() && !is_ambiguous(bench.first);
  });
}

void Baseline::compare(const TestCase& test_case, BenchResult& result) const {
  const FullName name = recorded_name(test_case);
  if (!_comparable || is_ambiguous(name)) {
    return;
  }
  const auto bench = _benches.find(name);
  if (bench != _benches.end() && bench->second.has_value()) {
    compare_bench(result, *bench->second, _threshold);
  } else {
    result.verdict = BenchVerdict::NEW;
  }
}

}  // namespace sueve::detail
