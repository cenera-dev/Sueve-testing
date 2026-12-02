#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#include "core/test_core_event_recorder.hpp"
#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_core_test_case.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

using sueve::Reporter;
using Events = std::vector<std::string>;

static_assert(std::has_virtual_destructor_v<Reporter>);

constexpr sueve::TestCase TEST_CASE{
    .suite = "Suite", .name = "Name", .location = {}, .suite_hooks = {}};

sueve::Failure failure_without_file(std::string message) {
  return {.file = {}, .message = std::move(message)};
}

sueve::TestResult passed_result() {
  sueve::TestResult result;
  result.test_case = &TEST_CASE;
  return result;
}

void send_all_events(Reporter& reporter) {
  reporter.on_run_start({});
  reporter.on_iteration_start(1, {});
  reporter.on_suite_start({.name = "Suite"});
  reporter.on_test_start(TEST_CASE);
  reporter.on_assertion_failed(TEST_CASE, failure_without_file("failed"));
  reporter.on_run_level_failure(failure_without_file("outside"));
  reporter.on_bench_result(TEST_CASE, {.iterations = 3, .samples_ns = {}});
  reporter.on_test_end(passed_result());
  reporter.on_suite_end({.name = "Suite"});
  reporter.on_iteration_end(1, {});
  reporter.on_run_end({});
  reporter.on_warning("warning text");
  reporter.on_error("error text");
}

// Qualified calls: the overrides record any event that a base function sends.
void call_all_base_functions(sueve_test::EventRecorder& recorder) {
  recorder.Reporter::on_run_start({});
  recorder.Reporter::on_iteration_start(1, {});
  recorder.Reporter::on_suite_start({.name = "Suite"});
  recorder.Reporter::on_test_start(TEST_CASE);
  recorder.Reporter::on_assertion_failed(TEST_CASE,
                                         failure_without_file("failed"));
  recorder.Reporter::on_run_level_failure(failure_without_file("outside"));
  recorder.Reporter::on_bench_result(TEST_CASE,
                                     {.iterations = 3, .samples_ns = {}});
  recorder.Reporter::on_test_end(passed_result());
  recorder.Reporter::on_suite_end({.name = "Suite"});
  recorder.Reporter::on_iteration_end(1, {});
  recorder.Reporter::on_run_end({});
  recorder.Reporter::on_warning("warning text");
  recorder.Reporter::on_error("error text");
}

class WarningReporter final : public Reporter {
 public:
  void on_warning(std::string_view text) override { _text += text; }
  const std::string& text() const { return _text; }

 private:
  std::string _text;
};

TEST(ReporterTest, BaseEventFunctionsDoNothing) {
  sueve_test::EventRecorder recorder;
  call_all_base_functions(recorder);
  EXPECT_EQ(recorder.events(), Events{});
}

TEST(ReporterTest, EachEventFunctionCanBeOverridden) {
  sueve_test::EventRecorder recorder;
  send_all_events(recorder);
  EXPECT_EQ(recorder.events(),
            (Events{"run_start 0", "iteration_start 1", "suite_start Suite",
                    "test_start Suite.Name", "failure failed",
                    "run_level_failure outside", "bench_result Suite.Name 3",
                    "test_end Suite.Name PASSED", "suite_end Suite",
                    "iteration_end 1", "run_end 0", "warning warning text",
                    "error error text"}));
}

TEST(ReporterTest, OneOverrideLeavesTheOtherEventsEmpty) {
  WarningReporter reporter;
  send_all_events(reporter);
  EXPECT_EQ(reporter.text(), "warning text");
}

TEST(RunSummaryTest, TheDurationInNanosecondsIsTheLastMember) {
  const sueve::RunSummary empty;
  EXPECT_EQ(empty.duration_ns, 0);
  const sueve::RunSummary summary{.failed = {},
                                  .skipped = {},
                                  .duration_ms = 1,
                                  .exit_code = 2,
                                  .duration_ns = 3};
  const auto& [test_count, suite_count, passed, failed, skipped, sixth, seventh,
               eighth] = summary;
  EXPECT_EQ(sixth, 1);
  EXPECT_EQ(seventh, 2);
  EXPECT_EQ(eighth, 3);
}

TEST(TestResultTest, TheNewMembersAreEmptyByDefault) {
  const sueve::TestResult result;
  EXPECT_EQ(result.duration_ns, 0);
  EXPECT_FALSE(result.bench.has_value());
  EXPECT_FALSE(result.property.has_value());
  EXPECT_TRUE(result.artifacts.empty());
  EXPECT_EQ(result.checks, 0U);
  EXPECT_EQ(result.succeeds, 0U);
}

TEST(TestResultTest, TheNewMembersFollowTheOldOnesInOrder) {
  const sueve::TestResult result{
      .failures = {},
      .skip_reason = {},
      .skip_file = {},
      .duration_ms = 1,
      .duration_ns = 2,
      .bench = sueve::BenchResult{.iterations = 3, .samples_ns = {}},
      .property = sueve::PropertyResult{.cases = 4, .counterexample = {}},
      .artifacts = {{.path = "path", .label = "label"}},
      .checks = 5,
      .succeeds = 6};
  const auto& [test_case, status, failures, skip_reason, skip_file, skip_line,
               seventh, eighth, ninth, tenth, eleventh, twelfth, thirteenth] =
      result;
  EXPECT_EQ(seventh, 1);
  EXPECT_EQ(eighth, 2);
  EXPECT_EQ(twelfth, 5U);
  EXPECT_EQ(thirteenth, 6U);
  static_assert(
      std::is_same_v<decltype(ninth), const std::optional<sueve::BenchResult>>);
  static_assert(std::is_same_v<decltype(tenth),
                               const std::optional<sueve::PropertyResult>>);
  static_assert(
      std::is_same_v<decltype(eleventh), const std::vector<sueve::Artifact>>);
}

}  // namespace
