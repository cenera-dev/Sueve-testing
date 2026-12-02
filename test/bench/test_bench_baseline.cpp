#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "bench/sueve_bench_baseline.hpp"
#include "report/sueve_report_results.hpp"
#include "report/sueve_report_results_reader.hpp"
#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_core_test_case.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

using sueve::BenchResult;
using sueve::BenchVerdict;
using sueve::detail::Baseline;
using sueve::detail::BuildEnvironment;
using sueve::detail::RecordedBench;

constexpr double THRESHOLD = 10;

BuildEnvironment environment() {
  return {.compiler = "X 1",
          .pointer_bits = 64,
          .ndebug = true,
          .exceptions = true};
}

RecordedBench recorded_bench(const std::string& suite, const std::string& name,
                             double time_ns = 10) {
  return {.suite = suite,
          .name = name,
          .median_ns = time_ns,
          .low_ns = time_ns,
          .high_ns = time_ns,
          .min_ns = time_ns,
          .max_ns = time_ns};
}

BenchResult result_of(double time_ns) {
  return {.samples_ns = {},
          .median_ns = time_ns,
          .low_ns = time_ns,
          .high_ns = time_ns,
          .min_ns = time_ns,
          .max_ns = time_ns};
}

constexpr sueve::TestCase case_of(sueve::Kind kind, std::string_view suite,
                                  std::string_view name) {
  return {.kind = kind,
          .suite = suite,
          .name = name,
          .location = {},
          .suite_hooks = {}};
}

struct FullName {
  std::string_view suite;
  std::string_view name;
};

BenchResult compared(const Baseline& baseline, const FullName& full_name,
                     double time_ns = 20) {
  BenchResult result = result_of(time_ns);
  baseline.compare(case_of(sueve::Kind::UNIT, full_name.suite, full_name.name),
                   result);
  return result;
}

Baseline baseline_of(const std::vector<RecordedBench>& benches,
                     double threshold = THRESHOLD) {
  return {{.environment = environment(), .benches = benches},
          environment(),
          threshold,
          {}};
}

BenchVerdict verdict(const std::vector<RecordedBench>& benches,
                     const FullName& full_name) {
  return compared(baseline_of(benches), full_name).verdict;
}

constexpr FullName NAME{.suite = "S", .name = "N"};

TEST(BenchBaselineTest, ComparesWithTheBenchmarkOfTheName) {
  const Baseline baseline =
      baseline_of({recorded_bench("S", "M", 40), recorded_bench("S", "N", 10),
                   recorded_bench("T", "N", 20)});
  const BenchResult slower = compared(baseline, NAME);
  EXPECT_EQ(slower.verdict, BenchVerdict::REGRESSION);
  EXPECT_EQ(slower.baseline_median_ns, 10.0);
  EXPECT_EQ(slower.change, 1.0);
  EXPECT_EQ(compared(baseline, {.suite = "S", .name = "M"}).verdict,
            BenchVerdict::FASTER);
  EXPECT_EQ(compared(baseline, {.suite = "T", .name = "N"}).verdict,
            BenchVerdict::SAME);
}

TEST(BenchBaselineTest, UsesTheThreshold) {
  const std::vector benches{recorded_bench("S", "N", 10)};
  EXPECT_EQ(compared(baseline_of(benches, 100), NAME).verdict,
            BenchVerdict::SAME);
  EXPECT_EQ(compared(baseline_of(benches, 99), NAME).verdict,
            BenchVerdict::REGRESSION);
}

TEST(BenchBaselineTest, ABenchmarkThatTheBaselineDoesNotHaveIsNew) {
  const BenchResult result = compared(
      baseline_of({recorded_bench("S", "M"), recorded_bench("T", "N")}), NAME);
  EXPECT_EQ(result.verdict, BenchVerdict::NEW);
  EXPECT_EQ(result.baseline_median_ns, 0.0);
  EXPECT_EQ(result.change, 0.0);
  EXPECT_EQ(verdict({}, NAME), BenchVerdict::NEW);
}

TEST(BenchBaselineTest, TheSuiteAndTheNameAreNotOneText) {
  EXPECT_EQ(
      verdict({recorded_bench("A.B", "C")}, {.suite = "A", .name = "B.C"}),
      BenchVerdict::NEW);
}

TEST(BenchBaselineTest, ABenchmarkWithANumberThatIsNullIsNew) {
  for (std::optional<double> RecordedBench::* member :
       {&RecordedBench::median_ns, &RecordedBench::low_ns,
        &RecordedBench::high_ns, &RecordedBench::min_ns,
        &RecordedBench::max_ns}) {
    RecordedBench bench = recorded_bench("S", "N");
    bench.*member = std::nullopt;
    EXPECT_EQ(verdict({bench}, NAME), BenchVerdict::NEW);
  }
}

