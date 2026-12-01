#include <array>
#include <cstdint>
#include <source_location>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "core/sueve_core_config.hpp"
#include "core/sueve_core_context_impl.hpp"
#include "core/sueve_core_runner.hpp"
#include "core/test_core_early_failures.hpp"
#include "core/test_core_fake_host.hpp"
#include "sueve/sueve_core_context.hpp"
#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_core_run_config.hpp"
#include "sueve/sueve_core_test_case.hpp"
#include "sueve/sueve_host.hpp"
#include "sueve/sueve_unit.hpp"

// The assertions come after the end of each tested run: in the run, a failed
// assertion would go to the tested context and not to the running test.

namespace {

using sueve::Kind;
using sueve::Reporter;
using sueve::RunConfig;
using sueve::TestCase;
using sueve::detail::current_run;
using sueve::detail::CurrentRun;
using sueve::detail::CurrentRunScope;
using sueve::detail::EarlierFailures;
using sueve::detail::RunScope;
using sueve::detail::set_repeat_index;
using sueve::detail::set_run_seed;
using sueve_test::EarlyFailureGuard;

using Lines = std::vector<std::string>;

struct Seen {
  std::string event;
  bool in_run = false;
  const RunConfig* config = nullptr;
  const sueve::Host* host = nullptr;
  std::string filter;
  int property_cases = 0;
  std::uint64_t seed = 0;
  int repeat_index = -1;
};

std::vector<Seen> seen_runs;
RunConfig* caller_config = nullptr;

Seen look(std::string event) {
  const CurrentRun* run = current_run();
  if (run == nullptr) {
    return Seen{.event = std::move(event)};
  }
  return Seen{.event = std::move(event),
              .in_run = true,
              .config = &run->config,
              .host = &run->host,
              .filter = run->config.filter,
              .property_cases = run->config.property_cases,
              .seed = run->seed,
              .repeat_index = run->repeat_index};
}

void see(std::string event) { seen_runs.push_back(look(std::move(event))); }

// The index tells the outer run from the nested run in one line.
std::string line_of(const Seen& seen) {
  if (!seen.in_run) {
    return seen.event + " no run";
  }
  return seen.event + " " + seen.filter + " " +
         std::to_string(seen.repeat_index);
}

Lines lines_of(const std::vector<Seen>& all) {
  Lines lines;
  for (const Seen& seen : all) {
    lines.push_back(line_of(seen));
  }
  return lines;
}

class SeeingReporter final : public Reporter {
 public:
  void on_run_start(const sueve::RunInfo& info) override {
    _info = info;
    see("run_start");
  }
  void on_iteration_start(int /*iteration*/,
                          const sueve::RunInfo& /*info*/) override {
    see("iteration_start");
  }
  void on_assertion_failed(const TestCase& /*test_case*/,
                           const sueve::Failure& /*failure*/) override {
    see("failure");
  }
  void on_iteration_end(int /*iteration*/,
                        const sueve::RunSummary& /*summary*/) override {
    see("iteration_end");
  }
  void on_run_end(const sueve::RunSummary& /*summary*/) override {
    see("run_end");
  }
  void on_warning(std::string_view /*text*/) override { see("warning"); }
  void on_error(std::string_view /*text*/) override { see("error"); }

  const sueve::RunInfo& info() const { return _info; }

 private:
  sueve::RunInfo _info;
};

class SilentReporter final : public Reporter {};

class SeeingSink final : public sueve::OutputSink {
 public:
  void write(std::string_view /*text*/) override { see("write"); }
};

class SeeingOutputHost final : public sueve::Host {
 public:
  sueve::OutputSink& output() override { return _sink; }
  sueve::Timer& timer() override { return _timer; }

