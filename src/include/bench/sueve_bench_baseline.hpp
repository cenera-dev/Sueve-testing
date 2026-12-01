#ifndef SUEVE_BENCH_BASELINE_HPP
#define SUEVE_BENCH_BASELINE_HPP

#include <map>
#include <optional>
#include <string>
#include <utility>

#include "bench/sueve_bench_compare.hpp"
#include "report/sueve_report_results.hpp"
#include "report/sueve_report_results_reader.hpp"
#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_core_test_case.hpp"

namespace sueve::detail {

// The benchmarks of an earlier run. They are comparable only when both runs
// have an equal compiler, pointer size and NDEBUG.
class Baseline {
 public:
  Baseline(const RecordedResults& recorded, const BuildEnvironment& environment,
           double threshold);
  Baseline(const Baseline&) = delete;
  Baseline& operator=(const Baseline&) = delete;

  [[nodiscard]] bool is_comparable() const { return _comparable; }

  // Usable: it has all its numbers, and its name one time.
  [[nodiscard]] bool has_usable_benchmark() const;

  // The verdict stays NONE when the runs are not comparable, or when the
  // baseline has two benchmarks with the name.
  void compare(const TestCase& test_case, BenchResult& result) const;

 private:
  using FullName = std::pair<std::string, std::string>;

  // Empty times: a number of the benchmark was not finite.
  std::multimap<FullName, std::optional<BenchTimes>> _benches;
  bool _comparable;
  double _threshold;
};

}  // namespace sueve::detail

#endif  // SUEVE_BENCH_BASELINE_HPP
