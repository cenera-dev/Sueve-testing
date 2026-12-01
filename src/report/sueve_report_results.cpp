#include "report/sueve_report_results.hpp"

#include <algorithm>
#include <iterator>
#include <optional>
#include <string>
#include <vector>

#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_core_test_case.hpp"

namespace sueve::detail {

namespace {

std::vector<StoredFailure> stored_failures(
    const std::vector<Failure>& failures) {
  std::vector<StoredFailure> stored;
  std::ranges::transform(failures, std::back_inserter(stored), stored_failure);
  return stored;
}

std::optional<StoredSkip> stored_skip(const TestResult& result) {
  if (result.status != TestStatus::SKIPPED) {
    return std::nullopt;
  }
  return StoredSkip{.reason = result.skip_reason,
                    .file = std::string{result.skip_file},
                    .line = result.skip_line};
}

}  // namespace

StoredFailure stored_failure(const Failure& failure) {
  return {.file = std::string{failure.file},
          .line = failure.line,
          .fatal = failure.fatal,
          .message = failure.message};
}

StoredResult stored_result(const TestResult& result) {
  const TestCase& test_case = *result.test_case;
  return {.kind = test_case.kind,
          .suite = std::string{test_case.suite},
          .name = std::string{test_case.name},
          .status = result.status,
          .file = test_case.location.file_name(),
          .line = test_case.location.line(),
          .duration_ns = result.duration_ns,
          .failures = stored_failures(result.failures),
          .skip = stored_skip(result),
          .artifacts = result.artifacts,
          .checks = result.checks,
          .succeeds = result.succeeds,
          .bench = result.bench,
          .property = result.property};
}

}  // namespace sueve::detail
