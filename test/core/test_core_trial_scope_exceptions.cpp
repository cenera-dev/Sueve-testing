#include <array>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "core/sueve_core_context_impl.hpp"
#include "core/sueve_core_exceptions.hpp"
#include "core/sueve_core_runner.hpp"
#include "core/test_core_event_recorder.hpp"
#include "core/test_core_fake_host.hpp"
#include "sueve/sueve_core_context.hpp"
#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_core_test_case.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

using sueve::Reporter;
using sueve::TestCase;
using sueve::detail::record_failures;
using sueve::detail::run_guarded;
using sueve::detail::TrialScope;
using Lines = std::vector<std::string>;

constexpr TestCase case_of(std::string_view suite, std::string_view name,
                           sueve::RunFn run) {
  return {.suite = suite,
          .name = name,
          .location = {},
          .run = run,
          .suite_hooks = {}};
}

Lines body_events(sueve::RunFn body) {
  sueve_test::FakeHost host;
  sueve_test::EventRecorder recorder;
  const std::array<Reporter*, 1> reporters{&recorder};
  const std::array tests{case_of("A", "1", body),
                         case_of("A", "2", [] { ADD_FAILURE(); })};
  sueve::detail::run_tests(tests, {}, host, reporters);
  Lines events = recorder.events();
  std::erase_if(events, [](const std::string& event) {
    return event.find("failure") == std::string::npos &&
           event.find("test_end") == std::string::npos;
  });
  return events;
}

void throw_described() { throw std::runtime_error("planted"); }
void throw_unknown() { throw 1; }

void drop_trial_with_exceptions() {
  const TrialScope trial;
  run_guarded(throw_described, "body()");
  run_guarded(throw_unknown, "body()");
}

TEST(TrialScopeExceptionsTest, AnExceptionInATrialGoesToTheTrial) {
  EXPECT_EQ(
      body_events(drop_trial_with_exceptions),
      (Lines{"test_end A.1 PASSED", "failure Failed", "test_end A.2 FAILED"}));
}

void report_trial_with_exceptions() {
  TrialScope trial;
  run_guarded(throw_described, "body()");
  run_guarded(throw_unknown, "body()");
  record_failures(trial.end());
}

TEST(TrialScopeExceptionsTest, AReportedExceptionIsAUsualFailure) {
  EXPECT_EQ(
      body_events(report_trial_with_exceptions),
      (Lines{"fatal_failure C++ exception with description \"planted\" " +
                 std::string("thrown in body()."),
             "fatal_failure Unknown C++ exception thrown in body().",
             "test_end A.1 FAILED", "failure Failed", "test_end A.2 FAILED"}));
}

void leave_trial() {
  const TrialScope trial;
  ADD_FAILURE();
  throw_unknown();
}

TEST(TrialScopeExceptionsTest, AnExceptionThatLeavesATrialEndsIt) {
  EXPECT_EQ(
      body_events([] { run_guarded(leave_trial, "body()"); }),
      (Lines{"fatal_failure Unknown C++ exception thrown in body().",
             "test_end A.1 FAILED", "failure Failed", "test_end A.2 FAILED"}));
}

class ThrowingReporter final : public Reporter {
 public:
  void on_test_start(const TestCase& /*test_case*/) override {
    throw_unknown();
  }
};

void leave_nested_run() {
  sueve_test::FakeHost host;
  ThrowingReporter throwing;
  const std::array<Reporter*, 1> reporters{&throwing};
  const std::array tests{case_of("I", "1", [] {})};
  sueve::detail::run_tests(tests, {}, host, reporters);
}

void drop_trial_with_left_run() {
  const TrialScope trial;
  run_guarded(leave_nested_run, "body()");
  ADD_FAILURE();
}

TEST(TrialScopeExceptionsTest, TheTrialIsActiveAfterAnExceptionEndsANestedRun) {
  EXPECT_EQ(
      body_events(drop_trial_with_left_run),
      (Lines{"test_end A.1 PASSED", "failure Failed", "test_end A.2 FAILED"}));
}

}  // namespace
