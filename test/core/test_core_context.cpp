#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <list>
#include <ranges>
#include <source_location>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#include "core/sueve_core_config.hpp"
#include "core/sueve_core_context_impl.hpp"
#include "core/sueve_core_runner.hpp"
#include "core/test_core_event_recorder.hpp"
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

using sueve::Failure;
using sueve::fatal_failure_count;
using sueve::has_fatal_failure;
using sueve::report_failure;
using sueve::report_skip;
using sueve::Reporter;
using sueve::TestCase;
using sueve::TestResult;
using sueve::TestStatus;
using sueve::detail::begin_suite_scope;
using sueve::detail::begin_test_case;
using sueve::detail::copy_run_level_failures_for_outer_context;
using sueve::detail::EarlierFailures;
using sueve::detail::end_suite_scope;
using sueve::detail::end_test_case;
using sueve::detail::has_failure;
using sueve::detail::is_skipped;
using sueve::detail::kept_file_name;
using sueve::detail::record_failures;
using sueve::detail::recorded_fatal_failures;
using sueve::detail::RunScope;
using sueve::detail::send_run_level_failures;
using sueve::detail::take_suppressed_failures;
using sueve_test::EventRecorder;

using Lines = std::vector<std::string>;

static_assert(
    std::is_same_v<std::underlying_type_t<EarlierFailures>, std::uint8_t>);

// Removes the unsent failures, so that they do not reach the running test.
class TestedRun {
 public:
  TestedRun() = default;
  ~TestedRun() { take_suppressed_failures(); }
  TestedRun(const TestedRun&) = delete;
  TestedRun& operator=(const TestedRun&) = delete;

 private:
  RunScope _scope{EarlierFailures::KEEP};
};

constexpr TestCase OUTER_CASE{.suite = "Outer", .name = "Case"};
constexpr TestCase OTHER_CASE{.suite = "Outer", .name = "Other"};

void fail(std::string message) {
  report_failure(std::source_location{}, false, std::move(message));
}

void fail_fatally(std::string message) {
  report_failure(std::source_location{}, true, std::move(message));
}

void skip(std::string reason) {
  report_skip(std::source_location{}, std::move(reason));
}

template <std::ranges::input_range Failures>
Lines lines_of(const Failures& failures) {
  Lines lines;
  for (const Failure& failure : failures) {
    lines.push_back((failure.fatal ? "fatal " : "nonfatal ") + failure.message);
  }
  return lines;
}

// Reacts one time, so that a context that sends an event for the failure of
// the reaction gives a wrong result and not a stack overflow.
class ReactingReporter final : public Reporter {
 public:
  explicit ReactingReporter(void (*reaction)()) : _reaction(reaction) {}

  void on_assertion_failed(const TestCase& /*test_case*/,
                           const Failure& /*failure*/) override {
    react();
  }
  void on_run_level_failure(const Failure& /*failure*/) override { react(); }

 private:
  void react() {
    if (!_reacted) {
      _reacted = true;
      _reaction();
    }
  }

  void (*_reaction)();
  bool _reacted = false;
};

class KeepingReporter final : public Reporter {
 public:
  void on_assertion_failed(const TestCase& test_case,
                           const Failure& failure) override {
    _test_cases.push_back(&test_case);
    _failures.push_back(failure);
  }
  void on_run_level_failure(const Failure& failure) override {
    _failures.push_back(failure);
  }

  const std::vector<const TestCase*>& test_cases() const { return _test_cases; }
  const std::vector<Failure>& failures() const { return _failures; }

 private:
  std::vector<const TestCase*> _test_cases;
  std::vector<Failure> _failures;
};

class WarningReporter final : public Reporter {
 public:
  void on_warning(std::string_view /*text*/) override {
    fail_fatally("in warning");
  }
};

class RunEndReporter final : public Reporter {
 public:
  void on_run_end(const sueve::RunSummary& /*summary*/) override {
    fail_fatally("in run end");
  }
};

class FailingSink final : public sueve::OutputSink {
 public:
  void write(std::string_view /*text*/) override { fail_fatally("in write"); }
};

class FailingOutputHost final : public sueve::Host {
 public:
  sueve::OutputSink& output() override { return _sink; }
  sueve::Timer& timer() override { return _timer; }

 private:
  FailingSink _sink;
  sueve_test::FakeTimer _timer;
};

void react_fatally() { fail_fatally("reaction"); }

void react_two_times() {
  fail("reaction 1");
  fail("reaction 2");
}

int run_inner(sueve::RunFn run, const sueve::RunConfig& config,
              sueve::Host& host, std::span<Reporter* const> reporters) {
  const std::array tests{
      TestCase{.suite = "Inner", .name = "Case", .run = run}};
  return sueve::detail::run_tests(tests, config, host, reporters);
}

int run_inner(sueve::RunFn run, std::span<Reporter* const> reporters,
              const sueve::RunConfig& config = {}) {
  sueve_test::FakeHost host;
  return run_inner(run, config, host, reporters);
}

int list_inner_with_failing_output() {
  FailingOutputHost host;
  return run_inner([] {}, sueve::RunConfig{.list_tests = true}, host, {});
}

void run_inner_with_reaction() {
  ReactingReporter reacting(react_fatally);
  const std::array<Reporter*, 1> reporters{&reacting};
  run_inner([] { fail("inner"); }, reporters);
}

struct ContextView {
  bool has_fatal = true;
  bool skipped = true;
  std::size_t fatal_count = 99;
  std::size_t recorded_count = 99;
};

ContextView current_view() {
  return ContextView{.has_fatal = has_fatal_failure(),
                     .skipped = is_skipped(),
                     .fatal_count = fatal_failure_count(),
                     .recorded_count = recorded_fatal_failures()};
}

struct InnerRun {
  ContextView view;
  Lines events;
};

InnerRun last_inner_run;

void record_inner_run(sueve::RunFn run) {
  EventRecorder recorder;
  const std::array<Reporter*, 1> reporters{&recorder};
  run_inner(run, reporters);
  last_inner_run.events = recorder.events();
}

void view_context_in_inner_run() {
  record_inner_run([] { last_inner_run.view = current_view(); });
}

void fail_in_inner_run() {
  record_inner_run([] { fail("inner"); });
}

// A test that has no inner run must not see the one of an earlier test.
InnerRun take_inner_run() { return std::exchange(last_inner_run, {}); }

void expect_empty_context_in_inner_run() {
  const InnerRun inner = take_inner_run();
  EXPECT_FALSE(inner.view.has_fatal);
  EXPECT_FALSE(inner.view.skipped);
  EXPECT_EQ(inner.view.fatal_count, 0U);
  EXPECT_EQ(inner.view.recorded_count, 0U);
  EXPECT_EQ(inner.events,
            (Lines{"run_start 1", "iteration_start 1", "suite_start Inner",
                   "test_start Inner.Case", "test_end Inner.Case PASSED",
                   "suite_end Inner", "iteration_end 1", "run_end 0"}));
}

