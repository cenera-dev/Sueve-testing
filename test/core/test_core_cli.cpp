#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "core/sueve_core_cli.hpp"
#include "sueve/sueve_core_entry.hpp"
#include "sueve/sueve_core_run_config.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

using sueve::ColorMode;
using sueve::ExtraArgs;
using sueve::InitStatus;
using sueve::ListFormat;
using sueve::LocationStyle;
using sueve::ReporterKind;
using sueve::RunConfig;
using sueve::detail::CliResult;
using sueve::detail::Environment;
using sueve::detail::parse_command_line;
using sueve::detail::usage_text;

using Arguments = std::initializer_list<const char*>;

Environment filter_variable(const std::string& value) {
  Environment environment;
  environment.sueve_filter = value;
  return environment;
}

Environment seed_variable(const std::string& value) {
  Environment environment;
  environment.sueve_seed = value;
  return environment;
}

Environment color_variable(const std::string& value) {
  Environment environment;
  environment.sueve_color = value;
  return environment;
}

Environment no_color(const std::string& value) {
  Environment environment;
  environment.no_color = value;
  return environment;
}

CliResult parse(Arguments arguments, const Environment& environment = {},
                ExtraArgs extra = ExtraArgs::ALLOW) {
  std::vector<const char*> argv{"sueve_tests"};
  argv.insert(argv.end(), arguments);
  return parse_command_line(argv, environment, extra);
}

CliResult parse_and_reject_extra(Arguments arguments) {
  return parse(arguments, {}, ExtraArgs::REJECT);
}

std::string usage_error(Arguments arguments,
                        const Environment& environment = {}) {
  const CliResult result = parse(arguments, environment);
  return result.status == InitStatus::USAGE_ERROR ? result.error
                                                  : "no usage error";
}

bool is_ready(const CliResult& result) {
  return result.status == InitStatus::READY && result.error.empty();
}

bool is_help(const CliResult& result) {
  return result.status == InitStatus::HELP_SHOWN && result.error.empty();
}

bool is_usage_error(const CliResult& result) {
  return result.status == InitStatus::USAGE_ERROR && !result.error.empty();
}

bool is_refused(const char* argument) {
  return is_usage_error(parse({argument}));
}

std::string filter_of(const CliResult& result) {
  return is_ready(result) ? result.config.filter : "not ready";
}

std::string filter_from_variable(const std::string& value) {
  return filter_of(parse({}, filter_variable(value)));
}

std::string filter_flag(const char* argument) {
  return filter_of(parse({argument}));
}

bool usage_lists(const std::string& name) {
  return usage_text().find("\n  " + name + " ") != std::string_view::npos;
}

std::string joined(Arguments arguments) {
  std::string text;
  for (const char* const argument : arguments) {
    text.append(" ").append(argument);
  }
  return text;
}

RunConfig accepted_config(Arguments arguments,
                          const Environment& environment = {}) {
  const CliResult result = parse(arguments, environment);
  EXPECT_TRUE(is_ready(result))
      << "arguments:" << joined(arguments) << ", error: " << result.error;
  return result.config;
}

void expect_measurement_options(const RunConfig& config,
                                const RunConfig& expected) {
  EXPECT_EQ(config.bench, expected.bench);
  EXPECT_EQ(config.bench_samples, expected.bench_samples);
  EXPECT_EQ(config.bench_time_ms, expected.bench_time_ms);
  EXPECT_EQ(config.bench_threshold, expected.bench_threshold);
  EXPECT_EQ(config.fail_on_regression, expected.fail_on_regression);
  EXPECT_EQ(config.property_cases, expected.property_cases);
  EXPECT_EQ(config.results_path, expected.results_path);
  EXPECT_EQ(config.baseline_path, expected.baseline_path);
  EXPECT_EQ(config.strict, expected.strict);
  EXPECT_EQ(config.allowed_skips_path, expected.allowed_skips_path);
}

void expect_config(const RunConfig& config, const RunConfig& expected) {
  EXPECT_EQ(config.filter, expected.filter);
  EXPECT_EQ(config.repeat, expected.repeat);
  EXPECT_EQ(config.seed, expected.seed);
  EXPECT_EQ(config.color, expected.color);
  EXPECT_EQ(config.location_style, expected.location_style);
  EXPECT_EQ(config.reporter, expected.reporter);
  EXPECT_EQ(config.shuffle, expected.shuffle);
  EXPECT_EQ(config.fail_fast, expected.fail_fast);
  EXPECT_EQ(config.break_on_failure, expected.break_on_failure);
  EXPECT_EQ(config.list_tests, expected.list_tests);
  EXPECT_EQ(config.skip_exit_code, expected.skip_exit_code);
  EXPECT_EQ(config.list_format, expected.list_format);
  expect_measurement_options(config, expected);
}

TEST(CliTest, NoArgumentsGiveTheDefaultConfig) {
  const CliResult result = parse({});
  EXPECT_TRUE(is_ready(result));
  EXPECT_TRUE(result.recognized_indexes.empty());
  expect_config(result.config, {});
}

TEST(CliTest, EmptyArgvGivesTheDefaultConfig) {
  const CliResult result = parse_command_line({}, {});
  EXPECT_TRUE(is_ready(result));
  expect_config(result.config, {});
}

TEST(CliTest, EachValueFlagSetsItsMember) {
  expect_config(accepted_config({"--filter=A.*", "--repeat=3", "--seed=7",
                                 "--color=always", "--location-style=gcc"}),
                {.filter = "A.*",
                 .repeat = 3,
                 .seed = 7,
                 .color = ColorMode::ALWAYS,
                 .location_style = LocationStyle::GCC});
}

TEST(CliTest, ShuffleSetsOnlyShuffle) {
  expect_config(accepted_config({"--shuffle"}), {.shuffle = true});
}

TEST(CliTest, FailFastSetsOnlyFailFast) {
  expect_config(accepted_config({"--fail-fast"}), {.fail_fast = true});
}

TEST(CliTest, BreakOnFailureSetsOnlyBreakOnFailure) {
  expect_config(accepted_config({"--break-on-failure"}),
                {.break_on_failure = true});
}

