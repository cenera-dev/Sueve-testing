#include <algorithm>
#include <array>
#include <string>
#include <string_view>
#include <vector>

#include "bench/test_bench_baseline_host.hpp"
#include "core/sueve_core_entry_impl.hpp"
#include "core/test_core_empty_registry.hpp"
#include "core/test_core_event_recorder.hpp"
#include "core/test_core_fake_host.hpp"
#include "sueve/sueve_core_entry.hpp"
#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_core_registry.hpp"
#include "sueve/sueve_core_run_config.hpp"
#include "sueve/sueve_core_test_case.hpp"
#include "sueve/sueve_host.hpp"
#include "sueve/sueve_unit.hpp"

// The assertions come after the end of each tested run: in the run, an
// assertion counts for the tested test case.

namespace {

using sueve::ReporterKind;
using sueve::RunConfig;
using sueve::TestCase;
using sueve::detail::RunPlace;
using sueve_test::MemoryHost;
using Lines = std::vector<std::string>;
using Tests = std::vector<TestCase>;

constexpr int SKIP_CODE = 77;
constexpr std::string_view RANGE_ERROR =
    "error The skip exit code is not 0 and not 4 to 255.";

class ExitCodeRecorder final : public sueve::Reporter {
 public:
  void on_iteration_end(int /*iteration*/,
                        const sueve::RunSummary& summary) override {
    _iteration_exit_codes.push_back(summary.exit_code);
  }

  const std::vector<int>& iteration_exit_codes() const {
    return _iteration_exit_codes;
  }

