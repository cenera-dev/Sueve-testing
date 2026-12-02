#include <array>
#include <cstdint>
#include <source_location>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

#include "core/sueve_core_runner.hpp"
#include "core/test_core_event_recorder.hpp"
#include "core/test_core_fake_host.hpp"
#include "sueve/sueve_core_context.hpp"
#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_core_run_config.hpp"
#include "sueve/sueve_core_test_case.hpp"
#include "sueve/sueve_host.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

using sueve::RunConfig;
using sueve::TestCase;
using Lines = std::vector<std::string>;

constexpr std::int64_t NS_PER_MS = 1'000'000;

struct RunData {
  sueve::RunInfo run_info;
  std::vector<sueve::RunInfo> iteration_infos;
  std::vector<sueve::SuiteInfo> suite_infos;
  std::vector<const TestCase*> started_tests;
  std::vector<sueve::TestResult> test_results;
  std::vector<sueve::SuiteResult> suite_results;
  std::vector<sueve::RunSummary> iteration_summaries;
  sueve::RunSummary run_summary;
};

class DataRecorder final : public sueve::Reporter {
 public:
  void on_run_start(const sueve::RunInfo& info) override {
    _data.run_info = info;
  }
  void on_iteration_start(int /*iteration*/,
                          const sueve::RunInfo& info) override {
    _data.iteration_infos.push_back(info);
  }
  void on_suite_start(const sueve::SuiteInfo& suite) override {
    _data.suite_infos.push_back(suite);
  }
  void on_test_start(const TestCase& test_case) override {
    _data.started_tests.push_back(&test_case);
  }
  void on_test_end(const sueve::TestResult& result) override {
    _data.test_results.push_back(result);
  }
  void on_suite_end(const sueve::SuiteResult& suite) override {
    _data.suite_results.push_back(suite);
  }
  void on_iteration_end(int /*iteration*/,
                        const sueve::RunSummary& summary) override {
    _data.iteration_summaries.push_back(summary);
  }
  void on_run_end(const sueve::RunSummary& summary) override {
    _data.run_summary = summary;
  }

  const RunData& data() const { return _data; }

 private:
  RunData _data;
};

struct Run {
  int exit_code = -1;
  Lines events;
  RunData data;
  std::string output;
  std::string flushed;
};

sueve_test::FakeHost* active_host = nullptr;
int body_count = 0;

void advance_ns(std::int64_t step) { active_host->timer().advance_ns(step); }

Run run(const std::vector<TestCase>& tests, const RunConfig& config = {}) {
  sueve_test::FakeHost host;
  sueve_test::EventRecorder events;
  DataRecorder data;
  const std::array<sueve::Reporter*, 2> reporters{&events, &data};
  active_host = &host;
  body_count = 0;
  const int exit_code =
      sueve::detail::run_tests(tests, config, host, reporters);
  active_host = nullptr;
  return Run{.exit_code = exit_code,
             .events = events.events(),
             .data = data.data(),
             .output = host.text(),
             .flushed = std::string(host.output().flushed_text())};
}

void pass() {}
void fail() {
  sueve::report_failure(std::source_location::current(), false, "planted");
}
void skip() { SKIP("planted"); }
void fail_first_call() {
  if (++body_count == 1) {
    fail();
  }
}
void fail_second_call() {
  if (++body_count == 2) {
    fail();
  }
}
void take_almost_two_ms() { advance_ns((2 * NS_PER_MS) - 1); }
void take_three_ms() { advance_ns(3 * NS_PER_MS); }
void take_one_ns() { advance_ns(1); }
void take_seven_ms() { advance_ns(7 * NS_PER_MS); }

TestCase make_test(std::string_view suite, std::string_view name,
                   sueve::RunFn body = pass, sueve::SuiteHooks hooks = {}) {
  return TestCase{.suite = suite,
                  .name = name,
                  .location = {},
                  .run = body,
                  .suite_hooks = hooks};
}

Lines started_names(const Run& result) {
  Lines names;
  for (const std::string& event : result.events) {
    if (event.starts_with("test_start ")) {
      names.push_back(event.substr(std::string_view("test_start ").size()));
    }
  }
  return names;
}

