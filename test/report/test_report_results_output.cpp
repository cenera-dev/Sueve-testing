#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <source_location>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "core/sueve_core_context_impl.hpp"
#include "core/sueve_core_entry_impl.hpp"
#include "core/sueve_core_ndebug.hpp"
#include "core/test_core_empty_registry.hpp"
#include "core/test_core_event_recorder.hpp"
#include "report/sueve_report_environment.hpp"
#include "report/sueve_report_results_output.hpp"
#include "report/sueve_report_results_reader.hpp"
#include "report/sueve_report_results_text.hpp"
#include "report/test_report_fake_file_system.hpp"
#include "sueve/sueve_core_context.hpp"
#include "sueve/sueve_core_entry.hpp"
#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_core_registry.hpp"
#include "sueve/sueve_core_run_config.hpp"
#include "sueve/sueve_core_test_case.hpp"
#include "sueve/sueve_host.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

using sueve::Kind;
using sueve::RunConfig;
using sueve::TestCase;
using sueve::detail::ndebug_of;
using sueve::detail::read_results;
using sueve::detail::RecordedResults;
using sueve::detail::ResultsError;
using sueve::detail::ResultsErrorKind;
using sueve::detail::ResultsReading;
using sueve::detail::RunPlace;
using sueve_test::FileHost;
using sueve_test::FileWrite;
using Lines = std::vector<std::string>;
using Tests = std::vector<TestCase>;

constexpr const char* FILE_PATH = "out/results.json";

constexpr const char* EMPTY_PATH_EVENT =
    "error The path of the results file is empty.";
constexpr const char* NO_FILE_SYSTEM_EVENT =
    "error The host has no file system for the results file.";
constexpr const char* START_ERROR_EVENT =
    "error Cannot write the results file 'out/results.json'. No test cases "
    "ran.";
constexpr const char* FINISH_ERROR_EVENT =
    "error Cannot write the results file 'out/results.json' after the run. Do "
    "not use the file.";
constexpr const char* DUPLICATE_EVENT =
    "error The test name 'A.1' is registered more than once.";
constexpr const char* INVALID_FILTER_EVENT =
    "error invalid value 'a-b-c' for the filter: expected a filter with at "
    "most one '-'";
constexpr const char* NO_TESTS_EVENT =
    "warning No tests registered. Check that the test sources are linked into "
    "this executable.";
constexpr const char* NO_MATCH_EVENT =
    "warning No tests matched the filter 'None.*'.";
constexpr const char* NO_BENCHMARKS_EVENT = "warning No benchmarks registered.";

void report(std::string_view message) {
  sueve::report_failure(std::source_location::current(), false,
                        std::string(message));
}

void pass() {}
void fail() { report("failed"); }
void must_not_run() { report("a test ran"); }

TestCase make_test(std::string_view suite, std::string_view name,
                   sueve::RunFn body, Kind kind = Kind::UNIT) {
  return {.kind = kind,
          .suite = suite,
          .name = name,
          .location = {},
          .run = body,
          .suite_hooks = {}};
}

Tests one_test(sueve::RunFn body = pass) { return {make_test("A", "1", body)}; }
Tests duplicate_tests() {
  return {make_test("A", "1", must_not_run), make_test("A", "1", must_not_run)};
}

RunConfig with_results(RunConfig config = {}) {
  config.results_path = FILE_PATH;
  return config;
}

RunConfig with_empty_path(RunConfig config = {}) {
  config.results_path = "";
  return config;
}

// The registry has only these test cases.
class RegisteredTests {
 public:
  explicit RegisteredTests(const Tests& tests) {
    for (const TestCase& test_case : tests) {
      sueve::register_test(test_case);
    }
  }

 private:
  sueve_test::EmptyRegistry _registry;
};

struct Run {
  int exit_code = -1;
  Lines events;
  std::vector<FileWrite> writes;
  std::string console;
};