 private:
  SeeingSink _sink;
  sueve_test::FakeTimer _timer;
};

void run_kind(Kind kind, sueve::RunFn body, const RunConfig& config,
              sueve::Host& host, Reporter& reporter) {
  const std::array tests{
      TestCase{.kind = kind, .suite = "A", .name = "1", .run = body}};
  const std::array<Reporter*, 1> reporters{&reporter};
  sueve::detail::run_tests(tests, config, host, reporters);
}

void run_one(sueve::RunFn body, const RunConfig& config, sueve::Host& host,
             Reporter& reporter) {
  run_kind(Kind::UNIT, body, config, host, reporter);
}

void run_one(sueve::RunFn body, const RunConfig& config, sueve::Host& host) {
  SilentReporter silent;
  run_one(body, config, host, silent);
}

std::vector<Seen> take_seen() { return std::exchange(seen_runs, {}); }

std::vector<Seen> seen_in(sueve::RunFn body, const RunConfig& config) {
  seen_runs.clear();
  sueve_test::FakeHost host;
  SeeingReporter seeing;
  run_one(body, config, host, seeing);
  return take_seen();
}

void see_body() { see("body"); }

TEST(RunAccessTest, ATestCaseSeesTheConfigAndTheHostOfItsRun) {
  seen_runs.clear();
  sueve_test::FakeHost host;
  run_one(see_body, {.filter = "A.*", .seed = 7, .property_cases = 12}, host);
  const std::vector<Seen> seen = take_seen();
  ASSERT_EQ(seen.size(), 1U);
  EXPECT_TRUE(seen[0].in_run);
  EXPECT_EQ(seen[0].host, &host);
  EXPECT_EQ(seen[0].filter, "A.*");
  EXPECT_EQ(seen[0].property_cases, 12);
  EXPECT_EQ(seen[0].seed, 7U);
  EXPECT_EQ(seen[0].repeat_index, 0);
}

void change_caller_config() {
  caller_config->filter = "changed";
  caller_config->property_cases = 1;
  see("body");
}

TEST(RunAccessTest, TheConfigIsTheCopyOfTheRun) {
  seen_runs.clear();
  sueve_test::FakeHost host;
  RunConfig config{.filter = "A.*", .property_cases = 12};
  caller_config = &config;
  run_one(change_caller_config, config, host);
  caller_config = nullptr;
  const std::vector<Seen> seen = take_seen();
  EXPECT_EQ(config.filter, "changed");
  ASSERT_EQ(seen.size(), 1U);
  EXPECT_EQ(seen[0].filter, "A.*");
  EXPECT_EQ(seen[0].property_cases, 12);
  EXPECT_NE(seen[0].config, &config);
}

TEST(RunAccessTest, EachRepeatHasItsIndex) {
  EXPECT_EQ(lines_of(seen_in(see_body, {.filter = "A.*", .repeat = 3})),
            (Lines{"run_start A.* 0", "iteration_start A.* 0", "body A.* 0",
                   "iteration_end A.* 0", "iteration_start A.* 1", "body A.* 1",
                   "iteration_end A.* 1", "iteration_start A.* 2", "body A.* 2",
                   "iteration_end A.* 2", "run_end A.* 2"}));
}

TEST(RunAccessTest, TheSeedIsTheChosenSeedOfTheRun) {
  seen_runs.clear();
  sueve_test::FakeHost host;
  SeeingReporter seeing;
  run_kind(Kind::PROPERTY, see_body, {.repeat = 2}, host, seeing);
  const std::vector<Seen> seen = take_seen();
  EXPECT_NE(seeing.info().seed, 0U);
  EXPECT_EQ(seen.size(), 8U);
  for (const Seen& each : seen) {
    EXPECT_EQ(each.seed, seeing.info().seed);
  }
}

void run_nested() {
  sueve_test::FakeHost host;
  run_one([] { see("inner"); }, {.filter = "*", .repeat = 2, .seed = 9}, host);
}

void see_around_nested_run() {
  see("before");
  run_nested();
  see("after");
}

TEST(RunAccessTest, ANestedRunHasItsOwnValues) {
  seen_runs.clear();
  sueve_test::FakeHost host;
  run_one(see_around_nested_run, {.filter = "A.*", .repeat = 2, .seed = 7},
          host);
  const std::vector<Seen> seen = take_seen();
  EXPECT_EQ(lines_of(seen),
            (Lines{"before A.* 0", "inner * 0", "inner * 1", "after A.* 0",
                   "before A.* 1", "inner * 0", "inner * 1", "after A.* 1"}));
  ASSERT_EQ(seen.size(), 8U);
  EXPECT_EQ(seen[4].seed, 7U);
  EXPECT_EQ(seen[5].seed, 9U);
  EXPECT_EQ(seen[7].seed, 7U);
  EXPECT_NE(seen[5].host, &host);
  EXPECT_EQ(seen[7].host, &host);
  EXPECT_EQ(seen[7].config, seen[4].config);
}

void stop_early(const RunConfig& config) {
  SeeingOutputHost host;
  SeeingReporter seeing;
  run_one([] {}, config, host, seeing);
}

// Two stops can send the same event. Only the text tells them apart.
class StopReporter final : public Reporter {
 public:
  void on_run_start(const sueve::RunInfo& /*info*/) override {
    see("run_start");
  }
  void on_warning(std::string_view text) override {
    see("warning: " + std::string{text});
  }
  void on_error(std::string_view text) override {
    see("error: " + std::string{text});
  }
};

std::string seed_line_of(const Seen& seen) {
  return seen.event +
         (seen.in_run ? " seed " + std::to_string(seen.seed) : " no run");
}

Lines seed_lines_of_stop(std::span<const TestCase> tests,
                         const RunConfig& config) {
  seen_runs.clear();
  SeeingOutputHost host;
  StopReporter stop;
  const std::array<Reporter*, 1> reporters{&stop};
  sueve::detail::run_tests(tests, config, host, reporters);
  Lines lines;
  for (const Seen& seen : take_seen()) {
    lines.push_back(seed_line_of(seen));
  }
  return lines;
}

constexpr std::array ONE_TEST{
    TestCase{.suite = "A", .name = "1", .run = see_body}};
constexpr std::array ONE_TEST_WITHOUT_RUN{TestCase{.suite = "A", .name = "1"}};

constexpr std::array ONE_PROPERTY{TestCase{
    .kind = Kind::PROPERTY, .suite = "A", .name = "1", .run = see_body}};
constexpr std::array ONE_PROPERTY_WITHOUT_RUN{
    TestCase{.kind = Kind::PROPERTY, .suite = "A", .name = "1"}};

constexpr std::string_view NO_MATCH =
    "warning: No tests matched the filter 'None.*'.";
constexpr std::string_view INVALID_FILTER =
    "error: invalid value 'a-b-c' for the filter: expected a filter with at "
    "most one '-'";
constexpr std::string_view INVALID_FILTER_OF_A =
    "error: invalid value 'A.*-b-c' for the filter: expected a filter with at "
    "most one '-'";
constexpr std::string_view NO_BENCHMARKS = "warning: No benchmarks registered.";
constexpr std::string_view REGISTRATION_ERROR =
    "error: The test 'A.1' has no run function.";
constexpr std::string_view NO_TESTS =
    "warning: No tests registered. Check that the test sources are linked into "
    "this executable.";

Lines seed_lines(std::string_view event, std::uint64_t seed) {
  return {std::string{event} + " seed " + std::to_string(seed)};
}

TEST(RunAccessTest, AnEarlyStopHasTheSeedOfTheConfig) {
  EXPECT_EQ(seed_lines_of_stop(ONE_TEST, {.filter = "None.*", .seed = 7}),
            seed_lines(NO_MATCH, 7));
  EXPECT_EQ(seed_lines_of_stop(ONE_TEST, {.filter = "a-b-c", .seed = 8}),
            seed_lines(INVALID_FILTER, 8));
  EXPECT_EQ(seed_lines_of_stop(ONE_TEST_WITHOUT_RUN, {.seed = 9}),
            seed_lines(REGISTRATION_ERROR, 9));
  EXPECT_EQ(seed_lines_of_stop({}, {.seed = 10}), seed_lines(NO_TESTS, 10));
}

TEST(RunAccessTest, AnEarlyStopHasNoRandomSeed) {
  EXPECT_EQ(seed_lines_of_stop(ONE_TEST, {.filter = "None.*", .shuffle = true}),
            seed_lines(NO_MATCH, 0));
  EXPECT_EQ(seed_lines_of_stop(ONE_TEST, {.filter = "a-b-c", .shuffle = true}),
            seed_lines(INVALID_FILTER, 0));
  EXPECT_EQ(seed_lines_of_stop(ONE_TEST_WITHOUT_RUN, {.shuffle = true}),
            seed_lines(REGISTRATION_ERROR, 0));
  EXPECT_EQ(seed_lines_of_stop({}, {.shuffle = true}), seed_lines(NO_TESTS, 0));
  EXPECT_EQ(seed_lines_of_stop(ONE_TEST, {.shuffle = true, .bench = true}),
            seed_lines(NO_BENCHMARKS, 0));
}

// NO_MATCH and NO_BENCHMARKS select no property, so only a seed for the tests
// that are not selected can fail them here. The test above has the seed for the
// selected tests.
TEST(RunAccessTest, AnEarlyStopWithAPropertyHasNoRandomSeed) {
  EXPECT_EQ(seed_lines_of_stop(ONE_PROPERTY, {.filter = "None.*"}),
            seed_lines(NO_MATCH, 0));
  EXPECT_EQ(seed_lines_of_stop(ONE_PROPERTY, {.filter = "A.*-b-c"}),
            seed_lines(INVALID_FILTER_OF_A, 0));
  EXPECT_EQ(seed_lines_of_stop(ONE_PROPERTY_WITHOUT_RUN, {}),
            seed_lines(REGISTRATION_ERROR, 0));
  EXPECT_EQ(seed_lines_of_stop(ONE_PROPERTY, {.bench = true}),
            seed_lines(NO_BENCHMARKS, 0));
}

TEST(RunAccessTest, AListHasTheSeedOfTheConfig) {
  EXPECT_EQ(seed_lines_of_stop(ONE_TEST, {.seed = 7, .list_tests = true}),
            seed_lines("write", 7));
}

TEST(RunAccessTest, AListHasNoRandomSeed) {
  EXPECT_EQ(seed_lines_of_stop(ONE_TEST, {.shuffle = true, .list_tests = true}),
            seed_lines("write", 0));
  EXPECT_EQ(seed_lines_of_stop(ONE_PROPERTY, {.list_tests = true}),
            seed_lines("write", 0));
}

TEST(RunAccessTest, ANestedEarlyStopHasItsOwnValues) {
  seen_runs.clear();
  sueve_test::FakeHost host;
  run_one(
      [] {
        stop_early({.filter = "None.*"});
        see("after");
        stop_early({.filter = "a-b-c"});
        see("after");
        stop_early({.filter = "*", .list_tests = true});
        see("after");
      },
      {.filter = "A.*"}, host);
  EXPECT_EQ(lines_of(take_seen()),
            (Lines{"warning None.* 0", "after A.* 0", "error a-b-c 0",
                   "after A.* 0", "write * 0", "after A.* 0"}));
}

// A failure of the failure handler goes to the outer context.
class FailingReporter final : public Reporter {
 public:
  void on_assertion_failed(const TestCase& /*test_case*/,
                           const sueve::Failure& /*failure*/) override {
    if (!_failed) {
      _failed = true;
      sueve::report_failure(std::source_location{}, false, "reaction");
    }
  }