TEST(CliTest, BreakOnFailureTakesNoValue) {
  EXPECT_EQ(usage_error({"--break-on-failure=1"}),
            "--break-on-failure takes no value");
  EXPECT_EQ(usage_error({"--break-on-failure="}),
            "--break-on-failure takes no value");
}

TEST(CliTest, ListTestsSetsOnlyListTests) {
  expect_config(accepted_config({"--list-tests"}), {.list_tests = true});
}

TEST(CliTest, BenchSetsOnlyBench) {
  expect_config(accepted_config({"--bench"}), {.bench = true});
}

TEST(CliTest, RepeatedSwitchStaysSet) {
  expect_config(
      accepted_config({"--shuffle", "--shuffle", "--fail-fast", "--fail-fast",
                       "--list-tests", "--list-tests", "--bench", "--bench"}),
      {.shuffle = true, .fail_fast = true, .list_tests = true, .bench = true});
}

TEST(CliTest, LastValueOfAFlagWins) {
  expect_config(accepted_config(
                    {"--filter=A.*", "--filter=B.*", "--repeat=3", "--repeat=2",
                     "--seed=7", "--seed=8", "--color=always", "--color=never",
                     "--location-style=gcc", "--location-style=msvc"}),
                {.filter = "B.*",
                 .repeat = 2,
                 .seed = 8,
                 .color = ColorMode::NEVER,
                 .location_style = LocationStyle::MSVC});
}

TEST(CliTest, FirstElementOfArgvIsNotParsed) {
  const std::vector<const char*> argv{"--shuffle"};
  const CliResult result = parse_command_line(argv, {}, ExtraArgs::REJECT);
  EXPECT_TRUE(is_ready(result));
  EXPECT_FALSE(result.config.shuffle);
  EXPECT_TRUE(result.recognized_indexes.empty());
}

TEST(CliTest, EachRecognizedFlagGivesItsIndex) {
  const CliResult result =
      parse({"extra", "--shuffle", "--filter=A.*", "--help", "--repeat=3", "--",
             "--seed=7", "--color=never", "--location-style=gcc", "--fail-fast",
             "--list-tests"});
  EXPECT_EQ(result.recognized_indexes,
            (std::vector<int>{2, 3, 4, 5, 7, 8, 9, 10, 11}));
}

TEST(CliTest, FlagWithAnErrorGivesItsIndex) {
  const CliResult result =
      parse({"--filter=--", "--repeat=0", "--shuffle=1", "extra", "--seed",
             "--color=x", "--location-style", "--fail-fast=1", "--list-tests=1",
             "--help=1"});
  EXPECT_EQ(result.recognized_indexes,
            (std::vector<int>{1, 2, 3, 5, 6, 7, 8, 9, 10}));
}

TEST(CliTest, AllowIgnoresOtherArguments) {
  const CliResult result = parse(
      {"extra", "--other=1", "shuffle", "-shuffle", "--SHUFFLE", "--shuffled",
       "", "--", "--filter:A.*", "--helper", "--HELP", "-help"});
  EXPECT_TRUE(is_ready(result));
  EXPECT_TRUE(result.recognized_indexes.empty());
  expect_config(result.config, {});
}

TEST(CliTest, AllowIsTheDefault) {
  const std::vector<const char*> argv{"sueve_tests", "extra"};
  EXPECT_TRUE(is_ready(parse_command_line(argv, {})));
}

TEST(CliTest, RejectAcceptsFlags) {
  const CliResult result = parse_and_reject_extra(
      {"--filter=A.*", "--repeat=3", "--seed=7", "--color=always",
       "--location-style=gcc", "--shuffle", "--fail-fast", "--list-tests"});
  EXPECT_TRUE(is_ready(result)) << result.error;
  EXPECT_TRUE(is_help(parse_and_reject_extra({"--help"})));
  EXPECT_EQ(result.recognized_indexes,
            (std::vector<int>{1, 2, 3, 4, 5, 6, 7, 8}));
  expect_config(result.config, {.filter = "A.*",
                                .repeat = 3,
                                .shuffle = true,
                                .seed = 7,
                                .color = ColorMode::ALWAYS,
                                .location_style = LocationStyle::GCC,
                                .fail_fast = true,
                                .list_tests = true});
}

TEST(CliTest, RejectReportsOtherArguments) {
  const CliResult result = parse_and_reject_extra({"--shuffle", "--other=1"});
  EXPECT_EQ(result.status, InitStatus::USAGE_ERROR);
  EXPECT_EQ(result.error, "unexpected argument '--other=1'");
  EXPECT_EQ(result.recognized_indexes, (std::vector<int>{1}));
}

TEST(CliTest, RejectRefusesEachOtherForm) {
  EXPECT_TRUE(is_usage_error(parse_and_reject_extra({""})));
  EXPECT_TRUE(is_usage_error(parse_and_reject_extra({"-"})));
  EXPECT_TRUE(is_usage_error(parse_and_reject_extra({"--"})));
  EXPECT_TRUE(is_usage_error(parse_and_reject_extra({"extra"})));
  EXPECT_TRUE(is_usage_error(parse_and_reject_extra({"shuffle"})));
  EXPECT_TRUE(is_usage_error(parse_and_reject_extra({"-shuffle"})));
  EXPECT_TRUE(is_usage_error(parse_and_reject_extra({"--SHUFFLE"})));
  EXPECT_TRUE(is_usage_error(parse_and_reject_extra({"--shuffled"})));
  EXPECT_TRUE(is_usage_error(parse_and_reject_extra({"--filter:A.*"})));
  EXPECT_TRUE(is_usage_error(parse_and_reject_extra({"--helper"})));
  EXPECT_TRUE(is_usage_error(parse_and_reject_extra({"--HELP"})));
  EXPECT_TRUE(is_usage_error(parse_and_reject_extra({"-help"})));
}