Run run_on(FileHost& host, const Tests& tests, const RunConfig& config,
           sueve::Reporter* extra = nullptr,
           RunPlace place = RunPlace::OUTERMOST) {
  const RegisteredTests registered(tests);
  sueve_test::EventRecorder recorder;
  const std::array<sueve::Reporter*, 2> reporters{&recorder, extra};
  const int exit_code =
      sueve::detail::run_and_write_results(config, host, reporters, place);
  return {.exit_code = exit_code,
          .events = recorder.events(),
          .writes = host.files().writes(),
          .console = host.text()};
}

Run run(const Tests& tests, const RunConfig& config) {
  FileHost host;
  return run_on(host, tests, config);
}

Run run_with_failing_write(const Tests& tests, std::size_t number) {
  FileHost host;
  host.files().fail_write(number);
  return run_on(host, tests, with_results());
}

Run run_without_file_system(const Tests& tests, const RunConfig& config) {
  FileHost host;
  host.remove_file_system();
  return run_on(host, tests, config);
}

bool contains(std::string_view text, std::string_view part) {
  return text.find(part) != std::string_view::npos;
}

std::string_view last_bytes(const Run& result) {
  return result.writes.empty() ? std::string_view{}
                               : result.writes.back().bytes;
}

std::string last_event(const Run& result, std::size_t from_end = 1) {
  return from_end <= result.events.size()
             ? result.events[result.events.size() - from_end]
             : "no event";
}

// The expected part is written with single quotes.
void expect_json(std::string_view text, std::string part) {
  std::ranges::replace(part, '\'', '"');
  EXPECT_TRUE(contains(text, part)) << part << " is not in " << text;
}

void expect_complete_file(const Run& result, std::string_view exit_code) {
  EXPECT_EQ(result.writes.size(), 2U);
  expect_json(last_bytes(result),
              "'state':'complete','exit_code':" + std::string(exit_code) + ",");
  EXPECT_TRUE(last_bytes(result).ends_with("]}"));
  EXPECT_TRUE(std::holds_alternative<RecordedResults>(
      read_results(last_bytes(result))));
}

RecordedResults recorded_results(const Run& result) {
  const ResultsReading reading = read_results(last_bytes(result));
  const auto* const recorded = std::get_if<RecordedResults>(&reading);
  return recorded != nullptr ? *recorded : RecordedResults{};
}

void attach_bench() {
  sueve::detail::attach_bench_result({.iterations = 1,
                                      .samples_ns = {2, 3, 4},
                                      .median_ns = 3,
                                      .low_ns = 2,
                                      .high_ns = 4,
                                      .min_ns = 2,
                                      .max_ns = 4});
}

TEST(ResultsOutputTest, TheReaderFindsTheBenchmarkOfTheFile) {
  const RecordedResults recorded =
      recorded_results(run({make_test("A", "1", attach_bench, Kind::BENCH)},
                           with_results({.repeat = 2, .bench = true})));
  EXPECT_EQ(recorded.environment.pointer_bits,
            sueve::detail::build_environment(std::nullopt).pointer_bits);
  ASSERT_EQ(recorded.benches.size(), 1U);
  EXPECT_EQ(recorded.benches[0].suite, "A");
  EXPECT_EQ(recorded.benches[0].name, "1");
  EXPECT_EQ(recorded.benches[0].median_ns, std::optional<double>{3});
}

TEST(ResultsOutputTest, TheReaderSaysThatTheStartFileIsIncomplete) {
  const Run result = run(one_test(), with_results());
  ASSERT_FALSE(result.writes.empty());
  const ResultsReading reading = read_results(result.writes.front().bytes);
  const auto* const error = std::get_if<ResultsError>(&reading);
  ASSERT_NE(error, nullptr);
  EXPECT_EQ(error->kind, ResultsErrorKind::INCOMPLETE);
}

void expect_stop(const Run& result, const Lines& events) {
  EXPECT_EQ(result.exit_code, 2);
  EXPECT_EQ(result.events, events);
}