struct OutermostRuns {
  bool kept_failures_sent = true;
  std::size_t recorded_at_start = 99;
  std::size_t recorded_before = 99;
  std::size_t recorded_in_taking_run = 99;
  std::size_t recorded_after_unsent = 99;
  std::size_t recorded_after_new_unsent = 99;
  bool earlier_failures_sent = false;
  Lines earlier_failures;
  bool completed = false;
  Lines copied;
  Lines suppressed;
  bool sent_again = true;
  bool sent_in_next_run = true;
};

void keep_earlier_failures(OutermostRuns& seen) {
  const RunScope run(EarlierFailures::KEEP);
  seen.kept_failures_sent = send_run_level_failures({});
}

void take_earlier_failures_and_leave_them(OutermostRuns& seen) {
  seen.recorded_before = recorded_fatal_failures();
  {
    const RunScope run(EarlierFailures::TAKE);
    seen.recorded_in_taking_run = recorded_fatal_failures();
  }
  seen.recorded_after_unsent = recorded_fatal_failures();
  {
    const RunScope run(EarlierFailures::TAKE);
    fail_fatally("in run");
  }
  seen.recorded_after_new_unsent = recorded_fatal_failures();
}

void send_earlier_failures(OutermostRuns& seen) {
  EventRecorder recorder;
  ReactingReporter reacting(react_fatally);
  const std::array<Reporter*, 2> reporters{&recorder, &reacting};
  const RunScope run(EarlierFailures::TAKE);
  copy_run_level_failures_for_outer_context();
  seen.copied = lines_of(take_suppressed_failures());
  seen.earlier_failures_sent = send_run_level_failures(reporters);
  seen.earlier_failures = recorder.events();
  seen.sent_again = send_run_level_failures(reporters);
  seen.suppressed = lines_of(take_suppressed_failures());
}

void find_failures_in_next_run(OutermostRuns& seen) {
  const RunScope run(EarlierFailures::TAKE);
  seen.sent_in_next_run = send_run_level_failures({});
}

// Another file can report a failure before main() too. It must fail the run.
std::list<Failure> take_failures_of_other_files() {
  KeepingReporter keeping;
  const std::array<Reporter*, 1> reporters{&keeping};
  const RunScope run(EarlierFailures::TAKE);
  send_run_level_failures(reporters);
  return {keeping.failures().begin(), keeping.failures().end()};
}

OutermostRuns outermost_runs() {
  OutermostRuns seen;
  const std::list<Failure> failures_of_other_files =
      take_failures_of_other_files();
  seen.recorded_at_start = recorded_fatal_failures();
  fail("early");
  fail_fatally("early fatal");
  keep_earlier_failures(seen);
  take_earlier_failures_and_leave_them(seen);
  send_earlier_failures(seen);
  find_failures_in_next_run(seen);
  record_failures(failures_of_other_files);
  seen.completed = true;
  return seen;
}

#ifdef SUEVE_HAS_EXCEPTIONS

// The values of a default object fail the tests.
OutermostRuns see_outermost_runs() noexcept {
  try {
    return outermost_runs();
  } catch (...) {
    return {};
  }
}

#else

OutermostRuns see_outermost_runs() noexcept { return outermost_runs(); }

#endif

// In a test, each run is nested. Only code before main() is in no run.
const OutermostRuns OUTERMOST_RUNS = see_outermost_runs();

TEST(ContextOutermostRunTest, KeepLeavesTheEarlierFailuresForTheNextRun) {
  EXPECT_FALSE(OUTERMOST_RUNS.kept_failures_sent);
  EXPECT_TRUE(OUTERMOST_RUNS.earlier_failures_sent);
  EXPECT_EQ(OUTERMOST_RUNS.earlier_failures.size(), 3U);
}

TEST(ContextOutermostRunTest, TakeGetsTheEarlierFailures) {
  EXPECT_EQ(
      OUTERMOST_RUNS.earlier_failures,
      (Lines{"run_level_failure early", "fatal_run_level_failure early fatal",
             "fatal_run_level_failure in run"}));
}

TEST(ContextOutermostRunTest, SentFailuresAreRemoved) {
  EXPECT_FALSE(OUTERMOST_RUNS.sent_again);
  EXPECT_FALSE(OUTERMOST_RUNS.sent_in_next_run);
}

TEST(ContextOutermostRunTest, UnsentFailuresAreCountedOneTime) {
  const std::size_t start = OUTERMOST_RUNS.recorded_at_start;
  EXPECT_EQ(OUTERMOST_RUNS.recorded_before, start + 1);
  EXPECT_EQ(OUTERMOST_RUNS.recorded_in_taking_run, 0U);
  EXPECT_EQ(OUTERMOST_RUNS.recorded_after_unsent, start + 1);
  EXPECT_EQ(OUTERMOST_RUNS.recorded_after_new_unsent, start + 2);
}

TEST(ContextOutermostRunTest, HasNoSuppressedFailures) {
  EXPECT_TRUE(OUTERMOST_RUNS.completed);
  EXPECT_EQ(OUTERMOST_RUNS.copied, Lines{});
  EXPECT_EQ(OUTERMOST_RUNS.suppressed, Lines{});
}

// A test case in the new run would hide what the new context holds.
struct NewRun {
  ContextView view;
  Lines suppressed;
  Lines events;
};

NewRun look_into_new_run() {
  EventRecorder recorder;
  const std::array<Reporter*, 1> reporters{&recorder};
  const RunScope inner(EarlierFailures::TAKE);
  NewRun seen{.view = current_view(),
              .suppressed = lines_of(take_suppressed_failures())};
  fail("inner");
  send_run_level_failures(reporters);
  seen.events = recorder.events();
  return seen;
}

void expect_empty_context(const NewRun& seen) {
  EXPECT_FALSE(seen.view.has_fatal);
  EXPECT_FALSE(seen.view.skipped);
  EXPECT_EQ(seen.view.fatal_count, 0U);
  EXPECT_EQ(seen.view.recorded_count, 0U);
  EXPECT_EQ(seen.suppressed, Lines{});
  EXPECT_EQ(seen.events, Lines{"run_level_failure inner"});
}

TEST(ContextRunScopeTest, NewContextInATestCaseIsEmpty) {
  NewRun seen;
  {
    const TestedRun run;
    begin_test_case(OUTER_CASE, {});
    fail_fatally("outer");
    skip("outer");
    seen = look_into_new_run();
  }
  expect_empty_context(seen);
}

TEST(ContextRunScopeTest, NewContextInASuiteScopeIsEmpty) {
  EventRecorder recorder;
  const std::array<Reporter*, 1> reporters{&recorder};
  NewRun seen;
  {
    const TestedRun run;
    begin_suite_scope(reporters);
    fail_fatally("outer");
    seen = look_into_new_run();
  }
  expect_empty_context(seen);
  EXPECT_EQ(recorder.events(), Lines{"fatal_run_level_failure outer"});
}

TEST(ContextRunScopeTest, NewContextHasNoSuppressedFailures) {
  NewRun seen;
  Lines suppressed;
  {
    const TestedRun run;
    fail("suppressed");
    copy_run_level_failures_for_outer_context();
    send_run_level_failures({});
    seen = look_into_new_run();
    suppressed = lines_of(take_suppressed_failures());
  }
  expect_empty_context(seen);
  EXPECT_EQ(suppressed, Lines{"nonfatal suppressed"});
}

