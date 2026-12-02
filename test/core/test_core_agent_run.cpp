#include <array>
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

#include "bench/test_bench_baseline_host.hpp"
#include "core/sueve_core_entry_impl.hpp"
#include "core/sueve_core_runner.hpp"
#include "core/test_core_empty_registry.hpp"
#include "core/test_core_fake_host.hpp"
#include "report/sueve_report_results_output.hpp"
#include "sueve/sueve_core_entry.hpp"
#include "sueve/sueve_core_registry.hpp"
#include "sueve/sueve_core_run_config.hpp"
#include "sueve/sueve_core_test_case.hpp"
#include "sueve/sueve_host.hpp"
#include "sueve/sueve_unit.hpp"

// The assertions come after the end of each tested run: in the run, an
// assertion counts for the tested test case.

namespace {

using sueve::ColorMode;
using sueve::LocationStyle;
using sueve::ReporterKind;
using sueve::RunConfig;
using sueve::TestCase;
using sueve::detail::RunPlace;
using Tests = std::vector<TestCase>;

constexpr auto NAMES = std::to_array<std::string_view>(
    {"1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11"});

void do_nothing() {}
void check() { EXPECT_EQ(1, 1); }
void fail() { ADD_FAILURE() << "planned"; }

Tests tests_of(sueve::RunFn body, std::size_t count = 1) {
  Tests tests;
  for (std::size_t index = 0; index < count; ++index) {
    tests.push_back({.suite = "A",
                     .name = NAMES[index],
                     .location = {},
                     .run = body,
                     .suite_hooks = {}});
  }
  return tests;
}

void output_on(sueve::Host& host, const Tests& tests, RunConfig config,
               RunPlace place = RunPlace::OUTERMOST) {
  const sueve_test::EmptyRegistry registry;
  for (const TestCase& test_case : tests) {
    sueve::register_test(test_case);
  }
  config.reporter = ReporterKind::AGENT;
  sueve::detail::run_and_write_results(config, host, {}, place);
}

std::string agent_text(const Tests& tests, const RunConfig& config,
                       RunPlace place = RunPlace::OUTERMOST) {
  sueve_test::MemoryHost host;
  output_on(host, tests, config, place);
  return host.text();
}

std::string second_line(const std::string& text) {
  const std::size_t start = text.find('\n') + 1;
  return text.substr(start, text.find('\n', start) - start);
}

TEST(AgentRunTest, APassedRunPrintsOnlyTheSummary) {
  EXPECT_EQ(agent_text(tests_of(check), {}),
            "sueve: 1 passed, 0 failed, 0 skipped, exit 0\n");
}

TEST(AgentRunTest, AStrictRunHasTheGateInTheSummary) {
  EXPECT_EQ(agent_text(tests_of(check), {.strict = true}),
            "sueve: 1 passed, 0 failed, 0 skipped, exit 0, gate PASSED\n");
  EXPECT_EQ(agent_text(tests_of(do_nothing), {.strict = true}),
            "gate: no_checks: A.1\n"
            "sueve: 1 passed, 0 failed, 0 skipped, exit 1, gate FAILED "
            "(no_checks 1)\n");
}

TEST(AgentRunTest, AFailedTestCaseHasABlockWithTheSeedOfTheRun) {
  const std::string text = agent_text(tests_of(fail), {.seed = 9});
  EXPECT_TRUE(text.starts_with("FAIL A.1\n")) << text;
  EXPECT_TRUE(
      text.ends_with("planned\n"
                     "repro: --filter=A.1 --seed=9\n"
                     "sueve: 0 passed, 1 failed, 0 skipped, exit 1\n"))
      << text;
}

TEST(AgentRunTest, TheLocationStyleIsGccUnlessTheRunSetsOne) {
  sueve_test::FakeHost msvc_host;
  msvc_host.set_location_style(LocationStyle::MSVC);
  output_on(msvc_host, tests_of(fail), {});
  EXPECT_NE(second_line(msvc_host.text()).find(".cpp:"), std::string::npos)
      << msvc_host.text();
  sueve_test::FakeHost other_host;
  output_on(other_host, tests_of(fail),
            {.location_style = LocationStyle::MSVC});
  EXPECT_NE(second_line(other_host.text()).find(".cpp("), std::string::npos)
      << other_host.text();
}

TEST(AgentRunTest, TheAgentReporterHasNoColor) {
  sueve_test::FakeHost host;
  host.output().set_supports_color(true);
  output_on(host, tests_of(fail), {.color = ColorMode::ALWAYS, .strict = true});
  EXPECT_EQ(host.text().find('\x1b'), std::string::npos) << host.text();
  EXPECT_TRUE(host.text().ends_with(", exit 1, gate PASSED\n")) << host.text();
}

TEST(AgentRunTest, AnEarlyStopPrintsTheSummaryWithZeros) {
  EXPECT_EQ(agent_text({}, {}),
            "warning: No tests registered. Check that the test sources are "
            "linked into this executable.\n"
            "sueve: 0 passed, 0 failed, 0 skipped, exit 3\n");
  EXPECT_EQ(agent_text(tests_of(check), {.results_path = "", .strict = true}),
            "error: The path of the results file is empty.\n"
            "sueve: 0 passed, 0 failed, 0 skipped, exit 2, gate FAILED\n");
  EXPECT_EQ(agent_text(tests_of(check), {.filter = "None.*", .strict = true}),
            "warning: No tests matched the filter 'None.*'.\n"
            "gate: no_match\n"
            "sueve: 0 passed, 0 failed, 0 skipped, exit 1, gate FAILED "
            "(no_match 1)\n");
}

TEST(AgentRunTest, AListEndsWithTheSummary) {
  EXPECT_EQ(agent_text(tests_of(check), {.list_tests = true, .strict = true}),
            "A.1\nsueve: 0 passed, 0 failed, 0 skipped, exit 0\n");
}

TEST(AgentRunTest, TheCountOfOtherBlocksNamesAWrittenResultsFile) {
  EXPECT_NE(agent_text(tests_of(fail, 11), {.results_path = "r.json"})
                .find("\n... and 1 more. See the results file.\n"),
            std::string::npos);
  EXPECT_NE(agent_text(tests_of(fail, 11), {.results_path = "r.json"},
                       RunPlace::NESTED)
                .find("\n... and 1 more.\nsueve: "),
            std::string::npos);
}

sueve_test::MemoryHost* host_of_the_run = nullptr;

void check_and_fail_the_next_writes() {
  host_of_the_run->files().fail_writes();
  check();
}

TEST(AgentRunTest, TheSummaryComesAfterAnErrorOfTheLastWrite) {
  sueve_test::MemoryHost host;
  host_of_the_run = &host;
  output_on(host, tests_of(check_and_fail_the_next_writes),
            {.results_path = "r.json"});
  host_of_the_run = nullptr;
  EXPECT_TRUE(host.text().starts_with("error: ")) << host.text();
  EXPECT_TRUE(
      host.text().ends_with("\nsueve: 1 passed, 0 failed, 0 skipped, exit 1\n"))
      << host.text();
}

void fail_and_fail_the_next_writes() {
  host_of_the_run->files().fail_writes();
  fail();
}

TEST(AgentRunTest, AFileThatWasNotWrittenIsNotNamed) {
  sueve_test::MemoryHost host;
  host_of_the_run = &host;
  output_on(host, tests_of(fail_and_fail_the_next_writes, 11),
            {.results_path = "r.json"});
  host_of_the_run = nullptr;
  EXPECT_NE(host.text().find("\n... and 1 more.\nsueve: "), std::string::npos)
      << host.text();
}

class SummaryCheckingSink final : public sueve::OutputSink {
 public:
  void write(std::string_view text) override {
    EXPECT_FALSE(text.starts_with("sueve: ")) << "in the sink";
  }
};

class SummaryCheckingHost final : public sueve::Host {
 public:
  sueve::OutputSink& output() override { return _sink; }
  sueve_test::FakeTimer& timer() override { return _timer; }

 private:
  SummaryCheckingSink _sink;
  sueve_test::FakeTimer _timer;
};

int nested_exit_code = -1;

void run_nested_with_a_failing_summary() {
  SummaryCheckingHost host;
  nested_exit_code = sueve::run_all(
      {.filter = "None.*", .reporter = ReporterKind::AGENT}, host);
}

TEST(AgentRunTest, AFailureOfTheSinkInTheSummaryFailsTheRun) {
  sueve_test::MemoryHost host;
  const int outer_exit_code = sueve::detail::run_tests(
      tests_of(run_nested_with_a_failing_summary), {}, host, {});
  EXPECT_EQ(nested_exit_code, 1);
  EXPECT_EQ(outer_exit_code, 1);
}

}  // namespace
