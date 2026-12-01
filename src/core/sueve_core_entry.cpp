#include "sueve/sueve_core_entry.hpp"

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "bench/sueve_bench_baseline.hpp"
#include "bench/sueve_bench_baseline_file.hpp"
#include "core/sueve_core_allowed_skips.hpp"
#include "core/sueve_core_cli.hpp"
#include "core/sueve_core_config_errors.hpp"
#include "core/sueve_core_console_reporter.hpp"
#include "core/sueve_core_context_impl.hpp"
#include "core/sueve_core_entry_impl.hpp"
#include "core/sueve_core_gate.hpp"
#include "core/sueve_core_run_minimums.hpp"
#include "core/sueve_core_runner.hpp"
#include "host/sueve_host_environment.hpp"
#include "report/sueve_report_environment.hpp"
#include "report/sueve_report_results_output.hpp"
#include "report/sueve_report_results_reader.hpp"
#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_core_registry.hpp"
#include "sueve/sueve_core_run_config.hpp"
#include "sueve/sueve_core_test_case.hpp"
#include "sueve/sueve_host.hpp"
#include "sueve/sueve_unit_compare.hpp"

namespace sueve {

namespace {

constexpr int EXIT_CODE_PASSED = 0;
constexpr int EXIT_CODE_HELP_SHOWN = 0;
constexpr int EXIT_CODE_FAILED = 1;
constexpr int EXIT_CODE_USAGE_ERROR = 2;

constexpr const char* OTHER_BUILD_ERROR =
    "The baseline has a different compiler, pointer size or NDEBUG. No test "
    "cases ran.";

struct EntryState {
  RunConfig config;
  InitStatus status = InitStatus::READY;
};

EntryState& entry_state() {
  static EntryState state;
  return state;
}

std::string environment_text(const char* name) {
  return detail::environment_value(name).value_or(std::string());
}

detail::Environment read_environment() {
  return {.sueve_filter = environment_text("SUEVE_FILTER"),
          .sueve_seed = environment_text("SUEVE_SEED"),
          .sueve_color = environment_text("SUEVE_COLOR"),
          .no_color = environment_text("NO_COLOR")};
}

std::span<const char* const> arguments(int argc, const char* const* argv) {
  if (argc <= 0 || argv == nullptr) {
    return {};
  }
  return {argv, static_cast<std::size_t>(argc)};
}

void remove_arguments(int& argc, char** argv,
                      const std::vector<int>& removed_indexes) {
  if (argv == nullptr) {
    return;
  }
  int kept = std::min(argc, 1);
  for (int index = kept; index < argc; ++index) {
    if (!std::ranges::binary_search(removed_indexes, index)) {
      argv[kept++] = argv[index];
    }
  }
  if (kept < argc) {
    argv[kept] = nullptr;
  }
  argc = kept;
}

void print_result(const detail::CliResult& result) {
  if (result.status == InitStatus::READY) {
    return;
  }
  OutputSink& output = default_host().output();
  if (result.status == InitStatus::USAGE_ERROR) {
    output.write("sueve: error: " + result.error + "\n\n");
  }
  output.write(detail::usage_text());
  output.flush();
}

detail::SeedNote seed_note(const RunConfig& config) {
  return detail::selects_property(registered_tests(), config)
             ? detail::SeedNote::ALWAYS
             : detail::SeedNote::ONLY_WITH_SHUFFLE;
}

detail::ConsoleReporter make_console_reporter(const RunConfig& config,
                                              Host& host) {
  OutputSink& output = host.output();
  return {output, detail::use_color(config.color, output.supports_color()),
          detail::resolve_location_style(config.location_style,
                                         host.default_location_style()),
          seed_note(config)};
}

// NaN stays NaN, so that it is an error. In this order of the arguments,
// std::max() loses NaN in each build, so a test finds a missing is_nan(). In
// the other order, it loses NaN only with fast math.
double raised_threshold(const double& threshold) {
  return detail::is_nan(threshold)
             ? threshold
             : std::max(detail::MIN_BENCH_THRESHOLD, threshold);
}

RunConfig raised_to_minimums(RunConfig config) {
  config.bench_samples =
      std::max(config.bench_samples, detail::MIN_BENCH_SAMPLES);
  config.bench_time_ms =
      std::max(config.bench_time_ms, detail::MIN_BENCH_TIME_MS);
  config.bench_threshold = raised_threshold(config.bench_threshold);
  config.property_cases =
      std::max(config.property_cases, detail::MIN_PROPERTY_CASES);
  return config;
}

std::vector<Reporter*> existing_reporters(
    std::vector<Reporter*> reporters,
    std::span<Reporter* const> extra_reporters) {
  std::ranges::copy(extra_reporters, std::back_inserter(reporters));
  std::erase(reporters, nullptr);
  return reporters;
}

struct RunSetup {
  std::vector<std::string> errors;
  std::optional<detail::RecordedResults> recorded = std::nullopt;
  detail::AllowedSkips allowed_skips;
};

void read_baseline(const std::string& path, Host& host, RunSetup& setup) {
  detail::BaselineReading reading = detail::read_baseline(path, host);
  if (auto* const recorded = std::get_if<detail::RecordedResults>(&reading)) {
    setup.recorded = std::move(*recorded);
  } else {
    setup.errors.push_back(*std::get_if<std::string>(&reading));
  }
}

void read_allowed_skips(const std::string& path, Host& host, RunSetup& setup) {
  detail::AllowedSkipsReading reading = detail::read_allowed_skips(path, host);
  if (auto* const names = std::get_if<detail::AllowedSkips>(&reading)) {
    setup.allowed_skips = std::move(*names);
  } else {
    setup.errors.push_back(*std::get_if<std::string>(&reading));
  }
}

void read_files(const RunConfig& config, Host& host, RunSetup& setup) {
  if (config.baseline_path.has_value()) {
    read_baseline(*config.baseline_path, host, setup);
  }
  if (config.allowed_skips_path.has_value()) {
    read_allowed_skips(*config.allowed_skips_path, host, setup);
  }
}

// The results file can be the baseline file, so the baseline is read first. A
// required baseline and a file of allowed skips get no start file.
RunSetup set_up(const RunConfig& config, Host& host,
                detail::ResultsOutput& results) {
  RunSetup setup;
  setup.errors = detail::config_errors(config);
  if (detail::replaces_required_baseline(config) ||
      detail::replaces_allowed_skips(config)) {
    return setup;
  }
  if (setup.errors.empty() && !config.list_tests) {
    read_files(config, host, setup);
  }
  if (const std::optional<std::string> error = results.start()) {
    setup.errors.push_back(*error);
  }
  return setup;
}

bool has_benchmark(std::span<const TestCase> tests) {
  return std::ranges::any_of(tests, [](const TestCase& test_case) {
    return test_case.kind == Kind::BENCH;
  });
}

// A required comparison that cannot occur must not pass.
void check_required_baseline(const detail::Baseline& baseline,
                             const RunConfig& config, RunSetup& setup) {
  if (!baseline.has_usable_benchmark()) {
    setup.errors.push_back("The baseline file '" +
                           config.baseline_path.value_or("") +
                           "' has no benchmarks. No test cases ran.");
  } else if (!baseline.is_comparable()) {
    setup.errors.emplace_back(OTHER_BUILD_ERROR);
  }
}

std::unique_ptr<const detail::Baseline> make_baseline(
    RunSetup& setup, const RunConfig& config, std::span<const TestCase> tests) {
  if (!setup.recorded.has_value()) {
    return nullptr;
  }
  auto baseline = std::make_unique<const detail::Baseline>(
      *setup.recorded, detail::build_environment(detail::ndebug_of(tests)),
      config.bench_threshold, tests);
  if (config.fail_on_regression && has_benchmark(tests)) {
    check_required_baseline(*baseline, config, setup);
  }
  return baseline;
}

std::unique_ptr<detail::Gate> make_gate(RunSetup& setup,
                                        const RunConfig& config) {
  return config.strict && !config.list_tests
             ? std::make_unique<detail::Gate>(std::move(setup.allowed_skips))
             : nullptr;
}

std::optional<detail::GateResult> result_of(const detail::Gate* gate) {
  return gate != nullptr ? std::optional(gate->result()) : std::nullopt;
}

// The scope keeps the checks and the failures of the sink away from the test
// case that called a nested run.
void print_gate(const detail::CurrentRun& run,
                std::span<Reporter* const> reporters,
                detail::ConsoleReporter& console,
                const detail::GateResult& gate) {
  const detail::CurrentRunScope scope(detail::EarlierFailures::TAKE, run.config,
                                      run.host);
  console.write_gate(gate);
  detail::send_run_level_failures(reporters);
}

}  // namespace

InitStatus init(int& argc, char** argv, ExtraArgs extra) {
  detail::CliResult result = detail::parse_command_line(
      arguments(argc, argv), read_environment(), extra);
  remove_arguments(argc, argv, result.recognized_indexes);
  print_result(result);
  entry_state() = {.config = std::move(result.config), .status = result.status};
  return result.status;
}

int run_all() {
  switch (detail::stored_init_status()) {
    case InitStatus::HELP_SHOWN:
      return EXIT_CODE_HELP_SHOWN;
    case InitStatus::USAGE_ERROR:
      return EXIT_CODE_USAGE_ERROR;
    case InitStatus::READY:
      break;
  }
  return run_all(detail::stored_run_config(), default_host());
}

int run_all(const RunConfig& config, Host& host,
            std::span<Reporter* const> extra_reporters) {
  const detail::RunPlace place = detail::current_run() == nullptr
                                     ? detail::RunPlace::OUTERMOST
                                     : detail::RunPlace::NESTED;
  return detail::run_and_write_results(config, host, extra_reporters, place);
}

namespace detail {

// The host can register test cases, so the list of them is read after the calls
// of the host.
int run_and_write_results(const RunConfig& config, Host& host,
                          std::span<Reporter* const> extra_reporters,
                          RunPlace place) {
  const RunConfig raised = raised_to_minimums(config);
  ResultsOutput results(raised, host, place);
  RunSetup setup = set_up(raised, host, results);
  ConsoleReporter console = make_console_reporter(raised, host);
  const std::vector<Reporter*> reporters =
      existing_reporters({&console, results.collector()}, extra_reporters);
  const std::span<const TestCase> tests = registered_tests();
  results.set_tests(tests);
  const std::unique_ptr<const Baseline> baseline =
      make_baseline(setup, raised, tests);
  const std::unique_ptr<Gate> gate = make_gate(setup, raised);
  const int exit_code =
      setup.errors.empty()
          ? run_tests_with_extras(
                tests, {.config = raised, .host = host}, reporters,
                {.baseline = baseline.get(), .gate = gate.get()})
          : stop_at_setup_errors(tests, {.config = raised, .host = host},
                                 reporters, setup.errors);
  const std::optional<GateResult> gate_result = result_of(gate.get());
  if (gate_result.has_value()) {
    print_gate({.config = raised, .host = host}, reporters, console,
               *gate_result);
  }
  const std::optional<std::string> error =
      results.finish(exit_code, gate_result);
  const bool failed =
      results.collector() != nullptr &&
      report_after_run({.config = raised, .host = host}, reporters, error);
  return failed && exit_code == EXIT_CODE_PASSED ? EXIT_CODE_FAILED : exit_code;
}

const RunConfig& stored_run_config() { return entry_state().config; }

InitStatus stored_init_status() { return entry_state().status; }

}  // namespace detail

}  // namespace sueve