TEST(ContextRunScopeTest, RunInATestCaseGetsAnEmptyContext) {
  {
    const TestedRun run;
    fail_fatally("run level");
    begin_test_case(OUTER_CASE, {});
    fail_fatally("outer");
    skip("outer");
    view_context_in_inner_run();
  }
  expect_empty_context_in_inner_run();
}

TEST(ContextRunScopeTest, RunInASuiteHookGetsAnEmptyContext) {
  {
    const TestedRun run;
    fail_fatally("run level");
    begin_suite_scope({});
    fail_fatally("outer");
    view_context_in_inner_run();
  }
  expect_empty_context_in_inner_run();
}

TEST(ContextRunScopeTest, RunInAReporterGetsAnEmptyContext) {
  ReactingReporter reacting(view_context_in_inner_run);
  const std::array<Reporter*, 1> reporters{&reacting};
  {
    const TestedRun run;
    begin_test_case(OUTER_CASE, reporters);
    fail_fatally("outer");
  }
  expect_empty_context_in_inner_run();
}

TEST(ContextRunScopeTest, RunInAReporterSendsItsOwnFailures) {
  ReactingReporter reacting(fail_in_inner_run);
  const std::array<Reporter*, 1> reporters{&reacting};
  {
    const TestedRun run;
    begin_test_case(OUTER_CASE, reporters);
    fail("outer");
  }
  EXPECT_EQ(take_inner_run().events,
            (Lines{"run_start 1", "iteration_start 1", "suite_start Inner",
                   "test_start Inner.Case", "failure inner",
                   "test_end Inner.Case FAILED", "suite_end Inner",
                   "iteration_end 1", "run_end 1"}));
}

TEST(ContextRunScopeTest, OuterTestCaseIsCurrentAgainAtTheEnd) {
  EventRecorder recorder;
  const std::array<Reporter*, 1> reporters{&recorder};
  ContextView view;
  TestResult result;
  {
    const TestedRun run;
    begin_test_case(OUTER_CASE, reporters);
    fail_fatally("before");
    skip("reason");
    {
      const RunScope inner(EarlierFailures::TAKE);
      begin_test_case(OTHER_CASE, {});
      fail_fatally("inner");
    }
    view = current_view();
    fail("after");
    result = end_test_case();
  }
  EXPECT_TRUE(view.has_fatal);
  EXPECT_TRUE(view.skipped);
  EXPECT_EQ(view.fatal_count, 1U);
  EXPECT_EQ(view.recorded_count, 1U);
  EXPECT_EQ(result.test_case, &OUTER_CASE);
  EXPECT_EQ(result.skip_reason, "reason");
  EXPECT_EQ(lines_of(result.failures),
            (Lines{"fatal before", "nonfatal after"}));
  EXPECT_EQ(recorder.events(),
            (Lines{"fatal_failure before", "failure after"}));
}

TEST(ContextRunScopeTest, OuterSuiteScopeIsCurrentAgainAtTheEnd) {
  EventRecorder recorder;
  const std::array<Reporter*, 1> reporters{&recorder};
  Lines failures;
  {
    const TestedRun run;
    begin_suite_scope(reporters);
    fail("before");
    view_context_in_inner_run();
    fail("after");
    failures = lines_of(end_suite_scope());
  }
  EXPECT_EQ(take_inner_run().events.size(), 8U);
  EXPECT_EQ(failures, (Lines{"nonfatal before", "nonfatal after"}));
  EXPECT_EQ(recorder.events(),
            (Lines{"run_level_failure before", "run_level_failure after"}));
}

TEST(ContextRunScopeTest, OuterContextReceivesTheUnsentFailures) {
  EventRecorder recorder;
  const std::array<Reporter*, 1> reporters{&recorder};
  std::size_t recorded_count = 0;
  {
    const TestedRun run;
    fail("outer");
    {
      const RunScope inner(EarlierFailures::TAKE);
      fail("inner");
      fail_fatally("inner fatal");
      begin_test_case(OTHER_CASE, {});
      fail_fatally("in the inner test case");
    }
    recorded_count = recorded_fatal_failures();
    send_run_level_failures(reporters);
  }
  EXPECT_EQ(recorded_count, 1U);
  EXPECT_EQ(recorder.events(),
            (Lines{"run_level_failure outer", "run_level_failure inner",
                   "fatal_run_level_failure inner fatal"}));
}

void leave_unsent_failure_in_new_run() {
  const RunScope inner(EarlierFailures::TAKE);
  fail_fatally("unsent");
}

TEST(ContextRunScopeTest, UnsentFailuresDoNotGoToTheOuterTestCase) {
  EventRecorder test_recorder;
  EventRecorder run_recorder;
  const std::array<Reporter*, 1> test_reporters{&test_recorder};
  const std::array<Reporter*, 1> run_reporters{&run_recorder};
  TestResult result;
  std::size_t recorded_count = 99;
  {
    const TestedRun run;
    begin_test_case(OUTER_CASE, test_reporters);
    leave_unsent_failure_in_new_run();
    recorded_count = recorded_fatal_failures();
    result = end_test_case();
    send_run_level_failures(run_reporters);
  }
  EXPECT_EQ(recorded_count, 1U);
  EXPECT_EQ(lines_of(result.failures), Lines{});
  EXPECT_EQ(test_recorder.events(), Lines{});
  EXPECT_EQ(run_recorder.events(), Lines{"fatal_run_level_failure unsent"});
}

TEST(ContextRunScopeTest, UnsentFailuresDoNotGoToTheOuterSuiteScope) {
  EventRecorder suite_recorder;
  EventRecorder run_recorder;
  const std::array<Reporter*, 1> suite_reporters{&suite_recorder};
  const std::array<Reporter*, 1> run_reporters{&run_recorder};
  Lines failures;
  std::size_t recorded_count = 99;
  {
    const TestedRun run;
    begin_suite_scope(suite_reporters);
    leave_unsent_failure_in_new_run();
    recorded_count = recorded_fatal_failures();
    failures = lines_of(end_suite_scope());
    send_run_level_failures(run_reporters);
  }
  EXPECT_EQ(recorded_count, 1U);
  EXPECT_EQ(failures, Lines{});
  EXPECT_EQ(suite_recorder.events(), Lines{});
  EXPECT_EQ(run_recorder.events(), Lines{"fatal_run_level_failure unsent"});
}

TEST(ContextRunScopeTest, NestedRunThatReturnsLeavesNoUnsentFailures) {
  RunEndReporter run_end;
  const std::array<Reporter*, 1> reporters{&run_end};
  int exit_code = 99;
  bool sent = true;
  std::size_t recorded_count = 99;
  {
    const TestedRun run;
    exit_code = run_inner([] {}, reporters);
    recorded_count = recorded_fatal_failures();
    sent = send_run_level_failures({});
  }
  EXPECT_EQ(exit_code, 1);
  EXPECT_EQ(recorded_count, 0U);
  EXPECT_FALSE(sent);
}

