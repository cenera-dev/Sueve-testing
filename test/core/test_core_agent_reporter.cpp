#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "core/sueve_core_agent_reporter.hpp"
#include "core/sueve_core_gate.hpp"
#include "core/test_core_fake_host.hpp"
#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_core_run_config.hpp"
#include "sueve/sueve_core_test_case.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

using sueve::Failure;
using sueve::Kind;
using sueve::LocationStyle;
using sueve::TestCase;
using sueve::TestResult;
using sueve::TestStatus;
using sueve::detail::AgentReporter;
using sueve::detail::GateReason;
using sueve::detail::GateReasonKind;
using sueve::detail::GateResult;

constexpr TestCase ADD{
    .suite = "Math", .name = "Add", .location = {}, .suite_hooks = {}};
constexpr TestCase CHECKED{.kind = Kind::PROPERTY,
                           .suite = "Math",
                           .name = "Checked",
                           .location = {},
                           .suite_hooks = {}};

class Agent {
 public:
  explicit Agent(LocationStyle style = LocationStyle::GCC)
      : _reporter(_sink, style) {}
  Agent(const Agent&) = delete;
  Agent& operator=(const Agent&) = delete;

  AgentReporter& reporter() { return _reporter; }
  const std::string& text() const { return _sink.text(); }
  bool has_flushed_text() const {
    return !text().empty() && _sink.flushed_text() == text();
  }

 private:
  sueve_test::FakeSink _sink;
  AgentReporter _reporter;
};

Failure failure_at(std::uint_least32_t line, std::string message) {
  return {
      .file = "src/math_test.cpp", .line = line, .message = std::move(message)};
}

TestResult result_of(const TestCase& test_case,
                     TestStatus status = TestStatus::PASSED) {
  TestResult result;
  result.test_case = &test_case;
  result.status = status;
  return result;
}

TestResult failed(const TestCase& test_case, std::vector<Failure> failures) {
  TestResult result = result_of(test_case, TestStatus::FAILED);
  result.failures = std::move(failures);
  return result;
}

std::string block_text(const TestResult& result, std::uint64_t seed = 0,
                       LocationStyle style = LocationStyle::GCC) {
  Agent agent(style);
  agent.reporter().on_run_start({.seed = seed, .filter = {}});
  agent.reporter().on_test_end(result);
  return agent.text();
}

std::vector<std::string> lines_of(std::string_view text) {
  std::vector<std::string> lines;
  std::size_t start = 0;
  for (std::size_t end = text.find('\n'); end != std::string_view::npos;
       end = text.find('\n', start)) {
    lines.emplace_back(text.substr(start, end - start));
    start = end + 1;
  }
  return lines;
}

std::string summary_of(int exit_code, const std::optional<GateResult>& gate) {
  Agent agent;
  agent.reporter().write_summary(exit_code, gate, false);
  return agent.text();
}

TEST(AgentReporterTest, ATestCaseThatPassedOrIsSkippedPrintsNothing) {
  Agent agent;
  agent.reporter().on_run_start({.seed = 7, .filter = {}});
  agent.reporter().on_test_end(result_of(ADD));
  TestResult skipped = result_of(ADD, TestStatus::SKIPPED);
  skipped.skip_reason = "x";
  agent.reporter().on_test_end(skipped);
  EXPECT_EQ(agent.text(), "");
}

TEST(AgentReporterTest, AFailureBlockHasTheFailuresAndAReproduceLine) {
  EXPECT_EQ(block_text(failed(ADD, {failure_at(4, "Expected: 1\n  Which: 2"),
                                    failure_at(9, "second")}),
                       42),
            "FAIL Math.Add\n"
            "src/math_test.cpp:4: error: Expected: 1\n"
            "  Which: 2\n"
            "src/math_test.cpp:9: error: second\n"
            "repro: --filter=Math.Add --seed=42\n");
}

TEST(AgentReporterTest, TheReproduceLineHasTheSeedOnlyWhenTheRunHasOne) {
  EXPECT_EQ(block_text(failed(ADD, {failure_at(4, "x")})),
            "FAIL Math.Add\nsrc/math_test.cpp:4: error: x\n"
            "repro: --filter=Math.Add\n");
}

TEST(AgentReporterTest, APropertyKeepsItsOwnReproduceLine) {
  EXPECT_EQ(
      block_text(failed(CHECKED, {failure_at(4, "Reproduce: --seed=3")}), 3),
      "FAIL Math.Checked\n"
      "src/math_test.cpp:4: error: Reproduce: --seed=3\n");
}