TEST(CliTest, EachEnvironmentVariableSetsItsMember) {
  expect_config(accepted_config({}, filter_variable("A.*")), {.filter = "A.*"});
  expect_config(accepted_config({}, seed_variable("7")), {.seed = 7});
  expect_config(accepted_config({}, color_variable("always")),
                {.color = ColorMode::ALWAYS});
  EXPECT_TRUE(parse({}, seed_variable("7")).recognized_indexes.empty());
  const Environment all{.sueve_filter = "A.*",
                        .sueve_seed = "7",
                        .sueve_color = "always",
                        .no_color = ""};
  expect_config(accepted_config({}, all),
                {.filter = "A.*", .seed = 7, .color = ColorMode::ALWAYS});
}

TEST(CliTest, CommandLineOverridesTheEnvironment) {
  const Environment environment{.sueve_filter = "A.*",
                                .sueve_seed = "7",
                                .sueve_color = "always",
                                .no_color = ""};
  expect_config(accepted_config({"--filter=B.*", "--seed=8", "--color=auto"},
                                environment),
                {.filter = "B.*", .seed = 8});
}

TEST(CliTest, EmptyFilterFlagOverridesTheEnvironment) {
  EXPECT_EQ(accepted_config({"--filter="}, filter_variable("A.*")).filter, "*");
}

TEST(CliTest, SeedZeroOverridesTheEnvironment) {
  EXPECT_EQ(accepted_config({"--seed=0"}, seed_variable("7")).seed, 0U);
}

TEST(CliTest, NonEmptyNoColorSetsNever) {
  EXPECT_EQ(accepted_config({}, no_color("1")).color, ColorMode::NEVER);
  EXPECT_EQ(accepted_config({}, no_color("0")).color, ColorMode::NEVER);
  EXPECT_EQ(accepted_config({}, no_color("always")).color, ColorMode::NEVER);
  EXPECT_EQ(accepted_config({}, no_color(" ")).color, ColorMode::NEVER);
  const Environment others{.sueve_filter = "A.*",
                           .sueve_seed = "7",
                           .sueve_color = "",
                           .no_color = "1"};
  expect_config(accepted_config({}, others),
                {.filter = "A.*", .seed = 7, .color = ColorMode::NEVER});
}

TEST(CliTest, SueveColorOverridesNoColor) {
  Environment environment = no_color("1");
  environment.sueve_color = "always";
  EXPECT_EQ(accepted_config({}, environment).color, ColorMode::ALWAYS);
  environment.sueve_color = "auto";
  EXPECT_EQ(accepted_config({}, environment).color, ColorMode::AUTO);
}

TEST(CliTest, CommandLineOverridesNoColor) {
  EXPECT_EQ(accepted_config({"--color=auto"}, no_color("1")).color,
            ColorMode::AUTO);
  EXPECT_EQ(accepted_config({"--color=always"}, no_color("1")).color,
            ColorMode::ALWAYS);
}

TEST(CliTest, EmptyEnvironmentValuesHaveNoEffect) {
  const CliResult result = parse({}, {.sueve_filter = "",
                                      .sueve_seed = "",
                                      .sueve_color = "",
                                      .no_color = ""});
  EXPECT_TRUE(is_ready(result));
  expect_config(result.config, {});
}

TEST(CliTest, EmptySueveColorDoesNotOverrideNoColor) {
  const Environment environment{
      .sueve_filter = "", .sueve_seed = "", .sueve_color = "", .no_color = "1"};
  EXPECT_EQ(accepted_config({}, environment).color, ColorMode::NEVER);
}

TEST(CliTest, RepeatAcceptsIntegersOfOneOrMore) {
  EXPECT_EQ(accepted_config({"--repeat=1"}).repeat, 1);
  EXPECT_EQ(accepted_config({"--repeat=2"}).repeat, 2);
  EXPECT_EQ(accepted_config({"--repeat=2", "--repeat=1"}).repeat, 1);
  EXPECT_EQ(accepted_config({"--repeat=2147483647"}).repeat, INT32_MAX);
  EXPECT_EQ(accepted_config({"--repeat=010"}).repeat, 10);
}

TEST(CliTest, RepeatRefusesOtherValues) {
  EXPECT_TRUE(is_refused("--repeat=0"));
  EXPECT_TRUE(is_refused("--repeat=-1"));
  EXPECT_TRUE(is_refused("--repeat="));
  EXPECT_TRUE(is_refused("--repeat=2147483648"));
  EXPECT_TRUE(is_refused("--repeat=+1"));
  EXPECT_TRUE(is_refused("--repeat= 1"));
  EXPECT_TRUE(is_refused("--repeat=1 "));
  EXPECT_TRUE(is_refused("--repeat=1x"));
  EXPECT_TRUE(is_refused("--repeat=1.5"));
  EXPECT_TRUE(is_refused("--repeat=many"));
}

RunConfig accepted_bench_config(const char* argument) {
  return accepted_config({"--bench", argument});
}

bool is_refused_with_bench(const char* argument) {
  return is_usage_error(parse({"--bench", argument}));
}

TEST(CliTest, BenchSamplesSetsOnlyBenchSamples) {
  expect_config(accepted_bench_config("--bench-samples=7"),
                {.bench = true, .bench_samples = 7});
}

TEST(CliTest, BenchTimeSetsOnlyBenchTime) {
  expect_config(accepted_bench_config("--bench-time=7"),
                {.bench = true, .bench_time_ms = 7});
}

TEST(CliTest, BenchSamplesAcceptsIntegersOfFiveOrMore) {
  EXPECT_EQ(accepted_bench_config("--bench-samples=5").bench_samples, 5);
  EXPECT_EQ(accepted_bench_config("--bench-samples=2147483647").bench_samples,
            INT32_MAX);
  EXPECT_TRUE(is_refused_with_bench("--bench-samples=4"));
  EXPECT_TRUE(is_refused_with_bench("--bench-samples=-5"));
  EXPECT_TRUE(is_refused_with_bench("--bench-samples="));
  EXPECT_TRUE(is_refused_with_bench("--bench-samples=5x"));
  EXPECT_TRUE(is_refused_with_bench("--bench-samples=2147483648"));
}