TEST(ContextTestCaseTest, BeginStartsANewContext) {
  ContextView view;
  TestResult result;
  {
    const TestedRun run;
    begin_test_case(OUTER_CASE, {});
    fail_fatally("first");
    report_skip(std::source_location::current(), "first");
    begin_test_case(OTHER_CASE, {});
    view = current_view();
    result = end_test_case();
  }
  EXPECT_FALSE(view.has_fatal);
  EXPECT_FALSE(view.skipped);
  EXPECT_EQ(view.fatal_count, 0U);
  EXPECT_EQ(result.test_case, &OTHER_CASE);
  EXPECT_EQ(result.status, TestStatus::PASSED);
  EXPECT_EQ(lines_of(result.failures), Lines{});
  EXPECT_EQ(result.skip_reason, "");
  EXPECT_EQ(result.skip_file, "");
  EXPECT_EQ(result.skip_line, 0U);
}

TEST(ContextTestCaseTest, BeginReplacesTheReporters) {
  EventRecorder first;
  EventRecorder second;
  const std::array<Reporter*, 1> first_reporters{&first};
  const std::array<Reporter*, 1> second_reporters{&second};
  {
    const TestedRun run;
    begin_test_case(OUTER_CASE, first_reporters);
    begin_test_case(OTHER_CASE, second_reporters);
    fail("text");
  }
  EXPECT_EQ(first.events(), Lines{});
  EXPECT_EQ(second.events(), Lines{"failure text"});
}

TEST(ContextTestCaseTest, EndStopsTheTestCase) {
  EventRecorder test_recorder;
  EventRecorder run_recorder;
  const std::array<Reporter*, 1> test_reporters{&test_recorder};
  const std::array<Reporter*, 1> run_reporters{&run_recorder};
  {
    const TestedRun run;
    begin_test_case(OUTER_CASE, test_reporters);
    end_test_case();
    fail("text");
    skip("");
    send_run_level_failures(run_reporters);
  }
  EXPECT_EQ(test_recorder.events(), Lines{});
  EXPECT_EQ(
      run_recorder.events(),
      (Lines{"run_level_failure text",
             "fatal_run_level_failure SKIP() was called outside a test case"}));
}

TEST(ContextTestCaseTest, FailureGoesToTheTestCaseWithItsLocation) {
  const std::source_location here = std::source_location::current();
  TestResult result;
  {
    const TestedRun run;
    begin_test_case(OUTER_CASE, {});
    report_failure(here, true, "text");
    result = end_test_case();
  }
  EXPECT_EQ(lines_of(result.failures), Lines{"fatal text"});
  ASSERT_EQ(result.failures.size(), 1U);
  EXPECT_EQ(result.failures[0].file, here.file_name());
  EXPECT_EQ(result.failures[0].line, here.line());
}

void expect_one_failure_at(const std::source_location& location,
                           const KeepingReporter& reporter) {
  EXPECT_EQ(lines_of(reporter.failures()), Lines{"nonfatal text"});
  ASSERT_EQ(reporter.failures().size(), 1U);
  EXPECT_EQ(reporter.failures()[0].file, location.file_name());
  EXPECT_EQ(reporter.failures()[0].line, location.line());
}

TEST(ContextTestCaseTest, FailureGoesToEachReporterWithItsLocation) {
  const std::source_location here = std::source_location::current();
  KeepingReporter first;
  KeepingReporter second;
  const std::array<Reporter*, 2> reporters{&first, &second};
  {
    const TestedRun run;
    begin_test_case(OUTER_CASE, reporters);
    report_failure(here, false, "text");
  }
  expect_one_failure_at(here, first);
  expect_one_failure_at(here, second);
  EXPECT_EQ(first.test_cases(), (std::vector{&OUTER_CASE}));
  EXPECT_EQ(second.test_cases(), (std::vector{&OUTER_CASE}));
}

bool same_text(std::string_view a, std::string_view b) {
  return a.data() == b.data() && a.size() == b.size();
}

TEST(ContextFileNameTest, AKeptNameIsACopy) {
  std::string name = "kept/a_name_that_is_too_long_for_a_small_string.cpp";
  const std::string expected = name;
  const std::string_view kept = kept_file_name(name);
  std::ranges::fill(name, 'x');
  EXPECT_EQ(kept, expected);
}

TEST(ContextFileNameTest, AShortKeptNameStaysValidWhenMoreNamesAreKept) {
  const std::string_view kept = kept_file_name("k.cpp");
  for (int number = 0; number < 100; ++number) {
    kept_file_name("k" + std::to_string(number) + ".cpp");
  }
  EXPECT_EQ(kept, "k.cpp");
  EXPECT_TRUE(same_text(kept, kept_file_name("k.cpp")));
}

TEST(ContextFileNameTest, EqualNamesShareOneCopy) {
  const std::string first_name = "kept/equal.cpp";
  const std::string second_name = "kept/equal.cpp";
  const std::string_view first = kept_file_name(first_name);
  const std::string_view second = kept_file_name(second_name);
  EXPECT_TRUE(same_text(first, second));
  EXPECT_EQ(second, first_name);
}

TEST(ContextFileNameTest, DifferentNamesHaveDifferentCopies) {
  const std::string_view longer = kept_file_name("kept/a.cpp");
  const std::string_view shorter = kept_file_name("kept/a.cp");
  const std::string_view empty = kept_file_name("");
  EXPECT_EQ(longer, "kept/a.cpp");
  EXPECT_EQ(shorter, "kept/a.cp");
  EXPECT_EQ(empty, "");
}

void expect_kept_name_of(const std::source_location& location,
                         std::string_view file) {
  EXPECT_EQ(file, location.file_name());
  EXPECT_FALSE(same_text(file, location.file_name()));
  EXPECT_TRUE(same_text(file, kept_file_name(location.file_name())));
}

TEST(ContextFileNameTest, AFailureHasTheKeptName) {
  const std::source_location here = std::source_location::current();
  TestResult result;
  {
    const TestedRun run;
    begin_test_case(OUTER_CASE, {});
    report_failure(here, false, "text");
    result = end_test_case();
  }
  ASSERT_EQ(result.failures.size(), 1U);
  expect_kept_name_of(here, result.failures[0].file);
}

TEST(ContextFileNameTest, ASkipHasTheKeptName) {
  const std::source_location here = std::source_location::current();
  TestResult result;
  {
    const TestedRun run;
    begin_test_case(OUTER_CASE, {});
    report_skip(here, "reason");
    result = end_test_case();
  }
  expect_kept_name_of(here, result.skip_file);
}

class NamedReporter final : public Reporter {
 public:
  NamedReporter(std::string name, Lines& log)
      : _name(std::move(name)), _log(log) {}

  void on_assertion_failed(const TestCase& /*test_case*/,
                           const Failure& /*failure*/) override {
    _log.push_back(_name);
  }

 private:
  std::string _name;
  Lines& _log;
};