TEST(AgentReporterTest, TheLocationHasTheStyleOfTheReporter) {
  EXPECT_EQ(lines_of(block_text(failed(ADD, {failure_at(4, "x")}), 0,
                                LocationStyle::MSVC))[1],
            "src/math_test.cpp(4): error: x");
  EXPECT_EQ(
      lines_of(block_text(failed(ADD, {{.file = {}, .message = "x"}})))[1],
      "unknown file: error: x");
}

TEST(AgentReporterTest, ABlockHasFiveFailuresAtMost) {
  std::vector<Failure> failures;
  for (std::uint_least32_t line = 1; line <= 6; ++line) {
    failures.push_back(failure_at(line, "f"));
  }
  const std::vector<std::string> lines =
      lines_of(block_text(failed(ADD, failures)));
  ASSERT_EQ(lines.size(), 7U);
  EXPECT_EQ(lines[5], "src/math_test.cpp:5: error: f [cut]");
  EXPECT_EQ(lines[6], "repro: --filter=Math.Add");
  failures.pop_back();
  EXPECT_EQ(lines_of(block_text(failed(ADD, failures)))[5],
            "src/math_test.cpp:5: error: f");
}

std::string numbered_lines(int count) {
  std::string text = "line 1";
  for (int number = 2; number <= count; ++number) {
    text += "\nline " + std::to_string(number);
  }
  return text;
}

TEST(AgentReporterTest, ABlockHasTwentyLinesAtMostAndKeepsItsLastLine) {
  const std::vector<std::string> lines =
      lines_of(block_text(failed(ADD, {failure_at(4, numbered_lines(30))})));
  ASSERT_EQ(lines.size(), 20U);
  EXPECT_EQ(lines[18], "line 18 [cut]");
  EXPECT_EQ(lines[19], "repro: --filter=Math.Add");
  EXPECT_EQ(
      lines_of(block_text(failed(ADD, {failure_at(4, numbered_lines(18))})))
          .size(),
      20U);
  EXPECT_EQ(lines_of(block_text(
                failed(CHECKED, {failure_at(4, numbered_lines(30))})))[19],
            "line 19 [cut]");
}

std::string failure_line_of(const std::string& message) {
  return lines_of(
      block_text(failed(ADD, {{.file = {}, .message = message}})))[1];
}

constexpr std::string_view PREFIX = "unknown file: error: ";
constexpr std::size_t BYTES_BEFORE_THE_MARK = 300 - 6;

std::string prefixed(std::string_view text) {
  return std::string(PREFIX).append(text);
}

TEST(AgentReporterTest, ALineHasThreeHundredBytesAtMostWithTheMark) {
  const std::string fits(300 - PREFIX.size(), 'a');
  EXPECT_EQ(failure_line_of(fits), prefixed(fits));
  const std::string cut = failure_line_of(fits + "b");
  EXPECT_EQ(cut, prefixed(fits).substr(0, BYTES_BEFORE_THE_MARK) + " [cut]");
  EXPECT_EQ(cut.size(), 300U);
}

TEST(AgentReporterTest, ACutKeepsWholeUtf8Characters) {
  const std::string before(BYTES_BEFORE_THE_MARK - 1 - PREFIX.size(), 'a');
  const std::string two_bytes = "\xC3\xA9";
  const std::string four_bytes = "\xF0\x9F\x98\x80";
  const std::string tail(10, 'z');
  EXPECT_EQ(failure_line_of(before + two_bytes + tail),
            prefixed(before) + " [cut]");
  EXPECT_EQ(failure_line_of(before.substr(1) + four_bytes + tail),
            prefixed(before.substr(1)) + " [cut]");
  EXPECT_EQ(failure_line_of(before + "b" + two_bytes + tail),
            prefixed(before) + "b [cut]");
}

TEST(AgentReporterTest, ACutOfTextThatIsNotUtf8KeepsItsLength) {
  const std::string continuation_bytes(400, '\x80');
  const std::size_t kept = BYTES_BEFORE_THE_MARK - PREFIX.size();
  EXPECT_EQ(failure_line_of(continuation_bytes),
            prefixed(continuation_bytes.substr(0, kept)) + " [cut]");
}

// A lead byte four bytes before the cut, then more continuation bytes than a
// UTF-8 character has: the cut stays at the limit.
TEST(AgentReporterTest, ACutStepsBackAtMostThreeContinuationBytes) {
  const std::size_t lead_index = BYTES_BEFORE_THE_MARK - 4;
  const std::string before(lead_index - PREFIX.size(), 'a');
  const std::string text = before + "\xF0" + std::string(20, '\x80');
  const std::string line = failure_line_of(text);
  EXPECT_EQ(line, prefixed(text).substr(0, BYTES_BEFORE_THE_MARK) + " [cut]");
  EXPECT_EQ(line.size(), 300U);
}