TEST(ResultsOutputTest, TheRunWritesTheStartFileAndThenTheCompleteFile) {
  const Run result = run(one_test(), with_results());
  EXPECT_EQ(result.exit_code, 0);
  ASSERT_EQ(result.writes.size(), 2U);
  EXPECT_EQ(result.writes[0].path, FILE_PATH);
  EXPECT_EQ(result.writes[0].bytes, sueve::detail::incomplete_results_text());
  EXPECT_EQ(result.writes[1].path, FILE_PATH);
  expect_complete_file(result, "0");
}

FileHost* observed_host = nullptr;
std::size_t observed_writes = 0;

void observe_writes() {
  observed_writes = observed_host->files().writes().size();
}

TEST(ResultsOutputTest, TheStartFileExistsWhenTheFirstTestRuns) {
  FileHost host;
  observed_host = &host;
  observed_writes = 0;
  run_on(host, one_test(observe_writes), with_results());
  observed_host = nullptr;
  EXPECT_EQ(observed_writes, 1U);
}

TEST(ResultsOutputTest, TheFileHasTheEnvironmentAndTheResultsOfTheRun) {
  const Run result =
      run({make_test("A", "1", fail)}, with_results({.filter = "A.*"}));
  const std::string compiler =
      sueve::detail::build_environment(std::nullopt).compiler;
  const std::string_view text = last_bytes(result);
  expect_json(text, "'compiler':'" + compiler + "'");
  expect_json(text, "'filter':'A.*'");
  expect_json(text, "'suite':'A','name':'1','status':'failed'");
  expect_json(text, "'message':'failed'");
}

TEST(ResultsOutputTest, AFailedRunHasItsExitCodeInTheFile) {
  const Run result = run(one_test(fail), with_results());
  EXPECT_EQ(result.exit_code, 1);
  expect_complete_file(result, "1");
}

class RunEndFailureReporter final : public sueve::Reporter {
 public:
  void on_run_end(const sueve::RunSummary& /*summary*/) override {
    report("in on_run_end");
  }
};

TEST(ResultsOutputTest, AFailureInTheRunEndIsInTheExitCodeOfTheFile) {
  FileHost host;
  RunEndFailureReporter reporter;
  const Run result = run_on(host, one_test(), with_results(), &reporter);
  EXPECT_EQ(result.exit_code, 1);
  expect_complete_file(result, "1");
  EXPECT_TRUE(contains(last_bytes(result), "in on_run_end"));
}

TEST(ResultsOutputTest, ARunWithoutAPathWritesNothing) {
  const Run result = run(one_test(), {});
  EXPECT_EQ(result.exit_code, 0);
  EXPECT_TRUE(result.writes.empty());
}

TEST(ResultsOutputTest, ARunWithoutAPathNeedsNoFileSystem) {
  EXPECT_EQ(run_without_file_system(one_test(), {}).exit_code, 0);
}

TEST(ResultsOutputTest, AListWritesNothing) {
  const Run result = run(one_test(), with_results({.list_tests = true}));
  EXPECT_EQ(result.exit_code, 0);
  EXPECT_TRUE(result.writes.empty());
  EXPECT_EQ(result.console, "A.1\n");
}

TEST(ResultsOutputTest, AListNeedsNoFileSystem) {
  const Run result =
      run_without_file_system(one_test(), with_results({.list_tests = true}));
  EXPECT_EQ(result.exit_code, 0);
  EXPECT_EQ(result.console, "A.1\n");
}

TEST(ResultsOutputTest, ANestedRunWritesNothing) {
  FileHost host;
  const Run result =
      run_on(host, one_test(), with_results(), nullptr, RunPlace::NESTED);
  EXPECT_EQ(result.exit_code, 0);
  EXPECT_TRUE(result.writes.empty());
}

FileHost* host_of_the_nested_run = nullptr;

// An outermost run writes the start of the file before its test cases.
TEST(ResultsOutputTarget, Runs) {
  ASSERT_NE(sueve::detail::current_run(), nullptr);
  if (host_of_the_nested_run != nullptr) {
    EXPECT_TRUE(host_of_the_nested_run->files().writes().empty());
  }
}

