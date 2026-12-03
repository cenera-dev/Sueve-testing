#include "core/sueve_core_cli.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "core/sueve_core_config_errors.hpp"
#include "core/sueve_core_filter.hpp"
#include "core/sueve_core_finite.hpp"
#include "core/sueve_core_number.hpp"
#include "core/sueve_core_run_minimums.hpp"
#include "core/sueve_core_text.hpp"
#include "sueve/sueve_core_entry.hpp"
#include "sueve/sueve_core_run_config.hpp"

namespace sueve::detail {

namespace {

constexpr std::string_view USAGE =
    "Usage: <test executable> [flags]\n"
    "\n"
    "Flags:\n"
    "  --filter=PATTERN         Run the test cases that match "
    "POSITIVE[-NEGATIVE].\n"
    "                           Each part is a ':' list of patterns with '*' "
    "and '?'.\n"
    "  --repeat=N               Run the selected test cases N times (N >= "
    "1).\n"
    "  --shuffle                Run the test cases in a random order.\n"
    "  --seed=N                 Set the random seed (unsigned 64-bit, 0 = "
    "random).\n"
    "  --color=MODE             Set the colour mode: auto, always or never.\n"
    "  --location-style=STYLE   Set the location style: auto, msvc or gcc.\n"
    "  --reporter=KIND          Set the reporter: console or agent.\n"
    "  --fail-fast              Stop after the first failed test case.\n"
    "  --break-on-failure       Stop in the attached debugger at each "
    "failure.\n"
    "  --list-tests             Print the test case names and run nothing.\n"
    "  --list-format=FORMAT     Set the form of the list: text or machine.\n"
    "                           Needs --list-tests.\n"
    "  --property-cases=N       Run N cases of each property (N >= 1).\n"
    "  --bench                  Measure the benchmarks and run no other test "
    "cases.\n"
    "  --bench-samples=N        Take N samples of each benchmark (N >= 5).\n"
    "                           Needs --bench.\n"
    "  --bench-time=MS          Measure each sample for about MS ms (MS >= "
    "1).\n"
    "                           Needs --bench.\n"
    "  --baseline=FILE          Compare the benchmarks with the results in "
    "FILE.\n"
    "                           Needs --bench.\n"
    "  --bench-threshold=N      Ignore a change of N percent or less (N >= "
    "0).\n"
    "                           Needs --bench.\n"
    "  --fail-on-regression     Fail the run when a benchmark is slower than "
    "in the\n"
    "                           baseline. Needs --bench and --baseline.\n"
    "  --results=FILE           Write the results to FILE in the JSON format.\n"
    "  --strict                 Fail the run when it proves too little, for "
    "example\n"
    "                           with no match, no check or a skip.\n"
    "  --allowed-skips=FILE     Allow the skips of the test cases in FILE.\n"
    "                           Needs --strict.\n"
    "  --skip-exit-code=N       Return N (4 to 255) in place of 0 when a test "
    "case\n"
    "                           is skipped (0 = off).\n"
    "  --help                   Print this usage.\n"
    "\n"
    "Environment variables:\n"
    "  SUEVE_FILTER             Same as --filter.\n"
    "  SUEVE_SEED               Same as --seed.\n"
    "  SUEVE_COLOR              Same as --color.\n"
    "  NO_COLOR                 Any non-empty value: same as --color=never.\n"
    "\n"
    "The command line overrides SUEVE_*. SUEVE_COLOR overrides NO_COLOR.\n";

constexpr std::string_view HELP_FLAG = "--help";
constexpr char VALUE_SEPARATOR = '=';
constexpr std::string_view MATCH_ALL = "*";

using ValueParser = bool (*)(std::string_view value, RunConfig& config);

struct ValueFlag {
  std::string_view name;
  std::string_view placeholder;
  std::string_view expected;
  ValueParser parse;
};

struct SwitchFlag {
  std::string_view name;
  bool RunConfig::* member;
};

template <typename Value>
struct Choice {
  std::string_view name;
  Value value;
};

bool parse_filter(std::string_view value, RunConfig& config) {
  const std::string_view filter = trim_blanks(value);
  if (!is_valid_filter(filter)) {
    return false;
  }
  config.filter = filter.empty() ? MATCH_ALL : filter;
  return true;
}

template <int RunConfig::* Member, int Minimum>
bool parse_integer(std::string_view value, RunConfig& config) {
  int number = 0;
  if (!parse_number(value, number) || number < Minimum) {
    return false;
  }
  config.*Member = number;
  return true;
}

bool parse_threshold(std::string_view value, RunConfig& config) {
  double percent = 0;
  if (!parse_number(value, percent) || !is_finite(percent) ||
      percent < MIN_BENCH_THRESHOLD) {
    return false;
  }
  config.bench_threshold = percent;
  return true;
}

template <std::optional<std::string> RunConfig::* Member>
bool parse_path(std::string_view value, RunConfig& config) {
  if (value.empty()) {
    return false;
  }
  config.*Member = value;
  return true;
}

bool parse_skip_exit_code(std::string_view value, RunConfig& config) {
  int code = 0;
  if (!parse_number(value, code) || !is_valid_skip_exit_code(code)) {
    return false;
  }
  config.skip_exit_code = code;
  return true;
}

bool parse_seed(std::string_view value, RunConfig& config) {
  std::uint64_t seed = 0;
  if (!parse_number(value, seed)) {
    return false;
  }
  config.seed = seed;
  return true;
}

template <typename Value, std::size_t Count>
bool parse_choice(std::string_view text,
                  const std::array<Choice<Value>, Count>& choices,
                  Value& value) {
  const auto found = std::ranges::find(choices, text, &Choice<Value>::name);
  if (found == choices.end()) {
    return false;
  }
  value = found->value;
  return true;
}

constexpr std::array COLOR_CHOICES{
    Choice<ColorMode>{.name = "auto", .value = ColorMode::AUTO},
    Choice<ColorMode>{.name = "always", .value = ColorMode::ALWAYS},
    Choice<ColorMode>{.name = "never", .value = ColorMode::NEVER},
};

constexpr std::array LOCATION_STYLE_CHOICES{
    Choice<LocationStyle>{.name = "auto", .value = LocationStyle::AUTO},
    Choice<LocationStyle>{.name = "msvc", .value = LocationStyle::MSVC},
    Choice<LocationStyle>{.name = "gcc", .value = LocationStyle::GCC},
};

constexpr std::array REPORTER_CHOICES{
    Choice<ReporterKind>{.name = "console", .value = ReporterKind::CONSOLE},
    Choice<ReporterKind>{.name = "agent", .value = ReporterKind::AGENT},
};

constexpr std::array LIST_FORMAT_CHOICES{
    Choice<ListFormat>{.name = "text", .value = ListFormat::TEXT},
    Choice<ListFormat>{.name = "machine", .value = ListFormat::MACHINE},
};

bool parse_list_format(std::string_view value, RunConfig& config) {
  return parse_choice(value, LIST_FORMAT_CHOICES, config.list_format);
}

bool parse_reporter(std::string_view value, RunConfig& config) {
  return parse_choice(value, REPORTER_CHOICES, config.reporter);
}

bool parse_color(std::string_view value, RunConfig& config) {
  return parse_choice(value, COLOR_CHOICES, config.color);
}

bool parse_location_style(std::string_view value, RunConfig& config) {
  return parse_choice(value, LOCATION_STYLE_CHOICES, config.location_style);
}

static_assert(MIN_REPEAT == 1 && MIN_BENCH_SAMPLES == 5 &&
                  MIN_BENCH_TIME_MS == 1 && MIN_BENCH_THRESHOLD == 0 &&
                  MIN_PROPERTY_CASES == 1 && MIN_SKIP_EXIT_CODE == 4 &&
                  MAX_SKIP_EXIT_CODE == 255,
              "the usage and the expected values have these numbers");

constexpr std::array VALUE_FLAGS{
    ValueFlag{.name = "--filter",
              .placeholder = "PATTERN",
              .expected = "a filter with at most one '-'",
              .parse = parse_filter},
    ValueFlag{.name = "--repeat",
              .placeholder = "N",
              .expected = "an integer of 1 or more",
              .parse = parse_integer<&RunConfig::repeat, MIN_REPEAT>},
    ValueFlag{.name = "--seed",
              .placeholder = "N",
              .expected = "an unsigned 64-bit integer",
              .parse = parse_seed},
    ValueFlag{.name = "--color",
              .placeholder = "MODE",
              .expected = "auto, always or never",
              .parse = parse_color},
    ValueFlag{.name = "--location-style",
              .placeholder = "STYLE",
              .expected = "auto, msvc or gcc",
              .parse = parse_location_style},
    ValueFlag{.name = "--reporter",
              .placeholder = "KIND",
              .expected = "console or agent",
              .parse = parse_reporter},
    ValueFlag{
        .name = "--property-cases",
        .placeholder = "N",
        .expected = "an integer of 1 or more",
        .parse = parse_integer<&RunConfig::property_cases, MIN_PROPERTY_CASES>},
    ValueFlag{
        .name = "--bench-samples",
        .placeholder = "N",
        .expected = "an integer of 5 or more",
        .parse = parse_integer<&RunConfig::bench_samples, MIN_BENCH_SAMPLES>},
    ValueFlag{
        .name = "--bench-time",
        .placeholder = "MS",
        .expected = "an integer of 1 or more",
        .parse = parse_integer<&RunConfig::bench_time_ms, MIN_BENCH_TIME_MS>},
    ValueFlag{.name = "--baseline",
              .placeholder = "FILE",
              .expected = "a file path",
              .parse = parse_path<&RunConfig::baseline_path>},
    ValueFlag{.name = "--bench-threshold",
              .placeholder = "N",
              .expected = "a finite number of 0 or more",
              .parse = parse_threshold},
    ValueFlag{.name = "--results",
              .placeholder = "FILE",
              .expected = "a file path",
              .parse = parse_path<&RunConfig::results_path>},
    ValueFlag{.name = "--allowed-skips",
              .placeholder = "FILE",
              .expected = "a file path",
              .parse = parse_path<&RunConfig::allowed_skips_path>},
    ValueFlag{.name = "--skip-exit-code",
              .placeholder = "N",
              .expected = "0 or an integer of 4 to 255",
              .parse = parse_skip_exit_code},
    ValueFlag{.name = "--list-format",
              .placeholder = "FORMAT",
              .expected = "text or machine",
              .parse = parse_list_format},
};

constexpr std::array SWITCH_FLAGS{
    SwitchFlag{.name = "--shuffle", .member = &RunConfig::shuffle},
    SwitchFlag{.name = "--fail-fast", .member = &RunConfig::fail_fast},
    SwitchFlag{.name = "--break-on-failure",
               .member = &RunConfig::break_on_failure},
    SwitchFlag{.name = "--list-tests", .member = &RunConfig::list_tests},
    SwitchFlag{.name = "--bench", .member = &RunConfig::bench},
    SwitchFlag{.name = "--fail-on-regression",
               .member = &RunConfig::fail_on_regression},
    SwitchFlag{.name = "--strict", .member = &RunConfig::strict},
};

template <typename Flag, std::size_t Count>
constexpr const Flag* find_flag(const std::array<Flag, Count>& flags,
                                std::string_view name) {
  const auto found = std::ranges::find(flags, name, &Flag::name);
  return found == flags.end() ? nullptr : &*found;
}

struct Requirement {
  std::string_view flag;
  std::string_view needed;
};

constexpr std::array REQUIREMENTS{
    Requirement{.flag = "--bench-samples", .needed = "--bench"},
    Requirement{.flag = "--bench-time", .needed = "--bench"},
    Requirement{.flag = "--bench-threshold", .needed = "--bench"},
    Requirement{.flag = "--baseline", .needed = "--bench"},
    Requirement{.flag = "--fail-on-regression", .needed = "--bench"},
    Requirement{.flag = "--fail-on-regression", .needed = "--baseline"},
    Requirement{.flag = "--allowed-skips", .needed = "--strict"},
    Requirement{.flag = "--list-format", .needed = "--list-tests"},
};

constexpr bool is_flag(std::string_view name) {
  return find_flag(SWITCH_FLAGS, name) != nullptr ||
         find_flag(VALUE_FLAGS, name) != nullptr;
}

static_assert(std::ranges::all_of(REQUIREMENTS,
                                  [](const Requirement& requirement) {
                                    return is_flag(requirement.flag) &&
                                           is_flag(requirement.needed);
                                  }));

struct EnvironmentVariable {
  std::string_view name;
  std::string Environment::* value;
  const ValueFlag* flag;
};

constexpr std::array ENVIRONMENT_VARIABLES{
    EnvironmentVariable{.name = "SUEVE_FILTER",
                        .value = &Environment::sueve_filter,
                        .flag = find_flag(VALUE_FLAGS, "--filter")},
    EnvironmentVariable{.name = "SUEVE_SEED",
                        .value = &Environment::sueve_seed,
                        .flag = find_flag(VALUE_FLAGS, "--seed")},
    EnvironmentVariable{.name = "SUEVE_COLOR",
                        .value = &Environment::sueve_color,
                        .flag = find_flag(VALUE_FLAGS, "--color")},
};

static_assert(std::ranges::none_of(ENVIRONMENT_VARIABLES,
                                   [](const EnvironmentVariable& variable) {
                                     return variable.flag == nullptr;
                                   }));

struct Argument {
  std::string_view name;
  std::string_view value;
  bool has_value = false;
};

Argument split_argument(std::string_view text) {
  const std::size_t separator = text.find(VALUE_SEPARATOR);
  if (separator == std::string_view::npos) {
    return {.name = text, .value = {}};
  }
  return {.name = text.substr(0, separator),
          .value = text.substr(separator + 1),
          .has_value = true};
}

class Parser {
 public:
  Parser(const Environment& environment, ExtraArgs extra) : _extra(extra) {
    if (!environment.no_color.empty()) {
      _result.config.color = ColorMode::NEVER;
    }
    for (const EnvironmentVariable& variable : ENVIRONMENT_VARIABLES) {
      apply_environment(variable, environment.*variable.value);
    }
  }