TEST(CliTest, BenchTimeAcceptsIntegersOfOneOrMore) {
  EXPECT_EQ(accepted_bench_config("--bench-time=1").bench_time_ms, 1);
  EXPECT_EQ(accepted_bench_config("--bench-time=2147483647").bench_time_ms,
            INT32_MAX);
  EXPECT_TRUE(is_refused_with_bench("--bench-time=0"));
  EXPECT_TRUE(is_refused_with_bench("--bench-time=-1"));
  EXPECT_TRUE(is_refused_with_bench("--bench-time="));
  EXPECT_TRUE(is_refused_with_bench("--bench-time=1.5"));
  EXPECT_TRUE(is_refused_with_bench("--bench-time=2147483648"));
}

TEST(CliTest, AFlagOfTheMeasurementNeedsBench) {
  EXPECT_EQ(usage_error({"--bench-samples=7"}),
            "--bench-samples needs --bench");
  EXPECT_EQ(usage_error({"--bench-time=7"}), "--bench-time needs --bench");
  EXPECT_EQ(usage_error({"--bench-time=7", "--bench-samples=7"}),
            "--bench-samples needs --bench");
}

TEST(CliTest, ADefaultValueOfAFlagOfTheMeasurementAlsoNeedsBench) {
  EXPECT_EQ(usage_error({"--bench-samples=30"}),
            "--bench-samples needs --bench");
  EXPECT_EQ(usage_error({"--list-tests", "--bench-time=10"}),
            "--bench-time needs --bench");
}

TEST(CliTest, BenchCanComeAfterTheFlagsOfTheMeasurement) {
  expect_config(
      accepted_config({"--bench-samples=7", "--bench-time=8", "--bench"}),
      {.bench = true, .bench_samples = 7, .bench_time_ms = 8});
}

TEST(CliTest, AMissingFlagIsTheLastErrorAndHelpWins) {
  EXPECT_EQ(usage_error({"--bench-samples=7", "--seed=x"}),
            "invalid value 'x' for --seed: "
            "expected an unsigned 64-bit integer");
  EXPECT_TRUE(is_help(parse({"--bench-samples=7", "--help"})));
}

TEST(CliTest, AnErrorOfABenchFlagTellsTheExpectedValue) {
  EXPECT_EQ(usage_error({"--bench-samples"}),
            "--bench-samples needs a value: --bench-samples=N");
  EXPECT_EQ(usage_error({"--bench-time"}),
            "--bench-time needs a value: --bench-time=MS");
  EXPECT_EQ(usage_error({"--bench-samples=4"}),
            "invalid value '4' for --bench-samples: "
            "expected an integer of 5 or more");
  EXPECT_EQ(usage_error({"--bench-time=0"}),
            "invalid value '0' for --bench-time: "
            "expected an integer of 1 or more");
}

TEST(CliTest, BaselineSetsOnlyTheBaselinePath) {
  expect_config(accepted_bench_config("--baseline=out.json"),
                {.bench = true, .baseline_path = "out.json"});
}

TEST(CliTest, BaselineNeedsBench) {
  EXPECT_EQ(usage_error({"--baseline=a"}), "--baseline needs --bench");
}

TEST(CliTest, BaselineRefusesAnEmptyPath) {
  EXPECT_EQ(usage_error({"--bench", "--baseline="}),
            "invalid value '' for --baseline: expected a file path");
  EXPECT_EQ(usage_error({"--bench", "--baseline"}),
            "--baseline needs a value: --baseline=FILE");
}

TEST(CliTest, FailOnRegressionSetsOnlyItsMember) {
  expect_config(
      accepted_config({"--fail-on-regression", "--baseline=a", "--bench"}),
      {.bench = true, .fail_on_regression = true, .baseline_path = "a"});
}

TEST(CliTest, FailOnRegressionNeedsBenchAndABaseline) {
  EXPECT_EQ(usage_error({"--fail-on-regression"}),
            "--fail-on-regression needs --bench");
  EXPECT_EQ(usage_error({"--fail-on-regression", "--bench"}),
            "--fail-on-regression needs --baseline");
  EXPECT_EQ(usage_error({"--fail-on-regression", "--baseline=a"}),
            "--baseline needs --bench");
}

TEST(CliTest, FailOnRegressionNeedsTwoFiles) {
  EXPECT_EQ(usage_error({"--bench", "--fail-on-regression", "--results=a",
                         "--baseline=a"}),
            "--results and --baseline name the same file with "
            "--fail-on-regression");
  EXPECT_TRUE(is_ready(parse(
      {"--bench", "--fail-on-regression", "--results=a", "--baseline=b"})));
  EXPECT_TRUE(is_ready(parse({"--bench", "--results=a", "--baseline=a"})));
}

TEST(CliTest, FailOnRegressionTakesNoValue) {
  EXPECT_EQ(usage_error({"--bench", "--baseline=a", "--fail-on-regression=1"}),
            "--fail-on-regression takes no value");
}

TEST(CliTest, BenchThresholdSetsOnlyTheThreshold) {
  expect_config(accepted_bench_config("--bench-threshold=2.5"),
                {.bench = true, .bench_threshold = 2.5});
}

TEST(CliTest, BenchThresholdNeedsBench) {
  EXPECT_EQ(usage_error({"--bench-threshold=10"}),
            "--bench-threshold needs --bench");
}

double accepted_threshold(const char* argument) {
  return accepted_bench_config(argument).bench_threshold;
}

TEST(CliTest, BenchThresholdAcceptsFiniteNumbersOfZeroOrMore) {
  EXPECT_EQ(accepted_threshold("--bench-threshold=0"), 0.0);
  EXPECT_EQ(accepted_threshold("--bench-threshold=7"), 7.0);
  EXPECT_EQ(accepted_threshold("--bench-threshold=1e3"), 1000.0);
  EXPECT_EQ(accepted_threshold("--bench-threshold=1e308"), 1e308);
}