// This test case is in a run, so this run_all() is nested.
TEST(ResultsOutputTest, RunAllInATestCaseIsNested) {
  FileHost host;
  host_of_the_nested_run = &host;
  const int exit_code =
      sueve::run_all(with_results({.filter = "ResultsOutputTarget.*"}), host);
  host_of_the_nested_run = nullptr;
  EXPECT_EQ(exit_code, 0);
  EXPECT_TRUE(contains(host.text(), "[  PASSED  ] 1 test.\n")) << host.text();
  EXPECT_TRUE(host.files().writes().empty());
}

TEST(ResultsOutputTest, AnEmptyPathIsAnErrorAndNothingRuns) {
  const Run result = run(one_test(must_not_run), with_empty_path());
  expect_stop(result, {EMPTY_PATH_EVENT});
  EXPECT_TRUE(result.writes.empty());
  EXPECT_EQ(result.console, "The path of the results file is empty.\n");
}

TEST(ResultsOutputTest, AnEmptyPathIsAnErrorForAListAndForANestedRun) {
  const Run list = run(one_test(), with_empty_path({.list_tests = true}));
  expect_stop(list, {EMPTY_PATH_EVENT});
  EXPECT_EQ(list.console, "The path of the results file is empty.\n");
  FileHost host;
  expect_stop(run_on(host, one_test(must_not_run), with_empty_path(), nullptr,
                     RunPlace::NESTED),
              {EMPTY_PATH_EVENT});
}

TEST(ResultsOutputTest, AHostWithoutAFileSystemIsAnErrorAndNothingRuns) {
  const Run result =
      run_without_file_system(one_test(must_not_run), with_results());
  expect_stop(result, {NO_FILE_SYSTEM_EVENT});
  EXPECT_TRUE(result.writes.empty());
}

TEST(ResultsOutputTest, TheEmptyPathComesBeforeTheFileSystem) {
  expect_stop(run_without_file_system(one_test(), with_empty_path()),
              {EMPTY_PATH_EVENT});
}

TEST(ResultsOutputTest, AStartFileThatCannotBeWrittenStopsTheRun) {
  const Run result = run_with_failing_write(one_test(must_not_run), 1);
  expect_stop(result, {START_ERROR_EVENT});
  EXPECT_EQ(result.writes.size(), 1U);
}

TEST(ResultsOutputTest, ASetupErrorDoesNotHideARegistrationError) {
  expect_stop(run(duplicate_tests(), with_empty_path()),
              {EMPTY_PATH_EVENT, DUPLICATE_EVENT});
  expect_stop(run_without_file_system(duplicate_tests(), with_results()),
              {NO_FILE_SYSTEM_EVENT, DUPLICATE_EVENT});
  expect_stop(run_with_failing_write(duplicate_tests(), 1),
              {START_ERROR_EVENT, DUPLICATE_EVENT});
}

TEST(ResultsOutputTest, ASetupErrorDoesNotHideTheFilterOrTheSelection) {
  expect_stop(run(one_test(), with_empty_path({.filter = "a-b-c"})),
              {EMPTY_PATH_EVENT, INVALID_FILTER_EVENT});
  expect_stop(run({}, with_empty_path()), {EMPTY_PATH_EVENT, NO_TESTS_EVENT});
  expect_stop(run(one_test(), with_empty_path({.bench = true})),
              {EMPTY_PATH_EVENT, NO_BENCHMARKS_EVENT});
  expect_stop(run(one_test(), with_empty_path({.filter = "None.*"})),
              {EMPTY_PATH_EVENT, NO_MATCH_EVENT});
}

TEST(ResultsOutputTest, AListWithASetupErrorHasNoWarningAboutTheMatch) {
  expect_stop(run(one_test(),
                  with_empty_path({.filter = "None.*", .list_tests = true})),
              {EMPTY_PATH_EVENT});
}

TEST(ResultsOutputTest, AFileThatCannotBeCompletedChangesExitCodeZeroToOne) {
  const Run result = run_with_failing_write(one_test(), 2);
  EXPECT_EQ(result.exit_code, 1);
  EXPECT_EQ(last_event(result), FINISH_ERROR_EVENT);
  EXPECT_EQ(last_event(result, 2), "run_end 0");
  EXPECT_TRUE(result.console.ends_with("Do not use the file.\n"));
}

