#ifndef SUEVE_BENCH_BASELINE_HPP
#define SUEVE_BENCH_BASELINE_HPP

#include <map>
#include <optional>
#include <set>
#include <span>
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
           double threshold, std::span<const TestCase> registered);
  Baseline(const Baseline&) = delete;
  Baseline& operator=(const Baseline&) = delete;

  [[nodiscard]] bool is_comparable() const { return _comparable; }

  // Usable: it has all its numbers, and its name is not ambiguous.
  [[nodiscard]] bool has_usable_benchmark() const;

  // The verdict stays NONE when the runs are not comparable, or when the name
  // is ambiguous.
  void compare(const TestCase& test_case, BenchResult& result) const;

 private:
  using FullName = std::pair<std::string, std::string>;

  // The name as a file has it, with U+FFFD.
  static FullName recorded_name(const TestCase& test_case);

  // Two benchmarks have the name, in the baseline or registered: with U+FFFD,
  // different names can be equal.
  bool is_ambiguous(const FullName& name) const;

  // Empty times: a number of the benchmark was not finite.
  std::multimap<FullName, std::optional<BenchTimes>> _benches;
  std::multiset<FullName> _registered;
  bool _comparable;
  double _threshold;
};

}  // namespace sueve::detail

#endif  // SUEVE_BENCH_BASELINE_HPP
