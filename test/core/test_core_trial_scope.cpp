#include <array>
#include <cstddef>
#include <initializer_list>
#include <optional>
#include <ranges>
#include <source_location>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "core/sueve_core_context_impl.hpp"
#include "core/sueve_core_runner.hpp"
#include "core/test_core_event_recorder.hpp"
#include "core/test_core_fake_host.hpp"
#include "sueve/sueve_core_context.hpp"
#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_core_run_config.hpp"
#include "sueve/sueve_core_test_case.hpp"
#include "sueve/sueve_unit.hpp"

// The assertions come after the end of each tested run: in the run, a failed
// assertion would go to the tested context and not to the running test.

namespace {

using sueve::Failure;
using sueve::fatal_failure_count;
using sueve::has_fatal_failure;
using sueve::Reporter;
using sueve::TestCase;
using sueve::TestResult;
using sueve::TestStatus;
using sueve::detail::begin_suite_scope;
using sueve::detail::begin_test_case;
using sueve::detail::discard_trial;
using sueve::detail::EarlierFailures;
using sueve::detail::end_suite_scope;
using sueve::detail::end_test_case;
using sueve::detail::has_failure;
using sueve::detail::is_skipped;
using sueve::detail::record_failures;
using sueve::detail::recorded_fatal_failures;
using sueve::detail::RunScope;
using sueve::detail::send_run_level_failures;
using sueve::detail::take_suppressed_failures;
using sueve::detail::TrialScope;
using sueve_test::EventRecorder;

using Lines = std::vector<std::string>;
using Counts = std::vector<std::size_t>;

constexpr TestCase case_of(std::string_view suite, std::string_view name,
                           sueve::RunFn run = nullptr) {
  return {.suite = suite,
          .name = name,
          .location = {},
          .run = run,
          .suite_hooks = {}};
}

constexpr TestCase OUTER_CASE = case_of("Outer", "Case");

void fail(std::string message) {
  sueve::report_failure(std::source_location{}, false, std::move(message));
}

void fail_fatally(std::string message) {
  sueve::report_failure(std::source_location{}, true, std::move(message));
}

template <std::ranges::input_range Failures>
Lines lines_of(const Failures& failures) {
  Lines lines;
  for (const Failure& failure : failures) {
    lines.push_back((failure.fatal ? "fatal " : "nonfatal ") + failure.message);
  }
  return lines;
}

// One test case in a nested context, with its events.
class TestedCase {
 public:
  explicit TestedCase(void (*reaction)()) : _reacting(reaction) { begin(); }
  TestedCase() : TestedCase([] {}) {}
  ~TestedCase() { take_suppressed_failures(); }
  TestedCase(const TestedCase&) = delete;
  TestedCase& operator=(const TestedCase&) = delete;

  void begin() { begin_test_case(OUTER_CASE, _reporters); }
  std::span<Reporter* const> reporters() const { return _reporters; }
  const Lines& events() const { return _recorder.events(); }

 private:
  // Reacts one time, so that an event for the reaction gives a wrong result and
  // not a stack overflow.
  class ReactingReporter final : public Reporter {
   public:
    explicit ReactingReporter(void (*reaction)()) : _reaction(reaction) {}
    void on_assertion_failed(const TestCase& /*test_case*/,
                             const Failure& /*failure*/) override {
      if (!_reacted) {
        _reacted = true;
        _reaction();
      }
    }

   private:
    void (*_reaction)();
    bool _reacted = false;
  };

