#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#include "core/sueve_core_console_reporter.hpp"
#include "core/sueve_core_gate.hpp"
#include "core/test_core_fake_host.hpp"
#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_core_run_config.hpp"
#include "sueve/sueve_core_test_case.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

using sueve::ColorMode;
using sueve::Failure;
using sueve::LocationStyle;
using sueve::RunInfo;
using sueve::RunSummary;
using sueve::TestCase;
using sueve::TestResult;
using sueve::TestStatus;
using sueve::detail::ConsoleReporter;
using sueve::detail::GateReasonKind;
using sueve::detail::GateResult;
using sueve::detail::resolve_location_style;
using sueve::detail::use_color;

static_assert(std::is_same_v<std::underlying_type_t<sueve::detail::ConsoleTag>,
                             std::uint8_t>);
static_assert(
    std::is_same_v<std::underlying_type_t<sueve::detail::ConsoleColor>,
                   std::uint8_t>);

constexpr TestCase test_case_of(std::string_view suite, std::string_view name) {
  return {.suite = suite, .name = name, .location = {}, .suite_hooks = {}};
}

constexpr TestCase ADD = test_case_of("Math", "Add");
constexpr TestCase NORMALIZE = test_case_of("Math", "Normalize");
constexpr TestCase PBR = test_case_of("Render", "Pbr");

TestResult result_of(const TestCase& test_case,
                     TestStatus status = TestStatus::PASSED) {
  TestResult result;
  result.test_case = &test_case;
  result.status = status;
  return result;
}

Failure failure_without_file(std::string message) {
  return {.file = {}, .message = std::move(message)};
}

constexpr std::int64_t MAX_DURATION = std::numeric_limits<std::int64_t>::max();
constexpr std::uint_least32_t MAX_LINE = 4294967295U;

class Console {
 public:
  explicit Console(bool color, LocationStyle style = LocationStyle::GCC)
      : _reporter(_sink, color, style) {}
  Console(const Console&) = delete;
  Console& operator=(const Console&) = delete;

  sueve_test::FakeSink& sink() { return _sink; }
  ConsoleReporter& reporter() { return _reporter; }
  const std::string& text() const { return _sink.text(); }
  bool has_flushed_text() const {
    return !text().empty() && _sink.flushed_text() == text();
  }

 private:
  sueve_test::FakeSink _sink;
  ConsoleReporter _reporter;
};

std::string failure_text(LocationStyle style, const Failure& failure) {
  Console console(false, style);
  console.reporter().on_assertion_failed(ADD, failure);
  return console.text();
}

std::string run_level_failure_text(LocationStyle style,
                                   const Failure& failure) {
  Console console(false, style);
  console.reporter().on_run_level_failure(failure);
  return console.text();
}

std::string test_end_text(LocationStyle style, const TestResult& result) {
  Console console(false, style);
  console.reporter().on_test_end(result);
  return console.text();
}

std::string run_start_text(const RunInfo& info) {
  Console console(false);
  console.reporter().on_run_start(info);
  return console.text();
}

RunInfo counts(std::size_t test_count, std::size_t suite_count) {
  return {.test_count = test_count, .suite_count = suite_count, .filter = {}};
}

std::string iteration_start_text(int iteration, const RunInfo& info) {
  Console console(false);
  console.reporter().on_iteration_start(iteration, info);
  return console.text();
}

std::string suite_start_text(std::size_t test_count) {
  Console console(false);
  console.reporter().on_suite_start({.name = "Math", .test_count = test_count});
  return console.text();
}

std::string suite_end_text(std::size_t test_count, std::int64_t duration_ms) {
  Console console(false);
  console.reporter().on_suite_end(
      {.name = "Math", .test_count = test_count, .duration_ms = duration_ms});
  return console.text();
}

std::string iteration_end_text(const RunSummary& summary) {
  Console console(false);
  console.reporter().on_iteration_end(1, summary);
  return console.text();
}

RunSummary passed_summary(std::size_t test_count, std::size_t suite_count) {
  return {.test_count = test_count,
          .suite_count = suite_count,
          .passed = test_count,
          .failed = {},
          .skipped = {}};
}

RunSummary summary_with_failures(std::size_t count) {
  return {.test_count = count,
          .suite_count = 1,
          .failed = std::vector<const TestCase*>(count, &ADD),
          .skipped = {}};
}

std::string text_after_last_blank_line(std::size_t failure_count) {
  const std::string text =
      iteration_end_text(summary_with_failures(failure_count));
  const std::size_t blank_line = text.rfind("\n\n");
  return blank_line == std::string::npos ? text : text.substr(blank_line + 2);
}

Failure sample_failure() {
  return {.file = "src/math_test.cpp",
          .line = 42,
          .message =
              "Expected equality of these values:\n"
              "  length(v)\n"
              "    Which is: 1.0001\n"
              "  1.0f\n"
              "    Which is: 1\n"
              "after normalize"};
}

TestResult sample_skip() {
  TestResult result = result_of(PBR, TestStatus::SKIPPED);
  result.skip_reason = "no GPU";
  result.skip_file = "src/render_test.cpp";
  result.skip_line = 10;
  result.duration_ms = 5;
  return result;
}

RunSummary sample_summary() {
  return {.test_count = 3,
          .suite_count = 2,
          .passed = 1,
          .failed = {&NORMALIZE},
          .skipped = {&PBR},
          .duration_ms = 9,
          .exit_code = 1};
}