TEST(BenchBaselineTest, TwoBenchmarksWithOneNameAreNotCompared) {
  EXPECT_EQ(verdict({recorded_bench("S", "N"), recorded_bench("S", "N")}, NAME),
            BenchVerdict::NONE);
  RecordedBench without_number = recorded_bench("S", "N");
  without_number.low_ns = std::nullopt;
  EXPECT_EQ(verdict({recorded_bench("S", "N"), without_number}, NAME),
            BenchVerdict::NONE);
}

TEST(BenchBaselineTest, TheNameThatRunsGetsTheReplacementOfTheFile) {
  EXPECT_EQ(verdict({recorded_bench("S\xEF\xBF\xBD", "N")},
                    {.suite = "S\xFF", .name = "N"}),
            BenchVerdict::REGRESSION);
  EXPECT_EQ(verdict({recorded_bench("S", "\xEF\xBF\xBDN\xC3\xA9")},
                    {.suite = "S", .name = "\xC3N\xC3\xA9"}),
            BenchVerdict::REGRESSION);
}

TEST(BenchBaselineTest, TwoBenchmarksWithOneReplacedNameAreNotCompared) {
  EXPECT_EQ(verdict({recorded_bench("S", "\xEF\xBF\xBD"),
                     recorded_bench("S", "\xEF\xBF\xBD")},
                    {.suite = "S", .name = "\xFF"}),
            BenchVerdict::NONE);
}

BenchVerdict verdict_with_registered(
    const std::vector<sueve::TestCase>& registered) {
  const Baseline baseline(
      {.environment = environment(),
       .benches = {recorded_bench("S", "\xEF\xBF\xBD", 10)}},
      environment(), THRESHOLD, registered);
  const BenchVerdict given =
      compared(baseline, {.suite = "S", .name = "\xFE"}).verdict;
  EXPECT_EQ(baseline.has_usable_benchmark(), given != BenchVerdict::NONE);
  return given;
}

TEST(BenchBaselineTest, TwoRegisteredBenchmarksWithOneReplacedNameAreNone) {
  const sueve::TestCase first = case_of(sueve::Kind::BENCH, "S", "\xFE");
  const sueve::TestCase second = case_of(sueve::Kind::BENCH, "S", "\xFF");
  const sueve::TestCase unit = case_of(sueve::Kind::UNIT, "S", "\xFF");
  const sueve::TestCase other = case_of(sueve::Kind::BENCH, "T", "\xFF");
  EXPECT_EQ(verdict_with_registered({first, second}), BenchVerdict::NONE);
  EXPECT_EQ(verdict_with_registered({first}), BenchVerdict::REGRESSION);
  EXPECT_EQ(verdict_with_registered({first, unit, other}),
            BenchVerdict::REGRESSION);
}

bool has_usable(const std::vector<RecordedBench>& benches) {
  return baseline_of(benches).has_usable_benchmark();
}

TEST(BenchBaselineTest, AUsableBenchmarkHasItsNumbersAndAnUniqueName) {
  const RecordedBench usable = recorded_bench("S", "N");
  RecordedBench without_number = recorded_bench("S", "M");
  without_number.max_ns = std::nullopt;
  EXPECT_FALSE(has_usable({}));
  EXPECT_FALSE(has_usable({without_number}));
  EXPECT_FALSE(has_usable({usable, usable}));
  EXPECT_TRUE(has_usable({usable}));
  EXPECT_TRUE(has_usable({without_number, usable}));
}

void expect_not_comparable(const BuildEnvironment& recorded) {
  const Baseline baseline(
      {.environment = recorded, .benches = {recorded_bench("S", "N")}},
      environment(), THRESHOLD, {});
  EXPECT_FALSE(baseline.is_comparable());
  EXPECT_EQ(compared(baseline, NAME).verdict, BenchVerdict::NONE);
  EXPECT_EQ(compared(baseline, NAME).baseline_median_ns, 0.0);
  EXPECT_EQ(compared(baseline, {.suite = "S", .name = "M"}).verdict,
            BenchVerdict::NONE);
}

TEST(BenchBaselineTest, ADifferentEnvironmentIsNotCompared) {
  BuildEnvironment compiler = environment();
  compiler.compiler = "X 2";
  expect_not_comparable(compiler);
  BuildEnvironment pointer_bits = environment();
  pointer_bits.pointer_bits = 32;
  expect_not_comparable(pointer_bits);
  BuildEnvironment ndebug = environment();
  ndebug.ndebug = false;
  expect_not_comparable(ndebug);
  BuildEnvironment without_ndebug = environment();
  without_ndebug.ndebug = std::nullopt;
  expect_not_comparable(without_ndebug);
}

TEST(BenchBaselineTest, ADifferentStateOfTheExceptionsIsCompared) {
  BuildEnvironment recorded = environment();
  recorded.exceptions = false;
  const Baseline baseline(
      {.environment = recorded, .benches = {recorded_bench("S", "N")}},
      environment(), THRESHOLD, {});
  EXPECT_TRUE(baseline.is_comparable());
  EXPECT_EQ(compared(baseline, NAME).verdict, BenchVerdict::REGRESSION);
}

}  // namespace