TEST(CliTest, BenchThresholdRefusesOtherValues) {
  for (const char* const argument :
       {"--bench-threshold=-0.5", "--bench-threshold=inf",
        "--bench-threshold=nan", "--bench-threshold=1e999",
        "--bench-threshold=", "--bench-threshold=5%", "--bench-threshold=1,5",
        "--bench-threshold= 5", "--bench-threshold=+5"}) {
    EXPECT_TRUE(is_refused_with_bench(argument)) << argument;
  }
  EXPECT_EQ(usage_error({"--bench-threshold=-1"}),
            "invalid value '-1' for --bench-threshold: expected a finite "
            "number of 0 or more");
  EXPECT_EQ(usage_error({"--bench-threshold"}),
            "--bench-threshold needs a value: --bench-threshold=N");
}

TEST(CliTest, ResultsSetsOnlyTheResultsPath) {
  expect_config(accepted_config({"--results=out.json"}),
                {.results_path = "out.json"});
}

TEST(CliTest, ResultsKeepsEachCharacterOfThePath) {
  EXPECT_EQ(accepted_config({"--results= a=b c "}).results_path,
            std::optional<std::string>(" a=b c "));
}

TEST(CliTest, TheLastResultsPathWins) {
  EXPECT_EQ(accepted_config({"--results=a", "--results=b"}).results_path,
            std::optional<std::string>("b"));
}

TEST(CliTest, ResultsRefusesAnEmptyPath) {
  const CliResult result = parse({"--results="});
  EXPECT_EQ(result.status, InitStatus::USAGE_ERROR);
  EXPECT_EQ(result.error,
            "invalid value '' for --results: expected a file path");
  EXPECT_FALSE(result.config.results_path.has_value());
  EXPECT_EQ(usage_error({"--results"}),
            "--results needs a value: --results=FILE");
}

TEST(CliTest, SeedAcceptsUnsigned64BitIntegers) {
  EXPECT_EQ(accepted_config({"--seed=0"}).seed, 0U);
  EXPECT_EQ(accepted_config({"--seed=1"}).seed, 1U);
  EXPECT_EQ(accepted_config({"--seed=1", "--seed=0"}).seed, 0U);
  EXPECT_EQ(accepted_config({"--seed=18446744073709551615"}).seed, UINT64_MAX);
  EXPECT_EQ(accepted_config({"--seed=010"}).seed, 10U);
}

TEST(CliTest, SeedRefusesOtherValues) {
  EXPECT_TRUE(is_refused("--seed=18446744073709551616"));
  EXPECT_TRUE(is_refused("--seed=-1"));
  EXPECT_TRUE(is_refused("--seed="));
  EXPECT_TRUE(is_refused("--seed=+1"));
  EXPECT_TRUE(is_refused("--seed= 1"));
  EXPECT_TRUE(is_refused("--seed=1 "));
  EXPECT_TRUE(is_refused("--seed=1x"));
  EXPECT_TRUE(is_refused("--seed=0x1"));
  EXPECT_TRUE(is_refused("--seed=1.5"));
}

TEST(CliTest, ColorAcceptsItsThreeModes) {
  EXPECT_EQ(accepted_config({"--color=never", "--color=auto"}).color,
            ColorMode::AUTO);
  EXPECT_EQ(accepted_config({"--color=always"}).color, ColorMode::ALWAYS);
  EXPECT_EQ(accepted_config({"--color=never"}).color, ColorMode::NEVER);
}

TEST(CliTest, ColorRefusesOtherValues) {
  EXPECT_TRUE(is_refused("--color="));
  EXPECT_TRUE(is_refused("--color=yes"));
  EXPECT_TRUE(is_refused("--color=Always"));
  EXPECT_TRUE(is_refused("--color=always "));
  EXPECT_TRUE(is_refused("--color=alway"));
}

TEST(CliTest, LocationStyleAcceptsItsThreeStyles) {
  EXPECT_EQ(accepted_config({"--location-style=gcc", "--location-style=auto"})
                .location_style,
            LocationStyle::AUTO);
  EXPECT_EQ(accepted_config({"--location-style=msvc"}).location_style,
            LocationStyle::MSVC);
  EXPECT_EQ(accepted_config({"--location-style=gcc"}).location_style,
            LocationStyle::GCC);
}

TEST(CliTest, LocationStyleRefusesOtherValues) {
  EXPECT_TRUE(is_refused("--location-style="));
  EXPECT_TRUE(is_refused("--location-style=clang"));
  EXPECT_TRUE(is_refused("--location-style=MSVC"));
  EXPECT_TRUE(is_refused("--location-style=gcc "));
}

TEST(CliTest, ReporterAcceptsItsTwoKinds) {
  expect_config(accepted_config({"--reporter=agent"}),
                {.reporter = ReporterKind::AGENT});
  expect_config(accepted_config({"--reporter=agent", "--reporter=console"}),
                {.reporter = ReporterKind::CONSOLE});
}

TEST(CliTest, ReporterRefusesOtherValues) {
  EXPECT_TRUE(is_refused("--reporter="));
  EXPECT_TRUE(is_refused("--reporter=Agent"));
  EXPECT_TRUE(is_refused("--reporter=agent "));
  EXPECT_TRUE(is_refused("--reporter=json"));
  EXPECT_TRUE(is_refused("--reporter"));
  EXPECT_EQ(usage_error({"--reporter=json"}),
            "invalid value 'json' for --reporter: expected console or agent");
  EXPECT_TRUE(usage_lists("--reporter=KIND"));
}

TEST(CliTest, SwitchFlagWithValueIsAnError) {
  EXPECT_EQ(usage_error({"--shuffle=1"}), "--shuffle takes no value");
  EXPECT_EQ(usage_error({"--fail-fast=1"}), "--fail-fast takes no value");
  EXPECT_EQ(usage_error({"--list-tests=1"}), "--list-tests takes no value");
  EXPECT_EQ(usage_error({"--bench=1"}), "--bench takes no value");
  EXPECT_EQ(usage_error({"--help=1"}), "--help takes no value");
  EXPECT_EQ(usage_error({"--shuffle="}), "--shuffle takes no value");
  EXPECT_EQ(usage_error({"--fail-fast="}), "--fail-fast takes no value");
  EXPECT_EQ(usage_error({"--list-tests="}), "--list-tests takes no value");
  EXPECT_EQ(usage_error({"--help="}), "--help takes no value");
}