TEST(ContextTestCaseTest, ReportersGetTheFailureInTheirOrder) {
  Lines log;
  NamedReporter first("first", log);
  NamedReporter second("second", log);
  const std::array<Reporter*, 2> reporters{&first, &second};
  {
    const TestedRun run;
    begin_test_case(OUTER_CASE, reporters);
    fail("text");
  }
  EXPECT_EQ(log, (Lines{"first", "second"}));
}

TEST(ContextTestCaseTest, FatalFailuresAreCountedUntilTheEnd) {
  std::array<ContextView, 4> views;
  {
    const TestedRun run;
    begin_test_case(OUTER_CASE, {});
    fail("not fatal");
    views[0] = current_view();
    fail_fatally("first");
    fail("not fatal");
    views[1] = current_view();
    fail_fatally("second");
    views[2] = current_view();
    end_test_case();
    views[3] = current_view();
  }
  EXPECT_FALSE(views[0].has_fatal);
  EXPECT_EQ(views[0].fatal_count, 0U);
  EXPECT_TRUE(views[1].has_fatal);
  EXPECT_EQ(views[1].fatal_count, 1U);
  EXPECT_TRUE(views[2].has_fatal);
  EXPECT_EQ(views[2].fatal_count, 2U);
  EXPECT_FALSE(views[3].has_fatal);
  EXPECT_EQ(views[3].fatal_count, 0U);
}

TEST(ContextTestCaseTest, HasAFailureUntilTheEnd) {
  std::array<bool, 4> seen{true, false, true, true};
  {
    const TestedRun run;
    begin_test_case(OUTER_CASE, {});
    skip("reason");
    seen[0] = has_failure();
    fail("not fatal");
    seen[1] = has_failure();
    begin_test_case(OTHER_CASE, {});
    seen[2] = has_failure();
    fail("not fatal");
    end_test_case();
    seen[3] = has_failure();
  }
  EXPECT_EQ(seen, (std::array{false, true, false, false}));
}

TEST(ContextTestCaseTest, FirstSkipIsKept) {
  const std::source_location here = std::source_location::current();
  TestResult result;
  {
    const TestedRun run;
    begin_test_case(OUTER_CASE, {});
    report_skip(here, "first");
    report_skip(std::source_location{}, "second");
    result = end_test_case();
  }
  EXPECT_EQ(result.skip_reason, "first");
  EXPECT_EQ(result.skip_file, here.file_name());
  EXPECT_EQ(result.skip_line, here.line());
}

TEST(ContextTestCaseTest, FirstSkipIsKeptWithoutAReason) {
  bool skipped = false;
  TestResult result;
  {
    const TestedRun run;
    begin_test_case(OUTER_CASE, {});
    skip("");
    skipped = is_skipped();
    skip("second");
    result = end_test_case();
  }
  EXPECT_TRUE(skipped);
  EXPECT_EQ(result.status, TestStatus::SKIPPED);
  EXPECT_EQ(result.skip_reason, "");
}

TEST(ContextTestCaseTest, IsSkippedUntilTheEnd) {
  bool before = true;
  bool after_skip = false;
  bool after_end = true;
  {
    const TestedRun run;
    begin_test_case(OUTER_CASE, {});
    before = is_skipped();
    skip("reason");
    after_skip = is_skipped();
    end_test_case();
    after_end = is_skipped();
  }
  EXPECT_FALSE(before);
  EXPECT_TRUE(after_skip);
  EXPECT_FALSE(after_end);
}

TestStatus status_after(void (*body)()) {
  const TestedRun run;
  begin_test_case(OUTER_CASE, {});
  body();
  return end_test_case().status;
}

// ASSERT_*: a context that keeps only fatal failures would lose EXPECT_*.
TEST(ContextTestCaseTest, EndGivesTheStatus) {
  ASSERT_EQ(status_after([] {}), TestStatus::PASSED);
  ASSERT_EQ(status_after([] { skip("reason"); }), TestStatus::SKIPPED);
  ASSERT_EQ(status_after([] { fail("text"); }), TestStatus::FAILED);
  ASSERT_EQ(status_after([] { fail_fatally("text"); }), TestStatus::FAILED);
}

void fail_and_skip() {
  fail("text");
  skip("reason");
}

void skip_and_fail() {
  skip("reason");
  fail("text");
}

TEST(ContextTestCaseTest, FailureWinsOverSkip) {
  EXPECT_EQ(status_after(fail_and_skip), TestStatus::FAILED);
  EXPECT_EQ(status_after(skip_and_fail), TestStatus::FAILED);
}

TEST(ContextReactionTest, FailureDuringATestFailureGetsNoEvent) {
  ReactingReporter reacting(react_fatally);
  EventRecorder recorder;
  const std::array<Reporter*, 2> reporters{&reacting, &recorder};
  TestResult result;
  Lines suppressed;
  ContextView view;
  {
    const TestedRun run;
    begin_test_case(OUTER_CASE, reporters);
    fail("first");
    fail("second");
    view = current_view();
    result = end_test_case();
    suppressed = lines_of(take_suppressed_failures());
  }
  EXPECT_EQ(recorder.events(), (Lines{"failure first", "failure second"}));
  EXPECT_EQ(lines_of(result.failures),
            (Lines{"nonfatal first", "fatal reaction", "nonfatal second"}));
  EXPECT_EQ(suppressed, Lines{"fatal reaction"});
  EXPECT_EQ(view.fatal_count, 1U);
  EXPECT_EQ(view.recorded_count, 1U);
}

TEST(ContextReactionTest, EachFailureDuringATestFailureGetsNoEvent) {
  ReactingReporter reacting(react_two_times);
  EventRecorder recorder;
  const std::array<Reporter*, 2> reporters{&reacting, &recorder};
  Lines suppressed;
  {
    const TestedRun run;
    begin_test_case(OUTER_CASE, reporters);
    fail("first");
    suppressed = lines_of(take_suppressed_failures());
  }
  EXPECT_EQ(recorder.events(), Lines{"failure first"});
  EXPECT_EQ(suppressed, (Lines{"nonfatal reaction 1", "nonfatal reaction 2"}));
}

TEST(ContextReactionTest, FailureDuringASuiteFailureGetsNoEvent) {
  ReactingReporter reacting(react_fatally);
  EventRecorder recorder;
  const std::array<Reporter*, 2> reporters{&reacting, &recorder};
  Lines failures;
  Lines suppressed;
  {
    const TestedRun run;
    begin_suite_scope(reporters);
    fail("first");
    fail("second");
    failures = lines_of(end_suite_scope());
    suppressed = lines_of(take_suppressed_failures());
  }
  EXPECT_EQ(recorder.events(),
            (Lines{"run_level_failure first", "run_level_failure second"}));
  EXPECT_EQ(failures,
            (Lines{"nonfatal first", "fatal reaction", "nonfatal second"}));
  EXPECT_EQ(suppressed, Lines{"fatal reaction"});
}