TEST(AgentReporterTest, ALineHasNoCarriageReturn) {
  EXPECT_EQ(block_text(failed(ADD, {failure_at(4, "a\r\nb\r")})),
            "FAIL Math.Add\nsrc/math_test.cpp:4: error: a\nb\n"
            "repro: --filter=Math.Add\n");
}

TEST(AgentReporterTest, TheMarkOfAFullLineKeepsTheLimit) {
  const std::string fits(300 - PREFIX.size(), 'a');
  const std::vector<std::string> lines = lines_of(block_text(failed(
      ADD, std::vector<Failure>(6, Failure{.file = {}, .message = fits}))));
  ASSERT_EQ(lines.size(), 7U);
  EXPECT_EQ(lines[5],
            prefixed(fits).substr(0, BYTES_BEFORE_THE_MARK) + " [cut]");
}

void fail_times(AgentReporter& reporter, int count) {
  for (int index = 0; index < count; ++index) {
    reporter.on_test_end(failed(ADD, {failure_at(1, "f")}));
  }
}

TEST(AgentReporterTest, TenBlocksPrintAndTheSummaryCountsTheOthers) {
  Agent agent;
  fail_times(agent.reporter(), 12);
  agent.reporter().write_summary(1, std::nullopt, false);
  const std::vector<std::string> lines = lines_of(agent.text());
  ASSERT_EQ(lines.size(), 32U);
  EXPECT_EQ(lines[30], "... and 2 more.");
  EXPECT_EQ(lines[31], "sueve: 0 passed, 12 failed, 0 skipped, exit 1");
}

TEST(AgentReporterTest, TheCountOfTheOthersNamesTheResultsFile) {
  Agent agent;
  fail_times(agent.reporter(), 11);
  agent.reporter().write_summary(1, std::nullopt, true);
  EXPECT_TRUE(
      agent.text().ends_with("\n... and 1 more. See the results file.\n"
                             "sueve: 0 passed, 11 failed, 0 skipped, exit 1\n"))
      << agent.text();
}

TEST(AgentReporterTest, TenBlocksHaveNoCountOfOthers) {
  Agent agent;
  fail_times(agent.reporter(), 10);
  agent.reporter().write_summary(1, std::nullopt, true);
  EXPECT_EQ(agent.text().find("more"), std::string::npos);
}

TEST(AgentReporterTest, ARunLevelFailureIsOneBlockWithoutAReproduceLine) {
  Agent agent;
  agent.reporter().on_run_start({.seed = 5, .filter = {}});
  agent.reporter().on_run_level_failure(failure_at(8, "late\nfailure"));
  EXPECT_EQ(agent.text(),
            "FAIL (run level)\nsrc/math_test.cpp:8: error: late\nfailure\n");
  EXPECT_TRUE(agent.has_flushed_text());
}

TEST(AgentReporterTest, ARunLevelFailureCountsAsABlock) {
  Agent agent;
  fail_times(agent.reporter(), 10);
  agent.reporter().on_run_level_failure(failure_at(8, "late"));
  agent.reporter().write_summary(1, std::nullopt, false);
  EXPECT_EQ(agent.text().find("FAIL (run level)"), std::string::npos);
  EXPECT_NE(agent.text().find("\n... and 1 more.\n"), std::string::npos);
}

GateReason reason(GateReasonKind kind, std::string name) {
  return {.kind = kind, .suite = "S", .name = std::move(name)};
}

TEST(AgentReporterTest, ABlockAfterTheSummaryAlwaysPrints) {
  Agent agent;
  fail_times(agent.reporter(), 11);
  agent.reporter().write_summary(1, std::nullopt, false);
  agent.reporter().on_run_level_failure(failure_at(8, "in the sink"));
  EXPECT_TRUE(agent.text().ends_with(
      "exit 1\nFAIL (run level)\nsrc/math_test.cpp:8: error: in the sink\n"))
      << agent.text();
}

