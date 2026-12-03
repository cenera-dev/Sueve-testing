#include <algorithm>
#include <array>
#include <iostream>
#include <iterator>
#include <limits>
#include <span>
#include <sstream>
#include <streambuf>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "core/sueve_core_cli.hpp"
#include "core/sueve_core_context_impl.hpp"
#include "core/sueve_core_entry_impl.hpp"
#include "core/test_core_event_recorder.hpp"
#include "core/test_core_fake_host.hpp"
#include "sueve/sueve_core_entry.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

using sueve::ColorMode;
using sueve::ExtraArgs;
using sueve::InitStatus;
using sueve::LocationStyle;
using sueve::RunConfig;
using sueve::detail::stored_init_status;
using sueve::detail::stored_run_config;

bool has_default_bench_options(const RunConfig& config) noexcept {
  return !config.bench && config.bench_samples == 30 &&
         config.bench_time_ms == 10 && config.bench_threshold == 10.0 &&
         !config.fail_on_regression;
}

bool has_default_output_options(const RunConfig& config) noexcept {
  return !config.results_path.has_value() &&
         !config.baseline_path.has_value() && !config.strict &&
         !config.allowed_skips_path.has_value() &&
         config.reporter == sueve::ReporterKind::CONSOLE;
}

bool is_stored_state_default() noexcept {
  const RunConfig& config = stored_run_config();
  return stored_init_status() == InitStatus::READY && config.filter == "*" &&
         config.repeat == 1 && !config.shuffle && config.seed == 0 &&
         config.color == ColorMode::AUTO &&
         config.location_style == LocationStyle::AUTO && !config.fail_fast &&
         !config.break_on_failure && !config.list_tests &&
         has_default_bench_options(config) && config.property_cases == 100 &&
         has_default_output_options(config);
}

// Static initialization is the only time before the init() of main().
const bool STORED_STATE_DEFAULT_BEFORE_INIT = is_stored_state_default();

class CommandLine {
 public:
  explicit CommandLine(std::vector<std::string> arguments)
      : _texts(std::move(arguments)) {
    std::ranges::transform(_texts, std::back_inserter(_argv),
                           [](std::string& text) { return text.data(); });
    _argc = static_cast<int>(_argv.size());
    _argv.push_back(nullptr);
  }

  CommandLine(const CommandLine&) = delete;
  CommandLine& operator=(const CommandLine&) = delete;

  InitStatus init() { return sueve::init(_argc, _argv.data()); }
  InitStatus init(ExtraArgs extra) {
    return sueve::init(_argc, _argv.data(), extra);
  }

  int argc() const { return _argc; }
  std::vector<std::string> arguments() const {
    return {_argv.begin(), std::ranges::find(_argv, nullptr)};
  }

 private:
  std::vector<std::string> _texts;
  std::vector<char*> _argv;
  int _argc = 0;
};

class FlushRecorder final : public std::stringbuf {
 public:
  bool is_flushed() const { return _flushed_text == str(); }

 protected:
  int sync() override {
    _flushed_text = str();
    return 0;
  }

 private:
  std::string _flushed_text;
};

struct CapturedText {
  std::string text;
  bool flushed = false;
};

// default_host() writes to std::cout. An assertion that fails during a capture
// would write its message into the captured text.
template <typename Action>
CapturedText capture_cout(Action action) {
  FlushRecorder buffer;
  std::streambuf* const previous = std::cout.rdbuf(&buffer);
  action();
  std::cout.rdbuf(previous);
  return {.text = buffer.str(), .flushed = buffer.is_flushed()};
}

struct InitResult {
  InitStatus status = InitStatus::READY;
  std::string output;
  bool flushed = false;
  std::vector<std::string> arguments;
  int argc = 0;
};

InitResult captured_init(std::vector<std::string> arguments,
                         ExtraArgs extra = ExtraArgs::ALLOW) {
  CommandLine command_line(std::move(arguments));
  InitStatus status = InitStatus::READY;
  CapturedText captured =
      capture_cout([&] { status = command_line.init(extra); });
  return {.status = status,
          .output = std::move(captured.text),
          .flushed = captured.flushed,
          .arguments = command_line.arguments(),
          .argc = command_line.argc()};
}

using TargetAction = void (*)();

void do_nothing() {}

void fail() { ADD_FAILURE() << "planted"; }

void call_init_and_fail() {
  CommandLine({"exe", "--repeat=1", "--filter=None.*", "--fail-fast"}).init();
  fail();
}

