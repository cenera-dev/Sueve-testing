#include <optional>
#include <string>
#include <type_traits>

#include "sueve/sueve_core_run_config.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

TEST(RunConfigTest, TheNewMembersFollowTheOldOnesInOrder) {
  const sueve::RunConfig config{.list_tests = true,
                                .bench = false,
                                .bench_samples = 11,
                                .bench_time_ms = 12,
                                .bench_threshold = 13.5,
                                .fail_on_regression = true,
                                .property_cases = 15,
                                .results_path = "results",
                                .baseline_path = "baseline",
                                .strict = true,
                                .allowed_skips_path = "skips",
                                .reporter = sueve::ReporterKind::AGENT,
                                .skip_exit_code = 77,
                                .list_format = sueve::ListFormat::MACHINE};
  const auto& [filter, repeat, shuffle, seed, color, location_style, fail_fast,
               eighth, ninth, tenth, eleventh, twelfth, thirteenth, fourteenth,
               fifteenth, sixteenth, seventeenth, eighteenth, nineteenth,
               twentieth, twenty_first, twenty_second] = config;
  static_assert(std::is_same_v<decltype(twenty_second), const bool>);
  static_assert(
      std::is_same_v<decltype(twenty_first), const sueve::ListFormat>);
  static_assert(std::is_same_v<decltype(twentieth), const int>);
  EXPECT_EQ(nineteenth, sueve::ReporterKind::AGENT);
  static_assert(
      std::is_same_v<decltype(nineteenth), const sueve::ReporterKind>);
  EXPECT_EQ(eighth, true);
  EXPECT_EQ(ninth, false);
  EXPECT_EQ(tenth, 11);
  EXPECT_EQ(eleventh, 12);
  EXPECT_EQ(twelfth, 13.5);
  EXPECT_EQ(thirteenth, true);
  EXPECT_EQ(fourteenth, 15);
  EXPECT_EQ(fifteenth, "results");
  EXPECT_EQ(sixteenth, "baseline");
  EXPECT_EQ(seventeenth, true);
  EXPECT_EQ(eighteenth, "skips");
  static_assert(
      std::is_same_v<decltype(eighteenth), const std::optional<std::string>>);
  static_assert(
      std::is_same_v<decltype(fifteenth), const std::optional<std::string>>);
  static_assert(
      std::is_same_v<decltype(sixteenth), const std::optional<std::string>>);
}

TEST(RunConfigTest, TheListFormatFollowsTheSkipExitCode) {
  const sueve::RunConfig config{.skip_exit_code = 77,
                                .list_format = sueve::ListFormat::MACHINE};
  const auto& [filter, repeat, shuffle, seed, color, location_style, fail_fast,
               list_tests, bench, bench_samples, bench_time_ms, bench_threshold,
               fail_on_regression, property_cases, results_path, baseline_path,
               strict, allowed_skips_path, reporter, skip_exit_code,
               list_format, break_on_failure] = config;
  EXPECT_EQ(skip_exit_code, 77);
  EXPECT_EQ(list_format, sueve::ListFormat::MACHINE);
}

TEST(RunConfigTest, TheBreakOnFailureIsTheLastMember) {
  const sueve::RunConfig config{.list_format = sueve::ListFormat::MACHINE,
                                .break_on_failure = true};
  const auto& [filter, repeat, shuffle, seed, color, location_style, fail_fast,
               list_tests, bench, bench_samples, bench_time_ms, bench_threshold,
               fail_on_regression, property_cases, results_path, baseline_path,
               strict, allowed_skips_path, reporter, skip_exit_code,
               list_format, break_on_failure] = config;
  EXPECT_EQ(list_format, sueve::ListFormat::MACHINE);
  EXPECT_TRUE(break_on_failure);
}

}  // namespace
