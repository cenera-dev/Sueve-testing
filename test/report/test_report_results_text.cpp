#include <algorithm>
#include <array>
#include <cstdint>
#include <iterator>
#include <limits>
#include <source_location>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "core/sueve_core_gate.hpp"
#include "report/sueve_report_json_text.hpp"
#include "report/sueve_report_results.hpp"
#include "report/sueve_report_results_text.hpp"
#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_core_test_case.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

using sueve::BenchResult;
using sueve::BenchVerdict;
using sueve::Kind;
using sueve::PropertyResult;
using sueve::TestCase;
using sueve::TestResult;
using sueve::TestStatus;
using sueve::detail::BuildEnvironment;
using sueve::detail::GateReasonKind;
using sueve::detail::GateResult;
using sueve::detail::incomplete_results_text;
using sueve::detail::JsonText;
using sueve::detail::MessageLevel;
using sueve::detail::results_text;
using sueve::detail::RunResults;
using sueve::detail::stored_failure;
using sueve::detail::stored_result;
using sueve::detail::StoredFailure;
using sueve::detail::StoredResult;
using sueve::detail::StoredSkip;

constexpr std::int64_t LARGEST_INTEGER =
    std::numeric_limits<std::int64_t>::max();
constexpr std::uint64_t LARGEST_UNSIGNED =
    std::numeric_limits<std::uint64_t>::max();

constexpr std::string_view SCHEMA_AND_STATE =
    "{'schema':'sueve-results/1','state':'complete',";
constexpr std::string_view NO_EXIT_CODE = "'exit_code':0,";
constexpr std::string_view NO_ENVIRONMENT =
    "'environment':{'compiler':'','pointer_bits':0,'ndebug':null,"
    "'exceptions':false},";
constexpr std::string_view NO_RUN =
    "'run':{'filter':'','repeat':1,'shuffle':false,'seed':'0',"
    "'bench':false},";
constexpr std::string_view NO_MESSAGES = "'messages':[],";
constexpr std::string_view NO_RUN_LEVEL_FAILURES = "'run_level_failures':[],";
constexpr std::string_view NO_GATE = "'gate':null,";
constexpr std::string_view NO_ITERATIONS = "'iterations':[]}";

constexpr std::string_view UNIT_BEFORE_STATUS =
    "{'kind':'unit','suite':'S','name':'N',";
constexpr std::string_view PASSED = "'status':'passed',";
constexpr std::string_view NO_LOCATION_AND_DURATION =
    "'file':'','line':0,'duration_ns':0,";
constexpr std::string_view NO_FAILURES = "'failures':[],";
constexpr std::string_view NO_SKIP = "'skip':null,";
constexpr std::string_view NO_ARTIFACTS = "'artifacts':[],";
constexpr std::string_view NO_CHECKS = "'checks':0,'succeeds':0,";
constexpr std::string_view NO_CHECKS_AND_PAYLOAD =
    "'checks':0,'succeeds':0,'payload':null}";

constexpr std::string_view EMPTY_BENCH_PAYLOAD =
    "{'iterations':0,'median_ns':0,'low_ns':0,'high_ns':0,'min_ns':0,"
    "'max_ns':0,'samples_ns':[],'baseline':null}";
constexpr std::string_view EMPTY_PROPERTY_PAYLOAD =
    "{'cases':0,'discarded':0,'shrinks':0,'seed':'0','counterexample':[]}";

// The expected texts are written with single quotes.
std::string joined(const std::vector<std::string_view>& parts) {
  std::string text;
  for (const std::string_view part : parts) {
    text += part;
  }
  std::ranges::replace(text, '\'', '"');
  return text;
}

struct Expected {
  std::string_view exit_code = NO_EXIT_CODE;
  std::string_view environment = NO_ENVIRONMENT;
  std::string_view run = NO_RUN;
  std::string_view messages = NO_MESSAGES;
  std::string_view run_level_failures = NO_RUN_LEVEL_FAILURES;
  std::string_view gate = NO_GATE;
  std::string_view iterations = NO_ITERATIONS;
};