TEST(ResultsOutputTest, AFileThatCannotBeCompletedKeepsAnotherExitCode) {
  EXPECT_EQ(run_with_failing_write(one_test(fail), 2).exit_code, 1);
  EXPECT_EQ(run_with_failing_write(duplicate_tests(), 2).exit_code, 2);
  const Run no_tests = run_with_failing_write({}, 2);
  EXPECT_EQ(no_tests.exit_code, 3);
  EXPECT_EQ(no_tests.events, (Lines{NO_TESTS_EVENT, FINISH_ERROR_EVENT}));
}

TEST(ResultsOutputTest, ADiskThatIsFullAfterTheStartFileFailsTheRun) {
  FileHost host;
  host.files().set_disk_size(sueve::detail::incomplete_results_text().size());
  const Run result = run_on(host, one_test(), with_results());
  EXPECT_EQ(result.exit_code, 1);
  EXPECT_EQ(last_event(result), FINISH_ERROR_EVENT);
  EXPECT_EQ(result.writes.size(), 2U);
}

TEST(ResultsOutputTest, ADiskThatIsFullBeforeTheStartFileStopsTheRun) {
  FileHost host;
  host.files().set_disk_size(sueve::detail::incomplete_results_text().size() -
                             1);
  expect_stop(run_on(host, one_test(must_not_run), with_results()),
              {START_ERROR_EVENT});
}

TEST(ResultsOutputTest, AnEarlyStopWritesACompleteFileWithItsMessage) {
  const Run filter = run(one_test(), with_results({.filter = "a-b-c"}));
  expect_complete_file(filter, "2");
  EXPECT_TRUE(contains(last_bytes(filter), "invalid value 'a-b-c'"));
  const Run registration = run(duplicate_tests(), with_results());
  expect_complete_file(registration, "2");
  EXPECT_TRUE(contains(last_bytes(registration), "'A.1' is registered"));
  const Run no_tests = run({}, with_results());
  expect_complete_file(no_tests, "3");
  EXPECT_TRUE(contains(last_bytes(no_tests), "No tests registered."));
  const Run no_match = run(one_test(), with_results({.filter = "None.*"}));
  expect_complete_file(no_match, "0");
  EXPECT_TRUE(contains(last_bytes(no_match), "No tests matched"));
  expect_json(last_bytes(no_match), "'iterations':[]");
}

RunConfig* callers_config = nullptr;

void change_callers_path() { callers_config->results_path = "other.json"; }

TEST(ResultsOutputTest, ATestCannotChangeThePathOfTheRun) {
  RunConfig config = with_results();
  callers_config = &config;
  const Run result = run(one_test(change_callers_path), config);
  callers_config = nullptr;
  EXPECT_EQ(config.results_path.value_or(""), "other.json");
  ASSERT_EQ(result.writes.size(), 2U);
  EXPECT_EQ(result.writes[1].path, FILE_PATH);
}

// The console and the extra reporter each change the name of the test case when
// it ends. So the name in the file shows who came before the collector.
class RenamingSink final : public sueve::OutputSink {
 public:
  explicit RenamingSink(std::string& name) : _name(&name) {}

  void write(std::string_view text) override {
    if (contains(text, "OK ]")) {
      *_name = "c";
    }
  }

 private:
  std::string* _name;
};

class RenamingConsoleHost final : public sueve::Host {
 public:
  explicit RenamingConsoleHost(std::string& name) : _sink(name) {}

  sueve::OutputSink& output() override { return _sink; }
  sueve_test::FakeTimer& timer() override { return _timer; }
  sueve_test::FakeFileSystem* file_system() override { return &_files; }

 private:
  RenamingSink _sink;
  sueve_test::FakeTimer _timer;
  sueve_test::FakeFileSystem _files;
};

class RenamingReporter final : public sueve::Reporter {
 public:
  explicit RenamingReporter(std::string& name) : _name(&name) {}