 private:
  std::vector<int> _iteration_exit_codes;
};

struct Run {
  int exit_code = -1;
  Lines events;
  std::vector<int> iteration_exit_codes;
};

Run run_on(MemoryHost& host, const Tests& tests, const RunConfig& config) {
  const sueve_test::EmptyRegistry registry;
  for (const TestCase& test_case : tests) {
    sueve::register_test(test_case);
  }
  sueve_test::EventRecorder recorder;
  ExitCodeRecorder exit_codes;
  const std::array<sueve::Reporter*, 2> reporters{&recorder, &exit_codes};
  const int exit_code = sueve::detail::run_and_write_results(
      config, host, reporters, RunPlace::OUTERMOST);
  return {.exit_code = exit_code,
          .events = recorder.events(),
          .iteration_exit_codes = exit_codes.iteration_exit_codes()};
}

Run run(const Tests& tests, const RunConfig& config) {
  MemoryHost host;
  return run_on(host, tests, config);
}

int exit_code_of(const Tests& tests, const RunConfig& config) {
  return run(tests, config).exit_code;
}

void check() { EXPECT_EQ(1, 1); }
void skip() { SKIP("no GPU"); }
void fail() { ADD_FAILURE() << "planned"; }

TestCase make_test(std::string_view name, sueve::RunFn body) {
  return {.suite = "A",
          .name = name,
          .location = {},
          .run = body,
          .suite_hooks = {}};
}

Tests check_and_skip() {
  return {make_test("check", check), make_test("skip", skip)};
}

bool contains(const Lines& lines, std::string_view line) {
  return std::ranges::find(lines, line) != lines.end();
}

TEST(SkipExitCodeTest, ASkipWithoutAFailureGivesTheSkipExitCode) {
  EXPECT_EQ(exit_code_of(check_and_skip(), {.skip_exit_code = SKIP_CODE}),
            SKIP_CODE);
  EXPECT_EQ(exit_code_of({make_test("skip", skip)}, {.skip_exit_code = 4}), 4);
  EXPECT_EQ(exit_code_of({make_test("skip", skip)}, {.skip_exit_code = 255}),
            255);
}

TEST(SkipExitCodeTest, ASkipAndAFailureGiveOne) {
  EXPECT_EQ(exit_code_of({make_test("fail", fail), make_test("skip", skip)},
                         {.skip_exit_code = SKIP_CODE}),
            1);
}

TEST(SkipExitCodeTest, ASkipAfterFailFastGivesOne) {
  EXPECT_EQ(exit_code_of({make_test("fail", fail), make_test("check", check)},
                         {.fail_fast = true, .skip_exit_code = SKIP_CODE}),
            1);
}

TEST(SkipExitCodeTest, ARunWithoutASkipGivesZero) {
  EXPECT_EQ(
      exit_code_of({make_test("check", check)}, {.skip_exit_code = SKIP_CODE}),
      0);
  EXPECT_EQ(exit_code_of(check_and_skip(),
                         {.filter = "None.*", .skip_exit_code = SKIP_CODE}),
            0);
}

TEST(SkipExitCodeTest, ZeroKeepsTheExitCodeOfASkip) {
  EXPECT_EQ(exit_code_of(check_and_skip(), {}), 0);
}

TEST(SkipExitCodeTest, AListGivesZero) {
  EXPECT_EQ(exit_code_of(check_and_skip(),
                         {.list_tests = true, .skip_exit_code = SKIP_CODE}),
            0);
}

TEST(SkipExitCodeTest, TheEventsHaveTheSkipExitCode) {
  const Run result = run(check_and_skip(), {.skip_exit_code = SKIP_CODE});
  EXPECT_EQ(result.events.back(), "run_end 77");
  EXPECT_EQ(result.iteration_exit_codes, std::vector<int>{SKIP_CODE});
}

int skip_calls = 0;

void skip_only_the_first_time() {
  if (skip_calls++ == 0) {
    SKIP("first repeat");
  }
  check();
}

TEST(SkipExitCodeTest, ASkipInAnEarlierRepeatStays) {
  skip_calls = 0;
  const Run result = run({make_test("skip", skip_only_the_first_time)},
                         {.repeat = 2, .skip_exit_code = SKIP_CODE});
  EXPECT_EQ(result.exit_code, SKIP_CODE);
  EXPECT_EQ(result.iteration_exit_codes,
            (std::vector<int>{SKIP_CODE, SKIP_CODE}));
}

RunConfig strict_with_allowed_skips(const char* path) {
  return {
      .strict = true, .allowed_skips_path = path, .skip_exit_code = SKIP_CODE};
}

Run strict_run(const Tests& tests, const RunConfig& config) {
  MemoryHost host;
  host.files().set_file("skips.txt", "A.skip\n");
  return run_on(host, tests, config);
}

TEST(SkipExitCodeTest, AStrictRunWithASkipThatIsNotAllowedGivesOne) {
  EXPECT_EQ(strict_run(check_and_skip(),
                       {.strict = true, .skip_exit_code = SKIP_CODE})
                .exit_code,
            1);
  EXPECT_EQ(strict_run({make_test("check", check), make_test("other", skip)},
                       strict_with_allowed_skips("skips.txt"))
                .exit_code,
            1);
}

TEST(SkipExitCodeTest, AStrictRunWithAnAllowedSkipGivesTheSkipExitCode) {
  EXPECT_EQ(strict_run(check_and_skip(), strict_with_allowed_skips("skips.txt"))
                .exit_code,
            SKIP_CODE);
}

TEST(SkipExitCodeTest, AStrictRunWithOnlyAnAllowedSkipGivesOne) {
  EXPECT_EQ(strict_run({make_test("skip", skip)},
                       strict_with_allowed_skips("skips.txt"))
                .exit_code,
            1);
}

TEST(SkipExitCodeTest, TheResultsFileHasTheSkipExitCode) {
  MemoryHost host;
  run_on(host, check_and_skip(),
         {.results_path = "r.json", .skip_exit_code = SKIP_CODE});
  EXPECT_NE(host.files().file("r.json").find("\"exit_code\":77,"),
            std::string::npos)
      << host.files().file("r.json");
}

MemoryHost* host_of_the_run = nullptr;

void fail_the_next_writes_and_skip() {
  host_of_the_run->files().fail_writes();
  skip();
}

TEST(SkipExitCodeTest, AnErrorOfTheLastWriteGivesOne) {
  MemoryHost host;
  host_of_the_run = &host;
  const Run result =
      run_on(host,
             {make_test("check", check),
              make_test("skip", fail_the_next_writes_and_skip)},
             {.results_path = "r.json", .skip_exit_code = SKIP_CODE});
  host_of_the_run = nullptr;
  EXPECT_EQ(result.exit_code, 1);
}

TEST(SkipExitCodeConfigTest, AValueOutsideTheRangeIsAnError) {
  for (const int code : {-1, 1, 2, 3, 256}) {
    const Run result = run(check_and_skip(), {.skip_exit_code = code});
    EXPECT_EQ(result.exit_code, 2) << code;
    EXPECT_TRUE(contains(result.events, RANGE_ERROR)) << code;
    EXPECT_FALSE(contains(result.events, "test_start A.check")) << code;
  }
}

TEST(SkipExitCodeConfigTest, ZeroAndTheRangeAreNoError) {
  for (const int code : {0, 4, 255}) {
    EXPECT_FALSE(contains(
        run(check_and_skip(), {.skip_exit_code = code}).events, RANGE_ERROR))
        << code;
  }
}

// The start file is written before the error event, so only the last write
// fails.
class WriteFailingReporter final : public sueve::Reporter {
 public:
  explicit WriteFailingReporter(MemoryHost& host) : _host(host) {}
  void on_error(std::string_view /*text*/) override {
    _host.files().fail_writes();
  }