std::string text_of(const Expected& expected) {
  return joined({SCHEMA_AND_STATE, expected.exit_code, expected.environment,
                 expected.run, expected.messages, expected.run_level_failures,
                 expected.gate, expected.iterations});
}

std::string text_of_results(std::vector<StoredResult> results) {
  RunResults run;
  run.iterations.push_back({.number = 1, .results = std::move(results)});
  return results_text(run);
}

std::string text_of_results(const std::vector<TestResult>& results) {
  std::vector<StoredResult> stored;
  std::ranges::transform(results, std::back_inserter(stored), stored_result);
  return text_of_results(std::move(stored));
}

std::string expected_results(std::string_view results) {
  return text_of({.iterations = joined(
                      {"'iterations':[{'number':1,'duration_ns':0,'results':[",
                       results, "]}]}"})});
}

void expect_result(const TestResult& result, std::string_view expected) {
  EXPECT_EQ(text_of_results(std::vector{result}), expected_results(expected));
}

TestCase case_of(Kind kind) {
  return {.kind = kind,
          .suite = "S",
          .name = "N",
          .location = {},
          .suite_hooks = {}};
}

TestResult result_of(const TestCase& test_case) {
  TestResult result;
  result.test_case = &test_case;
  return result;
}

TestResult with_status(TestStatus status) {
  TestResult result;
  result.status = status;
  return result;
}

TestResult with_bench(BenchResult bench) {
  TestResult result;
  result.bench = std::move(bench);
  return result;
}

TestResult with_property(PropertyResult property) {
  TestResult result;
  result.property = std::move(property);
  return result;
}

void expect_unit_result(TestResult result,
                        const std::vector<std::string_view>& after_name) {
  const TestCase test_case = case_of(Kind::UNIT);
  result.test_case = &test_case;
  expect_result(result, joined({UNIT_BEFORE_STATUS, joined(after_name)}));
}

struct NamedKind {
  Kind kind;
  std::string_view name;
};

constexpr NamedKind BENCH{.kind = Kind::BENCH, .name = "bench"};
constexpr NamedKind PROPERTY_TEST{.kind = Kind::PROPERTY, .name = "property"};
constexpr std::array KINDS_WITHOUT_A_PAYLOAD{
    NamedKind{.kind = Kind::UNIT, .name = "unit"},
    NamedKind{.kind = Kind::CHAOS, .name = "chaos"},
    NamedKind{.kind = Kind::FUZZ, .name = "fuzz"},
    NamedKind{.kind = Kind::IMAGE, .name = "image"}};

void expect_payload(const NamedKind& kind, TestResult result,
                    std::string_view payload) {
  const TestCase test_case = case_of(kind.kind);
  result.test_case = &test_case;
  expect_result(result,
                joined({"{'kind':'", kind.name, "','suite':'S','name':'N',",
                        PASSED, NO_LOCATION_AND_DURATION, NO_FAILURES, NO_SKIP,
                        NO_ARTIFACTS, NO_CHECKS, "'payload':", payload, "}"}));
}

void expect_baseline(BenchVerdict verdict, std::string_view baseline) {
  expect_payload(
      BENCH,
      with_bench({.samples_ns = {},
                  .baseline_median_ns = 11,
                  .change = 0.125,
                  .verdict = verdict}),
      joined({"{'iterations':0,'median_ns':0,'low_ns':0,'high_ns':0,",
              "'min_ns':0,'max_ns':0,'samples_ns':[],'baseline':", baseline,
              "}"}));
}

void expect_environment(const BuildEnvironment& environment,
                        std::string_view expected) {
  RunResults results;
  results.environment = environment;
  EXPECT_EQ(results_text(results), text_of({.environment = expected}));
}

std::string json_string(std::string_view text) {
  JsonText json;
  json.string(text);
  return std::move(json).take();
}

