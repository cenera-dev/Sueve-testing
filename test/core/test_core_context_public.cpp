#include <array>
#include <cstddef>
#include <source_location>
#include <span>
#include <string>
#include <vector>

#include "core/test_core_event_recorder.hpp"
#include "core/test_core_fake_host.hpp"
#include "sueve/sueve_core_context.hpp"
#include "sueve/sueve_core_entry.hpp"
#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_core_run_config.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

struct Counts {
  bool has_fatal = false;
  std::size_t fatal = 99;
  std::size_t recorded = 99;
};

Counts current_counts() {
  return Counts{.has_fatal = sueve::has_fatal_failure(),
                .fatal = sueve::fatal_failure_count(),
                .recorded = sueve::detail::recorded_fatal_failures()};
}

bool in_nested_run = false;
std::source_location target_location;
std::vector<Counts> seen_counts;

// The control case of the counts: a target outside the nested run reports
// nothing.
void expect_no_fatal_failure() {
  EXPECT_FALSE(sueve::has_fatal_failure());
  EXPECT_EQ(sueve::fatal_failure_count(), 0U);
}

TEST(ContextPublicTarget, Fails) {
  if (!in_nested_run) {
    expect_no_fatal_failure();
    return;
  }
  sueve::report_failure(std::source_location{}, false, "first");
  seen_counts.push_back(current_counts());
  sueve::report_failure(target_location, true, "second");
  seen_counts.push_back(current_counts());
}

TEST(ContextPublicTarget, Skips) {
  if (!in_nested_run) {
    expect_no_fatal_failure();
    return;
  }
  sueve::report_skip(target_location, "reason");
  seen_counts.push_back(current_counts());
}

class RunStartReporter final : public sueve::Reporter {
 public:
  void on_run_start(const sueve::RunInfo& /*info*/) override {
    sueve::report_skip(target_location, "too early");
    seen_counts.push_back(current_counts());
  }
};

class ResultReporter final : public sueve::Reporter {
 public:
  void on_test_end(const sueve::TestResult& result) override {
    _results.push_back(result);
  }

  const std::vector<sueve::TestResult>& results() const { return _results; }

 private:
  std::vector<sueve::TestResult> _results;
};

int run_target(const std::string& name,
               std::span<sueve::Reporter* const> reporters) {
  sueve_test::FakeHost host;
  return sueve::run_all(
      sueve::RunConfig{.filter = "ContextPublicTarget." + name}, host,
      reporters);
}

int inner_exit_code = 99;

TEST(ContextPublicTarget, FailsAndRunsAnother) {
  if (!in_nested_run) {
    expect_no_fatal_failure();
    return;
  }
  if (seen_counts.empty()) {
    sueve::report_failure(target_location, true, "outer");
    seen_counts.push_back(current_counts());
    inner_exit_code = run_target("Fails", {});
    seen_counts.push_back(current_counts());
  }
}

class NestedRun {
 public:
  NestedRun() { in_nested_run = true; }
  ~NestedRun() { in_nested_run = false; }
  NestedRun(const NestedRun&) = delete;
  NestedRun& operator=(const NestedRun&) = delete;
};

int run_nested(const std::string& name,
               std::span<sueve::Reporter* const> reporters = {}) {
  seen_counts.clear();
  inner_exit_code = 99;
  const NestedRun nested;
  return run_target(name, reporters);
}

TEST(ContextPublicTest, FailuresReachTheRunner) {
  sueve_test::EventRecorder recorder;
  const std::array<sueve::Reporter*, 1> reporters{&recorder};
  EXPECT_EQ(run_nested("Fails", reporters), 1);
  EXPECT_EQ(
      recorder.events(),
      (std::vector<std::string>{
          "run_start 1", "iteration_start 1", "suite_start ContextPublicTarget",
          "test_start ContextPublicTarget.Fails", "failure first",
          "fatal_failure second", "test_end ContextPublicTarget.Fails FAILED",
          "suite_end ContextPublicTarget", "iteration_end 1", "run_end 1"}));
}

TEST(ContextPublicTest, FailureKeepsItsLocation) {
  target_location = std::source_location::current();
  ResultReporter results;
  const std::array<sueve::Reporter*, 1> reporters{&results};
  run_nested("Fails", reporters);
  ASSERT_EQ(results.results().size(), 1U);
  const std::vector<sueve::Failure>& failures = results.results()[0].failures;
  ASSERT_EQ(failures.size(), 2U);
  EXPECT_EQ(failures[1].file, target_location.file_name());
  EXPECT_EQ(failures[1].line, target_location.line());
}

TEST(ContextPublicTest, FatalFailuresAreCounted) {
  run_nested("Fails");
  ASSERT_EQ(seen_counts.size(), 2U);
  EXPECT_FALSE(seen_counts[0].has_fatal);
  EXPECT_EQ(seen_counts[0].fatal, 0U);
  EXPECT_EQ(seen_counts[0].recorded, 0U);
  EXPECT_TRUE(seen_counts[1].has_fatal);
  EXPECT_EQ(seen_counts[1].fatal, 1U);
  EXPECT_EQ(seen_counts[1].recorded, 1U);
}

TEST(ContextPublicTest, SkipReachesTheRunner) {
  target_location = std::source_location::current();
  ResultReporter results;
  const std::array<sueve::Reporter*, 1> reporters{&results};
  EXPECT_EQ(run_nested("Skips", reporters), 0);
  ASSERT_EQ(results.results().size(), 1U);
  const sueve::TestResult& result = results.results()[0];
  EXPECT_EQ(result.status, sueve::TestStatus::SKIPPED);
  EXPECT_EQ(result.skip_reason, "reason");
  EXPECT_EQ(result.skip_file, target_location.file_name());
  EXPECT_EQ(result.skip_line, target_location.line());
}

TEST(ContextPublicTest, RunLevelFailureIsOnlyInTheRecordedCount) {
  RunStartReporter run_start;
  sueve_test::EventRecorder recorder;
  const std::array<sueve::Reporter*, 2> reporters{&run_start, &recorder};
  EXPECT_EQ(run_nested("Skips", reporters), 1);
  EXPECT_EQ(seen_counts.size(), 2U);
  for (const Counts& counts : seen_counts) {
    EXPECT_FALSE(counts.has_fatal);
    EXPECT_EQ(counts.fatal, 0U);
    EXPECT_EQ(counts.recorded, 1U);
  }
  ASSERT_GE(recorder.events().size(), 2U);
  EXPECT_EQ(recorder.events()[1],
            "fatal_run_level_failure SKIP() was called outside a test case: "
            "too early");
}

TEST(ContextPublicTest, NestedRunLeavesTheCountsOfTheOuterRun) {
  EXPECT_EQ(run_nested("FailsAndRunsAnother"), 1);
  EXPECT_EQ(inner_exit_code, 1);
  ASSERT_EQ(seen_counts.size(), 4U);
  for (const Counts& counts :
       {seen_counts[0], seen_counts[2], seen_counts[3]}) {
    EXPECT_TRUE(counts.has_fatal);
    EXPECT_EQ(counts.fatal, 1U);
    EXPECT_EQ(counts.recorded, 1U);
  }
  EXPECT_FALSE(seen_counts[1].has_fatal);
  EXPECT_EQ(seen_counts[1].fatal, 0U);
  EXPECT_EQ(seen_counts[1].recorded, 0U);
}

}  // namespace
