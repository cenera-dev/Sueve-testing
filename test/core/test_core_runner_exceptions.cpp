#include <array>
#include <cstdint>
#include <exception>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "core/sueve_core_context_impl.hpp"
#include "core/sueve_core_runner.hpp"
#include "core/test_core_event_recorder.hpp"
#include "core/test_core_fake_host.hpp"
#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_core_test_case.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

using sueve::SuiteHooks;
using sueve::TestCase;
using Lines = std::vector<std::string>;

class LocationRecorder final : public sueve::Reporter {
 public:
  void on_assertion_failed(const TestCase& /*test_case*/,
                           const sueve::Failure& failure) override {
    record(failure);
  }
  void on_run_level_failure(const sueve::Failure& failure) override {
    record(failure);
  }

  const Lines& locations() const { return _locations; }

 private:
  void record(const sueve::Failure& failure) {
    _locations.push_back(std::string(failure.file) + ":" +
                         std::to_string(failure.line));
  }

  Lines _locations;
};

struct Run {
  int exit_code = -1;
  Lines events;
  Lines locations;
};

Run run(const std::vector<TestCase>& tests) {
  sueve_test::FakeHost host;
  sueve_test::EventRecorder events;
  LocationRecorder locations;
  const std::array<sueve::Reporter*, 2> reporters{&events, &locations};
  const int exit_code = sueve::detail::run_tests(tests, {}, host, reporters);
  return Run{.exit_code = exit_code,
             .events = events.events(),
             .locations = locations.locations()};
}

class NullDescription final : public std::exception {
 public:
  const char* what() const noexcept override { return nullptr; }
};

void pass() {}
void throw_described() { throw std::runtime_error("planted"); }
void throw_null_description() { throw NullDescription(); }
void throw_unknown() { throw 1; }

TestCase make_test(std::string_view name, sueve::RunFn body,
                   SuiteHooks hooks = {}) {
  return TestCase{.suite = "A",
                  .name = name,
                  .location = {},
                  .run = body,
                  .suite_hooks = hooks};
}

Run run_body(sueve::RunFn body) {
  return run({make_test("1", body), make_test("2", pass)});
}

Run run_hooks(const SuiteHooks& hooks) {
  return run({make_test("1", pass, hooks)});
}

Lines events_with_failed_body(const std::string& message) {
  return {"run_start 2",
          "iteration_start 1",
          "suite_start A",
          "test_start A.1",
          "fatal_failure " + message,
          "test_end A.1 FAILED",
          "test_start A.2",
          "test_end A.2 PASSED",
          "suite_end A",
          "iteration_end 1",
          "run_end 1"};
}

Lines events_with_failed_set_up(const std::string& message) {
  return {"run_start 1",
          "iteration_start 1",
          "suite_start A",
          "fatal_run_level_failure " + message,
          "test_start A.1",
          "fatal_failure Not run: set_up_test_suite() has a fatal failure.",
          "test_end A.1 FAILED",
          "suite_end A",
          "iteration_end 1",
          "run_end 1"};
}

Lines events_with_failed_tear_down(const std::string& message) {
  return {"run_start 1",
          "iteration_start 1",
          "suite_start A",
          "test_start A.1",
          "test_end A.1 PASSED",
          "fatal_run_level_failure " + message,
          "suite_end A",
          "iteration_end 1",
          "run_end 1"};
}

TEST(RunnerExceptionsTest, ADescribedExceptionFailsItsTest) {
  const Run result = run_body(throw_described);
  EXPECT_EQ(result.exit_code, 1);
  EXPECT_EQ(result.events,
            events_with_failed_body(
                "C++ exception with description \"planted\" thrown in the "
                "test fixture's constructor or destructor."));
}

TEST(RunnerExceptionsTest, ANullDescriptionIsEmptyText) {
  EXPECT_EQ(run_body(throw_null_description).events,
            events_with_failed_body(
                "C++ exception with description \"\" thrown in the test "
                "fixture's constructor or destructor."));
}

TEST(RunnerExceptionsTest, AnUnknownExceptionFailsItsTest) {
  EXPECT_EQ(run_body(throw_unknown).events,
            events_with_failed_body("Unknown C++ exception thrown in the test "
                                    "fixture's constructor or destructor."));
}