TEST(ResultsTextTest, IncompleteTextHasOnlySchemaAndState) {
  EXPECT_EQ(incomplete_results_text(),
            joined({"{'schema':'sueve-results/1','state':'incomplete'}"}));
}

TEST(ResultsTextTest, EmptyRunHasEachFieldInOrder) {
  EXPECT_EQ(results_text({}), text_of({}));
}

TEST(ResultsTextTest, RunHasItsExitCode) {
  RunResults results;
  results.exit_code = 3;
  EXPECT_EQ(results_text(results), text_of({.exit_code = "'exit_code':3,"}));
}

TEST(ResultsTextTest, EnvironmentHasItsValues) {
  expect_environment(
      {.compiler = "X 1.2", .pointer_bits = 64, .ndebug = true},
      "'environment':{'compiler':'X 1.2','pointer_bits':64,'ndebug':true,"
      "'exceptions':false},");
  expect_environment(
      {.compiler = "Y",
       .pointer_bits = 32,
       .ndebug = false,
       .exceptions = true},
      "'environment':{'compiler':'Y','pointer_bits':32,'ndebug':false,"
      "'exceptions':true},");
}

TEST(ResultsTextTest, RunHasItsSettings) {
  RunResults results;
  results.run = {.filter = "A.*-\"B\"",
                 .repeat = 7,
                 .shuffle = true,
                 .seed = LARGEST_UNSIGNED};
  EXPECT_EQ(
      results_text(results),
      text_of({.run = "'run':{'filter':'A.*-\\'B\\'','repeat':7,'shuffle':true,"
                      "'seed':'18446744073709551615','bench':false},"}));
}

TEST(ResultsTextTest, RunHasItsBenchSetting) {
  RunResults results;
  results.run.bench = true;
  EXPECT_EQ(results_text(results),
            text_of({.run = "'run':{'filter':'','repeat':1,'shuffle':false,"
                            "'seed':'0','bench':true},"}));
}

TEST(ResultsTextTest, MessagesHaveTheirLevelInOrder) {
  RunResults results;
  results.messages = {{.level = MessageLevel::WARNING, .text = "w\n"},
                      {.level = MessageLevel::FAILURE, .text = "e"}};
  EXPECT_EQ(
      results_text(results),
      text_of({.messages = "'messages':[{'level':'warning','text':'w\\u000a'},"
                           "{'level':'error','text':'e'}],"}));
}

TEST(ResultsTextTest, RunLevelFailuresHaveTheFormOfFailures) {
  RunResults results;
  results.run_level_failures = {
      {.file = "a.cpp", .line = 4, .fatal = true, .message = "m"},
      {.file = {}, .message = "n"}};
  EXPECT_EQ(
      results_text(results),
      text_of(
          {.run_level_failures =
               "'run_level_failures':[{'file':'a.cpp','line':4,'fatal':true,"
               "'message':'m'},{'file':'','line':0,'fatal':false,"
               "'message':'n'}],"}));
}

TEST(ResultsTextTest, APassedGateHasNoReasons) {
  RunResults results;
  results.gate = GateResult{.passed = true, .reasons = {}};
  EXPECT_EQ(
      results_text(results),
      text_of({.gate = "'gate':{'strict':true,'passed':true,'reasons':[]},"}));
}

TEST(ResultsTextTest, AFailedGateHasItsReasonsInOrder) {
  const GateResult gate{
      .reasons = {{.kind = GateReasonKind::SKIP_NOT_ALLOWED,
                   .suite = "S",
                   .name = "\"N\""},
                  {.kind = GateReasonKind::NO_MATCH, .suite = {}, .name = {}}}};
  RunResults results;
  results.gate = gate;
  EXPECT_EQ(
      results_text(results),
      text_of({.gate = "'gate':{'strict':true,'passed':false,'reasons':["
                       "{'reason':'skip_not_allowed','suite':'S','name':"
                       "'\\'N\\''},{'reason':'no_match','suite':'','name':''}"
                       "]},"}));
}

