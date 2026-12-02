#include <cstddef>
#include <source_location>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "core/sueve_core_allowed_skips.hpp"
#include "core/sueve_core_gate.hpp"
#include "core/sueve_core_ndebug.hpp"
#include "core/sueve_core_runner.hpp"
#include "core/test_core_event_recorder.hpp"
#include "core/test_core_fake_host.hpp"
#include "sueve/sueve_core_context.hpp"
#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_core_run_config.hpp"
#include "sueve/sueve_core_test_case.hpp"
#include "sueve/sueve_unit.hpp"

// The assertions come after the end of each tested run: in the run, an
// assertion counts for the tested test case.

namespace {

using sueve::Kind;
using sueve::RunConfig;
using sueve::TestCase;
using sueve::TestResult;
using sueve::TestStatus;
using sueve::detail::Gate;
using sueve::detail::GateReason;
using sueve::detail::GateReasonKind;
using Lines = std::vector<std::string>;
using Tests = std::vector<TestCase>;

Lines lines_of(const Gate& gate) {
  Lines lines;
  for (const GateReason& reason : gate.reasons()) {
    lines.push_back(std::string(sueve::detail::gate_reason_name(reason.kind)) +
                    " " + reason.suite + "." + reason.name);
  }
  return lines;
}

constexpr TestCase test_case_of(Kind kind) {
  return {.kind = kind,
          .suite = "S",
          .name = "N",
          .location = {},
          .suite_hooks = {}};
}

constexpr TestCase UNIT_TEST = test_case_of(Kind::UNIT);
constexpr TestCase PROPERTY_TEST = test_case_of(Kind::PROPERTY);
constexpr TestCase BENCHMARK_TEST = test_case_of(Kind::BENCH);
constexpr TestCase IMAGE_TEST = test_case_of(Kind::IMAGE);

struct Outcome {
  const TestCase* test_case = nullptr;
  TestStatus status = TestStatus::PASSED;
  std::size_t checks = 0;
  std::size_t succeeds = 0;
};

TestResult result_of(const Outcome& outcome) {
  TestResult result;
  result.test_case = outcome.test_case;
  result.status = outcome.status;
  result.checks = outcome.checks;
  result.succeeds = outcome.succeeds;
  return result;
}

Lines judged(const Outcome& outcome) {
  Gate gate({});
  gate.judge(result_of(outcome));
  return lines_of(gate);
}

TEST(GateTest, ANewGateHasNoReasons) { EXPECT_EQ(lines_of(Gate({})), Lines{}); }

TEST(GateTest, EachReasonHasItsName) {
  Gate gate({});
  gate.add(GateReasonKind::NO_MATCH);
  gate.add(GateReasonKind::NO_TESTS_RAN);
  gate.add(GateReasonKind::NO_CHECKS, UNIT_TEST);
  gate.add(GateReasonKind::ONLY_SUCCEED, UNIT_TEST);
  gate.add(GateReasonKind::SKIP_NOT_ALLOWED, UNIT_TEST);
  gate.add(GateReasonKind::BENCH_WITHOUT_NDEBUG, UNIT_TEST);
  EXPECT_EQ(lines_of(gate),
            (Lines{"no_match .", "no_tests_ran .", "no_checks S.N",
                   "only_succeed S.N", "skip_not_allowed S.N",
                   "bench_without_ndebug S.N"}));
}

TEST(GateTest, APassedTestWithAUsualCheckIsGood) {
  EXPECT_EQ(judged({.test_case = &UNIT_TEST, .checks = 1}), Lines{});
  EXPECT_EQ(judged({.test_case = &UNIT_TEST, .checks = 3, .succeeds = 2}),
            Lines{});
}

TEST(GateTest, APassedTestNeedsACheck) {
  for (const TestCase* const test_case :
       {&UNIT_TEST, &PROPERTY_TEST, &IMAGE_TEST}) {
    EXPECT_EQ(judged({.test_case = test_case}), Lines{"no_checks S.N"});
  }
}

TEST(GateTest, APassedTestNeedsMoreThanSucceed) {
  for (const TestCase* const test_case :
       {&UNIT_TEST, &PROPERTY_TEST, &IMAGE_TEST}) {
    EXPECT_EQ(judged({.test_case = test_case, .checks = 2, .succeeds = 2}),
              Lines{"only_succeed S.N"});
  }
}

TEST(GateTest, ABenchmarkNeedsNoCheck) {
  EXPECT_EQ(judged({.test_case = &BENCHMARK_TEST}), Lines{});
  EXPECT_EQ(judged({.test_case = &BENCHMARK_TEST, .checks = 1, .succeeds = 1}),
            Lines{});
}

TEST(GateTest, AFailedTestGivesNoReason) {
  EXPECT_EQ(judged({.test_case = &UNIT_TEST, .status = TestStatus::FAILED}),
            Lines{});
}

TEST(GateTest, ASkippedTestIsNotAllowed) {
  EXPECT_EQ(judged({.test_case = &UNIT_TEST,
                    .status = TestStatus::SKIPPED,
                    .checks = 1}),
            Lines{"skip_not_allowed S.N"});
  EXPECT_EQ(
      judged({.test_case = &BENCHMARK_TEST, .status = TestStatus::SKIPPED}),
      Lines{"skip_not_allowed S.N"});
}

Lines skipped_with(sueve::detail::AllowedSkips allowed) {
  Gate gate(std::move(allowed));
  gate.judge(
      result_of({.test_case = &UNIT_TEST, .status = TestStatus::SKIPPED}));
  return lines_of(gate);
}

TEST(GateTest, ASkipInTheListIsAllowed) {
  EXPECT_EQ(skipped_with({"A.B", "S.N"}), Lines{});
}

TEST(GateTest, OnlyTheCompleteFullNameAllowsASkip) {
  EXPECT_EQ(skipped_with({"S", "N", "S.", ".N", "S.N2", "s.n", "S.*", "*"}),
            Lines{"skip_not_allowed S.N"});
}

TEST(GateTest, AnAllowedSkipStillNeedsAUsualCheckWhenItPasses) {
  Gate gate({"S.N"});
  gate.judge(result_of({.test_case = &UNIT_TEST}));
  EXPECT_EQ(lines_of(gate), Lines{"no_checks S.N"});
}

TEST(GateTest, OneReasonOfATestCaseIsKeptOneTime) {
  Gate gate({});
  gate.judge(result_of({.test_case = &UNIT_TEST}));
  gate.add(GateReasonKind::NO_TESTS_RAN);
  gate.judge(result_of({.test_case = &UNIT_TEST}));
  gate.judge(
      result_of({.test_case = &UNIT_TEST, .status = TestStatus::SKIPPED}));
  gate.add(GateReasonKind::NO_TESTS_RAN);
  EXPECT_EQ(lines_of(gate),
            (Lines{"no_checks S.N", "no_tests_ran .", "skip_not_allowed S.N"}));
}

TEST(GateTest, OnlyACompleteGateWithoutReasonsPasses) {
  Gate gate({});
  EXPECT_FALSE(gate.result().passed);
  gate.complete();
  EXPECT_TRUE(gate.result().passed);
  EXPECT_EQ(gate.result().reasons.size(), 0U);
  gate.add(GateReasonKind::NO_TESTS_RAN);
  EXPECT_FALSE(gate.result().passed);
  EXPECT_EQ(gate.result().reasons.size(), 1U);
}

TEST(GateTest, AReasonOwnsItsNames) {
  std::string suite = "Suite";
  std::string name = "Name";
  Gate gate({});
  gate.add(GateReasonKind::NO_CHECKS,
           {.suite = suite, .name = name, .location = {}, .suite_hooks = {}});
  suite.assign("xxxxx");
  name.assign("xxxx");
  EXPECT_EQ(lines_of(gate), Lines{"no_checks Suite.Name"});
}

struct Run {
  int exit_code = -1;
  Lines reasons;
  Lines events;
};

Run run(const Tests& tests, const RunConfig& config = {}) {
  sueve_test::FakeHost host;
  sueve_test::EventRecorder recorder;
  const std::vector<sueve::Reporter*> reporters{&recorder};
  Gate gate({});
  const int exit_code = sueve::detail::run_tests_with_extras(
      tests, {.config = config, .host = host}, reporters, {.gate = &gate});
  return {.exit_code = exit_code,
          .reasons = lines_of(gate),
          .events = recorder.events()};
}

void do_nothing() {}
void check() { EXPECT_EQ(1, 1); }
void succeed() { SUCCEED(); }
void fail() { ADD_FAILURE(); }
void skip() {
  sueve::report_skip(std::source_location::current(), "on purpose");
}

TestCase make_test(std::string_view name, sueve::RunFn body,
                   Kind kind = Kind::UNIT) {
  return {.kind = kind,
          .suite = "A",
          .name = name,
          .location = {},
          .run = body,
          .suite_hooks = {}};
}

TEST(GateRunTest, ARunWithGoodTestsPasses) {
  const Run result = run({make_test("1", check), make_test("2", check)});
  EXPECT_EQ(result.exit_code, 0);
  EXPECT_EQ(result.reasons, Lines{});
}

TEST(GateRunTest, TheReasonsHaveTheOrderOfTheRun) {
  const Run result = run({make_test("1", succeed), make_test("2", check),
                          make_test("3", do_nothing), make_test("4", skip)});
  EXPECT_EQ(result.exit_code, 1);
  EXPECT_EQ(result.reasons, (Lines{"only_succeed A.1", "no_checks A.3",
                                   "skip_not_allowed A.4"}));
}

TEST(GateRunTest, EachReasonAloneFailsTheRun) {
  EXPECT_EQ(run({make_test("1", do_nothing)}).exit_code, 1);
  EXPECT_EQ(run({make_test("1", succeed)}).exit_code, 1);
  EXPECT_EQ(run({make_test("1", check), make_test("2", skip)}).exit_code, 1);
  EXPECT_EQ(run({make_test("1", check)}, {.filter = "None.*"}).exit_code, 1);
}

TEST(GateRunTest, TheEndEventsHaveTheExitCodeOfTheGate) {
  EXPECT_EQ(run({make_test("1", do_nothing)}).events.back(), "run_end 1");
  EXPECT_EQ(run({make_test("1", check)}).events.back(), "run_end 0");
}

TEST(GateRunTest, AFilterThatMatchesNothingIsAReason) {
  const Run result = run({make_test("1", check)}, {.filter = "None.*"});
  EXPECT_EQ(result.reasons, Lines{"no_match ."});
  EXPECT_EQ(result.events,
            Lines{"warning No tests matched the filter 'None.*'."});
}

TEST(GateRunTest, ARunThatSkipsAllTestsIsAReason) {
  const Run result = run({make_test("1", skip), make_test("2", skip)});
  EXPECT_EQ(result.exit_code, 1);
  EXPECT_EQ(result.reasons, (Lines{"skip_not_allowed A.1",
                                   "skip_not_allowed A.2", "no_tests_ran ."}));
}

class IterationExitCodes final : public sueve::Reporter {
 public:
  void on_iteration_end(int /*iteration*/,
                        const sueve::RunSummary& summary) override {
    _exit_codes.push_back(summary.exit_code);
  }
  const std::vector<int>& exit_codes() const { return _exit_codes; }