  void on_test_end(const sueve::TestResult& /*result*/) override {
    *_name = "x";
  }

 private:
  std::string* _name;
};

TEST(ResultsOutputTest, TheCollectorIsAfterTheConsoleAndBeforeTheExtraOnes) {
  std::string name = "1";
  RenamingConsoleHost host(name);
  RenamingReporter reporter(name);
  const std::array<sueve::Reporter*, 1> reporters{&reporter};
  {
    const RegisteredTests registered({make_test("A", name, pass)});
    sueve::detail::run_and_write_results(with_results(), host, reporters,
                                         RunPlace::OUTERMOST);
  }
  EXPECT_EQ(name, "x");
  ASSERT_EQ(host.file_system()->writes().size(), 2U);
  expect_json(host.file_system()->writes()[1].bytes, "'suite':'A','name':'c'");
}

class ErrorFailureReporter final : public sueve::Reporter {
 public:
  void on_error(std::string_view /*text*/) override { report("in on_error"); }
};

Run nested_run;

void run_with_failing_reporter_and_finish() {
  FileHost host;
  host.files().fail_write(2);
  ErrorFailureReporter reporter;
  nested_run = run_on(host, one_test(), with_results(), &reporter);
}

TEST(ResultsOutputTest, AFailureDuringTheLastErrorIsARunLevelFailure) {
  nested_run = {};
  run(one_test(run_with_failing_reporter_and_finish), {});
  EXPECT_EQ(nested_run.exit_code, 1);
  EXPECT_EQ(last_event(nested_run, 2), FINISH_ERROR_EVENT);
  EXPECT_EQ(last_event(nested_run), "run_level_failure in on_error");
}

void register_property() {
  sueve::register_test(make_test("A", "1", pass, Kind::PROPERTY));
}

TEST(ResultsOutputTest, TheRunSeesTheTestsThatTheFileSystemRegisters) {
  FileHost host;
  host.set_on_file_system(register_property);
  const Run result = run_on(host, {}, with_results({.seed = 7}));
  EXPECT_EQ(result.exit_code, 0);
  EXPECT_TRUE(result.console.starts_with("Note: seed = 7\n")) << result.console;
}

void check_one() { EXPECT_EQ(1, 1); }

void skip() { sueve::report_skip(std::source_location::current(), "reason"); }

RunConfig strict_with_results(RunConfig config = {}) {
  config.strict = true;
  return with_results(std::move(config));
}

TEST(GateOfTheFileTest, ARunThatIsNotStrictHasNoGate) {
  expect_json(last_bytes(run(one_test(), with_results())), "'gate':null,");
}

TEST(GateOfTheFileTest, AGateThatPassedHasNoReasons) {
  const Run result = run(one_test(check_one), strict_with_results());
  expect_complete_file(result, "0");
  expect_json(last_bytes(result),
              "'gate':{'strict':true,'passed':true,'reasons':[]},");
}

TEST(GateOfTheFileTest, AGateThatFailedHasItsReasons) {
  const Run result = run({make_test("A", "1", check_one),
                          make_test("A", "2", pass), make_test("A", "3", skip)},
                         strict_with_results());
  expect_complete_file(result, "1");
  expect_json(last_bytes(result),
              "'gate':{'strict':true,'passed':false,'reasons':["
              "{'reason':'no_checks','suite':'A','name':'2'},"
              "{'reason':'skip_not_allowed','suite':'A','name':'3'}]},");
}

TEST(GateOfTheFileTest, AFailedTestAloneDoesNotFailTheGate) {
  const Run result = run(one_test(fail), strict_with_results());
  expect_complete_file(result, "1");
  expect_json(last_bytes(result),
              "'gate':{'strict':true,'passed':true,'reasons':[]},");
}

TEST(GateOfTheFileTest, TheGateOfAStopByFailFastDidNotPass) {
  const Run result = run({make_test("A", "1", fail), make_test("A", "2", pass)},
                         strict_with_results({.fail_fast = true}));
  expect_complete_file(result, "1");
  expect_json(last_bytes(result),
              "'gate':{'strict':true,'passed':false,'reasons':[]},");
}