TEST(ResultsTextTest, IterationsHaveTheirNumberAndDuration) {
  RunResults results;
  results.iterations = {
      {.number = 1, .duration_ns = 5, .results = {}},
      {.number = 2, .duration_ns = LARGEST_INTEGER, .results = {}}};
  EXPECT_EQ(results_text(results),
            text_of({.iterations =
                         "'iterations':[{'number':1,'duration_ns':5,"
                         "'results':[]},{'number':2,"
                         "'duration_ns':9223372036854775807,'results':[]}]}"}));
}

TEST(ResultsTextTest, EachKindHasItsName) {
  expect_payload(BENCH, {}, "null");
  expect_payload(PROPERTY_TEST, {}, "null");
  for (const NamedKind& kind : KINDS_WITHOUT_A_PAYLOAD) {
    expect_payload(kind, {}, "null");
  }
}

// The file name can have an apostrophe, so joined() does not see it.
TEST(ResultsTextTest, ResultHasTheLocationOfItsTestCase) {
  const std::source_location location = std::source_location::current();
  const TestCase test_case{.suite = "Suite",
                           .name = "Name",
                           .location = location,
                           .suite_hooks = {}};
  const std::string before_results =
      joined({SCHEMA_AND_STATE, NO_EXIT_CODE, NO_ENVIRONMENT, NO_RUN,
              NO_MESSAGES, NO_RUN_LEVEL_FAILURES, NO_GATE,
              "'iterations':[{'number':1,'duration_ns':0,'results':["});
  EXPECT_EQ(text_of_results(std::vector{result_of(test_case)}),
            before_results +
                joined({"{'kind':'unit','suite':'Suite','name':'Name',", PASSED,
                        "'file':"}) +
                json_string(location.file_name()) +
                joined({",'line':", std::to_string(location.line()),
                        ",'duration_ns':0,", NO_FAILURES, NO_SKIP, NO_ARTIFACTS,
                        NO_CHECKS_AND_PAYLOAD, "]}]}"}));
}

TEST(ResultsTextTest, ResultHasItsDurationInNanoseconds) {
  TestResult result;
  result.duration_ms = 9;
  result.duration_ns = 1234567890123;
  expect_unit_result(
      result, {PASSED, "'file':'','line':0,'duration_ns':1234567890123,",
               NO_FAILURES, NO_SKIP, NO_ARTIFACTS, NO_CHECKS_AND_PAYLOAD});
}

TEST(ResultsTextTest, FailedResultHasItsFailuresInOrder) {
  TestResult result = with_status(TestStatus::FAILED);
  result.failures = {
      {.file = "C:\\a.cpp", .line = 12, .message = "one"},
      {.file = "b.cpp", .line = 4294967295, .fatal = true, .message = "two"}};
  expect_unit_result(
      result,
      {"'status':'failed',", NO_LOCATION_AND_DURATION,
       "'failures':[{'file':'C:\\\\a.cpp','line':12,'fatal':false,",
       "'message':'one'},{'file':'b.cpp','line':4294967295,'fatal':true,",
       "'message':'two'}],", NO_SKIP, NO_ARTIFACTS, NO_CHECKS_AND_PAYLOAD});
}

TEST(ResultsTextTest, SkippedResultHasItsReasonAndLocation) {
  TestResult result = with_status(TestStatus::SKIPPED);
  result.skip_reason = "why";
  result.skip_file = "s.cpp";
  result.skip_line = 8;
  expect_unit_result(
      result, {"'status':'skipped',", NO_LOCATION_AND_DURATION, NO_FAILURES,
               "'skip':{'reason':'why','file':'s.cpp','line':8},", NO_ARTIFACTS,
               NO_CHECKS_AND_PAYLOAD});
}

