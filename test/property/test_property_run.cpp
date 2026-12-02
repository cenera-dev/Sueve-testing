#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <source_location>
#include <span>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include "core/sueve_core_context_impl.hpp"
#include "core/sueve_core_runner.hpp"
#include "core/test_core_event_recorder.hpp"
#include "core/test_core_fake_host.hpp"
#include "property/sueve_property_choices.hpp"
#include "property/sueve_property_seed.hpp"
#include "property/test_property_case_run.hpp"
#include "property/test_property_engine.hpp"
#include "sueve/sueve_core_context.hpp"
#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_core_run_config.hpp"
#include "sueve/sueve_core_test_case.hpp"
#include "sueve/sueve_property_generate.hpp"
#include "sueve/sueve_property_property.hpp"
#include "sueve/sueve_unit.hpp"

// The assertions come after the end of each tested run: in the run, a failed
// assertion would go to the tested context and not to the running test.

namespace {

using sueve::Failure;
using sueve::PropertyResult;
using sueve::RunConfig;
using sueve::Source;
using sueve::TestCase;
using sueve::TestResult;
using sueve::TestStatus;
using sueve::detail::discard_trial;
using sueve_test::Lines;
using sueve_test::messages_of;

using Body = void (*)(std::uint64_t);

Body current_body = nullptr;
int body_calls = 0;
std::vector<std::uint64_t> body_values;

void call_current_body(std::uint64_t value) {
  ++body_calls;
  body_values.push_back(value);
  current_body(value);
}

constexpr TestCase PROPERTY_CASE{.kind = sueve::Kind::PROPERTY,
                                 .suite = "Property",
                                 .name = "Case",
                                 .location = std::source_location::current(),
                                 .suite_hooks = {}};

void run_current_body() {
  sueve::detail::run_property(&call_current_body, PROPERTY_CASE,
                              "std::uint64_t value");
}

class Recorder final : public sueve::Reporter {
 public:
  void on_test_end(const TestResult& result) override {
    _results.push_back(result);
  }
  const std::vector<TestResult>& results() const { return _results; }