TEST(RunnerExceptionsTest, AnExceptionHasNoLocation) {
  EXPECT_EQ(run_body(throw_described).locations, Lines{":0"});
  EXPECT_EQ(run_body(throw_unknown).locations, Lines{":0"});
  EXPECT_EQ(run_hooks({.set_up = throw_described}).locations,
            (Lines{":0", ":0"}));
  EXPECT_EQ(run_hooks({.tear_down = throw_described}).locations, Lines{":0"});
}

class ThrowingFixture final : public sueve::Test {
 public:
  ThrowingFixture() { throw_described(); }

 private:
  void sueve_detail_body() override {}
};

TEST(RunnerExceptionsTest, AFixtureConstructorCanThrow) {
  EXPECT_EQ(run_body(sueve::detail::run_test_object<ThrowingFixture>).events,
            events_with_failed_body(
                "C++ exception with description \"planted\" thrown in the "
                "test fixture's constructor or destructor."));
}

TEST(RunnerExceptionsTest, AnExceptionInSetUpIsAFatalFailure) {
  const Run result = run_hooks({.set_up = throw_described});
  EXPECT_EQ(result.exit_code, 1);
  EXPECT_EQ(result.events,
            events_with_failed_set_up(
                "C++ exception with description \"planted\" thrown in "
                "set_up_test_suite()."));
}

TEST(RunnerExceptionsTest, AnUnknownExceptionInSetUpIsAFatalFailure) {
  EXPECT_EQ(run_hooks({.set_up = throw_unknown}).events,
            events_with_failed_set_up(
                "Unknown C++ exception thrown in set_up_test_suite()."));
}

TEST(RunnerExceptionsTest, AnExceptionInTearDownIsAFatalFailure) {
  const Run result = run_hooks({.tear_down = throw_described});
  EXPECT_EQ(result.exit_code, 1);
  EXPECT_EQ(result.events,
            events_with_failed_tear_down(
                "C++ exception with description \"planted\" thrown in "
                "tear_down_test_suite()."));
}

TEST(RunnerExceptionsTest, AnUnknownExceptionInTearDownIsAFatalFailure) {
  EXPECT_EQ(run_hooks({.tear_down = throw_unknown}).events,
            events_with_failed_tear_down(
                "Unknown C++ exception thrown in tear_down_test_suite()."));
}

int tear_down_calls = 0;

void count_tear_down() { ++tear_down_calls; }

TEST(RunnerExceptionsTest, TearDownRunsAfterAnExceptionInSetUp) {
  tear_down_calls = 0;
  run_hooks({.set_up = throw_unknown, .tear_down = count_tear_down});
  EXPECT_EQ(tear_down_calls, 1);
}

class ThrowingReporter final : public sueve::Reporter {
 public:
  void on_test_start(const TestCase& /*test_case*/) override {
    throw_unknown();
  }
};

bool nested_run_was_left() {
  sueve_test::FakeHost host;
  ThrowingReporter throwing;
  const std::array<sueve::Reporter*, 1> reporters{&throwing};
  const std::array tests{make_test("1", pass)};
  try {
    sueve::detail::run_tests(tests, {.seed = 9}, host, reporters);
  } catch (int) {
    return true;
  }
  return false;
}

struct LeftRun {
  bool left = false;
  const sueve::detail::CurrentRun* before = nullptr;
  const sueve::detail::CurrentRun* after = nullptr;
  std::uint64_t seed_after = 0;
};

LeftRun left_run;

void leave_nested_run() {
  left_run.before = sueve::detail::current_run();
  left_run.left = nested_run_was_left();
  left_run.after = sueve::detail::current_run();
  if (left_run.after != nullptr) {
    left_run.seed_after = left_run.after->seed;
  }
}

TEST(RunnerExceptionsTest, TheOuterRunIsCurrentAfterAnExceptionEndsANestedRun) {
  left_run = {};
  sueve_test::FakeHost host;
  const std::array tests{make_test("1", leave_nested_run)};
  sueve::detail::run_tests(tests, {.seed = 7}, host, {});
  EXPECT_TRUE(left_run.left);
  EXPECT_EQ(left_run.after, left_run.before);
  EXPECT_EQ(left_run.seed_after, 7U);
}

}  // namespace