Lines started(const std::vector<TestCase>& tests,
              const RunConfig& config = {}) {
  return started_names(run(tests, config));
}

std::vector<TestCase> interleaved_tests() {
  return {make_test("B", "1"), make_test("A", "1"), make_test("B", "2"),
          make_test("A", "2")};
}

std::vector<TestCase> three_suites() {
  std::vector<TestCase> tests;
  for (const std::string_view suite : {"A", "B", "C"}) {
    for (const std::string_view name : {"1", "2", "3"}) {
      tests.push_back(make_test(suite, name));
    }
  }
  return tests;
}

// These orders come from a separate implementation of std::mt19937_64 and of
// the shuffle: another order for a known seed is a break for the users.
Lines order_of_seed_7() {
  return {"B.2", "B.3", "B.1", "C.3", "C.1", "C.2", "A.2", "A.3", "A.1"};
}

Lines order_of_seed_8() {
  return {"C.2", "C.1", "C.3", "A.3", "A.1", "A.2", "B.2", "B.1", "B.3"};
}

Lines order_of_seed_9() {
  return {"C.3", "C.2", "C.1", "A.3", "A.1", "A.2", "B.1", "B.2", "B.3"};
}

Lines joined(const std::vector<Lines>& parts) {
  Lines all;
  for (const Lines& part : parts) {
    all.insert(all.end(), part.begin(), part.end());
  }
  return all;
}

TEST(RunnerOrderTest, SendsTheEventsOfEachTestInOrder) {
  const Run result = run({make_test("A", "1"), make_test("A", "2", fail),
                          make_test("B", "1", skip)});
  EXPECT_EQ(result.exit_code, 1);
  EXPECT_EQ(result.events,
            (Lines{"run_start 3", "iteration_start 1", "suite_start A",
                   "test_start A.1", "test_end A.1 PASSED", "test_start A.2",
                   "failure planted", "test_end A.2 FAILED", "suite_end A",
                   "suite_start B", "test_start B.1", "test_end B.1 SKIPPED",
                   "suite_end B", "iteration_end 1", "run_end 1"}));
}

class NamedReporter final : public sueve::Reporter {
 public:
  NamedReporter(std::string_view name, Lines& called)
      : _name(name), _called(called) {}
  void on_test_start(const TestCase& /*test_case*/) override {
    _called.emplace_back(_name);
  }

 private:
  std::string_view _name;
  Lines& _called;
};

TEST(RunnerOrderTest, TheReportersGetATestStartInTheGivenOrder) {
  Lines called;
  NamedReporter first("first", called);
  NamedReporter second("second", called);
  sueve_test::FakeHost host;
  const std::array<sueve::Reporter*, 2> reporters{&first, &second};
  sueve::detail::run_tests(three_suites(), {.filter = "A.1:A.2"}, host,
                           reporters);
  EXPECT_EQ(called, (Lines{"first", "second", "first", "second"}));
}

TEST(RunnerOrderTest, SkippedAndPassedTestsGiveExitCodeZero) {
  const Run result = run({make_test("A", "1"), make_test("A", "2", skip)});
  EXPECT_EQ(result.exit_code, 0);
  EXPECT_EQ(result.data.run_summary.exit_code, 0);
}

TEST(RunnerOrderTest, SuitesRunInTheOrderOfTheirFirstTest) {
  EXPECT_EQ(started(interleaved_tests()), (Lines{"B.1", "B.2", "A.1", "A.2"}));
}

TEST(RunnerOrderTest, AFilteredFirstTestKeepsThePlaceOfItsSuite) {
  EXPECT_EQ(started(interleaved_tests(), {.filter = "*-B.1"}),
            (Lines{"B.2", "A.1", "A.2"}));
}

TEST(RunnerOrderTest, ASuiteWithoutASelectedTestHasNoEvents) {
  EXPECT_EQ(run(interleaved_tests(), {.filter = "A.2"}).events,
            (Lines{"run_start 1", "iteration_start 1", "suite_start A",
                   "test_start A.2", "test_end A.2 PASSED", "suite_end A",
                   "iteration_end 1", "run_end 0"}));
}