int target_run_count = 0;
TargetAction target_action = do_nothing;
bool in_captured_run = false;

TEST(EntryTarget, Runs) {
  ASSERT_NE(sueve::detail::current_run(), nullptr);
  ++target_run_count;
  target_action();
}

constexpr const char* TARGET_FILTER = "EntryTarget.*";
constexpr const char* TARGET_FILTER_FLAG = "--filter=EntryTarget.*";

struct RunResult {
  int exit_code = 0;
  std::string output;
  int target_runs = 0;
};

// A nested run without the filter would reach this function again without end.
template <typename Run>
RunResult captured_run(TargetAction action, Run run) {
  if (in_captured_run) {
    return {.exit_code = -1, .output = "nested in a captured run"};
  }
  in_captured_run = true;
  target_action = action;
  const int runs_before = target_run_count;
  int exit_code = 0;
  CapturedText captured = capture_cout([&] { exit_code = run(); });
  target_action = do_nothing;
  in_captured_run = false;
  return {.exit_code = exit_code,
          .output = std::move(captured.text),
          .target_runs = target_run_count - runs_before};
}

RunResult captured_run_all(TargetAction action = do_nothing) {
  return captured_run(action, [] { return sueve::run_all(); });
}

RunResult run_failing_target(const RunConfig& config, sueve::Host& host,
                             std::span<sueve::Reporter* const> reporters = {}) {
  return captured_run(fail,
                      [&] { return sueve::run_all(config, host, reporters); });
}

TEST(EntryInitTest, StoredStateIsDefaultBeforeInit) {
  EXPECT_TRUE(STORED_STATE_DEFAULT_BEFORE_INIT);
}

TEST(EntryInitTest, RemovesTheFlagsAndKeepsTheOrderOfTheOtherArguments) {
  CommandLine command_line({"exe", "--shuffle", "one", "--unknown",
                            "--repeat=3", "--fail-fast", "two"});
  EXPECT_EQ(command_line.init(), InitStatus::READY);
  EXPECT_EQ(command_line.argc(), 4);
  EXPECT_EQ(command_line.arguments(),
            (std::vector<std::string>{"exe", "one", "--unknown", "two"}));
}

TEST(EntryInitTest, KeepsTheFirstArgument) {
  CommandLine command_line({"--shuffle", "--shuffle"});
  EXPECT_EQ(command_line.init(ExtraArgs::REJECT), InitStatus::READY);
  EXPECT_EQ(command_line.arguments(), (std::vector<std::string>{"--shuffle"}));
  EXPECT_EQ(command_line.argc(), 1);
}

TEST(EntryInitTest, AcceptsNoArguments) {
  CommandLine command_line({});
  EXPECT_EQ(command_line.init(ExtraArgs::REJECT), InitStatus::READY);
  EXPECT_EQ(command_line.argc(), 0);
}

TEST(EntryInitTest, DoesNotReadNullArguments) {
  int argc = 2;
  EXPECT_EQ(sueve::init(argc, nullptr, ExtraArgs::REJECT), InitStatus::READY);
  EXPECT_EQ(argc, 2);
}

TEST(EntryInitTest, RemovesTheFlagsForHelpAndForAUsageError) {
  const InitResult help = captured_init({"exe", "--help", "extra"});
  EXPECT_EQ(help.arguments, (std::vector<std::string>{"exe", "extra"}));
  EXPECT_EQ(help.argc, 2);
  const InitResult error = captured_init({"exe", "--repeat=x", "extra"});
  EXPECT_EQ(error.arguments, (std::vector<std::string>{"exe", "extra"}));
  EXPECT_EQ(error.argc, 2);
}

TEST(EntryInitTest, RejectsAnArgumentItDoesNotRecognize) {
  EXPECT_EQ(captured_init({"exe", "extra"}, ExtraArgs::REJECT).status,
            InitStatus::USAGE_ERROR);
  EXPECT_EQ(captured_init({"exe", "--shuffle"}, ExtraArgs::REJECT).status,
            InitStatus::READY);
}

TEST(EntryInitTest, AllowsOtherArgumentsByDefault) {
  CommandLine command_line({"exe", "extra"});
  EXPECT_EQ(command_line.init(), InitStatus::READY);
  EXPECT_EQ(command_line.argc(), 2);
}