  void apply_argument(int index, std::string_view text) {
    if (apply_flag(split_argument(text))) {
      _result.recognized_indexes.push_back(index);
    } else if (_extra == ExtraArgs::REJECT) {
      report_error("unexpected argument '" + std::string(text) + "'");
    }
  }

  CliResult finish() {
    check_requirements();
    if (_help_requested) {
      _result.status = InitStatus::HELP_SHOWN;
      _result.error.clear();
    } else if (!_result.error.empty()) {
      _result.status = InitStatus::USAGE_ERROR;
    }
    return std::move(_result);
  }

 private:
  bool apply_flag(const Argument& argument) {
    if (argument.name == HELP_FLAG) {
      if (accepts_switch(argument)) {
        _help_requested = true;
      }
      return true;
    }
    if (const SwitchFlag* flag = find_flag(SWITCH_FLAGS, argument.name)) {
      if (accepts_switch(argument)) {
        _result.config.*flag->member = true;
      }
      _used_flags.push_back(flag->name);
      return true;
    }
    if (const ValueFlag* flag = find_flag(VALUE_FLAGS, argument.name)) {
      apply_value(*flag, argument);
      _used_flags.push_back(flag->name);
      return true;
    }
    return false;
  }

  void report_error(std::string error) {
    if (_result.error.empty()) {
      _result.error = std::move(error);
    }
  }