TEST(RunnerOrderTest, RunInfoDescribesTheSelection) {
  const RunData data =
      run(three_suites(),
          {.filter = "A.*:B.1", .repeat = 2, .shuffle = true, .seed = 7})
          .data;
  EXPECT_EQ(data.run_info.test_count, 4U);
  EXPECT_EQ(data.run_info.suite_count, 2U);
  EXPECT_EQ(data.run_info.repeat, 2);
  EXPECT_TRUE(data.run_info.shuffle);
  EXPECT_EQ(data.run_info.seed, 7U);
  EXPECT_EQ(data.run_info.filter, "A.*:B.1");
}

TEST(RunnerOrderTest, EachIterationStartHasTheRunInfo) {
  const RunData data =
      run(three_suites(),
          {.filter = "A.*", .repeat = 2, .shuffle = true, .seed = 7})
          .data;
  ASSERT_EQ(data.iteration_infos.size(), 2U);
  for (const sueve::RunInfo& info : data.iteration_infos) {
    EXPECT_EQ(info.test_count, 3U);
    EXPECT_EQ(info.suite_count, 1U);
    EXPECT_EQ(info.repeat, 2);
    EXPECT_TRUE(info.shuffle);
    EXPECT_EQ(info.seed, 7U);
    EXPECT_EQ(info.filter, "A.*");
  }
}

TEST(RunnerOrderTest, ACopiedRunInfoKeepsItsFilterAfterTheRun) {
  // A view can show the correct text in a test, because its memory is free.
  static_assert(std::is_same_v<decltype(sueve::RunInfo::filter), std::string>);
  const std::string filter = "A.*:a filter too long for the small buffer";
  EXPECT_EQ(run(three_suites(), {.filter = filter}).data.run_info.filter,
            filter);
}

TEST(RunnerOrderTest, SuiteEventsHaveTheNameAndTheSelectedTestCount) {
  const RunData data = run(three_suites(), {.filter = "A.*:B.1"}).data;
  ASSERT_EQ(data.suite_infos.size(), 2U);
  ASSERT_EQ(data.suite_results.size(), 2U);
  EXPECT_EQ(data.suite_infos[0].name, "A");
  EXPECT_EQ(data.suite_infos[0].test_count, 3U);
  EXPECT_EQ(data.suite_infos[1].test_count, 1U);
  EXPECT_EQ(data.suite_results[0].test_count, 3U);
  EXPECT_EQ(data.suite_results[1].name, "B");
  EXPECT_EQ(data.suite_results[1].test_count, 1U);
}

TEST(RunnerOrderTest, ShuffleGivesTheKnownOrderOfTheSeed) {
  EXPECT_EQ(started(three_suites(), {.shuffle = true, .seed = 7}),
            order_of_seed_7());
  EXPECT_EQ(started(three_suites(), {.shuffle = true, .seed = 8}),
            order_of_seed_8());
}

TEST(RunnerOrderTest, EachIterationAddsItsIndexToTheSeed) {
  EXPECT_EQ(started(three_suites(), {.repeat = 3, .shuffle = true, .seed = 7}),
            joined({order_of_seed_7(), order_of_seed_8(), order_of_seed_9()}));
}

TEST(RunnerOrderTest, ASeedWithoutShuffleDoesNotChangeTheOrder) {
  const Run result = run(three_suites(), {.seed = 7});
  EXPECT_EQ(started_names(result), (Lines{"A.1", "A.2", "A.3", "B.1", "B.2",
                                          "B.3", "C.1", "C.2", "C.3"}));
  EXPECT_FALSE(result.data.run_info.shuffle);
  EXPECT_EQ(result.data.run_info.seed, 7U);
}

TEST(RunnerOrderTest, SeedZeroWithShuffleChoosesTheSeedInRunInfo) {
  const Run first = run(three_suites(), {.repeat = 2, .shuffle = true});
  const Run second = run(three_suites(), {.shuffle = true});
  const std::uint64_t seed = first.data.run_info.seed;
  EXPECT_NE(seed, 0U);
  EXPECT_NE(seed, second.data.run_info.seed);
  EXPECT_EQ(
      started_names(first),
      started(three_suites(), {.repeat = 2, .shuffle = true, .seed = seed}));
}

TEST(RunnerOrderTest, SeedZeroWithoutShuffleStaysZero) {
  EXPECT_EQ(run(three_suites()).data.run_info.seed, 0U);
}