TEST(EntryInitTest, WritesTheUsageForHelpAndFlushes) {
  const InitResult result = captured_init({"exe", "--help"});
  EXPECT_EQ(result.status, InitStatus::HELP_SHOWN);
  EXPECT_EQ(result.output, sueve::detail::usage_text());
  EXPECT_TRUE(result.flushed);
}

TEST(EntryInitTest, WritesTheErrorAndTheUsageAndFlushes) {
  const InitResult result = captured_init({"exe", "--repeat=x"});
  EXPECT_EQ(result.status, InitStatus::USAGE_ERROR);
  EXPECT_EQ(result.output,
            "sueve: error: invalid value 'x' for --repeat: expected an integer "
            "of 1 or more\n\n" +
                std::string(sueve::detail::usage_text()));
  EXPECT_TRUE(result.flushed);
}

TEST(EntryInitTest, WritesNothingWhenReady) {
  const InitResult result = captured_init({"exe", "--shuffle"});
  EXPECT_EQ(result.status, InitStatus::READY);
  EXPECT_EQ(result.output, "");
}

TEST(EntryInitTest, StoresTheRunConfig) {
  const InitResult result =
      captured_init({"exe", "--filter=A.*", "--repeat=3", "--shuffle",
                     "--seed=7", "--color=always", "--location-style=gcc",
                     "--fail-fast", "--break-on-failure", "--list-tests"});
  EXPECT_EQ(result.status, InitStatus::READY);
  const RunConfig& config = stored_run_config();
  EXPECT_EQ(config.filter, "A.*");
  EXPECT_EQ(config.repeat, 3);
  EXPECT_TRUE(config.shuffle);
  EXPECT_EQ(config.seed, 7U);
  EXPECT_EQ(config.color, ColorMode::ALWAYS);
  EXPECT_EQ(config.location_style, LocationStyle::GCC);
  EXPECT_TRUE(config.fail_fast);
  EXPECT_TRUE(config.break_on_failure);
  EXPECT_TRUE(config.list_tests);
}

TEST(EntryInitTest, StoresTheStatus) {
  captured_init({"exe", "--help"});
  EXPECT_EQ(stored_init_status(), InitStatus::HELP_SHOWN);
  captured_init({"exe", "--repeat=x"});
  EXPECT_EQ(stored_init_status(), InitStatus::USAGE_ERROR);
  captured_init({"exe"});
  EXPECT_EQ(stored_init_status(), InitStatus::READY);
}

TEST(EntryInitTest, ReplacesTheStoredRunConfig) {
  captured_init({"exe", "--repeat=3", "--fail-fast"});
  captured_init({"exe"});
  EXPECT_EQ(stored_run_config().repeat, 1);
  EXPECT_FALSE(stored_run_config().fail_fast);
}

TEST(EntryRunTest, ReturnsZeroAfterHelpAndRunsNothing) {
  captured_init({"exe", TARGET_FILTER_FLAG, "--help"});
  const RunResult result = captured_run_all();
  EXPECT_EQ(result.exit_code, 0);
  EXPECT_EQ(result.target_runs, 0);
  EXPECT_EQ(result.output, "");
}

TEST(EntryRunTest, ReturnsTwoAfterAUsageErrorAndRunsNothing) {
  captured_init({"exe", TARGET_FILTER_FLAG, "--repeat=x"});
  const RunResult result = captured_run_all();
  EXPECT_EQ(result.exit_code, 2);
  EXPECT_EQ(result.target_runs, 0);
  EXPECT_EQ(result.output, "");
}

TEST(EntryRunTest, RunsWithTheStoredConfigAndTheDefaultHost) {
  captured_init({"exe", TARGET_FILTER_FLAG, "--repeat=2", "--color=always"});
  const RunResult result = captured_run_all();
  EXPECT_EQ(result.exit_code, 0);
  EXPECT_EQ(result.target_runs, 2);
  EXPECT_TRUE(result.output.ends_with("\x1b[32m[  PASSED  ]\x1b[0m 1 test.\n"))
      << result.output;
}

TEST(EntryRunTest, ReturnsTheExitCodeOfTheRun) {
  captured_init({"exe", TARGET_FILTER_FLAG});
  const RunResult result = captured_run_all(fail);
  EXPECT_EQ(result.exit_code, 1);
  EXPECT_EQ(result.target_runs, 1);
}

