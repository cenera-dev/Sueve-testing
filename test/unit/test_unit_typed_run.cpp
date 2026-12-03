#include <algorithm>
#include <array>
#include <iterator>
#include <string>
#include <string_view>
#include <vector>

#include "core/sueve_core_runner.hpp"
#include "core/test_core_event_recorder.hpp"
#include "core/test_core_fake_host.hpp"
#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_core_registry.hpp"
#include "sueve/sueve_core_run_config.hpp"
#include "sueve/sueve_core_test_case.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

using Lines = std::vector<std::string>;

Lines& step_log() {
  static Lines log;
  return log;
}

bool fail_for_double = false;

template <typename T>
constexpr std::string_view NAME_OF = "?";
template <>
constexpr std::string_view NAME_OF<int> = "int";
template <>
constexpr std::string_view NAME_OF<double> = "double";

template <typename T>
class TypedRun : public sueve::Test {
 public:
  static void set_up_test_suite() {
    step_log().push_back("set_up " + std::string(NAME_OF<T>));
  }
  static void tear_down_test_suite() { step_log().emplace_back("tear_down"); }

 protected:
  void set_up() override { _value = T{2}; }
  T value() const { return _value; }

 private:
  T _value{};
};

TYPED_TEST_SUITE(TypedRun, sueve::Types<int, double>);

TYPED_TEST(TypedRun, Logs) {
  step_log().push_back("Logs " + std::string(NAME_OF<TypeParam>));
  EXPECT_EQ(this->value(), TypeParam{2});
}

TYPED_TEST(TypedRun, FailsForDouble) {
  EXPECT_FALSE(fail_for_double && NAME_OF<TypeParam> == "double");
}

std::vector<sueve::TestCase> typed_run_cases() {
  std::vector<sueve::TestCase> cases;
  std::ranges::copy_if(sueve::registered_tests(), std::back_inserter(cases),
                       [](const sueve::TestCase& test_case) {
                         return test_case.suite.starts_with("TypedRun/");
                       });
  return cases;
}

struct NestedRun {
  int exit_code = 0;
  Lines events;
  Lines steps;
};

NestedRun run_typed_cases(const sueve::RunConfig& config) {
  step_log().clear();
  sueve_test::EventRecorder recorder;
  sueve_test::FakeHost host;
  const std::array<sueve::Reporter*, 1> reporters{&recorder};
  const int exit_code =
      sueve::detail::run_tests(typed_run_cases(), config, host, reporters);
  return {
      .exit_code = exit_code, .events = recorder.events(), .steps = step_log()};
}

Lines events_starting_with(const Lines& events, std::string_view start) {
  Lines found;
  std::ranges::copy_if(
      events, std::back_inserter(found),
      [start](const std::string& event) { return event.starts_with(start); });
  return found;
}

TEST(TypedRunTest, EachTypeIsASuiteWithItsHooks) {
  const NestedRun run = run_typed_cases({});
  EXPECT_EQ(run.exit_code, 0);
  EXPECT_EQ(run.steps, (Lines{"set_up int", "Logs int", "tear_down",
                              "set_up double", "Logs double", "tear_down"}));
  EXPECT_EQ(events_starting_with(run.events, "suite_start"),
            (Lines{"suite_start TypedRun/0", "suite_start TypedRun/1"}));
}

TEST(TypedRunTest, AFilterSelectsByIndexAndName) {
  EXPECT_EQ(run_typed_cases({.filter = "TypedRun/1.*"}).steps,
            (Lines{"set_up double", "Logs double", "tear_down"}));
  EXPECT_EQ(run_typed_cases({.filter = "*/0.Logs"}).steps,
            (Lines{"set_up int", "Logs int", "tear_down"}));
  EXPECT_EQ(run_typed_cases({.filter = "*.Logs-TypedRun/0.*"}).steps,
            (Lines{"set_up double", "Logs double", "tear_down"}));
}

TEST(TypedRunTest, AListHasTheFullNames) {
  sueve_test::FakeHost host;
  const std::vector<sueve::TestCase> cases = typed_run_cases();
  EXPECT_EQ(sueve::detail::run_tests(cases, {.list_tests = true}, host, {}), 0);
  EXPECT_EQ(host.text(),
            "TypedRun/0.Logs\nTypedRun/0.FailsForDouble\n"
            "TypedRun/1.Logs\nTypedRun/1.FailsForDouble\n");
}

TEST(TypedRunTest, AFailureNamesTheTestCaseOfItsType) {
  fail_for_double = true;
  const NestedRun run = run_typed_cases({});
  fail_for_double = false;
  EXPECT_EQ(run.exit_code, 1);
  EXPECT_EQ(events_starting_with(run.events, "test_end"),
            (Lines{"test_end TypedRun/0.Logs PASSED",
                   "test_end TypedRun/0.FailsForDouble PASSED",
                   "test_end TypedRun/1.Logs PASSED",
                   "test_end TypedRun/1.FailsForDouble FAILED"}));
}

}  // namespace
