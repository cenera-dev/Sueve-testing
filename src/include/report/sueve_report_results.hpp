#ifndef SUEVE_REPORT_RESULTS_HPP
#define SUEVE_REPORT_RESULTS_HPP

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "core/sueve_core_gate.hpp"
#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_core_test_case.hpp"

namespace sueve::detail {

struct BuildEnvironment {
  std::string compiler;
  std::size_t pointer_bits = 0;
  std::optional<bool> ndebug;
  bool exceptions = false;
};

struct RunSettings {
  std::string filter;
  int repeat = 1;
  bool shuffle = false;
  std::uint64_t seed = 0;
  bool bench = false;
};

enum class MessageLevel : std::uint8_t { WARNING, FAILURE };

struct RunMessage {
  MessageLevel level = MessageLevel::WARNING;
  std::string text;
};

// The module that has the texts of a TestCase can be unloaded after the event.
// The file of a Failure that the caller made, not the context, can also become
// invalid. So the results own a copy of each text. The texts must still exist
// when the copy is made.
struct StoredFailure {
  std::string file;
  std::uint_least32_t line = 0;
  bool fatal = false;
  std::string message;
};

struct StoredSkip {
  std::string reason;
  std::string file;
  std::uint_least32_t line = 0;
};

struct StoredResult {
  Kind kind = Kind::UNIT;
  std::string suite;
  std::string name;
  TestStatus status = TestStatus::PASSED;
  std::string file;
  std::uint_least32_t line = 0;
  std::int64_t duration_ns = 0;
  std::vector<StoredFailure> failures;
  std::optional<StoredSkip> skip;
  std::vector<Artifact> artifacts;
  std::size_t checks = 0;
  std::size_t succeeds = 0;
  std::optional<BenchResult> bench;
  std::optional<PropertyResult> property;
};

[[nodiscard]] StoredFailure stored_failure(const Failure& failure);

// The result must have a test case.
[[nodiscard]] StoredResult stored_result(const TestResult& result);

struct IterationResults {
  int number = 1;
  std::int64_t duration_ns = 0;
  std::vector<StoredResult> results;
};

struct RunResults {
  int exit_code = 0;
  BuildEnvironment environment;
  RunSettings run;
  std::vector<RunMessage> messages;
  std::vector<StoredFailure> run_level_failures;
  std::optional<GateResult> gate;
  std::vector<IterationResults> iterations;
};

}  // namespace sueve::detail

#endif  // SUEVE_REPORT_RESULTS_HPP