TEST(ResultsTextTest, SkipWithoutAReasonIsNotNull) {
  expect_unit_result(with_status(TestStatus::SKIPPED),
                     {"'status':'skipped',", NO_LOCATION_AND_DURATION,
                      NO_FAILURES, "'skip':{'reason':'','file':'','line':0},",
                      NO_ARTIFACTS, NO_CHECKS_AND_PAYLOAD});
}

TEST(ResultsTextTest, SkipOfAFailedResultIsNull) {
  TestResult result = with_status(TestStatus::FAILED);
  result.skip_reason = "why";
  expect_unit_result(
      result, {"'status':'failed',", NO_LOCATION_AND_DURATION, NO_FAILURES,
               NO_SKIP, NO_ARTIFACTS, NO_CHECKS_AND_PAYLOAD});
}

TEST(ResultsTextTest, StoredResultsOwnTheirTexts) {
  std::string suite = "S";
  std::string name = "N";
  std::string file = "f.cpp";
  std::string skip_file = "s.cpp";
  const TestCase test_case{
      .suite = suite, .name = name, .location = {}, .suite_hooks = {}};
  TestResult skipped = result_of(test_case);
  skipped.status = TestStatus::SKIPPED;
  skipped.failures = {{.file = file, .message = {}}};
  skipped.skip_file = skip_file;
  const StoredResult result = stored_result(skipped);
  const StoredFailure failure = stored_failure({.file = file, .message = {}});
  for (std::string* text : {&suite, &name, &file, &skip_file}) {
    std::ranges::fill(*text, 'x');
  }
  EXPECT_EQ(result.suite, "S");
  EXPECT_EQ(result.name, "N");
  EXPECT_EQ(result.failures.at(0).file, "f.cpp");
  EXPECT_EQ(result.skip.value_or(StoredSkip{}).file, "s.cpp");
  EXPECT_EQ(failure.file, "f.cpp");
}

TEST(ResultsTextTest, StoredFailureHasEachValue) {
  const StoredFailure failure = stored_failure(
      {.file = "f.cpp", .line = 4, .fatal = true, .message = "m"});
  EXPECT_EQ(failure.file, "f.cpp");
  EXPECT_EQ(failure.line, 4U);
  EXPECT_TRUE(failure.fatal);
  EXPECT_EQ(failure.message, "m");
}

TEST(ResultsTextTest, ArtifactsHavePathAndLabelInOrder) {
  TestResult result;
  result.artifacts = {{.path = "p1", .label = "l1"},
                      {.path = "p2", .label = "l2"}};
  expect_unit_result(
      result,
      {PASSED, NO_LOCATION_AND_DURATION, NO_FAILURES, NO_SKIP,
       "'artifacts':[{'path':'p1','label':'l1'},{'path':'p2','label':'l2'}],",
       NO_CHECKS_AND_PAYLOAD});
}

TEST(ResultsTextTest, ResultHasItsChecksBeforeThePayload) {
  TestResult result;
  result.checks = 7;
  result.succeeds = 2;
  expect_unit_result(result,
                     {PASSED, NO_LOCATION_AND_DURATION, NO_FAILURES, NO_SKIP,
                      NO_ARTIFACTS, "'checks':7,'succeeds':2,'payload':null}"});
}

TEST(ResultsTextTest, BenchPayloadHasEachFieldInOrder) {
  expect_payload(BENCH,
                 with_bench({.iterations = LARGEST_UNSIGNED,
                             .samples_ns = {3.5, 1, 2.25},
                             .median_ns = 2.25,
                             .low_ns = 1.5,
                             .high_ns = 3.25,
                             .min_ns = 1,
                             .max_ns = 3.5}),
                 "{'iterations':18446744073709551615,'median_ns':2.25,"
                 "'low_ns':1.5,'high_ns':3.25,'min_ns':1,'max_ns':3.5,"
                 "'samples_ns':[3.5,1,2.25],'baseline':null}");
}

