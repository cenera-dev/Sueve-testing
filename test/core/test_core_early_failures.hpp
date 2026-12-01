#ifndef TEST_CORE_EARLY_FAILURES_HPP
#define TEST_CORE_EARLY_FAILURES_HPP

#include <array>
#include <vector>

#include "core/sueve_core_context_impl.hpp"
#include "sueve/sueve_core_events.hpp"

namespace sueve_test {

class RunLevelFailureKeeper final : public sueve::Reporter {
 public:
  void on_run_level_failure(const sueve::Failure& failure) override {
    _failures.push_back(failure);
  }

  const std::vector<sueve::Failure>& failures() const { return _failures; }

 private:
  std::vector<sueve::Failure> _failures;
};

inline std::vector<sueve::Failure> take_early_failures() {
  RunLevelFailureKeeper keeper;
  const std::array<sueve::Reporter*, 1> reporters{&keeper};
  const sueve::detail::RunScope run(sueve::detail::EarlierFailures::TAKE);
  sueve::detail::send_run_level_failures(reporters);
  return keeper.failures();
}

// For code before main() that takes the early failures. Those of other files
// must still fail the run, also when an exception ends that code.
class EarlyFailureGuard {
 public:
  EarlyFailureGuard() = default;
  ~EarlyFailureGuard() { sueve::detail::record_failures(_failures); }
  EarlyFailureGuard(const EarlyFailureGuard&) = delete;
  EarlyFailureGuard& operator=(const EarlyFailureGuard&) = delete;

 private:
  std::vector<sueve::Failure> _failures = take_early_failures();
};

}  // namespace sueve_test

#endif  // TEST_CORE_EARLY_FAILURES_HPP
