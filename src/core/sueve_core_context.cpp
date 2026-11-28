#include "sueve/sueve_core_context.hpp"

#include <algorithm>
#include <source_location>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "core/sueve_core_context_impl.hpp"
#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_core_test_case.hpp"

namespace sueve {

namespace {

struct ActiveTest {
  std::span<Reporter* const> reporters;
  detail::TestOutcome outcome;
  bool skipped = false;
};

struct ContextState {
  ActiveTest active;
  std::vector<Failure> run_level_failures;
};

ContextState& context_state() {
  static ContextState state;
  return state;
}

bool in_test_case(const ContextState& state) {
  return state.active.outcome.result.test_case != nullptr;
}

Failure make_failure(const std::source_location& location, bool fatal,
                     std::string message) {
  return Failure{.file = location.file_name(),
                 .line = location.line(),
                 .fatal = fatal,
                 .message = std::move(message)};
}

void notify_failure(const ActiveTest& active, const Failure& failure) {
  for (Reporter* reporter : active.reporters) {
    reporter->on_assertion_failed(*active.outcome.result.test_case, failure);
  }
}

TestStatus final_status(const ActiveTest& active) {
  if (!active.outcome.result.failures.empty()) {
    return TestStatus::FAILED;
  }
  return active.skipped ? TestStatus::SKIPPED : TestStatus::PASSED;
}

}  // namespace

void report_failure(const std::source_location& location, bool fatal,
                    std::string message) {
  ContextState& state = context_state();
  Failure failure = make_failure(location, fatal, std::move(message));
  if (!in_test_case(state)) {
    state.run_level_failures.push_back(std::move(failure));
    return;
  }
  // A reporter may report again, which can reallocate the failure list.
  const Failure notified = failure;
  state.active.outcome.result.failures.push_back(std::move(failure));
  notify_failure(state.active, notified);
}

void report_skip(const std::source_location& location, std::string reason) {
  ContextState& state = context_state();
  if (!in_test_case(state) || state.active.skipped) {
    return;
  }
  state.active.skipped = true;
  state.active.outcome.skip_location = location;
  state.active.outcome.result.skip_reason = std::move(reason);
}

bool has_fatal_failure() {
  return std::ranges::any_of(context_state().active.outcome.result.failures,
                             &Failure::fatal);
}

namespace detail {

void begin_test_case(const TestCase& test_case,
                     std::span<Reporter* const> reporters) {
  context_state().active = ActiveTest{
      .reporters = reporters, .outcome = {.result = {.test_case = &test_case}}};
}

bool is_skipped() { return context_state().active.skipped; }

TestOutcome end_test_case() {
  ActiveTest finished = std::exchange(context_state().active, ActiveTest{});
  finished.outcome.result.status = final_status(finished);
  return std::move(finished.outcome);
}

std::span<const Failure> run_level_failures() {
  return context_state().run_level_failures;
}

void clear_run_level_failures() { context_state().run_level_failures.clear(); }

}  // namespace detail

}  // namespace sueve