 private:
  bool _failed = false;
};

void run_nested_with_reaction() {
  sueve_test::FakeHost host;
  FailingReporter failing;
  run_one([] { sueve::report_failure(std::source_location{}, false, "inner"); },
          {.filter = "*"}, host, failing);
}

TEST(RunAccessTest, TheOuterRunIsCurrentWhenItGetsASuppressedFailure) {
  EXPECT_EQ(lines_of(seen_in(run_nested_with_reaction, {.filter = "A.*"})),
            (Lines{"run_start A.* 0", "iteration_start A.* 0", "failure A.* 0",
                   "iteration_end A.* 0", "run_end A.* 0"}));
}

class NestingReporter final : public Reporter {
 public:
  void on_test_start(const TestCase& /*test_case*/) override {
    see_around_nested_run();
  }
};

TEST(RunAccessTest, ARunInAReporterHasItsOwnValues) {
  seen_runs.clear();
  sueve_test::FakeHost host;
  NestingReporter nesting;
  run_one(see_body, {.filter = "A.*"}, host, nesting);
  EXPECT_EQ(lines_of(take_seen()),
            (Lines{"before A.* 0", "inner * 0", "inner * 1", "after A.* 0",
                   "body A.* 0"}));
}

TEST(RunAccessTest, AContextWithoutABegunRunIsOutsideARun) {
  seen_runs.clear();
  sueve_test::FakeHost host;
  run_one(
      [] {
        {
          const RunScope scope(EarlierFailures::KEEP);
          set_repeat_index(5);
          set_run_seed(5);
          see("scope");
        }
        see("after");
      },
      {.filter = "A.*", .seed = 7}, host);
  const std::vector<Seen> seen = take_seen();
  EXPECT_EQ(lines_of(seen), (Lines{"scope no run", "after A.* 0"}));
  ASSERT_EQ(seen.size(), 2U);
  EXPECT_EQ(seen[1].seed, 7U);
}

TEST(RunAccessTest, EachScopeHasItsOwnRunInItsOwnContext) {
  seen_runs.clear();
  sueve_test::FakeHost outer_host;
  sueve_test::FakeHost inner_host;
  std::vector<bool> is_current;
  {
    const CurrentRunScope outer(EarlierFailures::KEEP,
                                {.filter = "outer", .seed = 7}, outer_host);
    see("before");
    is_current.push_back(&outer.run() == current_run());
    {
      const CurrentRunScope inner(EarlierFailures::KEEP,
                                  {.filter = "inner", .seed = 9}, inner_host);
      see("inside");
      is_current.push_back(&inner.run() == current_run());
    }
    see("after");
    is_current.push_back(&outer.run() == current_run());
  }
  const std::vector<Seen> seen = take_seen();
  EXPECT_EQ(is_current, (std::vector<bool>{true, true, true}));
  EXPECT_EQ(lines_of(seen),
            (Lines{"before outer 0", "inside inner 0", "after outer 0"}));
  ASSERT_EQ(seen.size(), 3U);
  EXPECT_EQ(seen[0].host, &outer_host);
  EXPECT_EQ(seen[1].host, &inner_host);
  EXPECT_EQ(seen[2].host, &outer_host);
  EXPECT_EQ(seen[0].seed, 7U);
  EXPECT_EQ(seen[1].seed, 9U);
  EXPECT_EQ(seen[2].seed, 7U);
}

Lines lines_outside_runs() {
  const EarlyFailureGuard earlier_failures;
  std::vector<Seen> seen{look("before")};
  set_repeat_index(5);
  set_run_seed(5);
  seen.push_back(look("set"));
  seen_runs.clear();
  sueve_test::FakeHost host;
  run_one(see_body, {.filter = "A.*", .repeat = 2}, host);
  seen.push_back(look("after run"));
  run_one(see_body, {.list_tests = true}, host);
  seen.push_back(look("after list"));
  run_one(see_body, {.filter = "None.*"}, host);
  seen.push_back(look("after early stop"));
  std::vector<Seen> in_runs = take_seen();
  seen.insert(seen.end(), in_runs.begin(), in_runs.end());
  return lines_of(seen);
}

struct OutsideRuns {
  Lines lines;
  Lines planted;
  Lines given_back;
};

std::string text_of(const sueve::Failure& failure) {
  return std::string{failure.file} + ":" + std::to_string(failure.line) +
         (failure.fatal ? " fatal " : " nonfatal ") + failure.message;
}

std::string plant(
    bool fatal, const std::string& message,
    const std::source_location& here = std::source_location::current()) {
  sueve::report_failure(here, fatal, message);
  return text_of({.file = here.file_name(),
                  .line = here.line(),
                  .fatal = fatal,
                  .message = message});
}

// The inner guard keeps only the planted failures. The last step takes them, so
// that they do not fail the run.
OutsideRuns see_outside_runs() {
  const EarlyFailureGuard failures_of_other_files;
  OutsideRuns seen;
  seen.planted.push_back(plant(false, "planted"));
  seen.planted.push_back(plant(true, "planted fatal"));
  seen.lines = lines_outside_runs();
  for (const sueve::Failure& failure : sueve_test::take_early_failures()) {
    seen.given_back.push_back(text_of(failure));
  }
  return seen;
}

#ifdef SUEVE_HAS_EXCEPTIONS

// The values of a default object fail the tests.
OutsideRuns see_outside_runs_at_start() noexcept {
  try {
    return see_outside_runs();
  } catch (...) {
    return {};
  }
}

#else

OutsideRuns see_outside_runs_at_start() noexcept { return see_outside_runs(); }

#endif

// In a test, there is always a run. Only code before main() is in no run.
const OutsideRuns OUTSIDE_RUNS = see_outside_runs_at_start();

TEST(RunAccessTest, OutsideARunThereIsNoCurrentRun) {
  EXPECT_EQ(OUTSIDE_RUNS.lines,
            (Lines{"before no run", "set no run", "after run no run",
                   "after list no run", "after early stop no run", "body A.* 0",
                   "body A.* 1"}));
}

TEST(RunAccessTest, TheRunsBeforeMainGiveTheEarlyFailuresBack) {
  EXPECT_EQ(OUTSIDE_RUNS.planted.size(), 2U);
  EXPECT_EQ(OUTSIDE_RUNS.given_back, OUTSIDE_RUNS.planted);
}

}  // namespace
