#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "core/sueve_core_gate.hpp"
#include "report/sueve_report_json_reader.hpp"
#include "report/sueve_report_results.hpp"
#include "report/sueve_report_results_reader.hpp"
#include "report/sueve_report_results_text.hpp"
#include "report/test_report_json_fixed_text.hpp"
#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_core_test_case.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

using sueve::BenchResult;
using sueve::BenchVerdict;
using sueve::Kind;
using sueve::PropertyResult;
using sueve::TestStatus;
using sueve::detail::GateResult;
using sueve::detail::incomplete_results_text;
using sueve::detail::JsonError;
using sueve::detail::JsonErrorKind;
using sueve::detail::read_results;
using sueve::detail::RecordedBench;
using sueve::detail::RecordedResults;
using sueve::detail::results_text;
using sueve::detail::ResultsError;
using sueve::detail::ResultsErrorKind;
using sueve::detail::ResultsReading;
using sueve::detail::RunResults;
using sueve::detail::StoredResult;
using sueve::detail::StoredSkip;
using sueve_test::ExactText;
using sueve_test::with_double_quotes;

constexpr std::string_view SCHEMA = "'schema':'sueve-results/1'";
constexpr std::string_view STATE = "'state':'complete'";
constexpr std::string_view ENVIRONMENT =
    "'environment':{'compiler':'X 1','pointer_bits':64,'ndebug':true,"
    "'exceptions':false}";
constexpr std::string_view PAYLOAD =
    "'payload':{'median_ns':3,'low_ns':2,'high_ns':4,'min_ns':1,'max_ns':5}";
constexpr std::string_view RESULT =
    "{'kind':'bench','suite':'S','name':'N','status':'passed',"
    "'payload':{'median_ns':3,'low_ns':2,'high_ns':4,'min_ns':1,'max_ns':5}}";

ResultsReading read_exact(std::string_view text) {
  const ExactText exact{with_double_quotes(std::string{text})};
  return read_results(exact.view());
}

std::string with_iterations(std::string_view iterations) {
  return std::string{"{"}
      .append(SCHEMA)
      .append(",")
      .append(STATE)
      .append(",")
      .append(ENVIRONMENT)
      .append(",'iterations':")
      .append(iterations)
      .append("}");
}

std::string with_results(std::string_view results) {
  return with_iterations(
      std::string{"[{'results':["}.append(results).append("]}]"));
}

std::string replaced(std::string_view text, std::string_view old_part,
                     std::string_view new_part) {
  std::string result{text};
  const std::size_t position = result.find(old_part);
  if (position == std::string::npos) {
    ADD_FAILURE() << "not in the text: " << old_part;
    return result;
  }
  return result.replace(position, old_part.size(), new_part);
}

std::string complete_text() { return with_results(RESULT); }

RecordedResults recorded_bytes(std::string_view text) {
  const ResultsReading reading = read_results(text);
  const auto* const results = std::get_if<RecordedResults>(&reading);
  if (results == nullptr) {
    ADD_FAILURE() << "not read: " << text;
    return {};
  }
  return *results;
}

RecordedResults recorded(std::string_view text) {
  const ExactText exact{with_double_quotes(std::string{text})};
  return recorded_bytes(exact.view());
}

void expect_error(std::string_view text, ResultsErrorKind expected) {
  const ResultsReading reading = read_exact(text);
  const auto* const error = std::get_if<ResultsError>(&reading);
  ASSERT_NE(error, nullptr) << text;
  EXPECT_EQ(error->kind, expected) << text;
  EXPECT_FALSE(error->json.has_value()) << text;
}

void expect_invalid_json(std::string_view text, JsonErrorKind kind,
                         std::size_t offset) {
  const ResultsReading reading = read_exact(text);
  const auto* const error = std::get_if<ResultsError>(&reading);
  ASSERT_NE(error, nullptr) << text;
  EXPECT_EQ(error->kind, ResultsErrorKind::INVALID_JSON) << text;
  ASSERT_TRUE(error->json.has_value()) << text;
  const JsonError json = error->json.value_or(JsonError{});
  EXPECT_EQ(json.kind, kind) << text;
  EXPECT_EQ(json.offset, offset) << text;
}