 private:
  std::vector<int> _exit_codes;
};

TEST(GateRunTest, TheEndOfARepeatHasTheReasonsOfThatRepeat) {
  sueve_test::FakeHost host;
  IterationExitCodes recorder;
  const std::vector<sueve::Reporter*> reporters{&recorder};
  static int call = 0;
  call = 0;
  const Tests tests{make_test("1", [] {
    ++call;
    call == 1 ? check() : skip();
  })};
  Gate gate({"A.1"});
  sueve::detail::run_tests_with_extras(tests,
                                       {.config = {.repeat = 2}, .host = host},
                                       reporters, {.gate = &gate});
  EXPECT_EQ(lines_of(gate), Lines{"no_tests_ran ."});
  EXPECT_EQ(recorder.exit_codes(), (std::vector<int>{0, 1}));
}

TEST(GateRunTest, AFailedTestRan) {
  const Run result = run({make_test("1", fail), make_test("2", skip)});
  EXPECT_EQ(result.exit_code, 1);
  EXPECT_EQ(result.reasons, Lines{"skip_not_allowed A.2"});
}

TEST(GateRunTest, ASkipByFailFastIsNoReason) {
  const Run result = run({make_test("1", skip), make_test("2", fail),
                          make_test("3", check), make_test("4", skip)},
                         {.fail_fast = true});
  EXPECT_EQ(result.reasons, Lines{"skip_not_allowed A.1"});
}

int calls = 0;

void check_only_in_the_first_call() {
  ++calls;
  if (calls == 1) {
    check();
  } else if (calls == 3) {
    skip();
  }
}

TEST(GateRunTest, EachRepeatCanAddReasons) {
  calls = 0;
  const Run result =
      run({make_test("1", check_only_in_the_first_call)}, {.repeat = 4});
  EXPECT_EQ(result.exit_code, 1);
  EXPECT_EQ(result.reasons,
            (Lines{"no_checks A.1", "skip_not_allowed A.1", "no_tests_ran ."}));
}

TEST(GateRunTest, ARunThatStopsEarlyKeepsItsExitCode) {
  const Run no_tests = run({});
  EXPECT_EQ(no_tests.exit_code, 3);
  EXPECT_EQ(no_tests.reasons, Lines{});
  const Run duplicate =
      run({make_test("1", do_nothing), make_test("1", do_nothing)});
  EXPECT_EQ(duplicate.exit_code, 2);
  EXPECT_EQ(duplicate.reasons, Lines{});
  EXPECT_EQ(run({make_test("1", check)}, {.filter = "a-b-c"}).exit_code, 2);
  EXPECT_EQ(run({make_test("1", check)}, {.bench = true}).exit_code, 3);
}

TestCase recorded_benchmark(std::string_view name, bool has_ndebug) {
  const TestCase benchmark{.kind = Kind::BENCH,
                           .suite = "GateRunBench",
                           .name = name,
                           .location = {},
                           .run = do_nothing,
                           .suite_hooks = {}};
  sueve::detail::record_ndebug(benchmark, has_ndebug);
  return benchmark;
}

TEST(GateRunTest, EachSelectedBenchmarkWithoutNdebugIsAReason) {
  const Tests tests{recorded_benchmark("Without1", false),
                    recorded_benchmark("With", true),
                    recorded_benchmark("Without2", false),
                    recorded_benchmark("NotSelected", false),
                    make_test("Unknown", do_nothing, Kind::BENCH)};
  const Run result =
      run(tests, {.filter = "-*.NotSelected", .repeat = 2, .bench = true});
  EXPECT_EQ(result.exit_code, 1);
  EXPECT_EQ(result.reasons, (Lines{"bench_without_ndebug GateRunBench.Without1",
                                   "bench_without_ndebug "
                                   "GateRunBench.Without2"}));
}

TEST(GateRunTest, WithoutBenchABenchmarkNeedsNoNdebug) {
  const Run result = run({recorded_benchmark("Without", false)});
  EXPECT_EQ(result.exit_code, 0);
  EXPECT_EQ(result.reasons, Lines{});
}

}  // namespace