TEST(EntryRunTest, InitDuringTheRunHasNoEffectOnThatRun) {
  captured_init({"exe", TARGET_FILTER_FLAG, "--repeat=3"});
  const RunResult result = captured_run_all(call_init_and_fail);
  EXPECT_EQ(result.exit_code, 1);
  EXPECT_EQ(result.target_runs, 3);
  EXPECT_EQ(stored_run_config().filter, "None.*");
}

TEST(EntryRunWithHostTest, UsesOnlyItsParameters) {
  captured_init({"exe", "--filter=None.*", "--repeat=x"});
  sueve_test::FakeHost host;
  const RunResult result = run_failing_target(
      {.filter = TARGET_FILTER, .repeat = 2, .color = ColorMode::NEVER}, host);
  EXPECT_EQ(result.exit_code, 1);
  EXPECT_EQ(result.target_runs, 2);
  EXPECT_EQ(result.output, "");
  EXPECT_TRUE(host.text().ends_with(" 1 FAILED TEST\n")) << host.text();
}

TEST(EntryRunWithHostTest, ListsTheTestsOnTheGivenHost) {
  sueve_test::FakeHost host;
  const RunResult result =
      run_failing_target({.filter = TARGET_FILTER, .list_tests = true}, host);
  EXPECT_EQ(result.exit_code, 0);
  EXPECT_EQ(result.output, "");
  EXPECT_EQ(host.text(), "EntryTarget.Runs\n");
}

TEST(EntryRunWithHostTest, DoesNotCallInit) {
  captured_init({"exe", "--filter=None.*", "--repeat=x"});
  sueve_test::FakeHost host;
  const RunResult result = run_failing_target({.filter = TARGET_FILTER}, host);
  EXPECT_EQ(result.target_runs, 1);
  EXPECT_EQ(stored_init_status(), InitStatus::USAGE_ERROR);
  EXPECT_EQ(stored_run_config().filter, "None.*");
}

struct BenchNumbers {
  int bench_samples = 0;
  int bench_time_ms = 0;
};

BenchNumbers seen_numbers;

void see_numbers() {
  if (const sueve::detail::CurrentRun* run = sueve::detail::current_run()) {
    seen_numbers = {.bench_samples = run->config.bench_samples,
                    .bench_time_ms = run->config.bench_time_ms};
  }
}

BenchNumbers numbers_seen_with(int bench_samples, int bench_time_ms) {
  sueve_test::FakeHost host;
  seen_numbers = {};
  captured_run(see_numbers, [&] {
    return sueve::run_all({.filter = TARGET_FILTER,
                           .bench_samples = bench_samples,
                           .bench_time_ms = bench_time_ms},
                          host);
  });
  return seen_numbers;
}

TEST(EntryRunWithHostTest, RaisesTheBenchNumbersToTheirMinimum) {
  for (const int number : {std::numeric_limits<int>::min(), -1, 0}) {
    const BenchNumbers seen = numbers_seen_with(number, number);
    EXPECT_EQ(seen.bench_samples, 5);
    EXPECT_EQ(seen.bench_time_ms, 1);
  }
  EXPECT_EQ(numbers_seen_with(4, 2).bench_samples, 5);
}

TEST(EntryRunWithHostTest, KeepsTheBenchNumbersFromTheirMinimumUp) {
  EXPECT_EQ(numbers_seen_with(5, 1).bench_samples, 5);
  EXPECT_EQ(numbers_seen_with(5, 1).bench_time_ms, 1);
  EXPECT_EQ(numbers_seen_with(6, 2).bench_samples, 6);
  EXPECT_EQ(numbers_seen_with(6, 2).bench_time_ms, 2);
}

int seen_property_cases = 0;

void see_property_cases() {
  if (const sueve::detail::CurrentRun* run = sueve::detail::current_run()) {
    seen_property_cases = run->config.property_cases;
  }
}

int property_cases_seen_with(int property_cases) {
  sueve_test::FakeHost host;
  seen_property_cases = 0;
  captured_run(see_property_cases, [&] {
    return sueve::run_all(
        {.filter = TARGET_FILTER, .property_cases = property_cases}, host);
  });
  return seen_property_cases;
}

TEST(EntryRunWithHostTest, RaisesThePropertyCasesToTheirMinimum) {
  EXPECT_EQ(property_cases_seen_with(std::numeric_limits<int>::min()), 1);
  EXPECT_EQ(property_cases_seen_with(0), 1);
  EXPECT_EQ(property_cases_seen_with(1), 1);
  EXPECT_EQ(property_cases_seen_with(2), 2);
}