void expect_damaged(std::string_view old_part, std::string_view new_part) {
  expect_error(replaced(complete_text(), old_part, new_part),
               ResultsErrorKind::DAMAGED);
}

void expect_needed(std::string_view field, std::string_view wrong_value,
                   std::string_view value) {
  const std::string key = std::string{"'"}.append(field).append("':");
  expect_damaged(key, std::string{"'x_"}.append(field).append("':"));
  expect_damaged(key + std::string{value}, key + std::string{wrong_value});
}

void expect_names(std::string_view text,
                  const std::vector<std::string>& expected) {
  std::vector<std::string> names;
  for (const RecordedBench& bench : recorded(text).benches) {
    names.push_back(bench.suite + "." + bench.name);
  }
  EXPECT_EQ(names, expected);
}

StoredResult bench_result(std::string name, TestStatus status,
                          std::optional<BenchResult> bench) {
  return {.kind = Kind::BENCH,
          .suite = "Suite",
          .name = std::move(name),
          .status = status,
          .file = "C:\\a \"b\"\xFF.cpp",
          .line = 7,
          .duration_ns = std::numeric_limits<std::int64_t>::max(),
          .failures = {{.file = "f", .message = "m\n"}},
          .skip = {},
          .artifacts = {{.path = "p", .label = "l"}},
          .bench = std::move(bench),
          .property = {}};
}

StoredResult unit_result(std::string name) {
  StoredResult result;
  result.suite = "Suite";
  result.name = std::move(name);
  return result;
}

BenchResult measured(double median) {
  return {.iterations = std::numeric_limits<std::uint64_t>::max(),
          .samples_ns = {1.5, 2.5},
          .median_ns = median,
          .low_ns = median / 3,
          .high_ns = median * 1.1,
          .min_ns = std::numeric_limits<double>::denorm_min(),
          .max_ns = std::numeric_limits<double>::max(),
          .baseline_median_ns = 11,
          .change = 0.5,
          .verdict = BenchVerdict::SAME};
}

void expect_measured(const RecordedBench& bench, double median) {
  const BenchResult expected = measured(median);
  EXPECT_EQ(bench.median_ns, expected.median_ns);
  EXPECT_EQ(bench.low_ns, expected.low_ns);
  EXPECT_EQ(bench.high_ns, expected.high_ns);
  EXPECT_EQ(bench.min_ns, expected.min_ns);
  EXPECT_EQ(bench.max_ns, expected.max_ns);
}

RecordedResults read_again(std::vector<StoredResult> results) {
  RunResults written;
  written.iterations.push_back({.results = std::move(results)});
  return recorded_bytes(results_text(written));
}

TEST(ResultsReaderTest, TextOfTheWriterIsReadAgain) {
  const RunResults written{
      .exit_code = 1,
      .environment = {.compiler = "GNU \"13\"",
                      .pointer_bits = 64,
                      .ndebug = false,
                      .exceptions = true},
      .run = {.filter = "*", .bench = true},
      .messages = {{.text = "w"}},
      .run_level_failures = {{.file = {}, .message = "r"}},
      .gate = GateResult{.reasons = {{.suite = "S", .name = "N"}}},
      .iterations = {
          {.number = 1,
           .results = {bench_result("Old", TestStatus::PASSED, measured(1))}},
          {.number = 2,
           .results = {
               bench_result("A", TestStatus::PASSED, measured(2.25)),
               bench_result("Failed", TestStatus::FAILED, measured(3)),
               bench_result("OnePass", TestStatus::PASSED, std::nullopt),
               unit_result("Unit"),
               bench_result("\xC3\xA9 \"\x01", TestStatus::PASSED,
                            measured(12345.678901234567))}}}};
  const RecordedResults results = recorded_bytes(results_text(written));
  EXPECT_EQ(results.environment.compiler, "GNU \"13\"");
  EXPECT_EQ(results.environment.pointer_bits, 64U);
  EXPECT_EQ(results.environment.ndebug, std::optional{false});
  EXPECT_TRUE(results.environment.exceptions);
  ASSERT_EQ(results.benches.size(), 2U);
  EXPECT_EQ(results.benches[0].suite, "Suite");
  EXPECT_EQ(results.benches[0].name, "A");
  expect_measured(results.benches[0], 2.25);
  EXPECT_EQ(results.benches[1].name, "\xC3\xA9 \"\x01");
  expect_measured(results.benches[1], 12345.678901234567);
}