 private:
  MemoryHost& _host;
};

TEST(SkipExitCodeConfigTest, AnErrorOfTheLastWriteKeepsTheUsageError) {
  MemoryHost host;
  const sueve_test::EmptyRegistry registry;
  sueve::register_test(make_test("skip", skip));
  WriteFailingReporter write_failing(host);
  sueve_test::EventRecorder recorder;
  const std::array<sueve::Reporter*, 2> reporters{&write_failing, &recorder};
  const int exit_code = sueve::detail::run_and_write_results(
      {.results_path = "r.json", .skip_exit_code = 2}, host, reporters,
      RunPlace::OUTERMOST);
  EXPECT_EQ(exit_code, 2);
  EXPECT_EQ(std::ranges::count_if(recorder.events(),
                                  [](const std::string& event) {
                                    return event.starts_with("error ");
                                  }),
            2);
}

class SummaryCheckingSink final : public sueve::OutputSink {
 public:
  void write(std::string_view text) override {
    EXPECT_FALSE(text.starts_with("sueve: ")) << "in the sink";
  }
};

class SummaryCheckingHost final : public sueve::Host {
 public:
  sueve::OutputSink& output() override { return _sink; }
  sueve_test::FakeTimer& timer() override { return _timer; }

 private:
  SummaryCheckingSink _sink;
  sueve_test::FakeTimer _timer;
};

int nested_exit_code = -1;

void run_nested_with_a_failing_summary() {
  SummaryCheckingHost host;
  nested_exit_code = sueve::run_all({.filter = "A.skip",
                                     .reporter = ReporterKind::AGENT,
                                     .skip_exit_code = SKIP_CODE},
                                    host);
}

TEST(SkipExitCodeTest, AFailureOfTheSinkInTheSummaryGivesOne) {
  nested_exit_code = -1;
  run({make_test("nested", run_nested_with_a_failing_summary),
       make_test("skip", skip)},
      {.filter = "A.nested"});
  EXPECT_EQ(nested_exit_code, 1);
}

void run_nested_with_a_skip() {
  MemoryHost host;
  nested_exit_code =
      sueve::run_all({.filter = "A.skip", .skip_exit_code = SKIP_CODE}, host);
  check();
}

TEST(SkipExitCodeTest, ANestedRunHasItsOwnSkipExitCode) {
  nested_exit_code = -1;
  const int outer_exit_code = exit_code_of(
      {make_test("nested", run_nested_with_a_skip), make_test("skip", skip)},
      {.filter = "A.nested", .skip_exit_code = SKIP_CODE});
  EXPECT_EQ(nested_exit_code, SKIP_CODE);
  EXPECT_EQ(outer_exit_code, 0);
}

}  // namespace