void send_math_suite(ConsoleReporter& reporter) {
  reporter.on_suite_start({.name = "Math", .test_count = 2});
  reporter.on_test_start(ADD);
  reporter.on_test_end(result_of(ADD));
  reporter.on_test_start(NORMALIZE);
  reporter.on_assertion_failed(NORMALIZE, sample_failure());
  TestResult failed = result_of(NORMALIZE, TestStatus::FAILED);
  failed.failures = {sample_failure()};
  failed.duration_ms = 1;
  reporter.on_test_end(failed);
  reporter.on_suite_end({.name = "Math", .test_count = 2, .duration_ms = 3});
}

void send_render_suite(ConsoleReporter& reporter) {
  reporter.on_suite_start({.name = "Render", .test_count = 1});
  reporter.on_test_start(PBR);
  reporter.on_test_end(sample_skip());
  reporter.on_suite_end({.name = "Render", .test_count = 1, .duration_ms = 5});
}

std::string sample_run_text(bool color, LocationStyle style) {
  Console console(color, style);
  ConsoleReporter& reporter = console.reporter();
  const RunInfo info{.test_count = 3,
                     .suite_count = 2,
                     .shuffle = true,
                     .seed = 12345,
                     .filter = "Math.*:Render.*"};
  reporter.on_run_start(info);
  reporter.on_iteration_start(1, info);
  send_math_suite(reporter);
  send_render_suite(reporter);
  reporter.on_iteration_end(1, sample_summary());
  reporter.on_run_end(sample_summary());
  return console.text();
}

struct SampleLocations {
  std::string failure;
  std::string skip;
};

SampleLocations msvc_locations() {
  return {.failure = "src/math_test.cpp(42)",
          .skip = "src/render_test.cpp(10)"};
}

SampleLocations gcc_locations() {
  return {.failure = "src/math_test.cpp:42", .skip = "src/render_test.cpp:10"};
}

std::string plain_sample(const SampleLocations& locations) {
  return "Note: filter = Math.*:Render.*\n"
         "Note: shuffle seed = 12345\n"
         "[==========] Running 3 tests from 2 test suites.\n"
         "[----------] 2 tests from Math\n"
         "[ RUN      ] Math.Add\n"
         "[       OK ] Math.Add (0 ms)\n"
         "[ RUN      ] Math.Normalize\n" +
         locations.failure +
         ": error: Expected equality of these values:\n"
         "  length(v)\n"
         "    Which is: 1.0001\n"
         "  1.0f\n"
         "    Which is: 1\n"
         "after normalize\n"
         "[  FAILED  ] Math.Normalize (1 ms)\n"
         "[----------] 2 tests from Math (3 ms total)\n"
         "\n"
         "[----------] 1 test from Render\n"
         "[ RUN      ] Render.Pbr\n" +
         locations.skip +
         ": Skipped\n"
         "no GPU\n"
         "[  SKIPPED ] Render.Pbr (5 ms)\n"
         "[----------] 1 test from Render (5 ms total)\n"
         "\n"
         "[==========] 3 tests from 2 test suites ran. (9 ms total)\n"
         "[  PASSED  ] 1 test.\n"
         "[  SKIPPED ] 1 test, listed below:\n"
         "[  SKIPPED ] Render.Pbr\n"
         "[  FAILED  ] 1 test, listed below:\n"
         "[  FAILED  ] Math.Normalize\n"
         "\n"
         " 1 FAILED TEST\n";
}

std::string colored_sample(const SampleLocations& locations) {
  return "Note: filter = Math.*:Render.*\n"
         "Note: shuffle seed = 12345\n"
         "\x1b[32m[==========]\x1b[0m Running 3 tests from 2 test suites.\n"
         "\x1b[32m[----------]\x1b[0m 2 tests from Math\n"
         "\x1b[32m[ RUN      ]\x1b[0m Math.Add\n"
         "\x1b[32m[       OK ]\x1b[0m Math.Add (0 ms)\n"
         "\x1b[32m[ RUN      ]\x1b[0m Math.Normalize\n" +
         locations.failure +
         ": error: Expected equality of these values:\n"
         "  length(v)\n"
         "    Which is: 1.0001\n"
         "  1.0f\n"
         "    Which is: 1\n"
         "after normalize\n"
         "\x1b[31m[  FAILED  ]\x1b[0m Math.Normalize (1 ms)\n"
         "\x1b[32m[----------]\x1b[0m 2 tests from Math (3 ms total)\n"
         "\n"
         "\x1b[32m[----------]\x1b[0m 1 test from Render\n"
         "\x1b[32m[ RUN      ]\x1b[0m Render.Pbr\n" +
         locations.skip +
         ": Skipped\n"
         "no GPU\n"
         "\x1b[33m[  SKIPPED ]\x1b[0m Render.Pbr (5 ms)\n"
         "\x1b[32m[----------]\x1b[0m 1 test from Render (5 ms total)\n"
         "\n"
         "\x1b[32m[==========]\x1b[0m 3 tests from 2 test suites ran. "
         "(9 ms total)\n"
         "\x1b[32m[  PASSED  ]\x1b[0m 1 test.\n"
         "\x1b[33m[  SKIPPED ]\x1b[0m 1 test, listed below:\n"
         "\x1b[33m[  SKIPPED ]\x1b[0m Render.Pbr\n"
         "\x1b[31m[  FAILED  ]\x1b[0m 1 test, listed below:\n"
         "\x1b[31m[  FAILED  ]\x1b[0m Math.Normalize\n"
         "\n"
         "\x1b[31m 1 FAILED TEST\x1b[0m\n";
}

TEST(UseColorTest, AlwaysAndNeverIgnoreTheSink) {
  EXPECT_TRUE(use_color(ColorMode::ALWAYS, false));
  EXPECT_TRUE(use_color(ColorMode::ALWAYS, true));
  EXPECT_FALSE(use_color(ColorMode::NEVER, false));
  EXPECT_FALSE(use_color(ColorMode::NEVER, true));
}

