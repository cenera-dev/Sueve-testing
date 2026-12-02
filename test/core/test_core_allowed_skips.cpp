#include <source_location>
#include <string>
#include <string_view>
#include <vector>

#include "bench/test_bench_baseline_host.hpp"
#include "core/sueve_core_allowed_skips.hpp"
#include "core/sueve_core_entry_impl.hpp"
#include "core/test_core_empty_registry.hpp"
#include "core/test_core_event_recorder.hpp"
#include "report/sueve_report_results_output.hpp"
#include "sueve/sueve_core_context.hpp"
#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_core_registry.hpp"
#include "sueve/sueve_core_run_config.hpp"
#include "sueve/sueve_core_test_case.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

using sueve::RunConfig;
using sueve::detail::AllowedSkips;
using sueve::detail::parse_allowed_skips;
using sueve::detail::RunPlace;
using sueve_test::MemoryHost;
using Lines = std::vector<std::string>;

constexpr const char* SKIPS_PATH = "skips.txt";

constexpr const char* NO_FILE_SYSTEM_EVENT =
    "error The host has no file system for the file of allowed skips.";
constexpr const char* NO_FILE_EVENT =
    "error Cannot read the file of allowed skips 'skips.txt'. No test cases "
    "ran.";
constexpr const char* EMPTY_PATH_EVENT =
    "error The path of the file of allowed skips is empty.";
constexpr const char* NEEDS_STRICT_EVENT =
    "error A file of allowed skips needs 'strict'.";
constexpr const char* SAME_FILE_EVENT =
    "error The results file and the file of allowed skips are the same file.";

TEST(AllowedSkipsTest, EachLineIsOneName) {
  EXPECT_EQ(parse_allowed_skips("A.1\nB.2\nC.3"),
            (AllowedSkips{"A.1", "B.2", "C.3"}));
  EXPECT_EQ(parse_allowed_skips("A.1\n"), AllowedSkips{"A.1"});
}

TEST(AllowedSkipsTest, AnEmptyFileHasNoNames) {
  EXPECT_EQ(parse_allowed_skips(""), AllowedSkips{});
}

TEST(AllowedSkipsTest, EmptyLinesAreIgnored) {
  EXPECT_EQ(parse_allowed_skips("\n\nA.1\n\n \t\nB.2\n\n"),
            (AllowedSkips{"A.1", "B.2"}));
}

TEST(AllowedSkipsTest, BlanksAroundANameAreIgnored) {
  EXPECT_EQ(parse_allowed_skips(" A.1\t\n\tB.2 \nC.3\r\nD.4\r"),
            (AllowedSkips{"A.1", "B.2", "C.3", "D.4"}));
}

TEST(AllowedSkipsTest, ACommentEndsAtTheEndOfTheLine) {
  EXPECT_EQ(parse_allowed_skips("# A.1\nB.2 # reason\n  #\nC.3#D.4\n#"),
            (AllowedSkips{"B.2", "C.3"}));
}

TEST(AllowedSkipsTest, TheFirstHashStartsTheComment) {
  EXPECT_EQ(parse_allowed_skips("A.1 # see # 2\n## B.2"), AllowedSkips{"A.1"});
}

struct Run {
  int exit_code = -1;
  Lines events;
};

void skip() {
  sueve::report_skip(std::source_location::current(), "on purpose");
}
void check() { EXPECT_EQ(1, 1); }

int calls_of_the_first_test = 0;

void skip_and_count() {
  ++calls_of_the_first_test;
  skip();
}

Run run_on(MemoryHost& host, const RunConfig& config,
           RunPlace place = RunPlace::OUTERMOST) {
  const sueve_test::EmptyRegistry registry;
  sueve::register_test({.suite = "A",
                        .name = "Skips",
                        .location = {},
                        .run = skip_and_count,
                        .suite_hooks = {}});
  sueve::register_test({.suite = "A",
                        .name = "Passes",
                        .location = {},
                        .run = check,
                        .suite_hooks = {}});
  sueve_test::EventRecorder recorder;
  const std::vector<sueve::Reporter*> reporters{&recorder};
  calls_of_the_first_test = 0;
  const int exit_code =
      sueve::detail::run_and_write_results(config, host, reporters, place);
  return {.exit_code = exit_code, .events = recorder.events()};
}

RunConfig with_skips(RunConfig config = {}) {
  config.strict = true;
  config.allowed_skips_path = SKIPS_PATH;
  return config;
}

int exit_code_with_list(const std::string& text) {
  MemoryHost host;
  host.files().set_file(SKIPS_PATH, text);
  return run_on(host, with_skips()).exit_code;
}