class OrderReporter final : public sueve::Reporter {
 public:
  OrderReporter(std::string name, const sueve_test::FakeHost& host,
                std::vector<std::string>& log)
      : _name(std::move(name)), _host(&host), _log(&log) {}

  void on_run_start(const sueve::RunInfo& /*info*/) override {
    record("run_start");
  }
  void on_test_start(const sueve::TestCase& /*test_case*/) override {
    const bool console_was_first =
        _host->text().ends_with("[ RUN      ] EntryTarget.Runs\n");
    record(console_was_first ? "test_start after console"
                             : "test_start before console");
  }
  void on_run_end(const sueve::RunSummary& /*summary*/) override {
    record("run_end");
  }

 private:
  void record(std::string_view event) {
    _log->push_back(_name + " " + std::string(event));
  }

  std::string _name;
  const sueve_test::FakeHost* _host;
  std::vector<std::string>* _log;
};

TEST(EntryRunWithHostTest, ReportsToTheConsoleThenToEachReporterInOrder) {
  sueve_test::FakeHost host;
  std::vector<std::string> log;
  OrderReporter first("first", host, log);
  OrderReporter second("second", host, log);
  const std::array<sueve::Reporter*, 2> reporters{&first, &second};
  run_failing_target({.filter = TARGET_FILTER}, host, reporters);
  EXPECT_EQ(log,
            (std::vector<std::string>{"first run_start", "second run_start",
                                      "first test_start after console",
                                      "second test_start after console",
                                      "first run_end", "second run_end"}));
}

TEST(EntryRunWithHostTest, IgnoresNullReporters) {
  sueve_test::FakeHost host;
  sueve_test::EventRecorder recorder;
  const std::array<sueve::Reporter*, 3> reporters{nullptr, &recorder, nullptr};
  const RunResult result =
      run_failing_target({.filter = TARGET_FILTER}, host, reporters);
  EXPECT_EQ(result.exit_code, 1);
  ASSERT_FALSE(recorder.events().empty());
  EXPECT_EQ(recorder.events().back(), "run_end 1");
}

TEST(EntryRunWithHostTest, ReturnsTheExitCodeForAnInvalidFilter) {
  sueve_test::FakeHost host;
  const RunResult result = run_failing_target({.filter = "a-b-c"}, host);
  EXPECT_EQ(result.exit_code, 2);
  EXPECT_EQ(result.target_runs, 0);
}

bool contains(std::string_view text, std::string_view part) {
  return text.find(part) != std::string_view::npos;
}

std::string_view color_of_run(ColorMode mode, bool sink_supports_color) {
  sueve_test::FakeHost host;
  host.output().set_supports_color(sink_supports_color);
  run_failing_target({.filter = TARGET_FILTER, .color = mode}, host);
  if (contains(host.text(), "\x1b[31m[  FAILED  ]\x1b[0m EntryTarget.Runs")) {
    return "red";
  }
  return contains(host.text(), "\n[  FAILED  ] EntryTarget.Runs") ? "plain"
                                                                  : "none";
}

TEST(EntryRunWithHostTest, ColorComesFromTheConfigAndTheSink) {
  EXPECT_EQ(color_of_run(ColorMode::AUTO, true), "red");
  EXPECT_EQ(color_of_run(ColorMode::AUTO, false), "plain");
  EXPECT_EQ(color_of_run(ColorMode::ALWAYS, false), "red");
  EXPECT_EQ(color_of_run(ColorMode::NEVER, true), "plain");
}

std::string_view location_style_of_run(LocationStyle config_style,
                                       LocationStyle host_style) {
  sueve_test::FakeHost host;
  host.set_location_style(host_style);
  run_failing_target({.filter = TARGET_FILTER, .location_style = config_style},
                     host);
  if (contains(host.text(), "): error: Failed\nplanted\n")) {
    return "msvc";
  }
  return contains(host.text(), ": error: Failed\nplanted\n") ? "gcc" : "none";
}

TEST(EntryRunWithHostTest, LocationStyleComesFromTheConfigAndTheHost) {
  using enum LocationStyle;
  EXPECT_EQ(location_style_of_run(AUTO, MSVC), "msvc");
  EXPECT_EQ(location_style_of_run(AUTO, GCC), "gcc");
  EXPECT_EQ(location_style_of_run(MSVC, GCC), "msvc");
  EXPECT_EQ(location_style_of_run(GCC, MSVC), "gcc");
}

}  // namespace