  RunScope _scope{EarlierFailures::KEEP};
  ReactingReporter _reacting;
  EventRecorder _recorder;
  std::array<Reporter*, 2> _reporters{&_reacting, &_recorder};
};

struct View {
  bool has_fatal = true;
  std::size_t fatal_count = 99;
  std::size_t recorded_count = 99;
};

View current_view() {
  return View{.has_fatal = has_fatal_failure(),
              .fatal_count = fatal_failure_count(),
              .recorded_count = recorded_fatal_failures()};
}

void expect_view(const View& view, std::size_t fatal_count,
                 std::size_t recorded_count) {
  EXPECT_EQ(view.has_fatal, fatal_count > 0);
  EXPECT_EQ(view.fatal_count, fatal_count);
  EXPECT_EQ(view.recorded_count, recorded_count);
}

TEST(TrialScopeTest, AFailureGoesToTheTrialWithoutAnEvent) {
  const std::source_location here = std::source_location::current();
  std::vector<Failure> failures;
  TestResult result;
  Lines events;
  Lines suppressed;
  bool sent = true;
  {
    const TestedCase tested;
    TrialScope trial;
    sueve::report_failure(here, true, "first");
    fail("second");
    failures = trial.end();
    result = end_test_case();
    events = tested.events();
    sent = send_run_level_failures({});
    suppressed = lines_of(take_suppressed_failures());
  }
  EXPECT_EQ(lines_of(failures), (Lines{"fatal first", "nonfatal second"}));
  ASSERT_FALSE(failures.empty());
  EXPECT_EQ(failures[0].file, here.file_name());
  EXPECT_EQ(failures[0].line, here.line());
  EXPECT_EQ(events, Lines{});
  EXPECT_EQ(lines_of(result.failures), Lines{});
  EXPECT_EQ(result.status, TestStatus::PASSED);
  EXPECT_FALSE(sent);
  EXPECT_EQ(suppressed, Lines{});
}

TEST(TrialScopeTest, AFailureAfterTheEndGoesToTheTestCase) {
  Lines ended;
  Lines ended_again;
  Lines events;
  TestResult result;
  {
    const TestedCase tested;
    TrialScope trial;
    fail("in trial");
    ended = lines_of(trial.end());
    fail("after");
    ended_again = lines_of(trial.end());
    events = tested.events();
    result = end_test_case();
  }
  EXPECT_EQ(ended, Lines{"nonfatal in trial"});
  EXPECT_EQ(ended_again, Lines{});
  EXPECT_EQ(events, Lines{"failure after"});
  EXPECT_EQ(lines_of(result.failures), Lines{"nonfatal after"});
}

TEST(TrialScopeTest, ADestroyedTrialDropsItsFailures) {
  Lines events;
  TestResult result;
  std::array<View, 2> views;
  {
    const TestedCase tested;
    {
      const TrialScope trial;
      fail_fatally("in trial");
    }
    views[0] = current_view();
    fail_fatally("after");
    views[1] = current_view();
    events = tested.events();
    result = end_test_case();
  }
  expect_view(views[0], 0, 1);
  expect_view(views[1], 1, 2);
  EXPECT_EQ(events, Lines{"fatal_failure after"});
  EXPECT_EQ(lines_of(result.failures), Lines{"fatal after"});
}

TEST(TrialScopeTest, TheFatalFailuresAreThoseOfTheTrial) {
  std::array<View, 5> views;
  {
    const TestedCase tested;
    fail_fatally("before");
    TrialScope trial;
    views[0] = current_view();
    fail("not fatal");
    views[1] = current_view();
    fail_fatally("first");
    fail("not fatal");
    views[2] = current_view();
    fail_fatally("second");
    views[3] = current_view();
    trial.end();
    views[4] = current_view();
  }
  expect_view(views[0], 0, 1);
  expect_view(views[1], 0, 1);
  expect_view(views[2], 1, 2);
  expect_view(views[3], 2, 3);
  expect_view(views[4], 1, 3);
}

TEST(TrialScopeTest, HasTheFailuresOfTheTrial) {
  std::array<bool, 3> seen{true, false, false};
  {
    const TestedCase tested;
    fail("before");
    TrialScope trial;
    seen[0] = has_failure();
    fail("in trial");
    seen[1] = has_failure();
    trial.end();
    seen[2] = has_failure();
  }
  EXPECT_EQ(seen, (std::array{false, true, true}));
}

TEST(TrialScopeTest, EachTrialStartsWithoutTheFailuresOfTheEarlierOne) {
  std::array<Lines, 2> ended;
  View second_start;
  TestResult result;
  {
    const TestedCase tested;
    TrialScope first;
    fail_fatally("first");
    ended[0] = lines_of(first.end());
    TrialScope second;
    second_start = current_view();
    fail("second");
    ended[1] = lines_of(second.end());
    result = end_test_case();
  }
  expect_view(second_start, 0, 1);
  EXPECT_EQ(ended[0], Lines{"fatal first"});
  EXPECT_EQ(ended[1], Lines{"nonfatal second"});
  EXPECT_EQ(lines_of(result.failures), Lines{});
}

TEST(TrialScopeTest, TheEndOfAnEarlierTrialDoesNotEndTheCurrentOne) {
  Lines ended;
  Lines events;
  {
    const TestedCase tested;
    std::optional<TrialScope> first;
    first.emplace();
    first->end();
    TrialScope second;
    first->end();
    first.reset();
    fail("second");
    ended = lines_of(second.end());
    events = tested.events();
  }
  EXPECT_EQ(ended, Lines{"nonfatal second"});
  EXPECT_EQ(events, Lines{});
}

TEST(TrialScopeTest, ManyTrialsLeaveNothingBehind) {
  std::size_t failures_per_trial = 0;
  Lines suppressed;
  Lines events;
  bool sent = true;
  TestResult result;
  View view;
  {
    const TestedCase tested;
    for (int index = 0; index < 1000; ++index) {
      TrialScope trial;
      fail("text");
      fail_fatally("text");
      const std::size_t count = trial.end().size();
      failures_per_trial =
          index == 0 || count > failures_per_trial ? count : failures_per_trial;
    }
    view = current_view();
    events = tested.events();
    result = end_test_case();
    sent = send_run_level_failures({});
    suppressed = lines_of(take_suppressed_failures());
  }
  EXPECT_EQ(failures_per_trial, 2U);
  expect_view(view, 0, 1000);
  EXPECT_EQ(events, Lines{});
  EXPECT_EQ(result.failures.size(), 0U);
  EXPECT_FALSE(sent);
  EXPECT_EQ(suppressed, Lines{});
}

TEST(TrialScopeTest, ATrialIsActiveUntilItsEnd) {
  std::array<bool, 2> active{};
  {
    const TestedCase tested;
    TrialScope trial;
    active[0] = trial.is_active();
    trial.end();
    active[1] = trial.is_active();
  }
  EXPECT_TRUE(active[0]);
  EXPECT_FALSE(active[1]);
}

TEST(TrialScopeTest, ATrialInATrialIsNotActive) {
  std::array<bool, 2> active{true, true};
  Lines inner_failures;
  Lines outer_failures;
  Lines events;
  {
    const TestedCase tested;
    TrialScope outer;
    fail("before");
    {
      TrialScope inner;
      active[0] = inner.is_active();
      fail("inside");
      inner_failures = lines_of(inner.end());
      active[1] = inner.is_active();
    }
    fail("after");
    outer_failures = lines_of(outer.end());
    events = tested.events();
  }
  EXPECT_FALSE(active[0]);
  EXPECT_FALSE(active[1]);
  EXPECT_EQ(inner_failures, Lines{});
  EXPECT_EQ(outer_failures,
            (Lines{"nonfatal before", "nonfatal inside", "nonfatal after"}));
  EXPECT_EQ(events, Lines{});
}

TEST(TrialScopeTest, ATrialOutsideATestCaseIsNotActive) {
  bool active = true;
  Lines ended;
  Lines events;
  {
    const TestedCase tested;
    end_test_case();
    TrialScope trial;
    active = trial.is_active();
    fail("text");
    ended = lines_of(trial.end());
    send_run_level_failures(tested.reporters());
    events = tested.events();
  }
  EXPECT_FALSE(active);
  EXPECT_EQ(ended, Lines{});
  EXPECT_EQ(events, Lines{"run_level_failure text"});
}

TEST(TrialScopeTest, ATrialInASuiteHookIsNotActive) {
  bool active = true;
  Lines failures;
  Lines events;
  {
    const TestedCase tested;
    end_test_case();
    begin_suite_scope(tested.reporters());
    {
      const TrialScope trial;
      active = trial.is_active();
      fail("text");
    }
    failures = lines_of(end_suite_scope());
    events = tested.events();
  }
  EXPECT_FALSE(active);
  EXPECT_EQ(failures, Lines{"nonfatal text"});
  EXPECT_EQ(events, Lines{"run_level_failure text"});
}

TEST(TrialScopeTest, ASkipInATrialSkipsTheTestCase) {
  const std::source_location here = std::source_location::current();
  bool skipped_in_trial = false;
  bool skipped_after = false;
  Lines ended;
  Lines events;
  TestResult result;
  {
    const TestedCase tested;
    TrialScope trial;
    sueve::report_skip(here, "reason");
    sueve::report_skip(std::source_location{}, "later");
    skipped_in_trial = is_skipped();
    ended = lines_of(trial.end());
    skipped_after = is_skipped();
    events = tested.events();
    result = end_test_case();
  }
  EXPECT_TRUE(skipped_in_trial);
  EXPECT_TRUE(skipped_after);
  EXPECT_EQ(ended, Lines{});
  EXPECT_EQ(events, Lines{});
  EXPECT_EQ(result.status, TestStatus::SKIPPED);
  EXPECT_EQ(result.skip_reason, "reason");
  EXPECT_EQ(result.skip_file, here.file_name());
  EXPECT_EQ(result.skip_line, here.line());
}

TEST(TrialScopeTest, TheReportedFailuresAreUsualFailuresWithEvents) {
  const std::source_location here = std::source_location::current();
  Lines events;
  TestResult result;
  std::array<View, 2> views;
  {
    const TestedCase tested;
    {
      const TrialScope dropped;
      fail_fatally("dropped");
    }
    TrialScope chosen;
    sueve::report_failure(here, true, "first");
    fail("second");
    const std::vector<Failure> failures = chosen.end();
    views[0] = current_view();
    record_failures(failures);
    views[1] = current_view();
    events = tested.events();
    result = end_test_case();
  }
  EXPECT_EQ(events, (Lines{"fatal_failure first", "failure second"}));
  EXPECT_EQ(lines_of(result.failures),
            (Lines{"fatal first", "nonfatal second"}));
  ASSERT_FALSE(result.failures.empty());
  EXPECT_EQ(result.failures[0].file, here.file_name());
  EXPECT_EQ(result.failures[0].line, here.line());
  EXPECT_EQ(result.status, TestStatus::FAILED);
  expect_view(views[0], 0, 2);
  expect_view(views[1], 1, 3);
}

TEST(TrialScopeTest, AReportedFailureWinsOverASkipInATrial) {
  TestResult result;
  {
    const TestedCase tested;
    TrialScope trial;
    fail("text");
    sueve::report_skip(std::source_location{}, "reason");
    record_failures(trial.end());
    result = end_test_case();
  }
  EXPECT_EQ(result.status, TestStatus::FAILED);
}

using Step = void (*)();

void skip_trial() { sueve::report_skip(std::source_location{}, "reason"); }
void discard_current_trial() { discard_trial(); }
void fail_trial() { fail("text"); }

struct TrialState {
  bool failed = false;
  bool discarded = false;
  std::size_t failures = 99;