TEST(AllowedSkipsRunTest, ASkipInTheFilePasses) {
  EXPECT_EQ(exit_code_with_list("A.Skips\n"), 0);
}

TEST(AllowedSkipsRunTest, ARunWithOnlyAllowedSkipsRanNothing) {
  MemoryHost host;
  host.files().set_file(SKIPS_PATH, "A.Skips");
  const Run result = run_on(host, with_skips({.filter = "A.Skips"}));
  EXPECT_EQ(result.exit_code, 1);
  EXPECT_TRUE(host.text().ends_with("\n\ngate: no_tests_ran\n GATE FAILED\n"))
      << host.text();
}

TEST(AllowedSkipsRunTest, ASkipThatIsNotInTheFileFails) {
  EXPECT_EQ(exit_code_with_list("A.Other\n"), 1);
}

TEST(AllowedSkipsRunTest, ANameThatIsNotSkippedIsNoFailure) {
  EXPECT_EQ(exit_code_with_list("A.Skips\nA.Passes\nNo.Test\n"), 0);
}

TEST(AllowedSkipsRunTest, ANestedRunReadsTheFile) {
  MemoryHost host;
  host.files().set_file(SKIPS_PATH, "A.Skips");
  EXPECT_EQ(run_on(host, with_skips(), RunPlace::NESTED).exit_code, 0);
}

void expect_stop(MemoryHost& host, const RunConfig& config,
                 const Lines& events) {
  const Run result = run_on(host, config);
  EXPECT_EQ(result.exit_code, 2);
  EXPECT_EQ(result.events, events);
  EXPECT_EQ(calls_of_the_first_test, 0);
}

TEST(AllowedSkipsRunTest, AFileThatCannotBeReadStopsTheRun) {
  MemoryHost host;
  expect_stop(host, with_skips(), {NO_FILE_EVENT});
}

TEST(AllowedSkipsRunTest, ANullFileSystemStopsTheRun) {
  MemoryHost host;
  host.remove_file_system();
  expect_stop(host, with_skips(), {NO_FILE_SYSTEM_EVENT});
}

TEST(AllowedSkipsRunTest, AnEmptyPathStopsTheRun) {
  MemoryHost host;
  expect_stop(host, {.strict = true, .allowed_skips_path = ""},
              {EMPTY_PATH_EVENT});
}

TEST(AllowedSkipsRunTest, TheFileNeedsStrict) {
  MemoryHost host;
  host.files().set_file(SKIPS_PATH, "A.Skips");
  expect_stop(host, {.allowed_skips_path = SKIPS_PATH}, {NEEDS_STRICT_EVENT});
}

TEST(AllowedSkipsRunTest, TheResultsDoNotReplaceTheFile) {
  MemoryHost host;
  host.files().set_file(SKIPS_PATH, "A.Skips");
  expect_stop(host, with_skips({.results_path = SKIPS_PATH}),
              {SAME_FILE_EVENT});
  EXPECT_EQ(host.files().calls(), Lines{});
}

TEST(AllowedSkipsRunTest, TwoEmptyPathsAreNotTheSameFile) {
  MemoryHost host;
  expect_stop(
      host, {.results_path = "", .strict = true, .allowed_skips_path = ""},
      {EMPTY_PATH_EVENT, "error The path of the results file is empty."});
}

TEST(AllowedSkipsRunTest, TheFileIsReadBeforeTheResultsFileIsWritten) {
  MemoryHost host;
  host.files().set_file(SKIPS_PATH, "A.Skips");
  run_on(host, with_skips({.results_path = "out.json"}));
  EXPECT_EQ(host.files().calls(),
            (Lines{"read skips.txt", "write out.json", "write out.json"}));
}

TEST(AllowedSkipsRunTest, AListDoesNotReadTheFile) {
  MemoryHost host;
  EXPECT_EQ(run_on(host, with_skips({.list_tests = true})).exit_code, 0);
  EXPECT_EQ(host.files().calls(), Lines{});
}

TEST(AllowedSkipsRunTest, AnErrorOfTheBaselineDoesNotHideThatOfTheFile) {
  MemoryHost host;
  const Run result =
      run_on(host, with_skips({.bench = true, .baseline_path = "base.json"}));
  EXPECT_EQ(result.exit_code, 2);
  EXPECT_EQ(result.events,
            (Lines{"error Cannot read the baseline file 'base.json'. No test "
                   "cases ran.",
                   NO_FILE_EVENT, "warning No benchmarks registered."}));
}

}  // namespace
