#ifndef SUEVE_REPORT_RESULTS_HPP
#define SUEVE_REPORT_RESULTS_HPP

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "sueve/sueve_core_events.hpp"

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

struct IterationResults {
  int number = 1;
  std::int64_t duration_ns = 0;
  std::vector<TestResult> results;
};

// Each result needs a test case. The test cases and the file names of the
// failures and skips are not copies, so they must live longer.
struct RunResults {
  int exit_code = 0;
  BuildEnvironment environment;
  RunSettings run;
  std::vector<RunMessage> messages;
  std::vector<Failure> run_level_failures;
  std::vector<IterationResults> iterations;
};

}  // namespace sueve::detail

#endif  // SUEVE_REPORT_RESULTS_HPP