TEST(UseColorTest, AutoFollowsTheSink) {
  EXPECT_TRUE(use_color(ColorMode::AUTO, true));
  EXPECT_FALSE(use_color(ColorMode::AUTO, false));
}

TEST(ResolveLocationStyleTest, AutoGivesTheHostDefault) {
  EXPECT_EQ(resolve_location_style(LocationStyle::AUTO, LocationStyle::MSVC),
            LocationStyle::MSVC);
  EXPECT_EQ(resolve_location_style(LocationStyle::AUTO, LocationStyle::GCC),
            LocationStyle::GCC);
}

TEST(ResolveLocationStyleTest, ARequestedStyleWins) {
  EXPECT_EQ(resolve_location_style(LocationStyle::GCC, LocationStyle::MSVC),
            LocationStyle::GCC);
  EXPECT_EQ(resolve_location_style(LocationStyle::MSVC, LocationStyle::GCC),
            LocationStyle::MSVC);
}

TEST(ConsoleLayoutTest, WithoutColor) {
  EXPECT_EQ(sample_run_text(false, LocationStyle::MSVC),
            plain_sample(msvc_locations()));
  EXPECT_EQ(sample_run_text(false, LocationStyle::GCC),
            plain_sample(gcc_locations()));
}

TEST(ConsoleLayoutTest, WithColor) {
  EXPECT_EQ(sample_run_text(true, LocationStyle::MSVC),
            colored_sample(msvc_locations()));
  EXPECT_EQ(sample_run_text(true, LocationStyle::GCC),
            colored_sample(gcc_locations()));
}

TEST(ConsoleLayoutTest, WritesNothingOnConstruction) {
  EXPECT_EQ(Console(true).text(), "");
}

TEST(ConsoleNoteTest, FilterNoteAppearsOnlyForAnotherFilterThanAll) {
  EXPECT_EQ(run_start_text({.filter = "*"}), "");
  EXPECT_EQ(run_start_text({.filter = ""}), "");
  EXPECT_EQ(run_start_text({.filter = "**"}), "Note: filter = **\n");
  EXPECT_EQ(run_start_text({.filter = "Math.*"}), "Note: filter = Math.*\n");
}

TEST(ConsoleNoteTest, SeedNoteAppearsOnlyWithShuffle) {
  EXPECT_EQ(run_start_text({.seed = 7, .filter = "*"}), "");
  EXPECT_EQ(run_start_text({.shuffle = true, .seed = 0, .filter = "*"}),
            "Note: shuffle seed = 0\n");
  EXPECT_EQ(run_start_text({.shuffle = true,
                            .seed = std::numeric_limits<std::uint64_t>::max(),
                            .filter = "*"}),
            "Note: shuffle seed = 18446744073709551615\n");
}

std::string property_run_start_text(const RunInfo& info) {
  sueve_test::FakeSink sink;
  ConsoleReporter reporter(sink, false, LocationStyle::GCC,
                           sueve::detail::SeedNote::ALWAYS);
  reporter.on_run_start(info);
  return sink.text();
}

TEST(ConsoleNoteTest, APropertyRunPrintsItsSeedAfterTheFilter) {
  EXPECT_EQ(property_run_start_text({.seed = 7, .filter = "*"}),
            "Note: seed = 7\n");
  EXPECT_EQ(property_run_start_text({.seed = 7, .filter = "Math.*"}),
            "Note: filter = Math.*\nNote: seed = 7\n");
  EXPECT_EQ(
      property_run_start_text(
          {.seed = std::numeric_limits<std::uint64_t>::max(), .filter = "*"}),
      "Note: seed = 18446744073709551615\n");
}

TEST(ConsoleNoteTest, AShuffledPropertyRunPrintsOnlyTheShuffleSeed) {
  EXPECT_EQ(
      property_run_start_text({.shuffle = true, .seed = 7, .filter = "*"}),
      "Note: shuffle seed = 7\n");
}

TEST(ConsoleNoteTest, ARepeatedRunKeepsBothNotes) {
  EXPECT_EQ(run_start_text(
                {.repeat = 2, .shuffle = true, .seed = 7, .filter = "Math.*"}),
            "Note: filter = Math.*\nNote: shuffle seed = 7\n");
}

TEST(ConsoleRunHeaderTest, CountsAreSingularOnlyForOne) {
  EXPECT_EQ(iteration_start_text(1, counts(0, 0)),
            "[==========] Running 0 tests from 0 test suites.\n");
  EXPECT_EQ(iteration_start_text(1, counts(1, 1)),
            "[==========] Running 1 test from 1 test suite.\n");
  EXPECT_EQ(iteration_start_text(1, counts(2, 1)),
            "[==========] Running 2 tests from 1 test suite.\n");
  EXPECT_EQ(iteration_start_text(1, counts(11, 2)),
            "[==========] Running 11 tests from 2 test suites.\n");
}

TEST(ConsoleRunHeaderTest, BannerStartsEachIterationFromTheSecond) {
  const RunInfo info{.test_count = 1,
                     .suite_count = 1,
                     .repeat = 2,
                     .shuffle = true,
                     .seed = 7,
                     .filter = "Math.*"};
  const std::string header = "[==========] Running 1 test from 1 test suite.\n";
  EXPECT_EQ(iteration_start_text(1, info), header);
  EXPECT_EQ(iteration_start_text(2, info),
            "\nRepeating all tests (iteration 2) . . .\n\n" + header);
  EXPECT_EQ(iteration_start_text(12, info),
            "\nRepeating all tests (iteration 12) . . .\n\n" + header);
}

