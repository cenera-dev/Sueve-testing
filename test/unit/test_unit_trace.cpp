#include <array>
#include <cstddef>
#include <cstdint>
#include <latch>
#include <string>
#include <string_view>
#include <thread>
#include <utility>

#include "core/test_core_fake_host.hpp"
#include "sueve/sueve_core_entry.hpp"
#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_core_run_config.hpp"
#include "sueve/sueve_property.hpp"
#include "sueve/sueve_unit.hpp"
#include "unit/test_unit_expanded_text.hpp"
#include "unit/test_unit_result_recorder.hpp"

namespace {

static_assert(SUEVE_EXPANDED_TEXT(SCOPED_TRACE) == "SUEVE_SCOPED_TRACE");

using Body = void (*)();

Body nested_body = nullptr;

// Outside the nested run, the control case: a trace without a failure adds no
// failure.
TEST(TraceTarget, RunsTheBody) {
  if (nested_body != nullptr) {
    nested_body();
    return;
  }
  {
    SCOPED_TRACE("control");
  }
  EXPECT_FALSE(sueve::has_fatal_failure());
}

struct TracedRun {
  sueve::TestResult result;
  std::string output;
};

TracedRun run_test(
    std::string filter, sueve::RunConfig config = {},
    sueve::LocationStyle host_style = sueve::LocationStyle::GCC) {
  sueve_test::FakeHost host;
  host.set_location_style(host_style);
  sueve_test::ResultRecorder recorder;
  const std::array<sueve::Reporter*, 1> reporters{&recorder};
  config.filter = std::move(filter);
  sueve::run_all(config, host, reporters);
  return {.result = recorder.last_result(), .output = host.text()};
}

TracedRun run_body(
    Body body, sueve::RunConfig config = {},
    sueve::LocationStyle host_style = sueve::LocationStyle::GCC) {
  nested_body = body;
  TracedRun run =
      run_test("TraceTarget.RunsTheBody", std::move(config), host_style);
  nested_body = nullptr;
  return run;
}

std::string messages_of(const sueve::TestResult& result) {
  std::string messages;
  for (const sueve::Failure& failure : result.failures) {
    messages += failure.message;
    messages += "\n--\n";
  }
  return messages;
}

std::string trace_line(std::uint_least32_t line, std::string_view message) {
  return std::string(__FILE__) + ":" + std::to_string(line) +
         ": trace: " + std::string(message);
}

std::uint_least32_t outer_line = 0;
std::uint_least32_t inner_line = 0;

void fail_in_one_trace() {
  outer_line = __LINE__ + 1;
  SCOPED_TRACE("outer");
  ADD_FAILURE() << "planned";
}

TEST(TraceTest, AFailureInScopeShowsTheTraceLine) {
  const TracedRun run = run_body(fail_in_one_trace);
  EXPECT_EQ(messages_of(run.result),
            "Failed\nplanned\n" + trace_line(outer_line, "outer") + "\n--\n");
}

void fail_in_two_traces() {
  outer_line = __LINE__ + 1;
  SCOPED_TRACE("outer");
  inner_line = __LINE__ + 1;
  SCOPED_TRACE("inner");
  ADD_FAILURE();
}

TEST(TraceTest, NestedTracesShowTheInnermostLineFirst) {
  const TracedRun run = run_body(fail_in_two_traces);
  EXPECT_EQ(messages_of(run.result),
            "Failed\n" + trace_line(inner_line, "inner") + "\n" +
                trace_line(outer_line, "outer") + "\n--\n");
}

void fail_after_a_trace_scope() {
  {
    SCOPED_TRACE("ended");
    SUCCEED();
  }
  ADD_FAILURE();
}

TEST(TraceTest, ATraceEndsWithItsScope) {
  const TracedRun run = run_body(fail_after_a_trace_scope);
  EXPECT_EQ(messages_of(run.result), "Failed\n--\n");
}

void pass_in_a_trace() {
  SCOPED_TRACE("no failure");
  EXPECT_TRUE(true);
}

TEST(TraceTest, ATraceWithoutAFailurePasses) {
  const TracedRun run = run_body(pass_in_a_trace);
  EXPECT_EQ(run.result.status, sueve::TestStatus::PASSED);
}

void expect_positive(int value) { EXPECT_GT(value, 0); }

std::uint_least32_t first_call_line = 0;
std::uint_least32_t second_call_line = 0;

void call_a_helper_from_two_places() {
  {
    first_call_line = __LINE__ + 1;
    SCOPED_TRACE("first call");
    expect_positive(-1);
  }
  {
    second_call_line = __LINE__ + 1;
    SCOPED_TRACE("second call");
    expect_positive(-2);
  }
}

TEST(TraceTest, AHelperShowsTheTraceOfEachCaller) {
  const TracedRun run = run_body(call_a_helper_from_two_places);
  ASSERT_EQ(run.result.failures.size(), 2U);
  EXPECT_TRUE(run.result.failures[0].message.ends_with(
      "\n" + trace_line(first_call_line, "first call")))
      << run.result.failures[0].message;
  EXPECT_TRUE(run.result.failures[1].message.ends_with(
      "\n" + trace_line(second_call_line, "second call")))
      << run.result.failures[1].message;
}

void assert_in_a_trace() {
  SCOPED_TRACE("assert");
  ASSERT_TRUE(false);
}

void fail_after_an_assert_in_a_trace() {
  assert_in_a_trace();
  ADD_FAILURE() << "after";
}

TEST(TraceTest, AnAssertThatReturnsEarlyEndsTheTrace) {
  const TracedRun run = run_body(fail_after_an_assert_in_a_trace);
  ASSERT_EQ(run.result.failures.size(), 2U);
  EXPECT_NE(run.result.failures[0].message.find(": trace: assert"),
            std::string::npos)
      << run.result.failures[0].message;
  EXPECT_EQ(run.result.failures[1].message, "Failed\nafter");
}

void fail_in_a_number_trace() {
  inner_line = __LINE__ + 1;
  SCOPED_TRACE(42);
  ADD_FAILURE();
}

TEST(TraceTest, TheMessageCanBeAnyStreamableValue) {
  const TracedRun run = run_body(fail_in_a_number_trace);
  EXPECT_EQ(messages_of(run.result),
            "Failed\n" + trace_line(inner_line, "42") + "\n--\n");
}

constexpr std::string_view EXPLICIT_TRACE =
    "Failed\ntrace_file.cpp:7: trace: explicit 2.5";

void fail_in_an_explicit_trace() {
  const sueve::ScopedTrace trace("trace_file.cpp", 7,
                                 std::string("explicit 2.5"));
  ADD_FAILURE();
}

TEST(TraceTest, AnObjectTakesTheFileAndTheLine) {
  const TracedRun run = run_body(fail_in_an_explicit_trace);
  EXPECT_EQ(messages_of(run.result), std::string(EXPLICIT_TRACE) + "\n--\n");
}

TEST(TraceTest, TheConsoleShowsTheTraceLines) {
  const TracedRun run = run_body(fail_in_an_explicit_trace);
  EXPECT_NE(run.output.find(": error: " + std::string(EXPLICIT_TRACE) + "\n"),
            std::string::npos)
      << run.output;
}

TEST(TraceTest, TheConsoleShowsTheTraceInTheLocationStyleOfTheHost) {
  const TracedRun run =
      run_body(fail_in_an_explicit_trace, {}, sueve::LocationStyle::MSVC);
  EXPECT_NE(run.output.find("\ntrace_file.cpp(7): trace: explicit 2.5\n"),
            std::string::npos)
      << run.output;
}

TEST(TraceTest, TheConfigStyleReplacesTheStyleOfTheHost) {
  const TracedRun run = run_body(fail_in_an_explicit_trace,
                                 {.location_style = sueve::LocationStyle::GCC},
                                 sueve::LocationStyle::MSVC);
  EXPECT_NE(run.output.find("\ntrace_file.cpp:7: trace: explicit 2.5\n"),
            std::string::npos)
      << run.output;
}

// The agent reporter prints like GCC, also on a host with the MSVC style.
TEST(TraceTest, TheAgentReporterShowsTheTraceLines) {
  const TracedRun run = run_body(fail_in_an_explicit_trace,
                                 {.reporter = sueve::ReporterKind::AGENT},
                                 sueve::LocationStyle::MSVC);
  EXPECT_NE(run.output.find(": error: " + std::string(EXPLICIT_TRACE) + "\n"),
            std::string::npos)
      << run.output;
}

void skip_in_a_trace() {
  SCOPED_TRACE("skip");
  SKIP("why");
}

TEST(TraceTest, ASkipInATestCaseHasNoTraceLine) {
  const TracedRun run = run_body(skip_in_a_trace);
  EXPECT_EQ(run.result.status, sueve::TestStatus::SKIPPED);
  EXPECT_EQ(run.result.skip_reason, "why");
}

void fail_with_a_line_end_in_a_trace() {
  inner_line = __LINE__ + 1;
  SCOPED_TRACE("end");
  ADD_FAILURE() << "detail\n";
}

TEST(TraceTest, AMessageWithALineEndGetsNoEmptyLine) {
  const TracedRun run = run_body(fail_with_a_line_end_in_a_trace);
  EXPECT_EQ(messages_of(run.result),
            "Failed\ndetail\n" + trace_line(inner_line, "end") + "\n--\n");
}

// The worker keeps its trace while the test case fails.
void fail_while_another_thread_has_a_trace() {
  std::latch traced(1);
  std::latch failed(1);
  std::thread worker([&] {
    SCOPED_TRACE("worker");
    traced.count_down();
    failed.wait();
  });
  traced.wait();
  ADD_FAILURE();
  failed.count_down();
  worker.join();
}

TEST(TraceTest, ATraceInAnotherThreadDoesNothing) {
  const TracedRun run = run_body(fail_while_another_thread_has_a_trace);
  EXPECT_EQ(messages_of(run.result), "Failed\n--\n");
}

bool property_fails = false;
std::uint_least32_t property_line = 0;

PROPERTY(TraceProperty, FailsOnlyInANestedRun, int value) {
  property_line = __LINE__ + 1;
  SCOPED_TRACE("property");
  EXPECT_FALSE(property_fails) << value;
}

// The property adds the counterexample after the trace line. Each trace line
// has its own marker, so the counterexample cannot look like a trace line.
TEST(TraceTest, APropertyShowsTheTraceLineBeforeTheCounterexample) {
  property_fails = true;
  const TracedRun run = run_test("TraceProperty.FailsOnlyInANestedRun");
  property_fails = false;
  ASSERT_EQ(run.result.failures.size(), 1U);
  const std::string& message = run.result.failures[0].message;
  const std::string trace = "\n" + trace_line(property_line, "property") + "\n";
  const std::size_t trace_start = message.find(trace);
  ASSERT_NE(trace_start, std::string::npos) << message;
  const std::string_view after_trace =
      std::string_view(message).substr(trace_start + trace.size());
  EXPECT_TRUE(after_trace.starts_with("Property falsified")) << message;
  EXPECT_EQ(after_trace.find(": trace: "), std::string_view::npos) << message;
}

TEST(TraceTest, ANestedRunDoesNotShowTheTraceOfTheOuterRun) {
  SCOPED_TRACE("outer run");
  const TracedRun run = run_body([] { ADD_FAILURE(); });
  EXPECT_EQ(messages_of(run.result), "Failed\n--\n");
}

}  // namespace