TEST(AgentReporterTest, AWarningAnErrorAndAGateReasonKeepTheLineLimit) {
  Agent agent;
  const std::string long_text(400, 'w');
  agent.reporter().on_warning(long_text);
  agent.reporter().on_error("first\r\nsecond");
  agent.reporter().write_summary(
      1, GateResult{.reasons = {reason(GateReasonKind::NO_CHECKS, long_text)}},
      false);
  const std::vector<std::string> lines = lines_of(agent.text());
  ASSERT_EQ(lines.size(), 5U);
  EXPECT_EQ(lines[0].size(), 300U);
  EXPECT_TRUE(lines[0].ends_with(" [cut]"));
  EXPECT_EQ(lines[1], "error: first");
  EXPECT_EQ(lines[2], "second");
  EXPECT_EQ(lines[3].size(), 300U);
  EXPECT_TRUE(lines[3].starts_with("gate: no_checks: S.www"));
}

TEST(AgentReporterTest, AFailureThatEndsWithALineEndHasNoEmptyLine) {
  EXPECT_EQ(block_text(failed(ADD, {failure_at(4, "x\n")})),
            "FAIL Math.Add\nsrc/math_test.cpp:4: error: x\n"
            "repro: --filter=Math.Add\n");
}

TEST(AgentReporterTest, AWarningAndAnErrorHaveAPrefix) {
  Agent agent;
  agent.reporter().on_warning("No tests registered.");
  EXPECT_TRUE(agent.has_flushed_text());
  agent.reporter().on_error("bad flag");
  EXPECT_EQ(agent.text(), "warning: No tests registered.\nerror: bad flag\n");
  EXPECT_TRUE(agent.has_flushed_text());
}

TEST(AgentReporterTest, TheSummaryCountsEachResult) {
  Agent agent;
  agent.reporter().on_test_end(result_of(ADD));
  agent.reporter().on_test_end(result_of(ADD));
  agent.reporter().on_test_end(result_of(ADD, TestStatus::SKIPPED));
  fail_times(agent.reporter(), 1);
  agent.reporter().write_summary(1, std::nullopt, false);
  EXPECT_TRUE(agent.text().ends_with(
      "\nsueve: 2 passed, 1 failed, 1 skipped, exit 1\n"));
  EXPECT_TRUE(agent.has_flushed_text());
}

TEST(AgentReporterTest, TheSummaryOfAStopHasZeros) {
  EXPECT_EQ(summary_of(3, std::nullopt),
            "sueve: 0 passed, 0 failed, 0 skipped, exit 3\n");
}

TEST(AgentReporterTest, TheSummaryHasTheGateOfAStrictRun) {
  EXPECT_EQ(summary_of(0, GateResult{.passed = true, .reasons = {}}),
            "sueve: 0 passed, 0 failed, 0 skipped, exit 0, gate PASSED\n");
  EXPECT_EQ(summary_of(2, GateResult{}),
            "sueve: 0 passed, 0 failed, 0 skipped, exit 2, gate FAILED\n");
}

TEST(AgentReporterTest, AFailedGateCountsEachReasonInTheOrderOfTheKinds) {
  const GateResult gate{.reasons = {reason(GateReasonKind::ONLY_SUCCEED, "A"),
                                    reason(GateReasonKind::NO_CHECKS, "B"),
                                    reason(GateReasonKind::ONLY_SUCCEED, "C")}};
  EXPECT_EQ(summary_of(1, gate),
            "gate: only_succeed: S.A\n"
            "gate: no_checks: S.B\n"
            "gate: only_succeed: S.C\n"
            "sueve: 0 passed, 0 failed, 0 skipped, exit 1, gate FAILED "
            "(no_checks 1, only_succeed 2)\n");
}

TEST(AgentReporterTest, AFailedGateCountsTheLastKindAfterTheOthers) {
  const GateResult gate{
      .reasons = {reason(GateReasonKind::BENCH_WITHOUT_NDEBUG, "A"),
                  reason(GateReasonKind::NO_CHECKS, "B")}};
  EXPECT_TRUE(summary_of(1, gate).ends_with(
      "gate FAILED (no_checks 1, bench_without_ndebug 1)\n"))
      << summary_of(1, gate);
}

TEST(AgentReporterTest, AFailedGateNamesTenReasonsAtMost) {
  GateResult gate;
  for (int index = 0; index < 12; ++index) {
    gate.reasons.push_back(reason(GateReasonKind::NO_CHECKS, "N"));
  }
  const std::vector<std::string> lines = lines_of(summary_of(1, gate));
  ASSERT_EQ(lines.size(), 12U);
  EXPECT_EQ(lines[10], "... and 2 more.");
  EXPECT_EQ(lines[11],
            "sueve: 0 passed, 0 failed, 0 skipped, exit 1, gate FAILED "
            "(no_checks 12)");
}

}  // namespace