// The bytes of a complete file. The writer before the strict mode wrote no
// checks and no gate.
std::string written_file(std::string_view checks, std::string_view gate) {
  return std::string{
      "{'schema':'sueve-results/1','state':'complete','exit_code':0,"
      "'environment':{'compiler':'X 1','pointer_bits':64,'ndebug':true,"
      "'exceptions':true},'run':{'filter':'*','repeat':1,'shuffle':false,"
      "'seed':'0','bench':true},'messages':[],'run_level_failures':[],"}
      .append(gate)
      .append(
          "'iterations':[{'number':1,'duration_ns':5,'results':[{'kind':"
          "'bench','suite':'S','name':'N','status':'passed','file':'f.cpp',"
          "'line':7,'duration_ns':4,'failures':[],'skip':null,'artifacts':[],")
      .append(checks)
      .append(
          "'payload':{'iterations':1,'median_ns':3,'low_ns':2,'high_ns':4,"
          "'min_ns':1,'max_ns':5,'samples_ns':[3],'baseline':null}}]}]}");
}

TEST(ResultsReaderTest, AFileFromBeforeTheStrictModeIsRead) {
  expect_names(written_file("", ""), {"S.N"});
}

TEST(ResultsReaderTest, TheChecksAndTheGateDoNotChangeWhatIsRead) {
  const std::string_view checks = "'checks':3,'succeeds':1,";
  expect_names(written_file(checks, "'gate':null,"), {"S.N"});
  expect_names(written_file(checks,
                            "'gate':{'strict':true,'passed':false,'reasons':["
                            "{'reason':'no_checks','suite':'S','name':'N'}]},"),
               {"S.N"});
}

TEST(ResultsReaderTest, NumbersThatAreNotFiniteAreReadAgainWithoutAValue) {
  constexpr double infinity = std::numeric_limits<double>::infinity();
  constexpr double nan = std::numeric_limits<double>::quiet_NaN();
  const RecordedResults results =
      read_again({bench_result("A", TestStatus::PASSED,
                               BenchResult{.samples_ns = {nan, infinity},
                                           .median_ns = nan,
                                           .low_ns = -infinity,
                                           .high_ns = infinity,
                                           .min_ns = nan,
                                           .max_ns = 5,
                                           .baseline_median_ns = nan,
                                           .change = infinity,
                                           .verdict = BenchVerdict::SAME})});
  EXPECT_FALSE(results.environment.ndebug.has_value());
  ASSERT_EQ(results.benches.size(), 1U);
  EXPECT_FALSE(results.benches[0].median_ns.has_value());
  EXPECT_FALSE(results.benches[0].low_ns.has_value());
  EXPECT_FALSE(results.benches[0].high_ns.has_value());
  EXPECT_FALSE(results.benches[0].min_ns.has_value());
  EXPECT_EQ(results.benches[0].max_ns, 5.0);
}

TEST(ResultsReaderTest, EachVerdictIsReadAgain) {
  for (const BenchVerdict verdict :
       {BenchVerdict::NONE, BenchVerdict::NEW, BenchVerdict::SAME,
        BenchVerdict::FASTER, BenchVerdict::REGRESSION}) {
    BenchResult bench = measured(2);
    bench.verdict = verdict;
    const RecordedResults results =
        read_again({bench_result("A", TestStatus::PASSED, bench)});
    ASSERT_EQ(results.benches.size(), 1U);
    expect_measured(results.benches[0], 2);
  }
}