 private:
  std::vector<TestResult> _results;
};

struct Run {
  std::vector<TestResult> results;
  Lines events;
};

TestCase test_case(const char* name, sueve::RunFn run) {
  TestCase property = PROPERTY_CASE;
  property.name = name;
  property.run = run;
  return property;
}

Run run_tests(std::span<const TestCase> tests, const RunConfig& config) {
  sueve_test::FakeHost host;
  Recorder recorder;
  sueve_test::EventRecorder events;
  const std::array<sueve::Reporter*, 2> reporters{&recorder, &events};
  sueve::detail::run_tests(tests, config, host, reporters);
  return {.results = recorder.results(), .events = events.events()};
}

Run run_with(Body body, const RunConfig& config) {
  const std::array tests{test_case("Case", run_current_body)};
  body_calls = 0;
  body_values.clear();
  current_body = body;
  return run_tests(tests, config);
}

TestResult result_of(Body body, const RunConfig& config = {.seed = 7}) {
  const Run run = run_with(body, config);
  return run.results.size() == 1 ? run.results[0] : TestResult{};
}

PropertyResult property_of(const TestResult& result) {
  return result.property.value_or(
      PropertyResult{.cases = 9999, .counterexample = {}});
}

void pass(std::uint64_t /*value*/) {}

void fail(const char* text) {
  sueve::report_failure(std::source_location{}, false, text);
}

std::vector<std::uint64_t> generated_values(std::uint64_t seed, int count) {
  auto engine = sueve_test::engine_with(
      sueve::detail::case_stream_seed(PROPERTY_CASE, seed));
  std::vector<std::uint64_t> generated;
  for (int index = 0; index < count; ++index) {
    sueve::detail::ChoiceStream choices(engine);
    Source source(choices);
    generated.push_back(sueve::detail::generated<std::uint64_t>(source));
  }
  return generated;
}

TEST(PropertyRunTest, RunsTheCasesOfTheConfig) {
  for (const int count : {1, 2, 100}) {
    const TestResult result =
        result_of(pass, {.seed = 7, .property_cases = count});
    EXPECT_EQ(result.status, TestStatus::PASSED);
    EXPECT_EQ(body_calls, count);
    EXPECT_EQ(property_of(result).cases, static_cast<std::size_t>(count));
  }
}

TEST(PropertyRunTest, ARunHasAtLeastOneCase) {
  result_of(pass, {.seed = 7, .property_cases = 0});
  EXPECT_EQ(body_calls, 1);
}

TEST(PropertyRunTest, TheResultOfAPassedProperty) {
  const PropertyResult property = property_of(result_of(pass));
  EXPECT_EQ(property.cases, 100U);
  EXPECT_EQ(property.discarded, 0U);
  EXPECT_EQ(property.shrinks, 0U);
  EXPECT_EQ(property.seed, 7U);
  EXPECT_EQ(property.counterexample.size(), 0U);
}

TEST(PropertyRunTest, EachCaseCountsAsOneCheck) {
  for (const Body body : {Body{pass}, Body{[](std::uint64_t value) {
                            EXPECT_EQ(value, value);
                            SUCCEED();
                          }}}) {
    const TestResult result = result_of(body, {.seed = 7, .property_cases = 3});
    EXPECT_EQ(result.status, TestStatus::PASSED);
    EXPECT_EQ(result.checks, 3U);
    EXPECT_EQ(result.succeeds, 0U);
  }
}

TEST(PropertyRunTest, AFailedCaseCountsAsOneCheck) {
  const TestResult result = result_of(
      [](std::uint64_t /*value*/) { EXPECT_NE(body_calls, 2); }, {.seed = 7});
  EXPECT_EQ(result.status, TestStatus::FAILED);
  EXPECT_EQ(result.checks, 2U);
}

TEST(PropertyRunTest, ADiscardedCaseAndASkippedCaseAreNoChecks) {
  const TestResult result = result_of([](std::uint64_t /*value*/) {
    if (body_calls == 2) {
      discard_trial();
    } else if (body_calls == 4) {
      sueve::report_skip(std::source_location{}, "reason");
    }
  });
  EXPECT_EQ(result.status, TestStatus::SKIPPED);
  EXPECT_EQ(result.checks, 2U);
}

TEST(PropertyRunTest, TheChecksBesideThePropertyCountToo) {
  const std::array tests{test_case("Case", [] {
    SUCCEED();
    run_current_body();
    EXPECT_EQ(1, 1);
  })};
  current_body = pass;
  const Run run = run_tests(tests, {.seed = 7, .property_cases = 3});
  ASSERT_EQ(run.results.size(), 1U);
  EXPECT_EQ(run.results[0].checks, 5U);
  EXPECT_EQ(run.results[0].succeeds, 1U);
}

TEST(PropertyRunTest, AllCasesUseOneStreamOfTheSeed) {
  result_of(pass, {.seed = 7, .property_cases = 3});
  EXPECT_EQ(body_values, generated_values(7, 3));
}

TEST(PropertyRunTest, EachRepeatHasTheNextSeed) {
  const Run run = run_with(pass, {.repeat = 2, .seed = 7, .property_cases = 1});
  ASSERT_EQ(run.results.size(), 2U);
  EXPECT_EQ(property_of(run.results[0]).seed, 7U);
  EXPECT_EQ(property_of(run.results[1]).seed, 8U);
  EXPECT_EQ(body_values, (std::vector{generated_values(7, 1)[0],
                                      generated_values(8, 1)[0]}));
}

TEST(PropertyRunTest, ARepeatWhoseSumIsZeroHasTheSeedOne) {
  const Run run =
      run_with(pass, {.repeat = 2,
                      .seed = std::numeric_limits<std::uint64_t>::max(),
                      .property_cases = 1});
  ASSERT_EQ(run.results.size(), 2U);
  EXPECT_EQ(property_of(run.results[1]).seed, 1U);
  EXPECT_EQ(body_values[1], generated_values(1, 1)[0]);
}

TEST(PropertyRunTest, ShuffleDoesNotChangeTheValues) {
  const std::array tests{test_case("1", [] {}),
                         test_case("Case", run_current_body),
                         test_case("3", [] {})};
  for (const std::uint64_t seed : {7U, 8U, 9U}) {
    body_values.clear();
    current_body = pass;
    run_tests(tests, {.shuffle = true, .seed = seed, .property_cases = 2});
    EXPECT_EQ(body_values, generated_values(seed, 2));
  }
}

// Fails from the third case on, also in each shrink run.
void fail_third(std::uint64_t /*value*/) {
  if (body_calls >= 3) {
    sueve::report_failure(std::source_location::current(), true, "first");
    fail("second");
  }
}

TEST(PropertyRunTest, AFailedCaseIsTheLastCase) {
  const TestResult result = result_of(fail_third);
  EXPECT_EQ(result.status, TestStatus::FAILED);
  EXPECT_EQ(property_of(result).cases, 3U);
  ASSERT_GT(body_values.size(), 3U);
  EXPECT_EQ(std::vector(body_values.begin(), body_values.begin() + 3),
            generated_values(7, 3));
  EXPECT_EQ(std::ranges::count(body_values, generated_values(7, 4)[3]), 0);
}

TEST(PropertyRunTest, TheFirstFailureHasTheCounterexample) {
  const TestResult result = result_of(fail_third);
  const PropertyResult property = property_of(result);
  EXPECT_GT(property.shrinks, 1U);
  EXPECT_EQ(messages_of(result.failures),
            (Lines{"fatal first\n"
                   "Property falsified after 3 cases and " +
                       std::to_string(property.shrinks) +
                       " shrinks:\n"
                       "  value = 0\n"
                       "Reproduce: --filter=Property.Case --seed=7",
                   "nonfatal second"}));
  ASSERT_FALSE(result.failures.empty());
  EXPECT_EQ(result.failures[0].file,
            std::source_location::current().file_name());
  ASSERT_EQ(property.counterexample.size(), 1U);
  EXPECT_EQ(property.counterexample[0].name, "value");
  EXPECT_EQ(property.counterexample[0].text, "0");
}

TEST(PropertyRunTest, TheFailuresAreUsualFailuresWithEvents) {
  const Run run = run_with(fail_third, {.seed = 7});
  ASSERT_EQ(run.results.size(), 1U);
  const std::vector<Failure>& failures = run.results[0].failures;
  ASSERT_EQ(failures.size(), 2U);
  const Lines events(run.events.begin() + 4, run.events.begin() + 7);
  EXPECT_EQ(events, (Lines{"fatal_failure " + failures[0].message,
                           "failure second", "test_end Property.Case FAILED"}));
}

TEST(PropertyRunTest, TheSeedOfTheReproduceLineIsThatOfTheRepeat) {
  const Run run = run_with(
      [](std::uint64_t /*value*/) {
        if (body_calls == 4) {
          fail("text");
        }
      },
      {.repeat = 2, .seed = 7, .property_cases = 3});
  ASSERT_EQ(run.results.size(), 2U);
  EXPECT_EQ(run.results[0].status, TestStatus::PASSED);
  const Lines messages = messages_of(run.results[1].failures);
  ASSERT_EQ(messages.size(), 1U);
  EXPECT_NE(messages[0].find("Reproduce: --filter=Property.Case --seed=8 "
                             "--property-cases=3"),
            std::string::npos)
      << messages[0];
}

void discard(std::uint64_t /*value*/) { discard_trial(); }

constexpr const char* GAVE_UP =
    "fatal The property gave up: too many discarded cases.";

TEST(PropertyRunTest, TooManyDiscardsAreAFatalFailure) {
  const TestResult result =
      result_of(discard, {.seed = 7, .property_cases = 3});
  EXPECT_EQ(result.status, TestStatus::FAILED);
  EXPECT_EQ(messages_of(result.failures), Lines{GAVE_UP});
  EXPECT_EQ(body_calls, 31);
  EXPECT_EQ(property_of(result).cases, 0U);
  EXPECT_EQ(property_of(result).discarded, 31U);
  EXPECT_EQ(property_of(result).counterexample.size(), 0U);
}

TEST(PropertyRunTest, TheFailureOfTheDiscardsHasTheLocationOfTheProperty) {
  const TestResult result = result_of(discard);
  ASSERT_EQ(result.failures.size(), 1U);
  EXPECT_EQ(result.failures[0].file, PROPERTY_CASE.location.file_name());
  EXPECT_EQ(result.failures[0].line, PROPERTY_CASE.location.line());
}

TEST(PropertyRunTest, TenDiscardsForEachNecessaryCaseAreNotTooMany) {
  const TestResult result = result_of(
      [](std::uint64_t /*value*/) {
        if (body_calls <= 20) {
          discard_trial();
        }
      },
      {.seed = 7, .property_cases = 2});
  EXPECT_EQ(result.status, TestStatus::PASSED);
  EXPECT_EQ(body_calls, 22);
  EXPECT_EQ(property_of(result).cases, 2U);
  EXPECT_EQ(property_of(result).discarded, 20U);
}

TEST(PropertyRunTest, AFailureAfterDiscardsDoesNotCountThem) {
  const TestResult result = result_of([](std::uint64_t /*value*/) {
    body_calls < 3 ? static_cast<void>(discard_trial()) : fail("text");
  });
  const Lines messages = messages_of(result.failures);
  ASSERT_EQ(messages.size(), 1U);
  EXPECT_NE(messages[0].find("after 1 case and"), std::string::npos);
  EXPECT_EQ(property_of(result).discarded, 2U);
}

TEST(PropertyRunTest, ASkipIsTheLastCaseAndSkipsTheProperty) {
  const TestResult result = result_of([](std::uint64_t /*value*/) {
    if (body_calls == 3) {
      sueve::report_skip(std::source_location{}, "reason");
      fail("after");
    }
  });
  EXPECT_EQ(result.status, TestStatus::SKIPPED);
  EXPECT_EQ(result.skip_reason, "reason");
  EXPECT_EQ(result.failures.size(), 0U);
  EXPECT_EQ(body_calls, 3);
  EXPECT_EQ(property_of(result).cases, 2U);
}

TEST(PropertyRunTest, AFailureFromBeforeASkipFailsTheProperty) {
  const TestResult result = result_of([](std::uint64_t /*value*/) {
    fail("before");
    sueve::report_skip(std::source_location{}, "reason");
  });
  EXPECT_EQ(result.status, TestStatus::FAILED);
  const Lines messages = messages_of(result.failures);
  ASSERT_EQ(messages.size(), 1U);
  EXPECT_NE(messages[0].find("before\nProperty falsified after 1 case"),
            std::string::npos);
  EXPECT_EQ(body_calls, 1);
}

struct Wrong {};

Wrong generate(std::type_identity<Wrong> /*type*/, Source& source) {
  source.integer(2, 1);
  source.integer(2, 1);
  return {};
}

void run_wrong() {
  sueve::detail::run_property(
      +[](Wrong, bool) {}, PROPERTY_CASE, "Wrong, bool flag");
}

TEST(PropertyRunTest, AWrongGeneratorFailsTheProperty) {
  const std::array tests{test_case("Case", run_wrong)};
  const Run run = run_tests(tests, {.seed = 7});
  ASSERT_EQ(run.results.size(), 1U);
  const Lines messages = messages_of(run.results[0].failures);
  ASSERT_EQ(messages.size(), 1U);
  EXPECT_EQ(
      messages[0].find("fatal Source: the low bound is above the high bound.\n"
                       "The generators reported 1 more failure.\n"
                       "Property falsified after 1 case and 1 shrink:\n"
                       "Reproduce: "),
      0U)
      << messages[0];
}

void run_property_in_a_property() {
  sueve::detail::run_property(
      +[](bool) { run_current_body(); }, PROPERTY_CASE, "bool flag");
}

constexpr const char* NO_TEST_CASE =
    "A property can run only in a test case, and not in another property.";

TEST(PropertyRunTest, APropertyInAPropertyIsAFatalFailure) {
  const std::array tests{test_case("Case", run_property_in_a_property)};
  body_calls = 0;
  const Run run = run_tests(tests, {.seed = 7});
  ASSERT_EQ(run.results.size(), 1U);
  ASSERT_EQ(run.results[0].failures.size(), 1U);
  EXPECT_TRUE(run.results[0].failures[0].fatal);
  EXPECT_EQ(run.results[0].failures[0].message.find(NO_TEST_CASE), 0U);
  EXPECT_EQ(body_calls, 0);
}

TEST(PropertyRunTest, APropertyOutsideATestCaseIsAFatalFailure) {
  sueve_test::EventRecorder recorder;
  const std::array<sueve::Reporter*, 1> reporters{&recorder};
  body_calls = 0;
  {
    const sueve::detail::RunScope scope(sueve::detail::EarlierFailures::KEEP);
    run_current_body();
    sueve::detail::send_run_level_failures(reporters);
  }
  EXPECT_EQ(recorder.events(),
            Lines{std::string("fatal_run_level_failure ") + NO_TEST_CASE});
  EXPECT_EQ(body_calls, 0);
}

TEST(PropertyRunTest, InATestCaseWithoutARunItHasTheDefaultConfig) {
  PropertyResult property;
  body_calls = 0;
  current_body = pass;
  {
    const sueve::detail::RunScope scope(sueve::detail::EarlierFailures::KEEP);
    sueve::detail::begin_test_case(PROPERTY_CASE, {});
    run_current_body();
    property = property_of(sueve::detail::end_test_case());
  }
  EXPECT_EQ(body_calls, 100);
  EXPECT_EQ(property.cases, 100U);
  EXPECT_EQ(property.seed, 1U);
}

std::string message_of(const TestResult& result) {
  return result.failures.empty() ? std::string() : result.failures[0].message;
}

std::string flag_value(const std::string& message, const std::string& flag) {
  const std::size_t start = message.find(flag) + flag.size();
  return message.substr(start, message.find_first_of("\" \n", start) - start);
}

void fail_for_large(std::uint64_t value) {
  if (value > 1'000'000'000'000) {
    fail("large");
  }
}

// The flags of the message select only this property, and give its
// counterexample again.
void expect_reproduced(const TestResult& failed,
                       std::span<const TestCase> tests) {
  const std::string message = message_of(failed);
  const RunConfig config{.filter = flag_value(message, "--filter="),
                         .seed = std::stoull(flag_value(message, "--seed=")),
                         .property_cases = 60};
  EXPECT_NE(message.find("--property-cases=60"), std::string::npos) << message;
  const Run again = run_tests(tests, config);
  ASSERT_EQ(again.results.size(), 1U);
  EXPECT_EQ(message_of(again.results[0]), message);
  EXPECT_EQ(property_of(again.results[0]).counterexample.size(), 1U);
}

TEST(PropertyRunTest, TheReproduceLineGivesTheCounterexampleAgain) {
  const std::array tests{test_case("1", [] {}),
                         test_case("Case", run_current_body),
                         test_case("3", [] {})};
  current_body = fail_for_large;
  const Run run =
      run_tests(tests, {.repeat = 4,
                        .shuffle = true,
                        .seed = std::numeric_limits<std::uint64_t>::max() - 1,
                        .property_cases = 60});
  int failed = 0;
  for (const TestResult& result : run.results) {
    if (result.status == TestStatus::FAILED) {
      ++failed;
      expect_reproduced(result, tests);
    }
  }
  EXPECT_EQ(failed, 4);
}

constexpr TestCase SPECIAL{.kind = sueve::Kind::PROPERTY,
                           .suite = "Outer-Suite:1",
                           .name = "a*b $\xc3\xb6",
                           .location = {},
                           .suite_hooks = {}};

void run_special() {
  sueve::detail::run_property(&fail_for_large, SPECIAL, "std::uint64_t value");
}

TEST(PropertyRunTest, TheReproduceLineWorksForANameWithSpecialCharacters) {
  std::array tests{SPECIAL, test_case("Case", run_current_body)};
  tests[0].run = run_special;
  current_body = pass;
  const Run run = run_tests(tests, {.seed = 5, .property_cases = 60});
  ASSERT_EQ(run.results.size(), 2U);
  ASSERT_EQ(run.results[0].status, TestStatus::FAILED);
  expect_reproduced(run.results[0], tests);
}

int nested_failures = 0;

void run_nested(std::uint64_t /*value*/) {
  if (body_calls == 1) {
    const Body outer = std::exchange(current_body, fail_for_large);
    const std::array tests{test_case("Case", run_current_body)};
    const Run run = run_tests(tests, {.seed = 7});
    current_body = outer;
    nested_failures += run.results[0].status == TestStatus::FAILED ? 1 : 0;
  }
}

TEST(PropertyRunTest, ABodyCanRunAnotherPropertyInANestedRun) {
  nested_failures = 0;
  const TestResult result = result_of(run_nested);
  EXPECT_EQ(nested_failures, 1);
  EXPECT_EQ(result.status, TestStatus::PASSED);
}

constexpr std::uint64_t LARGE = 1'000'000'000'000;

std::string counterexample_of(const TestResult& result) {
  const PropertyResult property = property_of(result);
  return property.counterexample.size() == 1 ? property.counterexample[0].text
                                             : std::string();
}

TEST(PropertyShrinkingTest, ReportsTheSmallestFailedCase) {
  for (const std::uint64_t seed : {1U, 2U, 3U, 4U, 5U, 6U, 7U, 8U}) {
    const TestResult result = result_of(fail_for_large, {.seed = seed});
    const PropertyResult property = property_of(result);
    EXPECT_EQ(counterexample_of(result), "1000000000001") << seed;
    EXPECT_GT(property.shrinks, 0U);
    EXPECT_NE(
        message_of(result).find(" and " + std::to_string(property.shrinks) +
                                " shrinks:\n  value = 1000000000001\n"),
        std::string::npos)
        << message_of(result);
  }
}

TEST(PropertyShrinkingTest, ShrinkRunsAreNoCasesAndNoChecks) {
  const TestResult result = result_of(fail_for_large);
  const PropertyResult property = property_of(result);
  EXPECT_GT(body_calls, static_cast<int>(property.cases + property.shrinks));
  EXPECT_EQ(result.checks, property.cases);
  EXPECT_EQ(property.discarded, 0U);
}

TEST(PropertyShrinkingTest, TheSmallestCaseRunsOnceMore) {
  result_of(fail_for_large);
  ASSERT_FALSE(body_values.empty());
  EXPECT_EQ(body_values.back(), LARGE + 1);
}

TEST(PropertyShrinkingTest, TheFailuresAreThoseOfTheLastRun) {
  const TestResult result = result_of([](std::uint64_t value) {
    if (value > LARGE) {
      fail(("call " + std::to_string(body_calls)).c_str());
    }
  });
  EXPECT_EQ(message_of(result).find("call " + std::to_string(body_calls) +
                                    "\nProperty falsified"),
            0U)
      << message_of(result);
}

TEST(PropertyShrinkingTest, ACaseThatDiscardsIsNotKept) {
  const TestResult result = result_of([](std::uint64_t value) {
    if (value > 2 * LARGE) {
      fail("large");
    } else if (value > LARGE) {
      discard_trial();
    }
  });
  EXPECT_EQ(counterexample_of(result), "2000000000001");
}

TEST(PropertyShrinkingTest, AnyFailureCounts) {
  const TestResult result = result_of([](std::uint64_t value) {
    if (value > LARGE) {
      fail("large");
    } else if (value > 1000) {
      fail("other");
    }
  });
  EXPECT_EQ(counterexample_of(result), "1001");
  EXPECT_EQ(message_of(result).find("other\n"), 0U) << message_of(result);
}

int calls_at_skip = 0;

void skip_for_middle(std::uint64_t value) {
  if (value > LARGE) {
    fail("large");
  } else if (value > 1000) {
    calls_at_skip = body_calls;
    sueve::report_skip(std::source_location{}, "middle");
  }
}

TEST(PropertyShrinkingTest, ASkipWhileShrinkingReportsTheSmallestCaseBefore) {
  calls_at_skip = 0;
  const TestResult result = result_of(skip_for_middle);
  EXPECT_EQ(result.status, TestStatus::FAILED);
  EXPECT_GT(calls_at_skip, 1);
  EXPECT_EQ(body_calls, calls_at_skip);
  const std::string text = counterexample_of(result);
  EXPECT_GT(text.empty() ? 0 : std::stoull(text), LARGE);
  EXPECT_EQ(message_of(result).find("large\nProperty falsified"), 0U)
      << message_of(result);
}

struct Counted {
  std::uint64_t value = 0;
};

int generator_calls = 0;

Counted generate(std::type_identity<Counted> /*type*/, Source& source) {
  ++generator_calls;
  return {sueve::detail::generated<std::uint64_t>(source)};
}

// The only test case of the run, with the seed 7.
Run run_alone(sueve::RunFn run) {
  const std::array tests{test_case("Case", run)};
  return run_tests(tests, {.seed = 7});
}

TEST(PropertyShrinkingTest, NoGeneratorRunsAfterASkipWhileShrinking) {
  current_body = skip_for_middle;
  body_calls = 0;
  generator_calls = 0;
  calls_at_skip = 0;
  const Run run = run_alone([] {
    sueve::detail::run_property(
        +[](Counted counted) { call_current_body(counted.value); },
        PROPERTY_CASE, "Counted counted");
  });
  ASSERT_EQ(run.results.size(), 1U);
  EXPECT_EQ(run.results[0].status, TestStatus::FAILED);
  EXPECT_GT(calls_at_skip, 1);
  EXPECT_EQ(generator_calls, body_calls);
}

TEST(PropertyShrinkingTest, ASmallestCaseThatPassesAgainIsNotDeterministic) {
  const TestResult result = result_of([](std::uint64_t /*value*/) {
    if (body_calls == 1) {
      fail("first");
    }
  });
  EXPECT_EQ(result.status, TestStatus::FAILED);
  EXPECT_EQ(messages_of(result.failures),
            Lines{"nonfatal first\n"
                  "The property is not deterministic.\n"
                  "Property falsified after 1 case and 0 shrinks:\n"
                  "  value = " +
                  std::to_string(generated_values(7, 1)[0]) +
                  "\n"
                  "Reproduce: --filter=Property.Case --seed=7"});
}

TEST(PropertyShrinkingTest, ASmallestCaseThatDiscardsAgainIsNotDeterministic) {
  const TestResult result = result_of([](std::uint64_t /*value*/) {
    body_calls == 1 ? fail("first") : static_cast<void>(discard_trial());
  });
  EXPECT_EQ(result.status, TestStatus::FAILED);
  EXPECT_EQ(
      message_of(result).find("first\nThe property is not deterministic.\n"),
      0U)
      << message_of(result);
}

std::ptrdiff_t smallest_runs = 0;
std::ptrdiff_t skipped_run = 0;

void skip_last_smallest_run(std::uint64_t value) {
  if (value == LARGE + 1 && ++smallest_runs == skipped_run) {
    sueve::report_skip(std::source_location{}, "second run");
  } else if (value > LARGE) {
    fail("large");
  }
}

TEST(PropertyShrinkingTest, ASkipInTheSecondRunOfTheSmallestCaseGivesNoNote) {
  result_of(fail_for_large);
  skipped_run = std::ranges::count(body_values, LARGE + 1);
  smallest_runs = 0;
  const TestResult result = result_of(skip_last_smallest_run);
  EXPECT_EQ(result.status, TestStatus::FAILED);
  EXPECT_EQ(smallest_runs, skipped_run);
  EXPECT_EQ(body_values.back(), LARGE + 1);
  EXPECT_EQ(counterexample_of(result), "1000000000001");
  EXPECT_EQ(message_of(result).find("large\nProperty falsified"), 0U)
      << message_of(result);
}

std::vector<std::uint64_t> first_long;

// Only the first long vector fails, so each shrink run passes.
void fail_first_long(const std::vector<std::uint64_t>& numbers) {
  ++body_calls;
  if (first_long.empty() && numbers.size() >= 20) {
    first_long = numbers;
  }
  if (!first_long.empty() && numbers == first_long) {
    fail("long");
  }
}

TEST(PropertyShrinkingTest, ShrinkingRunsAtMost1000MoreCases) {
  body_calls = 0;
  first_long.clear();
  const Run run = run_alone([] {
    sueve::detail::run_property(&fail_first_long, PROPERTY_CASE,
                                "std::vector<std::uint64_t> numbers");
  });
  ASSERT_EQ(run.results.size(), 1U);
  EXPECT_EQ(run.results[0].status, TestStatus::FAILED);
  const PropertyResult property = property_of(run.results[0]);
  EXPECT_EQ(static_cast<std::size_t>(body_calls), property.cases + 1000);
  EXPECT_EQ(message_of(run.results[0]).find("long\nProperty falsified"), 0U);
}

struct Noisy {};

// Wrong for each element of a vector.
Noisy generate(std::type_identity<Noisy> /*type*/, Source& source) {
  source.boolean();
  fail("noisy");
  return {};
}

TEST(PropertyShrinkingTest, AWrongGeneratorReportsTheFailuresOfOneCase) {
  const Run run = run_alone([] {
    sueve::detail::run_property(
        +[](const std::vector<Noisy>&) {}, PROPERTY_CASE,
        "std::vector<Noisy> values");
  });
  ASSERT_EQ(run.results.size(), 1U);
  EXPECT_EQ(run.results[0].status, TestStatus::FAILED);
  EXPECT_EQ(messages_of(run.results[0].failures).size(), 1U);
  const auto failure_events =
      std::ranges::count_if(run.events, [](const std::string& event) {
        return event.find("failure") != std::string::npos;
      });
  EXPECT_EQ(failure_events, 1);
  EXPECT_EQ(message_of(run.results[0]).find("noisy\nProperty falsified"), 0U)
      << message_of(run.results[0]);
}

struct Looping {
  std::size_t zeros = 0;
};

// A replay without choices gives 0 to each draw.
Looping generate(std::type_identity<Looping> /*type*/, Source& source) {
  Looping looping;
  while (source.size(3) == 0) {
    ++looping.zeros;
  }
  return looping;
}

std::vector<std::size_t> zeros_of_calls;

TEST(PropertyShrinkingTest, AGeneratorThatDrawsUntilAChoiceIsNotZeroEnds) {
  zeros_of_calls.clear();
  const Run run = run_alone([] {
    sueve::detail::run_property(
        +[](Looping looping) {
          zeros_of_calls.push_back(looping.zeros);
          fail("always");
        },
        PROPERTY_CASE, "Looping looping");
  });
  ASSERT_EQ(run.results.size(), 1U);
  EXPECT_EQ(run.results[0].status, TestStatus::FAILED);
  ASSERT_FALSE(zeros_of_calls.empty());
  EXPECT_EQ(zeros_of_calls.back(), 0U);
  EXPECT_NE(
      std::ranges::find(zeros_of_calls,
                        sueve::detail::ChoiceStream::MAX_ZEROS_AFTER_REPLAY),
      zeros_of_calls.end());
}

}  // namespace
