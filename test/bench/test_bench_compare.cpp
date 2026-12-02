#include <limits>

#include "bench/sueve_bench_compare.hpp"
#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

using sueve::BenchResult;
using sueve::BenchVerdict;
using sueve::detail::BenchTimes;
using sueve::detail::compare_bench;
using sueve::detail::MAX_BENCH_CHANGE;

constexpr double MAX_TIME = std::numeric_limits<double>::max();
constexpr double MIN_TIME = std::numeric_limits<double>::min();

constexpr BenchTimes BASELINE{
    .median_ns = 100, .low_ns = 90, .high_ns = 105, .min_ns = 80};

constexpr BenchTimes SLOWER{
    .median_ns = 120, .low_ns = 110, .high_ns = 130, .min_ns = 96};

constexpr BenchTimes FASTER{
    .median_ns = 80, .low_ns = 70, .high_ns = 85, .min_ns = 64};

BenchResult compared(const BenchTimes& times,
                     const BenchTimes& baseline = BASELINE,
                     double threshold = 10) {
  BenchResult result{.samples_ns = {},
                     .median_ns = times.median_ns,
                     .low_ns = times.low_ns,
                     .high_ns = times.high_ns,
                     .min_ns = times.min_ns};
  compare_bench(result, baseline, threshold);
  return result;
}

BenchVerdict verdict(const BenchTimes& times,
                     const BenchTimes& baseline = BASELINE,
                     double threshold = 10) {
  return compared(times, baseline, threshold).verdict;
}

BenchTimes with_min(BenchTimes times, double min_ns) {
  times.min_ns = min_ns;
  return times;
}

BenchTimes with_median(BenchTimes times, double median_ns) {
  times.median_ns = median_ns;
  return times;
}

BenchTimes with_low(BenchTimes times, double low_ns) {
  times.low_ns = low_ns;
  return times;
}

BenchTimes with_high(BenchTimes times, double high_ns) {
  times.high_ns = high_ns;
  return times;
}

TEST(BenchCompareTest, SetsTheMedianOfTheBaselineAndTheChange) {
  const BenchResult slower = compared(SLOWER);
  EXPECT_EQ(slower.baseline_median_ns, 100.0);
  EXPECT_EQ(slower.change, 0.2);
  EXPECT_EQ(compared(FASTER).change, -0.2);
  EXPECT_EQ(compared(BASELINE).change, 0.0);
}

TEST(BenchCompareTest, EqualTimesAreTheSame) {
  EXPECT_EQ(verdict(BASELINE), BenchVerdict::SAME);
  EXPECT_EQ(verdict(BASELINE, BASELINE, 0), BenchVerdict::SAME);
}

TEST(BenchCompareTest, ARegressionHasThreeConditions) {
  EXPECT_EQ(verdict(SLOWER), BenchVerdict::REGRESSION);
  EXPECT_EQ(verdict(with_median(SLOWER, 110)), BenchVerdict::SAME);
  EXPECT_EQ(verdict(with_low(SLOWER, 105)), BenchVerdict::SAME);
  EXPECT_EQ(verdict(with_min(SLOWER, 88)), BenchVerdict::SAME);
}

TEST(BenchCompareTest, FasterHasTheMirroredConditions) {
  EXPECT_EQ(verdict(FASTER), BenchVerdict::FASTER);
  EXPECT_EQ(verdict(with_median(FASTER, 90)), BenchVerdict::SAME);
  EXPECT_EQ(verdict(with_high(FASTER, 90)), BenchVerdict::SAME);
  EXPECT_EQ(verdict(with_min(FASTER, 72)), BenchVerdict::SAME);
}

TEST(BenchCompareTest, AChangeMustBeAboveTheThreshold) {
  EXPECT_EQ(verdict(SLOWER, BASELINE, 20), BenchVerdict::SAME);
  EXPECT_EQ(verdict(SLOWER, BASELINE, 19.9), BenchVerdict::REGRESSION);
  EXPECT_EQ(verdict(FASTER, BASELINE, 20), BenchVerdict::SAME);
  EXPECT_EQ(verdict(FASTER, BASELINE, 19.9), BenchVerdict::FASTER);
}