TEST(ResultsReaderTest, PropertiesAndSkipsAreReadAgain) {
  StoredResult property = unit_result("Property");
  property.kind = Kind::PROPERTY;
  property.status = TestStatus::FAILED;
  property.property =
      PropertyResult{.cases = 100,
                     .seed = std::numeric_limits<std::uint64_t>::max(),
                     .counterexample = {{.name = "a", .text = "\"1\""}}};
  StoredResult skipped =
      bench_result("Skipped", TestStatus::SKIPPED, measured(1));
  skipped.skip = StoredSkip{.reason = "why\n", .file = "f", .line = 3};
  const RecordedResults results = read_again(
      {property, skipped, bench_result("A", TestStatus::PASSED, measured(2))});
  ASSERT_EQ(results.benches.size(), 1U);
  EXPECT_EQ(results.benches[0].name, "A");
}

TEST(ResultsReaderTest, EachNumberHasItsField) {
  const std::vector<RecordedBench> benches = recorded(complete_text()).benches;
  ASSERT_EQ(benches.size(), 1U);
  EXPECT_EQ(benches[0].suite, "S");
  EXPECT_EQ(benches[0].name, "N");
  EXPECT_EQ(benches[0].median_ns, 3.0);
  EXPECT_EQ(benches[0].low_ns, 2.0);
  EXPECT_EQ(benches[0].high_ns, 4.0);
  EXPECT_EQ(benches[0].min_ns, 1.0);
  EXPECT_EQ(benches[0].max_ns, 5.0);
}

TEST(ResultsReaderTest, TextThatIsNotJsonIsAnError) {
  expect_invalid_json("", JsonErrorKind::UNEXPECTED_END, 0);
  expect_invalid_json("PASSED", JsonErrorKind::UNEXPECTED_CHARACTER, 0);
  const std::string text = complete_text();
  expect_invalid_json(text + "x", JsonErrorKind::UNEXPECTED_CHARACTER,
                      text.size());
}

TEST(ResultsReaderTest, EqualFieldsAreAnError) {
  const std::string text = replaced(complete_text(), STATE,
                                    "'state':'incomplete','state':'complete'");
  expect_invalid_json(text, JsonErrorKind::DUPLICATE_KEY, text.size());
}

TEST(ResultsReaderTest, OtherSchemaIsAnError) {
  for (const std::string_view schema :
       {"'schema':'sueve-results/2'", "'schema':'sueve-results/10'",
        "'schema':'sueve-results/1 '", "'schema':'sueve-results/'",
        "'schema':'SUEVE-RESULTS/1'", "'schema':'other'", "'schema':1",
        "'schema':null", "'schema':['sueve-results/1']", "'schema_':''"}) {
    expect_error(replaced(complete_text(), SCHEMA, schema),
                 ResultsErrorKind::OTHER_SCHEMA);
  }
}

TEST(ResultsReaderTest, JsonThatIsNotAnObjectHasAnotherSchema) {
  for (const std::string_view text :
       {"null", "1", "'sueve-results/1'", "[]", "{}", "['schema',1]"}) {
    expect_error(text, ResultsErrorKind::OTHER_SCHEMA);
  }
}

TEST(ResultsReaderTest, IncompleteResultsAreAnError) {
  const ResultsReading reading = read_results(incomplete_results_text());
  const auto* const error = std::get_if<ResultsError>(&reading);
  ASSERT_NE(error, nullptr);
  EXPECT_EQ(error->kind, ResultsErrorKind::INCOMPLETE);
  expect_error(replaced(complete_text(), STATE, "'state':'incomplete'"),
               ResultsErrorKind::INCOMPLETE);
}

TEST(ResultsReaderTest, OtherSchemaComesBeforeTheState) {
  expect_error("{'schema':'sueve-results/2','state':'incomplete'}",
               ResultsErrorKind::OTHER_SCHEMA);
}

TEST(ResultsReaderTest, StateIsNeeded) {
  expect_needed("state", "'done'", "'complete'");
  expect_damaged(STATE, "'state':true");
  expect_damaged(STATE, "'state':null");
}

