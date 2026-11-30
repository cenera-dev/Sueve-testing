#include "sueve/sueve_core_entry.hpp"

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "core/sueve_core_cli.hpp"
#include "core/sueve_core_console_reporter.hpp"
#include "core/sueve_core_context_impl.hpp"
#include "core/sueve_core_entry_impl.hpp"
#include "core/sueve_core_run_minimums.hpp"
#include "core/sueve_core_runner.hpp"
#include "host/sueve_host_environment.hpp"
#include "report/sueve_report_results_output.hpp"
#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_core_registry.hpp"
#include "sueve/sueve_core_run_config.hpp"
#include "sueve/sueve_core_test_case.hpp"
#include "sueve/sueve_host.hpp"

namespace sueve {

namespace {

constexpr int EXIT_CODE_PASSED = 0;
constexpr int EXIT_CODE_HELP_SHOWN = 0;
constexpr int EXIT_CODE_FAILED = 1;
constexpr int EXIT_CODE_USAGE_ERROR = 2;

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

RunConfig raised_to_minimums(RunConfig config) {
  config.bench_samples =
      std::max(config.bench_samples, detail::MIN_BENCH_SAMPLES);
  config.bench_time_ms =
      std::max(config.bench_time_ms, detail::MIN_BENCH_TIME_MS);
  return config;
}

std::vector<Reporter*> existing_reporters(
    std::vector<Reporter*> reporters,
    std::span<Reporter* const> extra_reporters) {
  std::ranges::copy(extra_reporters, std::back_inserter(reporters));
  std::erase(reporters, nullptr);
  return reporters;
}

std::vector<std::string> setup_errors(detail::ResultsOutput& results) {
  std::vector<std::string> errors;
  if (const std::optional<std::string> error = results.start()) {
    errors.push_back(*error);
  }
  return errors;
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
  const std::vector<std::string> errors = setup_errors(results);
  ConsoleReporter console = make_console_reporter(raised, host);
  const std::vector<Reporter*> reporters =
      existing_reporters({&console, results.collector()}, extra_reporters);
  const std::span<const TestCase> tests = registered_tests();
  results.set_tests(tests);
  const int exit_code =
      errors.empty()
          ? run_tests(tests, raised, host, reporters)
          : stop_at_setup_errors(tests, {.config = raised, .host = host},
                                 reporters, errors);
  const std::optional<std::string> error = results.finish(exit_code);
  const bool failed =
      results.collector() != nullptr &&
      report_after_run({.config = raised, .host = host}, reporters, error);
  return failed && exit_code == EXIT_CODE_PASSED ? EXIT_CODE_FAILED : exit_code;
}

const RunConfig& stored_run_config() { return entry_state().config; }

InitStatus stored_init_status() { return entry_state().status; }

}  // namespace detail

}  // namespace sueve