TEST(GateOfTheFileTest, FailFastWithoutAFailureCompletesTheGate) {
  const Run result =
      run(one_test(check_one), strict_with_results({.fail_fast = true}));
  expect_complete_file(result, "0");
  expect_json(last_bytes(result),
              "'gate':{'strict':true,'passed':true,'reasons':[]},");
}

TEST(GateOfTheFileTest, ANoMatchIsAReasonWithoutNames) {
  const Run result =
      run(one_test(check_one), strict_with_results({.filter = "None.*"}));
  expect_complete_file(result, "1");
  expect_json(last_bytes(result),
              "'gate':{'strict':true,'passed':false,'reasons':["
              "{'reason':'no_match','suite':'','name':''}]},");
}

TEST(GateOfTheFileTest, TheGateOfAnEarlyStopDidNotPass) {
  const std::string gate =
      "'gate':{'strict':true,'passed':false,'reasons':[]},";
  const Run no_tests = run({}, strict_with_results());
  expect_complete_file(no_tests, "3");
  expect_json(last_bytes(no_tests), gate);
  const Run duplicate = run(duplicate_tests(), strict_with_results());
  expect_complete_file(duplicate, "2");
  expect_json(last_bytes(duplicate), gate);
  const Run setup_error =
      run(one_test(), strict_with_results({.allowed_skips_path = "none"}));
  expect_complete_file(setup_error, "2");
  expect_json(last_bytes(setup_error), gate);
}

TEST(GateOfTheFileTest, TheFileHasTheChecksOfTheTest) {
  const auto checks = [] {
    EXPECT_EQ(1, 1);
    SUCCEED();
  };
  expect_json(last_bytes(run(one_test(checks), with_results())),
              "'artifacts':[],'checks':2,'succeeds':1,'payload':null");
}

TEST(NdebugOfTest, IsEmptyWithoutABenchmark) {
  EXPECT_EQ(ndebug_of({}), std::nullopt);
  EXPECT_EQ(ndebug_of(one_test()), std::nullopt);
}

TestCase recorded_benchmark(std::string_view name, bool has_ndebug) {
  const TestCase benchmark =
      make_test("NdebugOfBench", name, pass, Kind::BENCH);
  sueve::detail::record_ndebug(benchmark, has_ndebug);
  return benchmark;
}

TEST(NdebugOfTest, IsTheStateOfTheBenchmarks) {
  const TestCase with = recorded_benchmark("With", true);
  const TestCase without = recorded_benchmark("Without", false);
  const TestCase unit = make_test("A", "1", pass);
  EXPECT_EQ(ndebug_of(Tests{with, unit}), std::optional{true});
  EXPECT_EQ(ndebug_of(Tests{unit, without}), std::optional{false});
}

TEST(NdebugOfTest, IsFalseWithOneBenchmarkWithoutNdebug) {
  const TestCase with = recorded_benchmark("With", true);
  const TestCase without = recorded_benchmark("Without", false);
  EXPECT_EQ(ndebug_of(Tests{with, without}), std::optional{false});
  EXPECT_EQ(ndebug_of(Tests{without, with}), std::optional{false});
}

void record_with_ndebug() { recorded_benchmark("Without", true); }

TEST(NdebugOfTest, TheFileHasTheStateFromBeforeTheRun) {
  const Tests tests{make_test("A", "1", record_with_ndebug),
                    recorded_benchmark("Without", false)};
  const Run result = run(tests, with_results({.filter = "A.*"}));
  EXPECT_EQ(ndebug_of(tests), std::optional{true});
  expect_json(last_bytes(result), "'ndebug':false");
}

TEST(NdebugOfTest, TheFileCountsTheBenchmarksThatTheFilterDoesNotSelect) {
  const Tests tests{make_test("A", "1", pass),
                    recorded_benchmark("Without", false)};
  expect_json(last_bytes(run(tests, with_results({.filter = "A.*"}))),
              "'ndebug':false");
  expect_json(last_bytes(run(one_test(), with_results())), "'ndebug':null");
}

}  // namespace