TEST(ResultsReaderTest, EachFieldOfTheEnvironmentIsNeeded) {
  expect_needed("environment", "1,'y':", "");
  expect_needed("compiler", "null", "'X 1'");
  expect_needed("pointer_bits", "'64'", "64");
  expect_needed("ndebug", "1", "true");
  expect_needed("exceptions", "null", "false");
}

TEST(ResultsReaderTest, EnvironmentIsAnObject) {
  expect_damaged(ENVIRONMENT, "'environment':null");
  expect_damaged(ENVIRONMENT, "'environment':[]");
}

TEST(ResultsReaderTest, PointerBitsAreAnInteger) {
  expect_damaged("'pointer_bits':64", "'pointer_bits':64.0");
  expect_damaged("'pointer_bits':64", "'pointer_bits':-64");
  expect_damaged("'pointer_bits':64", "'pointer_bits':99999999999999999999");
  expect_damaged("'pointer_bits':64", "'pointer_bits':null");
}

TEST(ResultsReaderTest, EnvironmentHasItsValues) {
  const RecordedResults results = recorded(complete_text());
  EXPECT_EQ(results.environment.compiler, "X 1");
  EXPECT_EQ(results.environment.pointer_bits, 64U);
  EXPECT_EQ(results.environment.ndebug, std::optional{true});
  EXPECT_FALSE(results.environment.exceptions);
}

TEST(ResultsReaderTest, NdebugCanBeNull) {
  const RecordedResults results =
      recorded(replaced(complete_text(), "'ndebug':true", "'ndebug':null"));
  EXPECT_FALSE(results.environment.ndebug.has_value());
}

TEST(ResultsReaderTest, EachFieldOfAMeasuredBenchmarkIsNeeded) {
  expect_needed("kind", "1", "'bench'");
  expect_needed("suite", "null", "'S'");
  expect_needed("name", "1", "'N'");
  expect_needed("status", "true", "'passed'");
  expect_needed("median_ns", "'3'", "3");
  expect_needed("low_ns", "true", "2");
  expect_needed("high_ns", "[4]", "4");
  expect_needed("min_ns", "{}", "1");
  expect_needed("max_ns", "'5'", "5");
}

TEST(ResultsReaderTest, NumberThatNoDoubleCanHoldIsAnError) {
  expect_damaged("'median_ns':3", "'median_ns':1e999");
}

TEST(ResultsReaderTest, NumberThatIsNullHasNoValue) {
  const std::vector<RecordedBench> benches =
      recorded(with_results(
                   "{'kind':'bench','suite':'S','name':'N','status':'passed',"
                   "'payload':{'median_ns':null,'low_ns':null,'high_ns':null,"
                   "'min_ns':null,'max_ns':null}}"))
          .benches;
  ASSERT_EQ(benches.size(), 1U);
  EXPECT_FALSE(benches[0].median_ns.has_value());
  EXPECT_FALSE(benches[0].low_ns.has_value());
  EXPECT_FALSE(benches[0].high_ns.has_value());
  EXPECT_FALSE(benches[0].min_ns.has_value());
  EXPECT_FALSE(benches[0].max_ns.has_value());
}

TEST(ResultsReaderTest, PayloadIsAnObjectOrNull) {
  expect_names(replaced(complete_text(), PAYLOAD, "'payload':null"), {});
  expect_damaged(PAYLOAD, "'x':null");
  for (const std::string_view value : {"1", "true", "'null'", "[]", "{}"}) {
    expect_damaged(PAYLOAD, std::string{"'payload':"}.append(value));
  }
}

TEST(ResultsReaderTest, OnlyBenchmarksThatPassedAreEntries) {
  for (const std::string_view kind :
       {"unit", "property", "chaos", "fuzz", "image", "Bench", "new", ""}) {
    expect_names(replaced(complete_text(), "'kind':'bench'",
                          std::string{"'kind':'"}.append(kind).append("'")),
                 {});
  }
  for (const std::string_view status : {"failed", "skipped"}) {
    expect_names(replaced(complete_text(), "'status':'passed'",
                          std::string{"'status':'"}.append(status).append("'")),
                 {});
  }
}

