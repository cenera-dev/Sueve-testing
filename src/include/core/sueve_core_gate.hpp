#ifndef SUEVE_CORE_GATE_HPP
#define SUEVE_CORE_GATE_HPP

#include <compare>
#include <cstddef>
#include <cstdint>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "core/sueve_core_allowed_skips.hpp"
#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_core_test_case.hpp"

namespace sueve::detail {

enum class GateReasonKind : std::uint8_t {
  NO_MATCH,
  NO_TESTS_RAN,
  NO_CHECKS,
  ONLY_SUCCEED,
  SKIP_NOT_ALLOWED,
  BENCH_WITHOUT_NDEBUG
};

constexpr std::size_t GATE_REASON_KIND_COUNT =
    static_cast<std::size_t>(GateReasonKind::BENCH_WITHOUT_NDEBUG) + 1;

[[nodiscard]] std::string_view gate_reason_name(GateReasonKind kind);

// Owns a copy of the names: the module that has them can be unloaded. Both are
// empty for a reason that belongs to no test case.
struct GateReason {
  GateReasonKind kind = GateReasonKind::NO_MATCH;
  std::string suite;
  std::string name;

  auto operator<=>(const GateReason&) const = default;
};

struct GateResult {
  bool passed = false;
  std::vector<GateReason> reasons;
};

// One line for each reason, `gate: no_checks: S.N`, at most ten, then the
// number of the others.
[[nodiscard]] std::vector<std::string> gate_reason_lines(
    const std::vector<GateReason>& reasons);

// The reasons why a strict run fails, in the order of the run. A reason that
// occurs again, for example in the next repeat, is kept one time.
class Gate {
 public:
  explicit Gate(AllowedSkips allowed_skips);

  void add(GateReasonKind kind);
  void add(GateReasonKind kind, const TestCase& test_case);

  // The result of a test case that the run started. A test case that fail-fast
  // stopped did not start.
  void judge(const TestResult& result);

  // Call it after the last repeat. A run that stops before it proves nothing,
  // so its gate does not pass.
  void complete();

  [[nodiscard]] const std::vector<GateReason>& reasons() const;
  [[nodiscard]] GateResult result() const;

 private:
  void add_reason(const GateReason& reason);
  void judge_checks(const TestResult& result);
  void judge_skip(const TestCase& test_case);

  AllowedSkips _allowed_skips;
  std::vector<GateReason> _reasons;
  std::set<GateReason> _known;
  bool _complete = false;
};

}  // namespace sueve::detail

#endif  // SUEVE_CORE_GATE_HPP