TEST(ConsoleSuiteTest, StartLineCounts) {
  EXPECT_EQ(suite_start_text(0), "[----------] 0 tests from Math\n");
  EXPECT_EQ(suite_start_text(1), "[----------] 1 test from Math\n");
  EXPECT_EQ(suite_start_text(2), "[----------] 2 tests from Math\n");
}

TEST(ConsoleSuiteTest, EndLineHasCountsDurationAndABlankLine) {
  EXPECT_EQ(suite_end_text(1, 0),
            "[----------] 1 test from Math (0 ms total)\n\n");
  EXPECT_EQ(suite_end_text(2, MAX_DURATION),
            "[----------] 2 tests from Math (9223372036854775807 ms total)"
            "\n\n");
}

TEST(ConsoleFailureTest, LocationStyles) {
  const Failure failure{.file = "a.cpp", .line = MAX_LINE, .message = "text"};
  EXPECT_EQ(failure_text(LocationStyle::MSVC, failure),
            "a.cpp(4294967295): error: text\n");
  EXPECT_EQ(failure_text(LocationStyle::GCC, failure),
            "a.cpp:4294967295: error: text\n");
  EXPECT_EQ(failure_text(LocationStyle::AUTO, failure),
            "a.cpp:4294967295: error: text\n");
}

TEST(ConsoleFailureTest, WithoutAFilePrintsUnknownFile) {
  const Failure failure{.file = {}, .line = 3, .message = "text"};
  EXPECT_EQ(failure_text(LocationStyle::MSVC, failure),
            "unknown file: error: text\n");
  EXPECT_EQ(failure_text(LocationStyle::GCC, failure),
            "unknown file: error: text\n");
}

TEST(ConsoleFailureTest, ALineOfZeroKeepsTheFile) {
  const Failure failure{.file = "a.cpp", .message = "text"};
  EXPECT_EQ(failure_text(LocationStyle::MSVC, failure),
            "a.cpp(0): error: text\n");
  EXPECT_EQ(failure_text(LocationStyle::GCC, failure),
            "a.cpp:0: error: text\n");
}

TEST(ConsoleFailureTest, AnEmptyMessageKeepsTheLine) {
  EXPECT_EQ(failure_text(LocationStyle::GCC,
                         {.file = "a.cpp", .line = 3, .message = {}}),
            "a.cpp:3: error: \n");
}

TEST(ConsoleFailureTest, AFatalFailurePrintsTheSameLine) {
  const Failure failure{
      .file = "a.cpp", .line = 3, .fatal = true, .message = "text"};
  EXPECT_EQ(failure_text(LocationStyle::GCC, failure),
            "a.cpp:3: error: text\n");
}

TEST(ConsoleFailureTest, MessageIsWrittenAsItIs) {
  const std::string message = "\xC3\xA9%s\x1b[32m\n\n  last";
  EXPECT_EQ(failure_text(LocationStyle::GCC,
                         {.file = "a.cpp", .line = 3, .message = message}),
            "a.cpp:3: error: " + message + "\n");
}

TEST(ConsoleFailureTest, AMessageCanHaveANullCharacter) {
  using std::string_view_literals::operator""sv;
  EXPECT_EQ(failure_text(
                LocationStyle::GCC,
                {.file = "a.cpp", .line = 3, .message = std::string("a\0b"sv)}),
            "a.cpp:3: error: a\0b\n"sv);
}

TEST(ConsoleFailureTest, ARunLevelFailurePrintsAFailureLine) {
  const Failure failure{.file = "a.cpp", .line = 3, .message = "text"};
  EXPECT_EQ(run_level_failure_text(LocationStyle::MSVC, failure),
            "a.cpp(3): error: text\n");
  EXPECT_EQ(run_level_failure_text(LocationStyle::GCC, failure),
            "a.cpp:3: error: text\n");
  EXPECT_EQ(
      run_level_failure_text(LocationStyle::GCC, failure_without_file("text")),
      "unknown file: error: text\n");
  const Failure fatal{
      .file = "a.cpp", .line = 3, .fatal = true, .message = "text"};
  EXPECT_EQ(run_level_failure_text(LocationStyle::GCC, fatal),
            "a.cpp:3: error: text\n");
}

TEST(ConsoleTestLineTest, StartPrintsTheRunLine) {
  Console console(false);
  console.reporter().on_test_start(ADD);
  EXPECT_EQ(console.text(), "[ RUN      ] Math.Add\n");
}

TEST(ConsoleTestLineTest, APassedTestPrintsOk) {
  TestResult result = result_of(ADD);
  result.duration_ms = MAX_DURATION;
  EXPECT_EQ(test_end_text(LocationStyle::GCC, result),
            "[       OK ] Math.Add (9223372036854775807 ms)\n");
}

TEST(ConsoleTestLineTest, AFailedTestDoesNotRepeatTheFailures) {
  TestResult result = result_of(ADD, TestStatus::FAILED);
  result.failures = {sample_failure()};
  EXPECT_EQ(test_end_text(LocationStyle::GCC, result),
            "[  FAILED  ] Math.Add (0 ms)\n");
}

TEST(ConsoleTestLineTest, AFailedTestWithASkipReasonPrintsNoSkip) {
  TestResult result = sample_skip();
  result.status = TestStatus::FAILED;
  EXPECT_EQ(test_end_text(LocationStyle::GCC, result),
            "[  FAILED  ] Render.Pbr (5 ms)\n");
}

TEST(ConsoleTestLineTest, ASkippedTestPrintsTheSkipFirst) {
  EXPECT_EQ(test_end_text(LocationStyle::MSVC, sample_skip()),
            "src/render_test.cpp(10): Skipped\nno GPU\n"
            "[  SKIPPED ] Render.Pbr (5 ms)\n");
  EXPECT_EQ(test_end_text(LocationStyle::GCC, sample_skip()),
            "src/render_test.cpp:10: Skipped\nno GPU\n"
            "[  SKIPPED ] Render.Pbr (5 ms)\n");
}