TEST(ResultsReaderTest, UnknownStatusIsAnErrorForEachKind) {
  for (const std::string_view kind : {"bench", "unit", "new"}) {
    const std::string text =
        replaced(complete_text(), "'kind':'bench'",
                 std::string{"'kind':'"}.append(kind).append("'"));
    for (const std::string_view status :
         {"Passed", "passed ", "pass", "FAILED", "Skipped", "new", ""}) {
      expect_error(
          replaced(text, "'status':'passed'",
                   std::string{"'status':'"}.append(status).append("'")),
          ResultsErrorKind::DAMAGED);
    }
  }
}

TEST(ResultsReaderTest, TimesInAWrongOrderAreAnError) {
  expect_damaged("'min_ns':1", "'min_ns':2.5");
  expect_damaged("'low_ns':2", "'low_ns':0.5");
  expect_damaged("'low_ns':2", "'low_ns':3.5");
  expect_damaged("'median_ns':3", "'median_ns':1.5");
  expect_damaged("'median_ns':3", "'median_ns':4.5");
  expect_damaged("'high_ns':4", "'high_ns':2.5");
  expect_damaged("'high_ns':4", "'high_ns':5.5");
  expect_damaged("'max_ns':5", "'max_ns':3.5");
}

TEST(ResultsReaderTest, NegativeTimesAreAnError) {
  expect_damaged("'min_ns':1", "'min_ns':-1");
  expect_damaged("'min_ns':1", "'min_ns':-4.9e-324");
  expect_damaged(PAYLOAD,
                 "'payload':{'median_ns':-3,'low_ns':-4,'high_ns':-2,"
                 "'min_ns':-5,'max_ns':-1}");
  expect_damaged(PAYLOAD,
                 "'payload':{'median_ns':null,'low_ns':null,'high_ns':null,"
                 "'min_ns':null,'max_ns':-1}");
}

TEST(ResultsReaderTest, EqualTimesAreAccepted) {
  std::string result{RESULT};
  for (const std::string_view number : {":3", ":2", ":4", ":1", ":5"}) {
    result = replaced(result, number, ":7");
  }
  expect_names(with_results(result), {"S.N"});
}

TEST(ResultsReaderTest, MedianOfZeroIsAnError) {
  for (const std::string_view zero : {"0", "-0", "0.0", "-0e5"}) {
    std::string result = replaced(RESULT, ":1", ":0");
    result = replaced(result, ":2", ":0");
    result = replaced(result, ":3", std::string{":"}.append(zero));
    expect_error(with_results(result), ResultsErrorKind::DAMAGED);
  }
}

TEST(ResultsReaderTest, OtherTimesCanBeZero) {
  for (const std::string_view zero : {":0", ":-0"}) {
    std::string result = replaced(RESULT, ":1", zero);
    expect_names(with_results(result), {"S.N"});
    result = replaced(result, ":2", zero);
    expect_names(with_results(result), {"S.N"});
    result = replaced(result, ":3", ":4.9e-324");
    expect_names(with_results(result), {"S.N"});
    result = replaced(result, ":4.9e-324", ":null");
    result = replaced(replaced(result, ":4", zero), ":5", zero);
    expect_names(with_results(result), {"S.N"});
  }
}

TEST(ResultsReaderTest, NullTimeHasNoOrder) {
  for (const std::string_view number : {":3", ":2", ":4", ":1", ":5"}) {
    const std::string result = replaced(RESULT, number, ":null");
    expect_names(with_results(result), {"S.N"});
  }
}

TEST(ResultsReaderTest, EntriesKeepTheirOrder) {
  const std::string second = replaced(RESULT, "'S'", "'R'");
  const std::string third = replaced(RESULT, "'N'", "'M'");
  expect_names(
      with_results(
          std::string{RESULT}.append(",").append(second).append(",").append(
              third)),
      {"S.N", "R.N", "S.M"});
}