TEST(CliTest, ValueFlagWithoutValueIsAnError) {
  EXPECT_EQ(usage_error({"--filter"}),
            "--filter needs a value: --filter=PATTERN");
  EXPECT_EQ(usage_error({"--repeat"}), "--repeat needs a value: --repeat=N");
  EXPECT_EQ(usage_error({"--seed"}), "--seed needs a value: --seed=N");
  EXPECT_EQ(usage_error({"--color"}), "--color needs a value: --color=MODE");
  EXPECT_EQ(usage_error({"--location-style"}),
            "--location-style needs a value: --location-style=STYLE");
}

TEST(CliTest, NextArgumentIsNotTheValue) {
  const CliResult result = parse({"--seed", "7"});
  EXPECT_TRUE(is_usage_error(result));
  EXPECT_EQ(result.config.seed, 0U);
  EXPECT_EQ(result.recognized_indexes, (std::vector<int>{1}));
}

TEST(CliTest, InvalidFlagValueIsAnError) {
  EXPECT_EQ(usage_error({"--filter=a-b-c"}),
            "invalid value 'a-b-c' for --filter: "
            "expected a filter with at most one '-'");
  EXPECT_EQ(usage_error({"--repeat=0"}),
            "invalid value '0' for --repeat: expected an integer of 1 or more");
  EXPECT_EQ(usage_error({"--seed=-1"}),
            "invalid value '-1' for --seed: "
            "expected an unsigned 64-bit integer");
  EXPECT_EQ(usage_error({"--color=red"}),
            "invalid value 'red' for --color: expected auto, always or never");
  EXPECT_EQ(usage_error({"--location-style=x"}),
            "invalid value 'x' for --location-style: "
            "expected auto, msvc or gcc");
}

TEST(CliTest, InvalidEnvironmentValueIsAnError) {
  EXPECT_EQ(usage_error({}, filter_variable("a-b-c")),
            "invalid value 'a-b-c' for SUEVE_FILTER: "
            "expected a filter with at most one '-'");
  EXPECT_EQ(usage_error({}, seed_variable("x")),
            "invalid value 'x' for SUEVE_SEED: "
            "expected an unsigned 64-bit integer");
  EXPECT_EQ(usage_error({}, color_variable("red")),
            "invalid value 'red' for SUEVE_COLOR: "
            "expected auto, always or never");
}

TEST(CliTest, OverriddenInvalidEnvironmentValueIsAnError) {
  EXPECT_TRUE(is_usage_error(parse({"--filter=*"}, filter_variable("a-b-c"))));
  EXPECT_TRUE(is_usage_error(parse({"--seed=7"}, seed_variable("x"))));
  EXPECT_TRUE(is_usage_error(parse({"--color=auto"}, color_variable("red"))));
}

TEST(CliTest, EnvironmentRefusesValuesWithOtherCharacters) {
  EXPECT_TRUE(is_usage_error(parse({}, seed_variable(" 7"))));
  EXPECT_TRUE(is_usage_error(parse({}, seed_variable("7 "))));
  EXPECT_TRUE(is_usage_error(parse({}, seed_variable("+7"))));
  EXPECT_TRUE(is_usage_error(parse({}, seed_variable("7x"))));
  EXPECT_TRUE(is_usage_error(parse({}, color_variable(" always"))));
  EXPECT_TRUE(is_usage_error(parse({}, color_variable("always "))));
  EXPECT_TRUE(is_usage_error(parse({}, color_variable("Always"))));
}

TEST(CliTest, ErrorTellsAboutTheFirstArgument) {
  EXPECT_EQ(usage_error({"--shuffle=1", "--fail-fast=1"}),
            "--shuffle takes no value");
  EXPECT_EQ(usage_error({"--fail-fast=1", "--shuffle=1"}),
            "--fail-fast takes no value");
  EXPECT_EQ(parse_and_reject_extra({"extra", "--shuffle=1"}).error,
            "unexpected argument 'extra'");
  EXPECT_EQ(parse_and_reject_extra({"--shuffle=1", "extra"}).error,
            "--shuffle takes no value");
  EXPECT_EQ(usage_error({"--shuffle=1", "--repeat=0"}),
            "--shuffle takes no value");
  EXPECT_EQ(usage_error({"--shuffle=1", "--seed"}), "--shuffle takes no value");
}

TEST(CliTest, ErrorTellsAboutTheEnvironmentBeforeTheArguments) {
  EXPECT_EQ(usage_error({"--shuffle=1"}, seed_variable("x")),
            "invalid value 'x' for SUEVE_SEED: "
            "expected an unsigned 64-bit integer");
  EXPECT_EQ(usage_error({"--seed=y"}, seed_variable("x")),
            "invalid value 'x' for SUEVE_SEED: "
            "expected an unsigned 64-bit integer");
}

TEST(CliTest, FilterLosesLeadingAndTrailingBlanks) {
  EXPECT_EQ(filter_flag("--filter= A.*"), "A.*");
  EXPECT_EQ(filter_flag("--filter=\tA.*"), "A.*");
  EXPECT_EQ(filter_flag("--filter=\rA.*"), "A.*");
  EXPECT_EQ(filter_flag("--filter=\nA.*"), "A.*");
  EXPECT_EQ(filter_flag("--filter=A.* "), "A.*");
  EXPECT_EQ(filter_flag("--filter=A.*\t"), "A.*");
  EXPECT_EQ(filter_flag("--filter=A.*\r"), "A.*");
  EXPECT_EQ(filter_flag("--filter=A.*\n"), "A.*");
  EXPECT_EQ(filter_flag("--filter= \t\r\nA.*\n\r\t "), "A.*");
}

TEST(CliTest, FilterFromTheEnvironmentLosesItsBlanks) {
  EXPECT_EQ(filter_from_variable(" \t\r\nA.*\n\r\t "), "A.*");
  EXPECT_EQ(filter_from_variable(" \t\r\n"), "*");
}

TEST(CliTest, FilterKeepsItsOtherCharacters) {
  EXPECT_EQ(filter_flag("--filter=A.*: B.* -C.*"), "A.*: B.* -C.*");
  EXPECT_EQ(filter_flag("--filter=A=B"), "A=B");
  EXPECT_EQ(filter_flag("--filter=\vA.*\v"), "\vA.*\v");
}