std::vector<TestCase> unit_test_and_property() {
  TestCase property = make_test("P", "1");
  property.kind = sueve::Kind::PROPERTY;
  return {make_test("A", "1"), property};
}

TEST(RunnerOrderTest, SeedZeroWithASelectedPropertyChoosesTheSeedInRunInfo) {
  const RunData first = run(unit_test_and_property()).data;
  const RunData second = run(unit_test_and_property()).data;
  EXPECT_NE(first.run_info.seed, 0U);
  EXPECT_NE(first.run_info.seed, second.run_info.seed);
  EXPECT_FALSE(first.run_info.shuffle);
}

TEST(RunnerOrderTest, SeedZeroWithShuffleAndAPropertyChoosesASeed) {
  const RunData data = run(unit_test_and_property(), {.shuffle = true}).data;
  EXPECT_TRUE(data.run_info.shuffle);
  EXPECT_NE(data.run_info.seed, 0U);
}

std::vector<TestCase> three_suites_with_a_property() {
  std::vector<TestCase> tests = three_suites();
  tests[4].kind = sueve::Kind::PROPERTY;
  return tests;
}

// The expected order comes from tests without a property: a rule that a
// property changes would change both orders.
TEST(RunnerOrderTest, ShuffleWithAPropertyUsesTheChosenSeedInRunInfo) {
  const RunConfig config{.repeat = 2, .shuffle = true};
  const Run first = run(three_suites_with_a_property(), config);
  const Run second = run(three_suites_with_a_property(), config);
  const std::uint64_t seed = first.data.run_info.seed;
  EXPECT_NE(seed, second.data.run_info.seed);
  EXPECT_EQ(
      started_names(first),
      started(three_suites(), {.repeat = 2, .shuffle = true, .seed = seed}));
}

TEST(RunnerOrderTest, APropertyThatIsNotTheFirstTestOfItsSuiteChoosesASeed) {
  TestCase property = make_test("A", "2");
  property.kind = sueve::Kind::PROPERTY;
  EXPECT_NE(run({make_test("A", "1"), property}).data.run_info.seed, 0U);
}

TEST(RunnerOrderTest, EachIterationOfAPropertyRunHasTheSeedOfTheRun) {
  const RunData data = run(unit_test_and_property(), {.repeat = 2}).data;
  ASSERT_EQ(data.iteration_infos.size(), 2U);
  EXPECT_EQ(data.iteration_infos[0].seed, data.run_info.seed);
  EXPECT_EQ(data.iteration_infos[1].seed, data.run_info.seed);
}

TEST(RunnerOrderTest, AGivenSeedStaysWithASelectedProperty) {
  EXPECT_EQ(run(unit_test_and_property(), {.seed = 7}).data.run_info.seed, 7U);
}

TEST(RunnerOrderTest, AChosenSeedOfAPropertyDoesNotChangeTheOrder) {
  std::vector<TestCase> tests = three_suites();
  const Lines registration_order = started(tests);
  tests.front().kind = sueve::Kind::PROPERTY;
  EXPECT_EQ(started(tests), registration_order);
}

TEST(RunnerOrderTest, APropertyThatIsNotSelectedLeavesSeedZero) {
  EXPECT_EQ(run(unit_test_and_property(), {.filter = "A.*"}).data.run_info.seed,
            0U);
}

TEST(RunnerOrderTest, OnlyAPropertyChoosesASeedWithoutShuffle) {
  using enum sueve::Kind;
  for (const sueve::Kind kind : {UNIT, BENCH, CHAOS, FUZZ, IMAGE}) {
    TestCase test_case = make_test("A", "1");
    test_case.kind = kind;
    EXPECT_EQ(run({test_case}).data.run_info.seed, 0U);
  }
}

TEST(RunnerOrderTest, ListWritesTheNamesInRunOrderAndFlushes) {
  const Run result = run(interleaved_tests(),
                         {.filter = "*-B.1", .repeat = 2, .list_tests = true});
  EXPECT_EQ(result.exit_code, 0);
  EXPECT_EQ(result.output, "B.2\nA.1\nA.2\n");
  EXPECT_EQ(result.flushed, result.output);
  EXPECT_EQ(result.events, Lines{});
}