TEST(ResultsTextTest, BenchNumbersThatAreNotFiniteAreNull) {
  constexpr double infinity = std::numeric_limits<double>::infinity();
  constexpr double nan = std::numeric_limits<double>::quiet_NaN();
  expect_payload(BENCH,
                 with_bench({.samples_ns = {nan, 1, -infinity},
                             .median_ns = nan,
                             .low_ns = infinity,
                             .high_ns = nan,
                             .min_ns = infinity,
                             .max_ns = nan,
                             .baseline_median_ns = infinity,
                             .change = nan,
                             .verdict = BenchVerdict::SAME}),
                 "{'iterations':0,'median_ns':null,'low_ns':null,"
                 "'high_ns':null,'min_ns':null,'max_ns':null,"
                 "'samples_ns':[null,1,null],'baseline':{'median_ns':null,"
                 "'change':null,'verdict':'same'}}");
}

TEST(ResultsTextTest, EachVerdictHasItsBaseline) {
  expect_baseline(BenchVerdict::NONE, "null");
  expect_baseline(BenchVerdict::NEW,
                  "{'median_ns':null,'change':null,'verdict':'new'}");
  expect_baseline(BenchVerdict::SAME,
                  "{'median_ns':11,'change':0.125,'verdict':'same'}");
  expect_baseline(BenchVerdict::FASTER,
                  "{'median_ns':11,'change':0.125,'verdict':'faster'}");
  expect_baseline(BenchVerdict::REGRESSION,
                  "{'median_ns':11,'change':0.125,'verdict':'regression'}");
}

TEST(ResultsTextTest, PropertyPayloadHasEachFieldInOrder) {
  expect_payload(
      PROPERTY_TEST,
      with_property({.cases = 100,
                     .discarded = 20,
                     .shrinks = 3,
                     .seed = LARGEST_UNSIGNED,
                     .counterexample = {{.name = "a", .text = "1"},
                                        {.name = "b", .text = "\"x\""}}}),
      "{'cases':100,'discarded':20,'shrinks':3,"
      "'seed':'18446744073709551615','counterexample':["
      "{'name':'a','text':'1'},{'name':'b','text':'\\'x\\''}]}");
}

TEST(ResultsTextTest, PropertyWithoutACounterexampleHasAnEmptyList) {
  expect_payload(PROPERTY_TEST, with_property({}), EMPTY_PROPERTY_PAYLOAD);
}

TEST(ResultsTextTest, KindChoosesThePayload) {
  TestResult both = with_bench({});
  both.property = PropertyResult{};
  expect_payload(BENCH, both, EMPTY_BENCH_PAYLOAD);
  expect_payload(PROPERTY_TEST, both, EMPTY_PROPERTY_PAYLOAD);
  for (const NamedKind& kind : KINDS_WITHOUT_A_PAYLOAD) {
    expect_payload(kind, both, "null");
    expect_payload(kind, with_bench({}), "null");
    expect_payload(kind, with_property({}), "null");
  }
}

TEST(ResultsTextTest, PayloadOfAnotherKindIsNull) {
  expect_payload(BENCH, with_property({}), "null");
  expect_payload(PROPERTY_TEST, with_bench({}), "null");
}

TEST(ResultsTextTest, ResultsOfAnIterationKeepTheirOrder) {
  const TestCase first{
      .suite = "S", .name = "A", .location = {}, .suite_hooks = {}};
  const TestCase second{
      .suite = "S", .name = "B", .location = {}, .suite_hooks = {}};
  const std::string after_name =
      joined({PASSED, NO_LOCATION_AND_DURATION, NO_FAILURES, NO_SKIP,
              NO_ARTIFACTS, NO_CHECKS_AND_PAYLOAD});
  EXPECT_EQ(text_of_results(std::vector{result_of(first), result_of(second)}),
            expected_results(joined(
                {"{'kind':'unit','suite':'S','name':'A',", after_name,
                 ",{'kind':'unit','suite':'S','name':'B',", after_name})));
}

}  // namespace