TEST(ContextReactionTest, FailureDuringARunLevelFailureGetsNoEvent) {
  ReactingReporter reacting(react_fatally);
  EventRecorder recorder;
  const std::array<Reporter*, 2> reporters{&reacting, &recorder};
  bool sent_again = true;
  std::size_t recorded_count = 0;
  Lines suppressed;
  {
    const TestedRun run;
    fail("first");
    fail("second");
    send_run_level_failures(reporters);
    sent_again = send_run_level_failures(reporters);
    recorded_count = recorded_fatal_failures();
    suppressed = lines_of(take_suppressed_failures());
  }
  EXPECT_EQ(recorder.events(),
            (Lines{"run_level_failure first", "run_level_failure second"}));
  EXPECT_FALSE(sent_again);
  EXPECT_EQ(recorded_count, 1U);
  EXPECT_EQ(suppressed, Lines{"fatal reaction"});
}

#ifdef SUEVE_HAS_EXCEPTIONS

void leave_event() { throw 1; }

bool failure_event_was_left() {
  try {
    fail("first");
  } catch (int) {
    return true;
  }
  return false;
}

#else

bool event_left = false;

void leave_event() { event_left = true; }

bool failure_event_was_left() {
  fail("first");
  return std::exchange(event_left, false);
}

#endif

TEST(ContextReactionTest, NextFailureGetsAnEventWhenAReporterLeavesItsEvent) {
  ReactingReporter leaving(leave_event);
  EventRecorder recorder;
  const std::array<Reporter*, 2> reporters{&leaving, &recorder};
  bool left = false;
  {
    const TestedRun run;
    begin_test_case(OUTER_CASE, reporters);
    left = failure_event_was_left();
    fail("next");
  }
  EXPECT_TRUE(left);
  ASSERT_FALSE(recorder.events().empty());
  EXPECT_EQ(recorder.events().back(), "failure next");
}

TEST(ContextSuppressedTest, OuterTestCaseReceivesTheFailureOneTime) {
  EventRecorder recorder;
  const std::array<Reporter*, 1> reporters{&recorder};
  TestResult result;
  std::size_t recorded_count = 0;
  bool sent = true;
  {
    const TestedRun run;
    begin_test_case(OUTER_CASE, reporters);
    run_inner_with_reaction();
    result = end_test_case();
    recorded_count = recorded_fatal_failures();
    sent = send_run_level_failures(reporters);
  }
  EXPECT_EQ(lines_of(result.failures), Lines{"fatal reaction"});
  EXPECT_EQ(recorder.events(), Lines{"fatal_failure reaction"});
  EXPECT_EQ(recorded_count, 1U);
  EXPECT_FALSE(sent);
}

TEST(ContextSuppressedTest, OuterContextReceivesTheFatalFlag) {
  ReactingReporter reacting([] { fail("reaction"); });
  const std::array<Reporter*, 1> reporters{&reacting};
  TestResult result;
  std::size_t recorded_count = 99;
  {
    const TestedRun run;
    begin_test_case(OUTER_CASE, {});
    run_inner([] { fail_fatally("inner"); }, reporters);
    result = end_test_case();
    recorded_count = recorded_fatal_failures();
  }
  EXPECT_EQ(lines_of(result.failures), Lines{"nonfatal reaction"});
  EXPECT_EQ(recorded_count, 0U);
}

TEST(ContextSuppressedTest, OuterSuiteScopeReceivesTheFailureOneTime) {
  EventRecorder recorder;
  const std::array<Reporter*, 1> reporters{&recorder};
  Lines failures;
  bool sent = true;
  {
    const TestedRun run;
    begin_suite_scope(reporters);
    run_inner_with_reaction();
    failures = lines_of(end_suite_scope());
    sent = send_run_level_failures(reporters);
  }
  EXPECT_EQ(failures, Lines{"fatal reaction"});
  EXPECT_EQ(recorder.events(), Lines{"fatal_run_level_failure reaction"});
  EXPECT_FALSE(sent);
}

TEST(ContextSuppressedTest, OuterRunLevelReceivesTheFailureOneTime) {
  EventRecorder recorder;
  const std::array<Reporter*, 1> reporters{&recorder};
  std::size_t recorded_count = 0;
  {
    const TestedRun run;
    run_inner_with_reaction();
    recorded_count = recorded_fatal_failures();
    send_run_level_failures(reporters);
  }
  EXPECT_EQ(recorder.events(), Lines{"fatal_run_level_failure reaction"});
  EXPECT_EQ(recorded_count, 1U);
}

TEST(ContextSuppressedTest, OuterContextThatHandlesAFailureSendsNoEvent) {
  ReactingReporter reacting(run_inner_with_reaction);
  EventRecorder recorder;
  const std::array<Reporter*, 2> reporters{&reacting, &recorder};
  TestResult result;
  Lines suppressed;
  {
    const TestedRun run;
    begin_test_case(OUTER_CASE, reporters);
    fail("outer");
    result = end_test_case();
    suppressed = lines_of(take_suppressed_failures());
  }
  EXPECT_EQ(recorder.events(), Lines{"failure outer"});
  EXPECT_EQ(lines_of(result.failures),
            (Lines{"nonfatal outer", "fatal reaction"}));
  EXPECT_EQ(suppressed, Lines{"fatal reaction"});
}

TEST(ContextSuppressedTest, OuterSuiteScopeThatHandlesAFailureSendsNoEvent) {
  ReactingReporter reacting(run_inner_with_reaction);
  EventRecorder recorder;
  const std::array<Reporter*, 2> reporters{&reacting, &recorder};
  Lines failures;
  Lines suppressed;
  {
    const TestedRun run;
    begin_suite_scope(reporters);
    fail("outer");
    failures = lines_of(end_suite_scope());
    suppressed = lines_of(take_suppressed_failures());
  }
  EXPECT_EQ(recorder.events(), Lines{"run_level_failure outer"});
  EXPECT_EQ(failures, (Lines{"nonfatal outer", "fatal reaction"}));
  EXPECT_EQ(suppressed, Lines{"fatal reaction"});
}

TEST(ContextSuppressedTest, OuterRunLevelThatHandlesAFailureSendsNoEvent) {
  ReactingReporter reacting(run_inner_with_reaction);
  EventRecorder recorder;
  const std::array<Reporter*, 2> reporters{&reacting, &recorder};
  Lines suppressed;
  {
    const TestedRun run;
    fail("outer");
    send_run_level_failures(reporters);
    suppressed = lines_of(take_suppressed_failures());
  }
  EXPECT_EQ(recorder.events(), Lines{"run_level_failure outer"});
  EXPECT_EQ(suppressed, Lines{"fatal reaction"});
}

constexpr std::source_location REACTION_LOCATION =
    std::source_location::current();

void react_with_location() {
  report_failure(REACTION_LOCATION, false, "reaction");
}

TEST(ContextSuppressedTest, SuppressedFailureKeepsItsLocation) {
  ReactingReporter reacting(react_with_location);
  const std::array<Reporter*, 1> reporters{&reacting};
  std::list<Failure> suppressed;
  {
    const TestedRun run;
    begin_test_case(OUTER_CASE, reporters);
    fail("first");
    suppressed = take_suppressed_failures();
  }
  ASSERT_EQ(suppressed.size(), 1U);
  EXPECT_EQ(suppressed.front().file, REACTION_LOCATION.file_name());
  EXPECT_EQ(suppressed.front().line, REACTION_LOCATION.line());
}

