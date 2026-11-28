#include "sueve/sueve_core_context.hpp"

#include <algorithm>
#include <cstddef>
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
  TestResult result;
  bool skipped = false;
};

struct SuiteScope {
  bool active = false;
  std::span<Reporter* const> reporters;
  std::vector<Failure> failures;
};

struct ContextState {
  ActiveTest active;
  SuiteScope suite;
  std::vector<Failure> run_level_failures;
};

ContextState& context_state() {
  static ContextState state;
  return state;
}

bool in_test_case(const ContextState& state) {
  return state.active.result.test_case != nullptr;
}

std::span<const Failure> current_failures(const ContextState& state) {
  if (!in_test_case(state) && state.suite.active) {
    return state.suite.failures;
  }
  return state.active.result.failures;
}

Failure make_failure(const std::source_location& location, bool fatal,
                     std::string message) {
  return Failure{.file = location.file_name(),
                 .line = location.line(),
                 .fatal = fatal,
                 .message = std::move(message)};
}

// A reporter may report again, which can reallocate the failure lists, so
// the reporters get a copy.
void record_test_failure(ActiveTest& active, Failure failure) {
  const Failure notified = failure;
  active.result.failures.push_back(std::move(failure));
  for (Reporter* reporter : active.reporters) {
    reporter->on_assertion_failed(*active.result.test_case, notified);
  }
}

void record_suite_failure(SuiteScope& suite, Failure failure) {
  const Failure notified = failure;
  suite.failures.push_back(std::move(failure));
  for (Reporter* reporter : suite.reporters) {
    reporter->on_run_level_failure(notified);
  }
}

std::string skip_outside_test_case_message(const std::string& reason) {
  std::string message = "SKIP() was called outside a test case";
  if (!reason.empty()) {
    message += ": ";
    message += reason;
  }
  return message;
}

TestStatus final_status(const ActiveTest& active) {
  if (!active.result.failures.empty()) {
    return TestStatus::FAILED;
  }
  return active.skipped ? TestStatus::SKIPPED : TestStatus::PASSED;
}

}  // namespace

void report_failure(const std::source_location& location, bool fatal,
                    std::string message) {
  ContextState& state = context_state();
  Failure failure = make_failure(location, fatal, std::move(message));
  if (in_test_case(state)) {
    record_test_failure(state.active, std::move(failure));
    return;
  }
  if (state.suite.active) {
    record_suite_failure(state.suite, std::move(failure));
    return;
  }
  state.run_level_failures.push_back(std::move(failure));
}

void report_skip(const std::source_location& location, std::string reason) {
  ContextState& state = context_state();
  if (!in_test_case(state)) {
    report_failure(location, true, skip_outside_test_case_message(reason));
    return;
  }
  if (state.active.skipped) {
    return;
  }
  state.active.skipped = true;
  state.active.result.skip_reason = std::move(reason);
  state.active.result.skip_file = location.file_name();
  state.active.result.skip_line = location.line();
}

bool has_fatal_failure() {
  return std::ranges::any_of(current_failures(context_state()),
                             &Failure::fatal);
}

std::size_t fatal_failure_count() {
  return static_cast<std::size_t>(std::ranges::count_if(
      current_failures(context_state()), &Failure::fatal));
}

namespace detail {

void begin_test_case(const TestCase& test_case,
                     std::span<Reporter* const> reporters) {
  context_state().active =
      ActiveTest{.reporters = reporters, .result = {.test_case = &test_case}};
}

bool is_skipped() { return context_state().active.skipped; }

TestResult end_test_case() {
  ActiveTest finished = std::exchange(context_state().active, ActiveTest{});
  finished.result.status = final_status(finished);
  return std::move(finished.result);
}

void begin_suite_scope(std::span<Reporter* const> reporters) {
  context_state().suite = SuiteScope{.active = true, .reporters = reporters};
}

std::vector<Failure> end_suite_scope() {
  return std::exchange(context_state().suite, SuiteScope{}).failures;
}

std::span<const Failure> run_level_failures() {
  return context_state().run_level_failures;
}

void clear_run_level_failures() { context_state().run_level_failures.clear(); }

}  // namespace detail

}  // namespace sueve