TEST(ResultsReaderTest, NamesThatTheWriterMakesEqualAreRead) {
  const RecordedResults results =
      read_again({bench_result("\xE8", TestStatus::PASSED, measured(1)),
                  bench_result("\xE9", TestStatus::PASSED, measured(2))});
  ASSERT_EQ(results.benches.size(), 2U);
  EXPECT_EQ(results.benches[0].name, "\xEF\xBF\xBD");
  EXPECT_EQ(results.benches[1].name, "\xEF\xBF\xBD");
  expect_measured(results.benches[0], 1);
  expect_measured(results.benches[1], 2);
}

TEST(ResultsReaderTest, ResultThatIsNoEntryCanHaveTheNameOfAnEntry) {
  const std::string failed = replaced(RESULT, "'passed'", "'failed'");
  expect_names(with_results(std::string{RESULT}.append(",").append(failed)),
               {"S.N"});
}

TEST(ResultsReaderTest, OnlyTheLastIterationCounts) {
  const std::string last = replaced(RESULT, "'N'", "'Last'");
  expect_names(with_iterations(std::string{"[{'results':["}
                                   .append(RESULT)
                                   .append("]},{'results':[")
                                   .append(last)
                                   .append("]}]")),
               {"S.Last"});
  expect_names(
      with_iterations(std::string{"[{'results':["}.append(RESULT).append(
          "]},{'results':[]}]")),
      {});
}

TEST(ResultsReaderTest, IterationsCanBeEmpty) {
  expect_names(with_iterations("[]"), {});
  expect_names(with_iterations("[{'results':[]}]"), {});
}

TEST(ResultsReaderTest, IterationsAreAListOfObjectsWithResults) {
  for (const std::string_view iterations :
       {"null", "{}", "1", "[null]", "[[]]", "[{}]", "[{'results':null}]",
        "[{'results':{}}]", "[{'results':[null]}]", "[{'results':[[]]}]",
        "[{'results':[{}]}]"}) {
    expect_error(with_iterations(iterations), ResultsErrorKind::DAMAGED);
  }
  expect_damaged("'iterations'", "'iteration'");
}

TEST(ResultsReaderTest, UnknownFieldsAreAccepted) {
  std::string text = complete_text();
  for (const std::string_view part :
       {"'schema'", "'compiler'", "'results'", "'kind'", "'median_ns'"}) {
    text =
        replaced(text, part, std::string{"'new':[{'schema':1}],"}.append(part));
  }
  expect_names(text, {"S.N"});
}

TEST(ResultsReaderTest, OrderOfTheFieldsHasNoEffect) {
  expect_names(std::string{"{'iterations':[{'results':["}
                   .append(RESULT)
                   .append("]}],")
                   .append(ENVIRONMENT)
                   .append(",")
                   .append(STATE)
                   .append(",")
                   .append(SCHEMA)
                   .append("}"),
               {"S.N"});
}

TEST(ResultsReaderTest, EachPrefixOfATextIsAnError) {
  const std::string text = complete_text();
  for (std::size_t size = 0; size < text.size(); ++size) {
    expect_invalid_json(text.substr(0, size), JsonErrorKind::UNEXPECTED_END,
                        size);
  }
}

TEST(ResultsReaderTest, EachReplacedByteGivesAResult) {
  constexpr std::string_view bytes =
      "\"\\/{}[]:,0-9.eEu \n\x01\x7F\x80\xC3\xF0\xFF";
  const std::string text = complete_text();
  std::size_t errors = 0;
  for (std::size_t index = 0; index < text.size(); ++index) {
    for (const char byte : bytes) {
      std::string changed = text;
      changed[index] = byte;
      const ResultsReading reading = read_exact(changed);
      errors += std::holds_alternative<ResultsError>(reading) ? 1U : 0U;
    }
  }
  EXPECT_GT(errors, text.size() * bytes.size() / 2);
  EXPECT_LT(errors, text.size() * bytes.size());
}

}  // namespace