TEST(RunnerOrderTest, ListUsesTheShuffledOrderOfTheFirstIteration) {
  EXPECT_EQ(
      run(three_suites(), {.shuffle = true, .seed = 8, .list_tests = true})
          .output,
      "C.2\nC.1\nC.3\nA.3\nA.1\nA.2\nB.2\nB.1\nB.3\n");
}

TEST(RunnerOrderTest, RepeatNumbersTheIterationsFromOne) {
  EXPECT_EQ(run({make_test("A", "1")}, {.repeat = 2}).events,
            (Lines{"run_start 1", "iteration_start 1", "suite_start A",
                   "test_start A.1", "test_end A.1 PASSED", "suite_end A",
                   "iteration_end 1", "iteration_start 2", "suite_start A",
                   "test_start A.1", "test_end A.1 PASSED", "suite_end A",
                   "iteration_end 2", "run_end 0"}));
}

TEST(RunnerOrderTest, ARepeatBelowOneIsOneIteration) {
  for (const int repeat : {0, -1}) {
    const RunData data = run({make_test("A", "1")}, {.repeat = repeat}).data;
    EXPECT_EQ(data.run_info.repeat, 1);
    EXPECT_EQ(data.iteration_summaries.size(), 1U);
  }
}

TEST(RunnerOrderTest, EachIterationSummaryCountsOnlyItsOwnTests) {
  const RunData data = run({make_test("A", "1", fail_first_call),
                            make_test("A", "2", skip), make_test("B", "1")},
                           {.repeat = 2})
                           .data;
  ASSERT_EQ(data.iteration_summaries.size(), 2U);
  const sueve::RunSummary& first = data.iteration_summaries[0];
  const sueve::RunSummary& second = data.iteration_summaries[1];
  EXPECT_EQ(first.passed, 1U);
  EXPECT_EQ(first.failed.size(), 1U);
  EXPECT_EQ(first.skipped.size(), 1U);
  EXPECT_EQ(first.test_count, 3U);
  EXPECT_EQ(second.passed, 2U);
  EXPECT_EQ(second.failed.size(), 0U);
  EXPECT_EQ(second.skipped.size(), 1U);
  EXPECT_EQ(second.suite_count, 2U);
}

TEST(RunnerOrderTest, TheExitCodeOfAnIterationIncludesTheEarlierOnes) {
  const RunData data =
      run({make_test("A", "1", fail_second_call)}, {.repeat = 3}).data;
  ASSERT_EQ(data.iteration_summaries.size(), 3U);
  EXPECT_EQ(data.iteration_summaries[0].exit_code, 0);
  EXPECT_EQ(data.iteration_summaries[1].exit_code, 1);
  EXPECT_EQ(data.iteration_summaries[2].exit_code, 1);
}

TEST(RunnerOrderTest, RunEndHasTheCountsOfTheLastIteration) {
  const Run result =
      run({make_test("A", "1", fail_first_call), make_test("B", "1", skip)},
          {.repeat = 2});
  const sueve::RunSummary& summary = result.data.run_summary;
  EXPECT_EQ(summary.test_count, 2U);
  EXPECT_EQ(summary.suite_count, 2U);
  EXPECT_EQ(summary.passed, 1U);
  EXPECT_EQ(summary.failed.size(), 0U);
  EXPECT_EQ(summary.skipped.size(), 1U);
  EXPECT_EQ(summary.exit_code, 1);
  EXPECT_EQ(result.exit_code, 1);
}

TEST(RunnerOrderTest, ResultsPointToTheGivenTestCases) {
  const std::vector<TestCase> tests{make_test("A", "1", fail),
                                    make_test("A", "2", skip)};
  const RunData data = run(tests).data;
  ASSERT_EQ(data.test_results.size(), 2U);
  EXPECT_EQ(data.started_tests,
            (std::vector<const TestCase*>{tests.data(), &tests[1]}));
  EXPECT_EQ(data.test_results[0].test_case, tests.data());
  EXPECT_EQ(data.run_summary.failed,
            std::vector<const TestCase*>{tests.data()});
  EXPECT_EQ(data.run_summary.skipped, std::vector<const TestCase*>{&tests[1]});
}