TEST(CliTest, EmptyFilterBecomesStar) {
  EXPECT_EQ(filter_flag("--filter="), "*");
  EXPECT_EQ(filter_flag("--filter= \t\r\n"), "*");
}

TEST(CliTest, FilterAcceptsAtMostOneMinus) {
  EXPECT_EQ(filter_flag("--filter=-B.*"), "-B.*");
  EXPECT_EQ(filter_flag("--filter=A.*-B.*"), "A.*-B.*");
  EXPECT_TRUE(is_refused("--filter=--"));
  EXPECT_TRUE(is_refused("--filter=A.*-B.*-C.*"));
}

TEST(CliTest, HelpGivesHelpShown) { EXPECT_TRUE(is_help(parse({"--help"}))); }

TEST(CliTest, HelpWinsOverErrors) {
  EXPECT_TRUE(is_help(parse({"--repeat=0", "--help"})));
  EXPECT_TRUE(is_help(parse({"--help", "--repeat=0"})));
  EXPECT_TRUE(is_help(parse({"--help", "--help=1"})));
  EXPECT_TRUE(is_help(parse({"--help"}, seed_variable("x"))));
  EXPECT_TRUE(is_help(parse_and_reject_extra({"extra", "--help"})));
  EXPECT_TRUE(is_help(parse_and_reject_extra({"--help", "extra"})));
  EXPECT_TRUE(is_help(parse({"--seed", "--help"})));
}

TEST(CliTest, UsageListsAllFlags) {
  EXPECT_TRUE(usage_lists("--filter=PATTERN"));
  EXPECT_TRUE(usage_lists("--repeat=N"));
  EXPECT_TRUE(usage_lists("--seed=N"));
  EXPECT_TRUE(usage_lists("--color=MODE"));
  EXPECT_TRUE(usage_lists("--location-style=STYLE"));
  EXPECT_TRUE(usage_lists("--shuffle"));
  EXPECT_TRUE(usage_lists("--fail-fast"));
  EXPECT_TRUE(usage_lists("--list-tests"));
  EXPECT_TRUE(usage_lists("--bench"));
  EXPECT_TRUE(usage_lists("--bench-samples=N"));
  EXPECT_TRUE(usage_lists("--bench-time=MS"));
  EXPECT_TRUE(usage_lists("--help"));
}

std::string_view usage_entry(const std::string& name) {
  const std::string_view usage = usage_text();
  const std::size_t start = usage.find("\n  " + name + " ");
  if (start == std::string_view::npos) {
    return {};
  }
  const std::size_t end = usage.find("\n  --", start + 1);
  return usage.substr(start, end == std::string_view::npos ? end : end - start);
}

bool usage_says(const std::string& name, std::string_view text) {
  return usage_entry(name).find(text) != std::string_view::npos;
}

TEST(CliTest, UsageSaysThatTheFlagsOfTheMeasurementNeedBench) {
  EXPECT_TRUE(usage_says("--bench-samples=N", " Needs --bench."));
  EXPECT_TRUE(usage_says("--bench-time=MS", " Needs --bench."));
  EXPECT_TRUE(usage_says("--baseline=FILE", " Needs --bench."));
  EXPECT_FALSE(usage_says("--results=FILE", "Needs"));
}

TEST(CliTest, UsageSaysThatBreakOnFailureNeedsADebugger) {
  EXPECT_TRUE(usage_says("--break-on-failure", "attached debugger"));
}

TEST(CliTest, UsageListsTheFlagsOfTheComparison) {
  EXPECT_TRUE(usage_lists("--baseline=FILE"));
  EXPECT_TRUE(usage_lists("--bench-threshold=N"));
  EXPECT_TRUE(usage_says("--bench-threshold=N", " Needs --bench."));
  EXPECT_TRUE(usage_lists("--fail-on-regression"));
  EXPECT_TRUE(
      usage_says("--fail-on-regression", " Needs --bench and --baseline."));
}

TEST(CliTest, PropertyCasesSetsOnlyPropertyCases) {
  expect_config(accepted_config({"--property-cases=7"}), {.property_cases = 7});
}

TEST(CliTest, PropertyCasesAcceptsIntegersOfOneOrMore) {
  EXPECT_EQ(accepted_config({"--property-cases=1"}).property_cases, 1);
  EXPECT_EQ(accepted_config({"--property-cases=2147483647"}).property_cases,
            INT32_MAX);
  EXPECT_TRUE(is_refused("--property-cases=0"));
  EXPECT_TRUE(is_refused("--property-cases=-1"));
  EXPECT_TRUE(is_refused("--property-cases="));
  EXPECT_TRUE(is_refused("--property-cases=1.5"));
  EXPECT_TRUE(is_refused("--property-cases=2147483648"));
}

TEST(CliTest, AnErrorOfPropertyCasesTellsTheExpectedValue) {
  EXPECT_EQ(usage_error({"--property-cases"}),
            "--property-cases needs a value: --property-cases=N");
  EXPECT_EQ(usage_error({"--property-cases=0"}),
            "invalid value '0' for --property-cases: "
            "expected an integer of 1 or more");
}

TEST(CliTest, UsageListsTheFlagOfTheProperties) {
  EXPECT_TRUE(usage_lists("--property-cases=N"));
}

TEST(CliTest, UsageListsTheFlagOfTheResults) {
  EXPECT_TRUE(usage_lists("--results=FILE"));
}

TEST(CliTest, StrictSetsOnlyStrict) {
  expect_config(accepted_config({"--strict"}), {.strict = true});
}

TEST(CliTest, StrictTakesNoValue) {
  EXPECT_EQ(usage_error({"--strict=1"}), "--strict takes no value");
}

TEST(CliTest, UsageListsTheFlagsOfTheStrictMode) {
  EXPECT_TRUE(usage_lists("--strict"));
  EXPECT_TRUE(usage_lists("--allowed-skips=FILE"));
  EXPECT_TRUE(usage_says("--allowed-skips=FILE", " Needs --strict."));
}