TEST(BenchCompareTest, EachConditionHasTheThresholdAsItsEdge) {
  EXPECT_EQ(verdict(with_median(SLOWER, 111)), BenchVerdict::REGRESSION);
  EXPECT_EQ(verdict(with_low(SLOWER, 105.5)), BenchVerdict::REGRESSION);
  EXPECT_EQ(verdict(with_min(SLOWER, 88.5)), BenchVerdict::REGRESSION);
  EXPECT_EQ(verdict(with_median(FASTER, 89)), BenchVerdict::FASTER);
  EXPECT_EQ(verdict(with_high(FASTER, 89.5)), BenchVerdict::FASTER);
  EXPECT_EQ(verdict(with_min(FASTER, 71.5)), BenchVerdict::FASTER);
}

TEST(BenchCompareTest, AMinimumThatMovesTheOtherWayIsTheSame) {
  EXPECT_EQ(verdict(with_min(SLOWER, 40)), BenchVerdict::SAME);
  EXPECT_EQ(verdict(with_min(FASTER, 160)), BenchVerdict::SAME);
}

TEST(BenchCompareTest, WithTheThresholdZeroEachSlowerTimeCounts) {
  const BenchTimes times{
      .median_ns = 105.5, .low_ns = 105.25, .high_ns = 106, .min_ns = 80.125};
  EXPECT_EQ(verdict(times, BASELINE, 0), BenchVerdict::REGRESSION);
}

TEST(BenchCompareTest, AThresholdOfOneHundredPercentOrMoreHasNoFaster) {
  const BenchTimes zero{};
  EXPECT_EQ(compared(zero).change, -1.0);
  EXPECT_EQ(verdict(zero, BASELINE, 99), BenchVerdict::FASTER);
  EXPECT_EQ(verdict(zero, BASELINE, 100), BenchVerdict::SAME);
  EXPECT_EQ(verdict(SLOWER, with_min(BASELINE, 8), 1e308), BenchVerdict::SAME);
}

TEST(BenchCompareTest, ATimeAboveZeroIsSlowerThanAMinimumOfZero) {
  const BenchTimes baseline = with_min(BASELINE, 0);
  EXPECT_EQ(verdict(SLOWER, baseline), BenchVerdict::REGRESSION);
  EXPECT_EQ(verdict(with_min(SLOWER, MIN_TIME), baseline),
            BenchVerdict::REGRESSION);
  EXPECT_EQ(verdict(with_min(SLOWER, 0), baseline), BenchVerdict::SAME);
  EXPECT_EQ(verdict(with_min(FASTER, 0), baseline), BenchVerdict::SAME);
}

TEST(BenchCompareTest, AVeryLargeChangeStaysFinite) {
  const BenchTimes huge{.median_ns = MAX_TIME,
                        .low_ns = MAX_TIME,
                        .high_ns = MAX_TIME,
                        .min_ns = MAX_TIME};
  const BenchTimes tiny{.median_ns = MIN_TIME,
                        .low_ns = MIN_TIME,
                        .high_ns = MIN_TIME,
                        .min_ns = MIN_TIME};
  EXPECT_EQ(compared(huge, tiny).change, MAX_BENCH_CHANGE);
  EXPECT_EQ(verdict(huge, tiny), BenchVerdict::REGRESSION);
  EXPECT_EQ(compared(tiny, huge).change, -1.0);
  EXPECT_EQ(verdict(tiny, huge), BenchVerdict::FASTER);
  EXPECT_EQ(compared(huge, huge).change, 0.0);
  EXPECT_EQ(compared(tiny, with_median(tiny, 0)).change, MAX_BENCH_CHANGE);
}

}  // namespace