  bool operator==(const TrialState&) const = default;
};

TrialState state_after(std::initializer_list<Step> steps) {
  const TestedCase tested;
  TrialScope trial;
  for (const Step step : steps) {
    step();
  }
  const std::size_t failures = trial.end().size();
  return {.failed = trial.has_failed(),
          .discarded = trial.is_discarded(),
          .failures = failures};
}

TEST(TrialScopeTest, AFailureMakesATrialFail) {
  const std::array states{state_after({}), state_after({fail_trial})};
  EXPECT_EQ(states[0], TrialState{.failures = 0});
  EXPECT_EQ(states[1], (TrialState{.failed = true, .failures = 1}));
}

TEST(TrialScopeTest, OnlyAFailureFromBeforeASkipMakesATrialFail) {
  const std::array states{state_after({skip_trial, fail_trial}),
                          state_after({fail_trial, skip_trial, fail_trial})};
  EXPECT_EQ(states[0], TrialState{.failures = 0});
  EXPECT_EQ(states[1], (TrialState{.failed = true, .failures = 1}));
}

TEST(TrialScopeTest, OnlyAFailureFromBeforeADiscardMakesATrialFail) {
  const std::array states{
      state_after({discard_current_trial}),
      state_after({discard_current_trial, fail_trial}),
      state_after({fail_trial, discard_current_trial, fail_trial})};
  EXPECT_EQ(states[0], (TrialState{.discarded = true, .failures = 0}));
  EXPECT_EQ(states[1], (TrialState{.discarded = true, .failures = 0}));
  EXPECT_EQ(states[2],
            (TrialState{.failed = true, .discarded = true, .failures = 1}));
}

TEST(TrialScopeTest, TheFirstDiscardOrSkipDecidesWhichFailuresCount) {
  const std::array states{
      state_after({discard_current_trial, fail_trial, discard_current_trial}),
      state_after({skip_trial, fail_trial, discard_current_trial})};
  EXPECT_EQ(states[0], (TrialState{.discarded = true, .failures = 0}));
  EXPECT_EQ(states[1], (TrialState{.discarded = true, .failures = 0}));
}

TEST(TrialScopeTest, ASkipAfterADiscardDoesNothing) {
  bool skipped = true;
  TestResult result;
  {
    const TestedCase tested;
    TrialScope trial;
    discard_current_trial();
    skip_trial();
    trial.end();
    skipped = is_skipped();
    result = end_test_case();
  }
  EXPECT_FALSE(skipped);
  EXPECT_EQ(result.status, TestStatus::PASSED);
}

TEST(TrialScopeTest, AFailureAfterADiscardIsVisibleUntilTheEnd) {
  View view;
  {
    const TestedCase tested;
    const TrialScope trial;
    discard_current_trial();
    fail_fatally("text");
    view = current_view();
  }
  expect_view(view, 1, 1);
}

TEST(TrialScopeTest, OnlyAnActiveTrialCanBeDiscarded) {
  std::array<bool, 3> discarded{};
  {
    const TestedCase tested;
    discarded[0] = discard_trial();
    TrialScope trial;
    discarded[1] = discard_trial();
    trial.end();
    discarded[2] = discard_trial();
  }
  EXPECT_EQ(discarded, (std::array{false, true, false}));
}

void expect_no_fatal_failure_in_trial() {
  TrialScope trial;
  EXPECT_NO_FATAL_FAILURE(fail("not fatal"));
  EXPECT_NO_FATAL_FAILURE(fail_fatally("fatal"));
  record_failures(trial.end());
}

// The first failure of the list is what the statement reports.
TEST(TrialScopeTest, NoFatalFailureWorksInATrial) {
  Lines failures;
  {
    const TestedCase tested;
    expect_no_fatal_failure_in_trial();
    failures = lines_of(end_test_case().failures);
  }
  ASSERT_EQ(failures.size(), 3U);
  EXPECT_EQ(failures[0], "nonfatal not fatal");
  EXPECT_EQ(failures[1], "fatal fatal");
  EXPECT_TRUE(failures[2].starts_with("nonfatal Expected: "));
}

void report_fatal_trial() {
  TrialScope trial;
  fail_fatally("fatal");
  record_failures(trial.end());
}

void report_nonfatal_trial() {
  TrialScope trial;
  fail("not fatal");
  record_failures(trial.end());
}

std::vector<Failure> fatal_trial() {
  TrialScope trial;
  fail_fatally("fatal");
  return trial.end();
}

TEST(TrialScopeTest, NoFatalFailureSeesEachReportOfATrial) {
  Counts failure_counts;
  {
    const TestedCase tested;
    EXPECT_NO_FATAL_FAILURE(report_nonfatal_trial());
    failure_counts.push_back(end_test_case().failures.size());
  }
  {
    const TestedCase tested;
    EXPECT_NO_FATAL_FAILURE(report_fatal_trial());
    failure_counts.push_back(end_test_case().failures.size());
  }
  {
    const TestedCase tested;
    const std::vector<Failure> failures = fatal_trial();
    EXPECT_NO_FATAL_FAILURE(record_failures(failures));
    failure_counts.push_back(end_test_case().failures.size());
  }
  EXPECT_EQ(failure_counts, (Counts{1, 2, 2}));
}

TEST(TrialScopeTest, AReactionToAReportedFailureGetsNoEvent) {
  Lines events;
  Lines suppressed;
  TestResult result;
  View view;
  {
    const TestedCase tested([] { fail_fatally("reaction"); });
    TrialScope trial;
    fail("first");
    fail("second");
    record_failures(trial.end());
    view = current_view();
    events = tested.events();
    result = end_test_case();
    suppressed = lines_of(take_suppressed_failures());
  }
  EXPECT_EQ(events, (Lines{"failure first", "failure second"}));
  EXPECT_EQ(lines_of(result.failures),
            (Lines{"nonfatal first", "fatal reaction", "nonfatal second"}));
  EXPECT_EQ(suppressed, Lines{"fatal reaction"});
  expect_view(view, 1, 1);
}

TEST(TrialScopeTest, TheNextTestCaseStartsWithoutATrial) {
  Lines events;
  Lines ended;
  TestResult first;
  TestResult second;
  {
    TestedCase tested;
    TrialScope trial;
    fail("in trial");
    first = end_test_case();
    tested.begin();
    fail("next");
    ended = lines_of(trial.end());
    fail("last");
    events = tested.events();
    second = end_test_case();
  }
  EXPECT_EQ(lines_of(first.failures), Lines{});
  EXPECT_EQ(ended, Lines{"nonfatal in trial"});
  EXPECT_EQ(lines_of(second.failures),
            (Lines{"nonfatal next", "nonfatal last"}));
  EXPECT_EQ(events, (Lines{"failure next", "failure last"}));
}

TEST(TrialScopeTest, AnOldTrialDoesNotEndTheTrialOfTheNextTestCase) {
  Lines ended;
  TestResult result;
  {
    TestedCase tested;
    std::optional<TrialScope> old;
    old.emplace();
    end_test_case();
    tested.begin();
    TrialScope next;
    old.reset();
    fail("next");
    ended = lines_of(next.end());
    result = end_test_case();
  }
  EXPECT_EQ(ended, Lines{"nonfatal next"});
  EXPECT_EQ(lines_of(result.failures), Lines{});
}

void run_nested(sueve::RunFn body, Reporter& reporter) {
  sueve_test::FakeHost host;
  const std::array tests{case_of("Inner", "Case", body)};
  const std::array<Reporter*, 1> reporters{&reporter};
  sueve::detail::run_tests(tests, {}, host, reporters);
}

Lines inner_test_events(sueve::RunFn body) {
  EventRecorder inner;
  run_nested(body, inner);
  Lines events = inner.events();
  std::erase_if(events, [](const std::string& event) {
    return event.find("failure") == std::string::npos &&
           event.find("test_end") == std::string::npos;
  });
  return events;
}

View inner_view;

void view_and_fail() {
  inner_view = current_view();
  fail_fatally("inner");
  sueve::report_skip(std::source_location{}, "inner");
}

TEST(TrialScopeTest, ANestedRunInATrialHasItsOwnContext) {
  Lines inner_events;
  Lines ended;
  Lines events;
  View after;
  bool skipped = true;
  {
    const TestedCase tested;
    TrialScope trial;
    fail_fatally("before");
    inner_events = inner_test_events(view_and_fail);
    after = current_view();
    skipped = is_skipped();
    fail("after");
    ended = lines_of(trial.end());
    events = tested.events();
  }
  expect_view(std::exchange(inner_view, {}), 0, 0);
  EXPECT_EQ(inner_events,
            (Lines{"fatal_failure inner", "test_end Inner.Case FAILED"}));
  expect_view(after, 1, 1);
  EXPECT_FALSE(skipped);
  EXPECT_EQ(ended, (Lines{"fatal before", "nonfatal after"}));
  EXPECT_EQ(events, Lines{});
}

TEST(TrialScopeTest, AFailureOfANestedRunOutsideItsTestCasesStaysInThatRun) {
  Lines inner_events;
  Lines ended;
  {
    const TestedCase tested;
    TrialScope trial;
    {
      EventRecorder inner;
      const std::array<Reporter*, 1> reporters{&inner};
      const RunScope scope(EarlierFailures::TAKE);
      fail("run level");
      send_run_level_failures(reporters);
      inner_events = inner.events();
    }
    ended = lines_of(trial.end());
  }
  EXPECT_EQ(inner_events, Lines{"run_level_failure run level"});
  EXPECT_EQ(ended, Lines{});
}

class FailingReporter final : public Reporter {
 public:
  void on_assertion_failed(const TestCase& /*test_case*/,
                           const Failure& /*failure*/) override {
    fail_fatally("reaction");
  }
};

void run_nested_with_reaction() {
  FailingReporter failing;
  run_nested([] { fail("inner"); }, failing);
}

TEST(TrialScopeTest, TheSuppressedFailuresOfANestedRunGoToTheTrial) {
  Lines ended;
  Lines events;
  Lines suppressed;
  TestResult result;
  View view;
  {
    const TestedCase tested;
    TrialScope trial;
    run_nested_with_reaction();
    view = current_view();
    ended = lines_of(trial.end());
    events = tested.events();
    result = end_test_case();
    suppressed = lines_of(take_suppressed_failures());
  }
  expect_view(view, 1, 1);
  EXPECT_EQ(ended, Lines{"fatal reaction"});
  EXPECT_EQ(events, Lines{});
  EXPECT_EQ(lines_of(result.failures), Lines{});
  EXPECT_EQ(suppressed, Lines{});
}

void fail_in_inner_trial() {
  TrialScope trial;
  fail("chosen");
  const std::vector<Failure> failures = trial.end();
  {
    const TrialScope dropped;
    fail("dropped");
  }
  record_failures(failures);
}

TEST(TrialScopeTest, ANestedRunInATrialCanHaveItsOwnTrials) {
  Lines inner_events;
  Lines ended;
  {
    const TestedCase tested;
    TrialScope trial;
    inner_events = inner_test_events(fail_in_inner_trial);
    fail("outer");
    ended = lines_of(trial.end());
  }
  EXPECT_EQ(inner_events,
            (Lines{"failure chosen", "test_end Inner.Case FAILED"}));
  EXPECT_EQ(ended, Lines{"nonfatal outer"});
}

bool nested_discard = true;

TEST(TrialScopeTest, ANestedRunCannotDiscardTheOuterTrial) {
  bool outer_discarded = true;
  {
    const TestedCase tested;
    const TrialScope trial;
    inner_test_events([] { nested_discard = discard_trial(); });
    outer_discarded = trial.is_discarded();
  }
  EXPECT_FALSE(std::exchange(nested_discard, true));
  EXPECT_FALSE(outer_discarded);
}

TEST(TrialScopeTest, TheRunnerGivesTheNextTestCaseItsOwnState) {
  sueve_test::FakeHost host;
  EventRecorder recorder;
  const std::array<Reporter*, 1> reporters{&recorder};
  const std::array tests{case_of("A", "1", fail_in_inner_trial),
                         case_of("A", "2",
                                 [] {
                                   const TrialScope trial;
                                   fail("dropped");
                                 }),
                         case_of("A", "3",
                                 [] {
                                   const TrialScope trial;
                                   sueve::report_skip(std::source_location{},
                                                      "skipped");
                                 }),
                         case_of("A", "4", [] { fail("usual"); })};
  const int exit_code = sueve::detail::run_tests(tests, {}, host, reporters);
  EXPECT_EQ(exit_code, 1);
  EXPECT_EQ(recorder.events(),
            (Lines{"run_start 4", "iteration_start 1", "suite_start A",
                   "test_start A.1", "failure chosen", "test_end A.1 FAILED",
                   "test_start A.2", "test_end A.2 PASSED", "test_start A.3",
                   "test_end A.3 SKIPPED", "test_start A.4", "failure usual",
                   "test_end A.4 FAILED", "suite_end A", "iteration_end 1",
                   "run_end 1"}));
}

}  // namespace