TEST(CliTest, AllowedSkipsSetsOnlyItsPath) {
  expect_config(accepted_config({"--allowed-skips=a b.txt", "--strict"}),
                {.strict = true, .allowed_skips_path = "a b.txt"});
}

TEST(CliTest, AllowedSkipsNeedsStrict) {
  EXPECT_EQ(usage_error({"--allowed-skips=a"}),
            "--allowed-skips needs --strict");
}

TEST(CliTest, AllowedSkipsRefusesAnEmptyPath) {
  EXPECT_EQ(usage_error({"--strict", "--allowed-skips="}),
            "invalid value '' for --allowed-skips: expected a file path");
  EXPECT_EQ(usage_error({"--strict", "--allowed-skips"}),
            "--allowed-skips needs a value: --allowed-skips=FILE");
}

TEST(CliTest, AllowedSkipsAndResultsNeedTwoFiles) {
  EXPECT_EQ(usage_error({"--strict", "--allowed-skips=a", "--results=a"}),
            "--results and --allowed-skips name the same file");
  EXPECT_TRUE(
      is_ready(parse({"--strict", "--allowed-skips=a", "--results=b"})));
}

TEST(CliTest, SkipExitCodeSetsOnlyItsMember) {
  expect_config(accepted_config({"--skip-exit-code=77"}),
                {.skip_exit_code = 77});
}

TEST(CliTest, SkipExitCodeAcceptsZeroAndFourTo255) {
  EXPECT_EQ(accepted_config({"--skip-exit-code=4"}).skip_exit_code, 4);
  EXPECT_EQ(accepted_config({"--skip-exit-code=255"}).skip_exit_code, 255);
  EXPECT_EQ(accepted_config({"--skip-exit-code=077"}).skip_exit_code, 77);
  EXPECT_EQ(accepted_config({"--skip-exit-code=77", "--skip-exit-code=0"})
                .skip_exit_code,
            0);
}

TEST(CliTest, SkipExitCodeRefusesOtherValues) {
  EXPECT_TRUE(is_refused("--skip-exit-code=1"));
  EXPECT_TRUE(is_refused("--skip-exit-code=2"));
  EXPECT_TRUE(is_refused("--skip-exit-code=3"));
  EXPECT_TRUE(is_refused("--skip-exit-code=256"));
  EXPECT_TRUE(is_refused("--skip-exit-code=-1"));
  EXPECT_TRUE(is_refused("--skip-exit-code=-77"));
  EXPECT_TRUE(is_refused("--skip-exit-code=4294967373"));
  EXPECT_TRUE(is_refused("--skip-exit-code="));
  EXPECT_TRUE(is_refused("--skip-exit-code=+77"));
  EXPECT_TRUE(is_refused("--skip-exit-code=77.0"));
  EXPECT_TRUE(is_refused("--skip-exit-code=skip"));
}

TEST(CliTest, AnErrorOfSkipExitCodeTellsTheExpectedValue) {
  EXPECT_EQ(usage_error({"--skip-exit-code=3"}),
            "invalid value '3' for --skip-exit-code: "
            "expected 0 or an integer of 4 to 255");
  EXPECT_EQ(usage_error({"--skip-exit-code"}),
            "--skip-exit-code needs a value: --skip-exit-code=N");
}

TEST(CliTest, UsageListsTheSkipExitCode) {
  EXPECT_TRUE(usage_lists("--skip-exit-code=N"));
  EXPECT_TRUE(usage_says("--skip-exit-code=N", "Return N (4 to 255)"));
  EXPECT_TRUE(usage_says("--skip-exit-code=N", "(0 = off)."));
}

TEST(CliTest, ListFormatAcceptsItsTwoForms) {
  expect_config(accepted_config({"--list-tests", "--list-format=machine"}),
                {.list_tests = true, .list_format = ListFormat::MACHINE});
  expect_config(accepted_config({"--list-tests", "--list-format=machine",
                                 "--list-format=text"}),
                {.list_tests = true, .list_format = ListFormat::TEXT});
}

TEST(CliTest, ListFormatRefusesOtherValues) {
  EXPECT_TRUE(is_usage_error(parse({"--list-tests", "--list-format="})));
  EXPECT_TRUE(is_usage_error(parse({"--list-tests", "--list-format=Machine"})));
  EXPECT_TRUE(is_usage_error(parse({"--list-tests", "--list-format=json"})));
  EXPECT_TRUE(is_usage_error(parse({"--list-tests", "--list-format"})));
  EXPECT_EQ(usage_error({"--list-tests", "--list-format=json"}),
            "invalid value 'json' for --list-format: expected text or machine");
}

TEST(CliTest, ListFormatNeedsListTests) {
  EXPECT_EQ(usage_error({"--list-format=machine"}),
            "--list-format needs --list-tests");
  EXPECT_EQ(usage_error({"--list-format=text"}),
            "--list-format needs --list-tests");
}

TEST(CliTest, UsageListsTheListFormat) {
  EXPECT_TRUE(usage_lists("--list-format=FORMAT"));
  EXPECT_TRUE(usage_says("--list-format=FORMAT", "text or machine"));
}

TEST(CliTest, TheDescriptionsOfTheUsageStartInOneColumn) {
  constexpr std::size_t column = 27;
  std::size_t count = 0;
  std::size_t start = usage_text().find("\n  ");
  while (start != std::string_view::npos) {
    const std::size_t end = usage_text().find('\n', start + 1);
    const std::string_view line =
        usage_text().substr(start + 1, end - start - 1);
    EXPECT_EQ(line.find_first_not_of(' ', line.find(' ', 2)), column) << line;
    ++count;
    start = usage_text().find("\n  ", start + 1);
  }
  EXPECT_GT(count, 0U);
}

TEST(CliTest, UsageListsAllEnvironmentVariables) {
  EXPECT_TRUE(usage_lists("SUEVE_FILTER"));
  EXPECT_TRUE(usage_lists("SUEVE_SEED"));
  EXPECT_TRUE(usage_lists("SUEVE_COLOR"));
  EXPECT_TRUE(usage_lists("NO_COLOR"));
}

}  // namespace
