#include "core/sueve_core_gate.hpp"

#include <array>
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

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

}  // namespace

std::string_view gate_reason_name(GateReasonKind kind) {
  return REASON_NAMES[static_cast<std::size_t>(kind)];
}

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
      add(GateReasonKind::SKIP_NOT_ALLOWED, *result.test_case);
      return;
    case TestStatus::FAILED:
      return;
  }
}

const std::vector<GateReason>& Gate::reasons() const { return _reasons; }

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

}  // namespace sueve::detail