RunData run_with_durations() {
  const sueve::SuiteHooks hooks{.set_up = take_seven_ms,
                                .tear_down = take_seven_ms};
  return run({make_test("A", "1", take_almost_two_ms, hooks),
              make_test("A", "2", take_one_ns, hooks),
              make_test("B", "1", take_three_ms)},
             {.repeat = 2})
      .data;
}

TEST(RunnerOrderTest, TestDurationsAreWholeMillisecondsOfTheHostTimer) {
  const RunData data = run_with_durations();
  ASSERT_EQ(data.test_results.size(), 6U);
  EXPECT_EQ(data.test_results[0].duration_ms, 1);
  EXPECT_EQ(data.test_results[1].duration_ms, 0);
  EXPECT_EQ(data.test_results[2].duration_ms, 3);
  EXPECT_EQ(data.test_results[5].duration_ms, 3);
}

TEST(RunnerOrderTest, TestDurationsAlsoHaveTheNanoseconds) {
  const RunData data = run_with_durations();
  ASSERT_EQ(data.test_results.size(), 6U);
  EXPECT_EQ(data.test_results[0].duration_ns, (2 * NS_PER_MS) - 1);
  EXPECT_EQ(data.test_results[1].duration_ns, 1);
  EXPECT_EQ(data.test_results[2].duration_ns, 3 * NS_PER_MS);
  EXPECT_EQ(data.test_results[5].duration_ns, 3 * NS_PER_MS);
}

TEST(RunnerOrderTest, SuiteDurationsIncludeTheHooks) {
  const RunData data = run_with_durations();
  ASSERT_EQ(data.suite_results.size(), 4U);
  EXPECT_EQ(data.suite_results[0].duration_ms, 16);
  EXPECT_EQ(data.suite_results[1].duration_ms, 3);
  EXPECT_EQ(data.suite_results[2].duration_ms, 16);
}

TEST(RunnerOrderTest, EachIterationMeasuresItsOwnDuration) {
  const RunData data = run_with_durations();
  ASSERT_EQ(data.iteration_summaries.size(), 2U);
  EXPECT_EQ(data.iteration_summaries[0].duration_ms, 19);
  EXPECT_EQ(data.iteration_summaries[1].duration_ms, 19);
  EXPECT_EQ(data.run_summary.duration_ms, 19);
}

void take_almost_two_ms_in_repeat() {
  if (++body_count == 1) {
    take_almost_two_ms();
  } else {
    take_one_ns();
  }
}

TEST(RunnerOrderTest, IterationDurationsAlsoHaveTheNanoseconds) {
  const RunData data =
      run({make_test("A", "1", take_almost_two_ms_in_repeat)}, {.repeat = 2})
          .data;
  ASSERT_EQ(data.iteration_summaries.size(), 2U);
  EXPECT_EQ(data.iteration_summaries[0].duration_ns, (2 * NS_PER_MS) - 1);
  EXPECT_EQ(data.iteration_summaries[0].duration_ms, 1);
  EXPECT_EQ(data.iteration_summaries[1].duration_ns, 1);
  EXPECT_EQ(data.iteration_summaries[1].duration_ms, 0);
  EXPECT_EQ(data.run_summary.duration_ns, 1);
}

// The time of a second measurement would differ by 1 ms.
class TickingTimer final : public sueve::Timer {
 public:
  std::int64_t now_ns() const override { return _now_ns += NS_PER_MS; }

 private:
  mutable std::int64_t _now_ns = 0;
};

class TickingHost final : public sueve::Host {
 public:
  sueve::OutputSink& output() override { return _sink; }
  sueve::Timer& timer() override { return _timer; }

 private:
  sueve_test::FakeSink _sink;
  TickingTimer _timer;
};

TEST(RunnerOrderTest, TheIterationDurationIsMeasuredOneTime) {
  TickingHost host;
  DataRecorder recorder;
  const std::array<sueve::Reporter*, 1> reporters{&recorder};
  sueve::detail::run_tests(std::vector{make_test("A", "1")}, {}, host,
                           reporters);
  const sueve::RunSummary& summary = recorder.data().run_summary;
  EXPECT_GT(summary.duration_ms, 0);
  EXPECT_EQ(summary.duration_ns, summary.duration_ms * NS_PER_MS);
}

}  // namespace