TEST(ContextSuppressedTest, CopiedFailureKeepsItsLocation) {
  std::list<Failure> suppressed;
  {
    const TestedRun run;
    react_with_location();
    copy_run_level_failures_for_outer_context();
    send_run_level_failures({});
    suppressed = take_suppressed_failures();
  }
  ASSERT_EQ(suppressed.size(), 1U);
  EXPECT_EQ(suppressed.front().file, REACTION_LOCATION.file_name());
  EXPECT_EQ(suppressed.front().line, REACTION_LOCATION.line());
}

TEST(ContextSuppressedTest, OuterContextReceivesTheFailureOfAnEarlyStop) {
  WarningReporter warning;
  EventRecorder recorder;
  const std::array<Reporter*, 2> reporters{&warning, &recorder};
  TestResult result;
  int exit_code = 99;
  {
    const TestedRun run;
    begin_test_case(OUTER_CASE, {});
    exit_code =
        run_inner([] {}, reporters, sueve::RunConfig{.filter = "NoSuch.*"});
    result = end_test_case();
  }
  EXPECT_EQ(exit_code, 1);
  EXPECT_EQ(lines_of(result.failures), Lines{"fatal in warning"});
  EXPECT_EQ(recorder.events(),
            (Lines{"warning No tests matched the filter 'NoSuch.*'.",
                   "fatal_run_level_failure in warning"}));
}

TEST(ContextSuppressedTest, OuterContextReceivesTheFailureOfAListOutput) {
  TestResult result;
  bool sent = true;
  int exit_code = 99;
  {
    const TestedRun run;
    begin_test_case(OUTER_CASE, {});
    exit_code = list_inner_with_failing_output();
    result = end_test_case();
    sent = send_run_level_failures({});
  }
  EXPECT_EQ(exit_code, 0);
  EXPECT_EQ(lines_of(result.failures), Lines{"fatal in write"});
  EXPECT_FALSE(sent);
}

TEST(ContextSuppressedTest, CopyKeepsTheRunLevelFailures) {
  EventRecorder recorder;
  const std::array<Reporter*, 1> reporters{&recorder};
  Lines suppressed;
  {
    const TestedRun run;
    fail("first");
    fail_fatally("second");
    copy_run_level_failures_for_outer_context();
    send_run_level_failures(reporters);
    suppressed = lines_of(take_suppressed_failures());
  }
  EXPECT_EQ(recorder.events(), (Lines{"run_level_failure first",
                                      "fatal_run_level_failure second"}));
  EXPECT_EQ(suppressed, (Lines{"nonfatal first", "fatal second"}));
}

TEST(ContextSuppressedTest, TakeGivesTheSuppressedAndUnsentFailuresOneTime) {
  Lines taken;
  Lines taken_again;
  bool sent = true;
  {
    const TestedRun run;
    fail("suppressed");
    copy_run_level_failures_for_outer_context();
    send_run_level_failures({});
    fail_fatally("unsent");
    taken = lines_of(take_suppressed_failures());
    taken_again = lines_of(take_suppressed_failures());
    sent = send_run_level_failures({});
  }
  EXPECT_EQ(taken, (Lines{"nonfatal suppressed", "fatal unsent"}));
  EXPECT_EQ(taken_again, Lines{});
  EXPECT_FALSE(sent);
}

TEST(ContextSuppressedTest, RecordedFailuresKeepTheirData) {
  const std::source_location here = std::source_location::current();
  const std::list<Failure> failures{Failure{.file = here.file_name(),
                                            .line = here.line(),
                                            .fatal = true,
                                            .message = "first"},
                                    Failure{.message = "second"}};
  TestResult result;
  {
    const TestedRun run;
    begin_test_case(OUTER_CASE, {});
    record_failures(failures);
    result = end_test_case();
  }
  EXPECT_EQ(lines_of(result.failures),
            (Lines{"fatal first", "nonfatal second"}));
  ASSERT_FALSE(result.failures.empty());
  EXPECT_EQ(result.failures[0].file, here.file_name());
  EXPECT_EQ(result.failures[0].line, here.line());
}

TEST(ContextOutsideTestCaseTest, FailureIsARunLevelFailure) {
  EventRecorder first;
  EventRecorder second;
  const std::array<Reporter*, 2> reporters{&first, &second};
  bool sent = false;
  bool sent_again = true;
  {
    const TestedRun run;
    fail("text");
    fail_fatally("fatal text");
    sent = send_run_level_failures(reporters);
    sent_again = send_run_level_failures(reporters);
  }
  EXPECT_TRUE(sent);
  EXPECT_FALSE(sent_again);
  EXPECT_EQ(first.events(), (Lines{"run_level_failure text",
                                   "fatal_run_level_failure fatal text"}));
  EXPECT_EQ(second.events(), first.events());
}

TEST(ContextOutsideTestCaseTest, FailureIsSentWithItsLocation) {
  const std::source_location here = std::source_location::current();
  KeepingReporter keeping;
  const std::array<Reporter*, 1> reporters{&keeping};
  {
    const TestedRun run;
    report_failure(here, false, "text");
    send_run_level_failures(reporters);
  }
  expect_one_failure_at(here, keeping);
}

TEST(ContextOutsideTestCaseTest, HasNoFatalFailure) {
  ContextView view;
  {
    const TestedRun run;
    fail_fatally("text");
    view = current_view();
  }
  EXPECT_FALSE(view.has_fatal);
  EXPECT_EQ(view.fatal_count, 0U);
}

TEST(ContextOutsideTestCaseTest, SkipIsAFatalRunLevelFailure) {
  EventRecorder recorder;
  const std::array<Reporter*, 1> reporters{&recorder};
  bool skipped = true;
  {
    const TestedRun run;
    skip("reason");
    skip("");
    skipped = is_skipped();
    send_run_level_failures(reporters);
  }
  EXPECT_FALSE(skipped);
  EXPECT_EQ(
      recorder.events(),
      (Lines{"fatal_run_level_failure SKIP() was called outside a test case: "
             "reason",
             "fatal_run_level_failure SKIP() was called outside a test case"}));
}

TEST(ContextOutsideTestCaseTest, SkipKeepsItsLocation) {
  const std::source_location here = std::source_location::current();
  std::list<Failure> failures;
  {
    const TestedRun run;
    report_skip(here, "reason");
    failures = take_suppressed_failures();
  }
  ASSERT_EQ(failures.size(), 1U);
  EXPECT_EQ(failures.front().file, here.file_name());
  EXPECT_EQ(failures.front().line, here.line());
}