  void report_invalid_value(std::string_view source, std::string_view value,
                            std::string_view expected) {
    report_error("invalid value '" + std::string(value) + "' for " +
                 std::string(source) + ": expected " + std::string(expected));
  }

  void apply_environment(const EnvironmentVariable& variable,
                         std::string_view value) {
    if (!value.empty() && !variable.flag->parse(value, _result.config)) {
      report_invalid_value(variable.name, value, variable.flag->expected);
    }
  }

  bool accepts_switch(const Argument& argument) {
    if (argument.has_value) {
      report_error(std::string(argument.name) + " takes no value");
    }
    return !argument.has_value;
  }

  void apply_value(const ValueFlag& flag, const Argument& argument) {
    if (!argument.has_value) {
      report_error(std::string(flag.name) +
                   " needs a value: " + std::string(flag.name) + "=" +
                   std::string(flag.placeholder));
    } else if (!flag.parse(argument.value, _result.config)) {
      report_invalid_value(flag.name, argument.value, flag.expected);
    }
  }

  bool is_used(std::string_view flag) const {
    return std::ranges::find(_used_flags, flag) != _used_flags.end();
  }

  void check_requirements() {
    for (const Requirement& requirement : REQUIREMENTS) {
      if (is_used(requirement.flag) && !is_used(requirement.needed)) {
        report_error(std::string(requirement.flag) + " needs " +
                     std::string(requirement.needed));
      }
    }
    if (replaces_required_baseline(_result.config)) {
      report_error(
          "--results and --baseline name the same file with "
          "--fail-on-regression");
    }
    if (replaces_allowed_skips(_result.config)) {
      report_error("--results and --allowed-skips name the same file");
    }
  }

  ExtraArgs _extra;
  std::vector<std::string_view> _used_flags;
  CliResult _result;
  bool _help_requested = false;
};

}  // namespace

CliResult parse_command_line(std::span<const char* const> argv,
                             const Environment& environment, ExtraArgs extra) {
  Parser parser(environment, extra);
  int index = 0;
  for (const char* const argument : argv) {
    if (index > 0) {
      parser.apply_argument(index, argument);
    }
    ++index;
  }
  return parser.finish();
}

std::string_view usage_text() { return USAGE; }

}  // namespace sueve::detail
