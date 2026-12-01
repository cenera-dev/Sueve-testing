#ifndef SUEVE_CORE_EVENTS_HPP
#define SUEVE_CORE_EVENTS_HPP

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "sueve/sueve_core_test_case.hpp"

namespace sueve {

enum class TestStatus : std::uint8_t { PASSED, FAILED, SKIPPED };

struct Failure {
  std::string_view file;
  std::uint_least32_t line = 0;
  bool fatal = false;
  std::string message;
};

struct RunInfo {
  std::size_t test_count = 0;
  std::size_t suite_count = 0;
  int repeat = 1;
  bool shuffle = false;
  std::uint64_t seed = 0;
  std::string filter;
};

struct SuiteInfo {
  std::string_view name;
  std::size_t test_count = 0;
};

struct Artifact {
  std::string path;
  std::string label;
};

enum class BenchVerdict : std::uint8_t { NONE, NEW, SAME, FASTER, REGRESSION };

struct BenchResult {
  std::uint64_t iterations = 0;
  std::vector<double> samples_ns;
  double median_ns = 0;
  double low_ns = 0;
  double high_ns = 0;
  double min_ns = 0;
  double max_ns = 0;
  double baseline_median_ns = 0;
  double change = 0;
  BenchVerdict verdict = BenchVerdict::NONE;
};

struct PropertyArgument {
  std::string name;
  std::string text;
};

struct PropertyResult {
  std::size_t cases = 0;
  std::size_t discarded = 0;
  std::size_t shrinks = 0;
  std::uint64_t seed = 0;
  std::vector<PropertyArgument> counterexample;
};

struct TestResult {
  const TestCase* test_case = nullptr;
  TestStatus status = TestStatus::PASSED;
  std::vector<Failure> failures;
  std::string skip_reason;
  std::string_view skip_file;
  std::uint_least32_t skip_line = 0;
  std::int64_t duration_ms = 0;
  std::int64_t duration_ns = 0;
  std::optional<BenchResult> bench;
  std::optional<PropertyResult> property;
  std::vector<Artifact> artifacts;
  std::size_t checks = 0;
  std::size_t succeeds = 0;
};

struct SuiteResult {
  std::string_view name;
  std::size_t test_count = 0;
  std::int64_t duration_ms = 0;
};

struct RunSummary {
  std::size_t test_count = 0;
  std::size_t suite_count = 0;
  std::size_t passed = 0;
  std::vector<const TestCase*> failed;
  std::vector<const TestCase*> skipped;
  std::int64_t duration_ms = 0;
  int exit_code = 0;
  std::int64_t duration_ns = 0;
};

class Reporter {
 public:
  virtual ~Reporter() = default;
  virtual void on_run_start([[maybe_unused]] const RunInfo& info) {}
  virtual void on_iteration_start([[maybe_unused]] int iteration,
                                  [[maybe_unused]] const RunInfo& info) {}
  virtual void on_suite_start([[maybe_unused]] const SuiteInfo& suite) {}
  virtual void on_test_start([[maybe_unused]] const TestCase& test_case) {}
  virtual void on_assertion_failed([[maybe_unused]] const TestCase& test_case,
                                   [[maybe_unused]] const Failure& failure) {}
  virtual void on_run_level_failure([[maybe_unused]] const Failure& failure) {}
  virtual void on_bench_result([[maybe_unused]] const TestCase& test_case,
                               [[maybe_unused]] const BenchResult& result) {}
  virtual void on_test_end([[maybe_unused]] const TestResult& result) {}
  virtual void on_suite_end([[maybe_unused]] const SuiteResult& suite) {}
  virtual void on_iteration_end([[maybe_unused]] int iteration,
                                [[maybe_unused]] const RunSummary& summary) {}
  virtual void on_run_end([[maybe_unused]] const RunSummary& summary) {}
  virtual void on_warning([[maybe_unused]] std::string_view text) {}
  virtual void on_error([[maybe_unused]] std::string_view text) {}
};

}  // namespace sueve

#endif  // SUEVE_CORE_EVENTS_HPP