TEST(ContextRecordedTest, CountsEachFatalFailureAndNeverGoesDown) {
  std::array<std::size_t, 7> counts{};
  {
    const TestedRun run;
    counts[0] = recorded_fatal_failures();
    fail_fatally("run level");
    fail("not fatal");
    counts[1] = recorded_fatal_failures();
    send_run_level_failures({});
    counts[2] = recorded_fatal_failures();
    begin_suite_scope({});
    fail_fatally("suite");
    end_suite_scope();
    counts[3] = recorded_fatal_failures();
    begin_test_case(OUTER_CASE, {});
    fail_fatally("test case");
    counts[4] = recorded_fatal_failures();
    end_test_case();
    counts[5] = recorded_fatal_failures();
    begin_test_case(OTHER_CASE, {});
    counts[6] = recorded_fatal_failures();
  }
  EXPECT_EQ(counts, (std::array<std::size_t, 7>{0, 1, 1, 2, 3, 3, 3}));
}

TEST(ContextRecordedTest, NestedRunHasItsOwnCount) {
  std::size_t inner_start = 99;
  std::size_t inner_end = 99;
  std::size_t after = 99;
  {
    const TestedRun run;
    begin_test_case(OUTER_CASE, {});
    fail_fatally("outer");
    {
      const RunScope inner(EarlierFailures::KEEP);
      inner_start = recorded_fatal_failures();
      begin_test_case(OTHER_CASE, {});
      fail_fatally("inner");
      fail_fatally("inner");
      inner_end = recorded_fatal_failures();
    }
    after = recorded_fatal_failures();
  }
  EXPECT_EQ(inner_start, 0U);
  EXPECT_EQ(inner_end, 2U);
  EXPECT_EQ(after, 1U);
}

TEST(ContextSuiteScopeTest, FailureIsSentAtOnceToEachReporter) {
  EventRecorder first;
  EventRecorder second;
  const std::array<Reporter*, 2> reporters{&first, &second};
  Lines first_events;
  Lines second_events;
  {
    const TestedRun run;
    begin_suite_scope(reporters);
    fail("text");
    fail_fatally("fatal text");
    first_events = first.events();
    second_events = second.events();
  }
  EXPECT_EQ(first_events, (Lines{"run_level_failure text",
                                 "fatal_run_level_failure fatal text"}));
  EXPECT_EQ(second_events, first_events);
}

TEST(ContextSuiteScopeTest, FailureIsSentWithItsLocation) {
  const std::source_location here = std::source_location::current();
  KeepingReporter keeping;
  const std::array<Reporter*, 1> reporters{&keeping};
  {
    const TestedRun run;
    begin_suite_scope(reporters);
    report_failure(here, false, "text");
  }
  expect_one_failure_at(here, keeping);
}

TEST(ContextSuiteScopeTest, EndGivesTheFailuresWithTheirLocation) {
  const std::source_location here = std::source_location::current();
  std::vector<Failure> failures;
  {
    const TestedRun run;
    begin_suite_scope({});
    report_failure(here, false, "text");
    failures = end_suite_scope();
  }
  ASSERT_EQ(failures.size(), 1U);
  EXPECT_EQ(failures[0].file, here.file_name());
  EXPECT_EQ(failures[0].line, here.line());
}

TEST(ContextSuiteScopeTest, FailuresAreNotRunLevelFailures) {
  Lines failures;
  bool sent = true;
  {
    const TestedRun run;
    begin_suite_scope({});
    fail("text");
    skip("reason");
    failures = lines_of(end_suite_scope());
    sent = send_run_level_failures({});
  }
  EXPECT_EQ(failures,
            (Lines{"nonfatal text",
                   "fatal SKIP() was called outside a test case: reason"}));
  EXPECT_FALSE(sent);
}

TEST(ContextSuiteScopeTest, FatalFailuresAreThoseOfTheSuiteScope) {
  std::array<ContextView, 4> views;
  {
    const TestedRun run;
    fail_fatally("run level");
    begin_suite_scope({});
    fail("not fatal");
    views[0] = current_view();
    fail_fatally("suite");
    views[1] = current_view();
    end_suite_scope();
    views[2] = current_view();
    begin_suite_scope({});
    views[3] = current_view();
  }
  EXPECT_FALSE(views[0].has_fatal);
  EXPECT_EQ(views[0].fatal_count, 0U);
  EXPECT_TRUE(views[1].has_fatal);
  EXPECT_EQ(views[1].fatal_count, 1U);
  EXPECT_FALSE(views[2].has_fatal);
  EXPECT_EQ(views[2].fatal_count, 0U);
  EXPECT_FALSE(views[3].has_fatal);
  EXPECT_EQ(views[3].fatal_count, 0U);
}

TEST(ContextSuiteScopeTest, FailureInATestCaseStaysInTheTestCase) {
  EventRecorder recorder;
  const std::array<Reporter*, 1> reporters{&recorder};
  ContextView view;
  TestResult result;
  Lines failures;
  {
    const TestedRun run;
    begin_suite_scope(reporters);
    fail_fatally("suite");
    begin_test_case(OUTER_CASE, reporters);
    fail("test case");
    view = current_view();
    result = end_test_case();
    failures = lines_of(end_suite_scope());
  }
  EXPECT_FALSE(view.has_fatal);
  EXPECT_EQ(view.fatal_count, 0U);
  EXPECT_EQ(lines_of(result.failures), Lines{"nonfatal test case"});
  EXPECT_EQ(failures, Lines{"fatal suite"});
  EXPECT_EQ(recorder.events(),
            (Lines{"fatal_run_level_failure suite", "failure test case"}));
}

TEST(ContextSuiteScopeTest, BeginStartsANewSuiteScope) {
  EventRecorder first;
  EventRecorder second;
  const std::array<Reporter*, 1> first_reporters{&first};
  const std::array<Reporter*, 1> second_reporters{&second};
  Lines failures;
  {
    const TestedRun run;
    begin_suite_scope(first_reporters);
    fail("first");
    begin_suite_scope(second_reporters);
    fail("second");
    failures = lines_of(end_suite_scope());
  }
  EXPECT_EQ(failures, Lines{"nonfatal second"});
  EXPECT_EQ(first.events(), Lines{"run_level_failure first"});
  EXPECT_EQ(second.events(), Lines{"run_level_failure second"});
}

TEST(ContextSuiteScopeTest, SuiteScopeContinuesAfterATestCase) {
  TestResult result;
  Lines failures;
  {
    const TestedRun run;
    begin_suite_scope({});
    begin_test_case(OUTER_CASE, {});
    skip("reason");
    result = end_test_case();
    fail("after");
    failures = lines_of(end_suite_scope());
  }
  EXPECT_EQ(result.status, TestStatus::SKIPPED);
  EXPECT_EQ(result.skip_reason, "reason");
  EXPECT_EQ(failures, Lines{"nonfatal after"});
}

TEST(ContextSuiteScopeTest, EndStopsTheSuiteScope) {
  Lines failures;
  Lines failures_of_next_scope;
  bool sent = false;
  {
    const TestedRun run;
    begin_suite_scope({});
    fail("in scope");
    failures = lines_of(end_suite_scope());
    fail("after scope");
    sent = send_run_level_failures({});
    begin_suite_scope({});
    failures_of_next_scope = lines_of(end_suite_scope());
  }
  EXPECT_EQ(failures, Lines{"nonfatal in scope"});
  EXPECT_TRUE(sent);
  EXPECT_EQ(failures_of_next_scope, Lines{});
}

}  // namespace