TEST(ConsoleTestLineTest, ASkipWithoutALocationPrintsUnknownFile) {
  TestResult result = result_of(PBR, TestStatus::SKIPPED);
  result.skip_reason = "fail-fast";
  EXPECT_EQ(test_end_text(LocationStyle::MSVC, result),
            "unknown file: Skipped\nfail-fast\n"
            "[  SKIPPED ] Render.Pbr (0 ms)\n");
  EXPECT_EQ(test_end_text(LocationStyle::GCC, result),
            "unknown file: Skipped\nfail-fast\n"
            "[  SKIPPED ] Render.Pbr (0 ms)\n");
}

TEST(ConsoleTestLineTest, ASkipLineOfZeroKeepsTheFile) {
  TestResult result = sample_skip();
  result.skip_line = 0;
  EXPECT_TRUE(test_end_text(LocationStyle::GCC, result)
                  .starts_with("src/render_test.cpp:0: Skipped\n"));
}

TEST(ConsoleTestLineTest, ASkipLineCanHaveAllDigits) {
  TestResult result = sample_skip();
  result.skip_line = MAX_LINE;
  EXPECT_TRUE(test_end_text(LocationStyle::GCC, result)
                  .starts_with("src/render_test.cpp:4294967295: Skipped\n"));
}

TEST(ConsoleTestLineTest, ASkipReasonCanHaveSeveralLines) {
  TestResult result = sample_skip();
  result.skip_reason = "no GPU\n\n  driver 7\n";
  EXPECT_EQ(test_end_text(LocationStyle::GCC, result),
            "src/render_test.cpp:10: Skipped\nno GPU\n\n  driver 7\n\n"
            "[  SKIPPED ] Render.Pbr (5 ms)\n");
}

TEST(ConsoleTestLineTest, AnEmptySkipReasonKeepsItsLine) {
  EXPECT_EQ(
      test_end_text(LocationStyle::GCC, result_of(PBR, TestStatus::SKIPPED)),
      "unknown file: Skipped\n\n[  SKIPPED ] Render.Pbr (0 ms)\n");
}

std::string bench_text(const sueve::BenchResult& result) {
  Console console(false);
  console.reporter().on_bench_result(ADD, result);
  return console.text();
}

TEST(ConsoleBenchTest, PrintsTheMedianTheIntervalAndTheCounts) {
  EXPECT_EQ(bench_text({.iterations = 806,
                        .samples_ns = std::vector(30, 0.0),
                        .median_ns = 12'400,
                        .low_ns = 12'100,
                        .high_ns = 12'900,
                        .min_ns = 1,
                        .max_ns = 2}),
            "[    BENCH ] Math.Add: median 12.4 us [12.1 us, 12.9 us], "
            "30 x 806\n");
}

