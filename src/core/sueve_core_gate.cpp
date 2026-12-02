#include "core/sueve_core_gate.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "core/sueve_core_allowed_skips.hpp"
#include "core/sueve_core_text.hpp"
#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_core_test_case.hpp"

namespace sueve::detail {

namespace {

constexpr auto REASON_NAMES = std::to_array<std::string_view>(
    {"no_match", "no_tests_ran", "no_checks", "only_succeed",
     "skip_not_allowed", "bench_without_ndebug"});
static_assert(REASON_NAMES.size() ==
              static_cast<std::size_t>(GateReasonKind::BENCH_WITHOUT_NDEBUG) +
                  1);

constexpr std::size_t MAX_REASON_LINES = 10;

bool has_test_case(const GateReason& reason) {
  return !reason.suite.empty() || !reason.name.empty();
}

std::string reason_line(const GateReason& reason) {
  std::string line = "gate: ";
  line += gate_reason_name(reason.kind);
  if (has_test_case(reason)) {
    line += ": " + full_name(reason.suite, reason.name);
  }
  return line;
}

}  // namespace

std::string_view gate_reason_name(GateReasonKind kind) {
  return REASON_NAMES[static_cast<std::size_t>(kind)];
}

std::vector<std::string> gate_reason_lines(
    const std::vector<GateReason>& reasons) {
  const std::size_t shown = std::min(reasons.size(), MAX_REASON_LINES);
  std::vector<std::string> lines;
  for (const GateReason& reason : std::span(reasons).first(shown)) {
    lines.push_back(reason_line(reason));
  }
  if (const std::size_t more = reasons.size() - shown; more > 0) {
    lines.push_back("... and " + std::to_string(more) + " more.");
  }
  return lines;
}

Gate::Gate(AllowedSkips allowed_skips)
    : _allowed_skips(std::move(allowed_skips)) {}

void Gate::add(GateReasonKind kind) { add_reason({.kind = kind}); }

void Gate::add(GateReasonKind kind, const TestCase& test_case) {
  add_reason({.kind = kind,
              .suite = std::string(test_case.suite),
              .name = std::string(test_case.name)});
}

void Gate::judge(const TestResult& result) {
  switch (result.status) {
    case TestStatus::PASSED:
      judge_checks(result);
      return;
    case TestStatus::SKIPPED:
      judge_skip(*result.test_case);
      return;
    case TestStatus::FAILED:
      return;
  }
}

void Gate::complete() { _complete = true; }

const std::vector<GateReason>& Gate::reasons() const { return _reasons; }

GateResult Gate::result() const {
  return {.passed = _complete && _reasons.empty(), .reasons = _reasons};
}

void Gate::add_reason(const GateReason& reason) {
  if (_known.insert(reason).second) {
    _reasons.push_back(reason);
  }
}

// One pass of a benchmark usually has no check.
void Gate::judge_checks(const TestResult& result) {
  if (result.test_case->kind == Kind::BENCH) {
    return;
  }
  if (result.checks == 0) {
    add(GateReasonKind::NO_CHECKS, *result.test_case);
  } else if (result.checks == result.succeeds) {
    add(GateReasonKind::ONLY_SUCCEED, *result.test_case);
  }
}

void Gate::judge_skip(const TestCase& test_case) {
  const std::string skipped = full_name(test_case.suite, test_case.name);
  if (std::ranges::find(_allowed_skips, skipped) == _allowed_skips.end()) {
    add(GateReasonKind::SKIP_NOT_ALLOWED, test_case);
  }
}

}  // namespace sueve::detail
