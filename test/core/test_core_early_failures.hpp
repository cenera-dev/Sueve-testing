#ifndef TEST_CORE_EARLY_FAILURES_HPP
#define TEST_CORE_EARLY_FAILURES_HPP

#include <array>
#include <exception>
#include <string>
#include <vector>

#include "core/sueve_core_config.hpp"
#include "core/sueve_core_context_impl.hpp"
#include "sueve/sueve_core_context.hpp"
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

inline std::vector<std::string> take_early_messages() {
  std::vector<std::string> messages;
  for (const sueve::Failure& failure : take_early_failures()) {
    messages.push_back(failure.message);
  }
  return messages;
}

#ifdef SUEVE_HAS_EXCEPTIONS

template <typename Step>
auto run_and_record_after_exception(
    Step step, const std::vector<sueve::Failure>& failures) {
  try {
    return step();
  } catch (...) {
    sueve::detail::record_failures(failures);
    throw;
  }
}

#else

template <typename Step>
auto run_and_record_after_exception(
    Step step, const std::vector<sueve::Failure>& /*failures*/) {
  return step();
}

#endif

// For code before main() that takes the early failures. Those of other files
// must still fail the run, also when an exception ends that code. A destructor
// cannot give them back: that can throw, which would end the process.
template <typename Step>
auto keep_early_failures(Step step) {
  const std::vector<sueve::Failure> failures = take_early_failures();
  auto value = run_and_record_after_exception(step, failures);
  sueve::detail::record_failures(failures);
  return value;
}

#ifdef SUEVE_HAS_EXCEPTIONS

// Without memory for the report, the process ends as it does for an exception
// from a static initializer: the run fails, not silently. noexcept alone would
// end it too; the explicit end shows clang-tidy that no exception escapes.
inline void report_exception_before_main() noexcept {
  try {
    sueve::report_failure({}, false, "exception before main()");
  } catch (...) {
    std::terminate();
  }
}

// Only code before main() is in no run. An exception there fails the run, also
// when the filter selects no test that looks at the default object.
template <typename Step>
auto value_before_main(Step step) noexcept -> decltype(step()) {
  try {
    return keep_early_failures(step);
  } catch (...) {
    report_exception_before_main();
    return {};
  }
}

#else

template <typename Step>
auto value_before_main(Step step) noexcept {
  return keep_early_failures(step);
}

#endif

}  // namespace sueve_test

#endif  // TEST_CORE_EARLY_FAILURES_HPP