TEST(ConsoleBenchTest, EachTimeHasItsUnit) {
  EXPECT_EQ(bench_text({.iterations = 1'000'000'000,
                        .samples_ns = {1.0},
                        .median_ns = 2'500'000,
                        .low_ns = 999,
                        .high_ns = 1'230'000'000}),
            "[    BENCH ] Math.Add: median 2.5 ms [999 ns, 1.23 s], "
            "1 x 1000000000\n");
}

std::string median_text(double median_ns) {
  const std::string start = "[    BENCH ] Math.Add: median ";
  const std::string text =
      bench_text({.samples_ns = {}, .median_ns = median_ns});
  const std::size_t end = text.find(" [0 ns, ");
  return text.starts_with(start) && end != std::string::npos
             ? text.substr(start.size(), end - start.size())
             : text;
}

TEST(ConsoleBenchTest, ATimeHasThreeSignificantDigits) {
  EXPECT_EQ(median_text(1.2345), "1.23 ns");
  EXPECT_EQ(median_text(12.345), "12.3 ns");
  EXPECT_EQ(median_text(123.45), "123 ns");
  EXPECT_EQ(median_text(0.25), "0.25 ns");
  EXPECT_EQ(median_text(0.0012345), "0.00123 ns");
  EXPECT_EQ(median_text(11'000), "11 us");
  EXPECT_EQ(median_text(110'000), "110 us");
  EXPECT_EQ(median_text(0), "0 ns");
}

TEST(ConsoleBenchTest, TheUnitChangesWhenTheRoundedValueReachesOneThousand) {
  EXPECT_EQ(median_text(999.4), "999 ns");
  EXPECT_EQ(median_text(999.5), "1 us");
  EXPECT_EQ(median_text(1'000), "1 us");
  EXPECT_EQ(median_text(999'400), "999 us");
  EXPECT_EQ(median_text(999'500), "1 ms");
  EXPECT_EQ(median_text(999'400'000), "999 ms");
  EXPECT_EQ(median_text(999'500'000), "1 s");
}

TEST(ConsoleBenchTest, AVeryLongTimeAndAVeryShortTimeHaveAnExponent) {
  EXPECT_EQ(median_text(999'000'000'000), "999 s");
  EXPECT_EQ(median_text(12'345'000'000'000), "1.23e+04 s");
  EXPECT_EQ(median_text(0.00001234), "1.23e-05 ns");
  EXPECT_EQ(median_text(-1.7976931348623157e308), "-1.8e+308 ns");
}

sueve::BenchResult regression(double change) {
  return {.samples_ns = {},
          .median_ns = 12'400,
          .baseline_median_ns = 11'000,
          .change = change,
          .verdict = sueve::BenchVerdict::REGRESSION};
}

TEST(ConsoleBenchTest, ARegressionHasALineAfterTheResult) {
  EXPECT_EQ(
      bench_text(regression(0.1272727)),
      "[    BENCH ] Math.Add: median 12.4 us [0 ns, 0 ns], 0 x 0\n"
      "[    BENCH ] Math.Add: regression +12.7% (baseline median 11 us)\n");
}

std::string change_text(double change) {
  const std::string start = "regression ";
  const std::string text = bench_text(regression(change));
  const std::size_t position = text.find(start);
  const std::size_t end = text.find(" (baseline");
  return position != std::string::npos && end != std::string::npos
             ? text.substr(position + start.size(),
                           end - position - start.size())
             : text;
}

TEST(ConsoleBenchTest, AChangeHasThreeSignificantDigits) {
  EXPECT_EQ(change_text(1.5), "+150%");
  EXPECT_EQ(change_text(0.1004), "+10%");
  EXPECT_EQ(change_text(12.34), "+1.23e+03%");
  EXPECT_EQ(change_text(1e300), "+1e+302%");
}

TEST(ConsoleBenchTest, OnlyARegressionHasALine) {
  for (const sueve::BenchVerdict verdict :
       {sueve::BenchVerdict::NONE, sueve::BenchVerdict::NEW,
        sueve::BenchVerdict::SAME, sueve::BenchVerdict::FASTER}) {
    sueve::BenchResult result = regression(0.5);
    result.verdict = verdict;
    EXPECT_EQ(bench_text(result),
              "[    BENCH ] Math.Add: median 12.4 us [0 ns, 0 ns], 0 x 0\n");
  }
}

TEST(ConsoleBenchTest, TheTagOfARegressionIsYellow) {
  Console console(true);
  console.reporter().on_bench_result(ADD, regression(0.5));
  EXPECT_EQ(console.text(),
            "\x1b[32m[    BENCH ]\x1b[0m Math.Add: median 12.4 us [0 ns, 0 "
            "ns], 0 x 0\n"
            "\x1b[33m[    BENCH ]\x1b[0m Math.Add: regression +50% (baseline "
            "median 11 us)\n");
  EXPECT_TRUE(console.has_flushed_text());
}

std::string end_text_with_regressions(int count, const RunSummary& summary) {
  Console console(true);
  console.reporter().on_iteration_start(1, {});
  for (int index = 0; index < count; ++index) {
    console.reporter().on_bench_result(ADD, regression(0.5));
  }
  const std::size_t before = console.text().size();
  console.reporter().on_iteration_end(1, summary);
  return console.text().substr(before);
}

TEST(ConsoleSummaryTest, RegressionsHaveAYellowLineAtTheEnd) {
  EXPECT_TRUE(end_text_with_regressions(1, {}).ends_with(
      " 0 tests.\n\n\x1b[33m 1 BENCHMARK REGRESSION\x1b[0m\n"));
  EXPECT_TRUE(end_text_with_regressions(2, {}).ends_with(
      " 0 tests.\n\n\x1b[33m 2 BENCHMARK REGRESSIONS\x1b[0m\n"));
  EXPECT_TRUE(end_text_with_regressions(10, {}).ends_with(
      " 0 tests.\n\n\x1b[33m10 BENCHMARK REGRESSIONS\x1b[0m\n"));
  EXPECT_TRUE(end_text_with_regressions(0, {}).ends_with(" 0 tests.\n"));
}

TEST(ConsoleSummaryTest, TheLineOfTheRegressionsFollowsTheFailedTests) {
  EXPECT_TRUE(
      end_text_with_regressions(1, summary_with_failures(1))
          .ends_with(
              "\n\n\x1b[31m 1 FAILED TEST\x1b[0m\n\n\x1b[33m 1 BENCHMARK "
              "REGRESSION\x1b[0m\n"));
}

TEST(ConsoleSummaryTest, EachRepeatCountsItsOwnRegressions) {
  Console console(false);
  console.reporter().on_iteration_start(1, {});
  console.reporter().on_bench_result(ADD, regression(0.5));
  console.reporter().on_iteration_end(1, {});
  EXPECT_TRUE(console.text().ends_with("\n\n 1 BENCHMARK REGRESSION\n"));
  console.reporter().on_iteration_start(2, {});
  console.reporter().on_iteration_end(2, {});
  EXPECT_TRUE(console.text().ends_with(" 0 tests.\n"));
  EXPECT_TRUE(console.has_flushed_text());
}

TEST(ConsoleSummaryTest, WithOnlyPassedTestsHasNoOtherBlock) {
  EXPECT_EQ(iteration_end_text(passed_summary(0, 0)),
            "[==========] 0 tests from 0 test suites ran. (0 ms total)\n"
            "[  PASSED  ] 0 tests.\n");
  EXPECT_EQ(iteration_end_text(passed_summary(1, 1)),
            "[==========] 1 test from 1 test suite ran. (0 ms total)\n"
            "[  PASSED  ] 1 test.\n");
  RunSummary long_summary = passed_summary(2, 2);
  long_summary.duration_ms = MAX_DURATION;
  EXPECT_EQ(iteration_end_text(long_summary),
            "[==========] 2 tests from 2 test suites ran. "
            "(9223372036854775807 ms total)\n"
            "[  PASSED  ] 2 tests.\n");
}

TEST(ConsoleSummaryTest, AnExitCodeWithoutAFailedTestAddsNoBlock) {
  RunSummary summary = passed_summary(1, 1);
  summary.exit_code = 1;
  EXPECT_EQ(iteration_end_text(summary),
            "[==========] 1 test from 1 test suite ran. (0 ms total)\n"
            "[  PASSED  ] 1 test.\n");
}

TEST(ConsoleSummaryTest, ListsSkippedTests) {
  EXPECT_EQ(iteration_end_text({.test_count = 2,
                                .suite_count = 2,
                                .failed = {},
                                .skipped = {&PBR, &ADD}}),
            "[==========] 2 tests from 2 test suites ran. (0 ms total)\n"
            "[  PASSED  ] 0 tests.\n"
            "[  SKIPPED ] 2 tests, listed below:\n"
            "[  SKIPPED ] Render.Pbr\n"
            "[  SKIPPED ] Math.Add\n");
}

TEST(ConsoleSummaryTest, ListsFailedTests) {
  EXPECT_EQ(iteration_end_text({.test_count = 2,
                                .suite_count = 2,
                                .failed = {&PBR, &ADD},
                                .skipped = {}}),
            "[==========] 2 tests from 2 test suites ran. (0 ms total)\n"
            "[  PASSED  ] 0 tests.\n"
            "[  FAILED  ] 2 tests, listed below:\n"
            "[  FAILED  ] Render.Pbr\n"
            "[  FAILED  ] Math.Add\n"
            "\n"
            " 2 FAILED TESTS\n");
}

TEST(ConsoleSummaryTest, PassedCountIsTheGivenCount) {
  EXPECT_EQ(iteration_end_text({.test_count = 9,
                                .suite_count = 1,
                                .passed = 2,
                                .failed = {&ADD},
                                .skipped = {&PBR}}),
            "[==========] 9 tests from 1 test suite ran. (0 ms total)\n"
            "[  PASSED  ] 2 tests.\n"
            "[  SKIPPED ] 1 test, listed below:\n"
            "[  SKIPPED ] Render.Pbr\n"
            "[  FAILED  ] 1 test, listed below:\n"
            "[  FAILED  ] Math.Add\n"
            "\n"
            " 1 FAILED TEST\n");
}

TEST(ConsoleSummaryTest, FailedCountHasAMinimumWidthOfTwo) {
  EXPECT_EQ(text_after_last_blank_line(1), " 1 FAILED TEST\n");
  EXPECT_EQ(text_after_last_blank_line(9), " 9 FAILED TESTS\n");
  EXPECT_EQ(text_after_last_blank_line(10), "10 FAILED TESTS\n");
  EXPECT_EQ(text_after_last_blank_line(100), "100 FAILED TESTS\n");
}

TEST(ConsoleSummaryTest, EachIterationPrintsItsOwn) {
  Console console(false);
  console.reporter().on_iteration_end(1, summary_with_failures(1));
  console.reporter().on_iteration_end(2, passed_summary(1, 1));
  EXPECT_EQ(console.text(),
            "[==========] 1 test from 1 test suite ran. (0 ms total)\n"
            "[  PASSED  ] 0 tests.\n"
            "[  FAILED  ] 1 test, listed below:\n"
            "[  FAILED  ] Math.Add\n"
            "\n"
            " 1 FAILED TEST\n"
            "[==========] 1 test from 1 test suite ran. (0 ms total)\n"
            "[  PASSED  ] 1 test.\n");
}

TEST(ConsoleSummaryTest, RunEndPrintsNothing) {
  Console console(true);
  console.reporter().on_run_end(sample_summary());
  EXPECT_EQ(console.text(), "");
}

TEST(ConsoleColorTest, ColorOffIgnoresTheSupportOfTheSink) {
  Console console(false);
  console.sink().set_supports_color(true);
  console.reporter().on_test_start(ADD);
  EXPECT_EQ(console.text(), "[ RUN      ] Math.Add\n");
}

TEST(ConsoleColorTest, WarningAndErrorWithoutColor) {
  Console console(false);
  console.reporter().on_warning("warning text");
  console.reporter().on_error("error text");
  EXPECT_EQ(console.text(), "warning text\nerror text\n");
}

TEST(ConsoleColorTest, WarningIsYellowAndErrorIsRed) {
  Console console(true);
  console.reporter().on_warning("warning text");
  console.reporter().on_error("error text");
  EXPECT_EQ(console.text(),
            "\x1b[33mwarning text\x1b[0m\n"
            "\x1b[31merror text\x1b[0m\n");
}

TEST(ConsoleColorTest, FailedTestsTextIsRed) {
  Console console(true);
  console.reporter().on_iteration_end(1, summary_with_failures(10));
  EXPECT_TRUE(console.text().ends_with("\n\n\x1b[31m10 FAILED TESTS\x1b[0m\n"));
}

TEST(ConsoleColorTest, TheBenchTagIsGreen) {
  Console console(true);
  console.reporter().on_bench_result(ADD, {});
  EXPECT_EQ(console.text(),
            "\x1b[32m[    BENCH ]\x1b[0m Math.Add: median 0 ns [0 ns, 0 ns], "
            "0 x 0\n");
}

TEST(ConsoleColorTest, RunLevelFailureHasNoColor) {
  Console console(true);
  console.reporter().on_run_level_failure(
      {.file = "a.cpp", .line = 3, .message = "text"});
  EXPECT_EQ(console.text(), "a.cpp:3: error: text\n");
}

TEST(ConsoleColorTest, UnknownFileHasNoColor) {
  Console console(true);
  console.reporter().on_assertion_failed(ADD, failure_without_file("failure"));
  console.reporter().on_run_level_failure(failure_without_file("run level"));
  TestResult skipped = result_of(PBR, TestStatus::SKIPPED);
  skipped.skip_reason = "fail-fast";
  console.reporter().on_test_end(skipped);
  EXPECT_EQ(console.text(),
            "unknown file: error: failure\n"
            "unknown file: error: run level\n"
            "unknown file: Skipped\n"
            "fail-fast\n"
            "\x1b[33m[  SKIPPED ]\x1b[0m Render.Pbr (0 ms)\n");
}

TEST(ConsoleColorTest, OnlyTheTagHasColorAfterTheBanner) {
  Console console(true);
  console.reporter().on_iteration_start(2, counts(1, 1));
  EXPECT_EQ(console.text(),
            "\nRepeating all tests (iteration 2) . . .\n\n"
            "\x1b[32m[==========]\x1b[0m Running 1 test from 1 test suite.\n");
}

TEST(ConsoleFlushTest, AfterTheFirstLineOfASuite) {
  Console console(false);
  console.reporter().on_suite_start({.name = "Math", .test_count = 1});
  EXPECT_TRUE(console.has_flushed_text());
}

TEST(ConsoleFlushTest, AfterTheRunLine) {
  Console console(false);
  console.reporter().on_test_start(ADD);
  EXPECT_TRUE(console.has_flushed_text());
}

TEST(ConsoleFlushTest, AfterEachFailureLine) {
  Console console(false);
  console.reporter().on_assertion_failed(ADD, sample_failure());
  EXPECT_TRUE(console.has_flushed_text());
  console.reporter().on_run_level_failure(sample_failure());
  EXPECT_TRUE(console.has_flushed_text());
}

TEST(ConsoleFlushTest, AfterEachResultLine) {
  Console console(false);
  console.reporter().on_test_end(result_of(ADD));
  EXPECT_TRUE(console.has_flushed_text());
  console.reporter().on_test_end(result_of(ADD, TestStatus::FAILED));
  EXPECT_TRUE(console.has_flushed_text());
  console.reporter().on_test_end(sample_skip());
  EXPECT_TRUE(console.has_flushed_text());
}

TEST(ConsoleFlushTest, AfterABenchLine) {
  Console console(false);
  console.reporter().on_bench_result(ADD, {});
  EXPECT_TRUE(console.has_flushed_text());
}

TEST(ConsoleFlushTest, AtTheEndOfEachIteration) {
  Console console(false);
  console.reporter().on_iteration_end(1, sample_summary());
  EXPECT_TRUE(console.has_flushed_text());
  console.reporter().on_iteration_end(2, {});
  EXPECT_TRUE(console.has_flushed_text());
}

GateResult failed_gate(std::size_t reason_count) {
  GateResult gate;
  for (std::size_t index = 1; index <= reason_count; ++index) {
    gate.reasons.push_back({.kind = GateReasonKind::NO_CHECKS,
                            .suite = "S",
                            .name = std::to_string(index)});
  }
  return gate;
}

std::string gate_text(const GateResult& gate, bool color = false) {
  Console console(color);
  console.reporter().write_gate(gate);
  return console.text();
}

TEST(ConsoleGateTest, AGateThatPassedGivesNoText) {
  EXPECT_EQ(gate_text({.passed = true, .reasons = {}}, true), "");
}

TEST(ConsoleGateTest, EachReasonHasALine) {
  const GateResult gate{
      .reasons = {
          {.kind = GateReasonKind::NO_CHECKS, .suite = "S", .name = "N"},
          {.kind = GateReasonKind::SKIP_NOT_ALLOWED,
           .suite = "Other",
           .name = "Test"},
          {.kind = GateReasonKind::NO_TESTS_RAN, .suite = {}, .name = {}}}};
  EXPECT_EQ(gate_text(gate),
            "\n"
            "gate: no_checks: S.N\n"
            "gate: skip_not_allowed: Other.Test\n"
            "gate: no_tests_ran\n"
            " GATE FAILED\n");
}

TEST(ConsoleGateTest, AFailedGateCanHaveNoReason) {
  EXPECT_EQ(gate_text({}), "\n GATE FAILED\n");
}

TEST(ConsoleGateTest, TenReasonsHaveALine) {
  const std::string text = gate_text(failed_gate(10));
  EXPECT_TRUE(text.starts_with("\ngate: no_checks: S.1\n")) << text;
  EXPECT_TRUE(text.ends_with("\ngate: no_checks: S.10\n GATE FAILED\n"))
      << text;
}

TEST(ConsoleGateTest, MoreThanTenReasonsGiveTheirNumber) {
  EXPECT_TRUE(gate_text(failed_gate(11))
                  .ends_with("\ngate: no_checks: S.10\n... and 1 more.\n GATE "
                             "FAILED\n"));
  EXPECT_TRUE(
      gate_text(failed_gate(123))
          .ends_with("\ngate: no_checks: S.10\n... and 113 more.\n GATE "
                     "FAILED\n"));
}

TEST(ConsoleGateTest, EachLineIsRed) {
  EXPECT_EQ(gate_text(failed_gate(1), true),
            "\n\x1b[31mgate: no_checks: S.1\x1b[0m\n"
            "\x1b[31m GATE FAILED\x1b[0m\n");
  EXPECT_TRUE(gate_text(failed_gate(11), true)
                  .ends_with("\n\x1b[31m... and 1 more.\x1b[0m\n"
                             "\x1b[31m GATE FAILED\x1b[0m\n"));
}

TEST(ConsoleFlushTest, AfterTheGate) {
  Console console(false);
  console.reporter().write_gate(failed_gate(1));
  EXPECT_TRUE(console.has_flushed_text());
}

TEST(ConsoleFlushTest, AfterAWarningAndAnError) {
  Console console(false);
  console.reporter().on_warning("warning text");
  EXPECT_TRUE(console.has_flushed_text());
  console.reporter().on_error("error text");
  EXPECT_TRUE(console.has_flushed_text());
}

}  // namespace
