#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#include <numeric>
#include <utility>
#include <vector>

#include "bench/sueve_bench_statistics.hpp"
#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

using sueve::BenchResult;
using sueve::BenchVerdict;
using sueve::detail::fill_statistics;
using sueve::detail::median_interval;
using sueve::detail::SampleInterval;

using Numbers = std::vector<double>;

constexpr double DOUBLE_INFINITY = std::numeric_limits<double>::infinity();
constexpr double NOT_A_NUMBER = std::numeric_limits<double>::quiet_NaN();
constexpr double LARGEST = std::numeric_limits<double>::max();
constexpr double SMALLEST = std::numeric_limits<double>::denorm_min();

struct IntervalCase {
  std::size_t count;
  std::size_t low;
  std::size_t high;
};

void expect_interval(const IntervalCase& expected) {
  const SampleInterval interval = median_interval(expected.count);
  EXPECT_EQ(interval.low, expected.low) << expected.count << " samples";
  EXPECT_EQ(interval.high, expected.high) << expected.count << " samples";
}

BenchResult statistics_of(Numbers samples) {
  BenchResult result{.samples_ns = std::move(samples)};
  EXPECT_TRUE(fill_statistics(result));
  return result;
}

// Only a step without a common factor gives each number one time.
std::size_t mixing_step(std::size_t count) {
  std::size_t step = 7;
  while (count > 0 && std::gcd(step, count) != 1) {
    ++step;
  }
  return step;
}

Numbers mixed_numbers_to(std::size_t count) {
  const std::size_t step = mixing_step(count);
  Numbers numbers;
  for (std::size_t i = 0; i < count; ++i) {
    numbers.push_back(static_cast<double>(((i * step) % count) + 1));
  }
  return numbers;
}

Numbers statistic_members(const BenchResult& result) {
  return {result.median_ns, result.low_ns, result.high_ns, result.min_ns,
          result.max_ns};
}

void expect_no_statistics(Numbers samples) {
  BenchResult result{.samples_ns = std::move(samples),
                     .median_ns = 1,
                     .low_ns = 2,
                     .high_ns = 3,
                     .min_ns = 4,
                     .max_ns = 5};
  EXPECT_FALSE(fill_statistics(result));
  EXPECT_EQ(statistic_members(result), (Numbers{1, 2, 3, 4, 5}));
}

// The expected positions come from exact integers, up to 100000 samples, and
// from decimals with 60 digits above that. The library does not calculate them.

TEST(StatisticsTest, NoSamplesGiveAnEmptyInterval) {
  expect_interval({.count = 0, .low = 1, .high = 0});
}

TEST(StatisticsTest, FewerThanSixSamplesGiveTheCompleteRange) {
  for (std::size_t count = 1; count < 6; ++count) {
    expect_interval({.count = count, .low = 1, .high = count});
  }
}

TEST(StatisticsTest, EachCountToFortyHasTheNarrowestInterval) {
  constexpr std::array<std::size_t, 35> low_from_six = {
      1, 1, 1, 2, 2, 2, 3,  3,  3,  4,  4,  5,  5,  5,  6,  6,  6, 7,
      7, 8, 8, 8, 9, 9, 10, 10, 10, 11, 11, 12, 12, 13, 13, 13, 14};
  std::size_t count = 6;
  for (const std::size_t low : low_from_six) {
    expect_interval({.count = count, .low = low, .high = count + 1 - low});
    ++count;
  }
}

TEST(StatisticsTest, ThirtySamplesGiveTheTenthAndTheTwentyFirst) {
  expect_interval({.count = 30, .low = 10, .high = 21});
}

TEST(StatisticsTest, LargeCountsHaveTheNarrowestInterval) {
  expect_interval({.count = 100, .low = 40, .high = 61});
  expect_interval({.count = 1000, .low = 469, .high = 532});
  expect_interval({.count = 10000, .low = 4902, .high = 5099});
  expect_interval({.count = 99999, .low = 49690, .high = 50310});
  expect_interval({.count = 100000, .low = 49690, .high = 50311});
}

TEST(StatisticsTest, TheLargestCountsDoNotOverflow) {
  expect_interval({.count = 1000000, .low = 499020, .high = 500981});
  expect_interval({.count = 2147483646, .low = 1073696410, .high = 1073787237});
  expect_interval({.count = 2147483647, .low = 1073696410, .high = 1073787238});
}

TEST(StatisticsTest, AnOddCountHasTheMiddleSampleAsMedian) {
  EXPECT_EQ(statistics_of({9, 1, 4}).median_ns, 4.0);
}

TEST(StatisticsTest, AnEvenCountHasTheMeanOfTheTwoMiddleSamplesAsMedian) {
  EXPECT_EQ(statistics_of({9, 1, 4, 7}).median_ns, 5.5);
}

TEST(StatisticsTest, TheMedianOfLargeSamplesDoesNotOverflow) {
  EXPECT_EQ(statistics_of({LARGEST, LARGEST}).median_ns, LARGEST);
}

TEST(StatisticsTest, TheMedianOfFarSamplesIsRoundedOneTime) {
  constexpr double two_to_52 = 4503599627370496;
  EXPECT_EQ(statistics_of({1, (2 * two_to_52) + 2}).median_ns, two_to_52 + 2);
}

TEST(StatisticsTest, TheMedianOfOppositeLargeSamplesDoesNotOverflow) {
  EXPECT_EQ(statistics_of({-LARGEST, LARGEST}).median_ns, 0.0);
}

TEST(StatisticsTest, TheMedianOfTheSmallestSamplesDoesNotUnderflow) {
  EXPECT_EQ(statistics_of({SMALLEST, SMALLEST}).median_ns, SMALLEST);
}

TEST(StatisticsTest, OneSampleIsEachStatistic) {
  EXPECT_EQ(statistic_members(statistics_of({2.5})),
            (Numbers{2.5, 2.5, 2.5, 2.5, 2.5}));
}

TEST(StatisticsTest, EqualSamplesAreEachStatistic) {
  EXPECT_EQ(statistic_members(statistics_of(Numbers(30, 12.5))),
            (Numbers{12.5, 12.5, 12.5, 12.5, 12.5}));
}

TEST(StatisticsTest, FiveSamplesHaveTheCompleteRangeAsInterval) {
  EXPECT_EQ(statistic_members(statistics_of({30, 50, 10, 40, 20})),
            (Numbers{30, 10, 50, 10, 50}));
}

TEST(StatisticsTest, ThirtySamplesFillEachStatistic) {
  EXPECT_EQ(statistic_members(statistics_of(mixed_numbers_to(30))),
            (Numbers{15.5, 10, 21, 1, 30}));
}

TEST(StatisticsTest, ThirtyFiveSamplesFillEachStatistic) {
  EXPECT_EQ(statistic_members(statistics_of(mixed_numbers_to(35))),
            (Numbers{18, 12, 24, 1, 35}));
}

TEST(StatisticsTest, ManySamplesFillEachStatistic) {
  EXPECT_EQ(statistic_members(statistics_of(mixed_numbers_to(100000))),
            (Numbers{50000.5, 49690, 50311, 1, 100000}));
}

TEST(StatisticsTest, TheSamplesKeepTheRunOrder) {
  EXPECT_EQ(statistics_of({3, 1, 2}).samples_ns, (Numbers{3, 1, 2}));
}

TEST(StatisticsTest, TheOtherMembersStay) {
  BenchResult result{.iterations = 806,
                     .samples_ns = {1, 2, 3},
                     .baseline_median_ns = 7,
                     .change = 0.5,
                     .verdict = BenchVerdict::FASTER};
  EXPECT_TRUE(fill_statistics(result));
  EXPECT_EQ(result.iterations, 806U);
  EXPECT_EQ(result.baseline_median_ns, 7.0);
  EXPECT_EQ(result.change, 0.5);
  EXPECT_TRUE(result.verdict == BenchVerdict::FASTER);
}

TEST(StatisticsTest, NoSamplesGiveNoStatistics) { expect_no_statistics({}); }

TEST(StatisticsTest, ANotANumberGivesNoStatistics) {
  expect_no_statistics({1, 2, NOT_A_NUMBER});
  expect_no_statistics({-NOT_A_NUMBER, 1, 2});
}

TEST(StatisticsTest, AnInfinityGivesNoStatistics) {
  expect_no_statistics({1, 2, DOUBLE_INFINITY});
  expect_no_statistics({-DOUBLE_INFINITY, 1, 2});
}

TEST(StatisticsTest, TheLargestFiniteSamplesAreAccepted) {
  EXPECT_EQ(statistic_members(statistics_of({LARGEST, 1, -LARGEST})),
            (Numbers{1, -LARGEST, LARGEST, -LARGEST, LARGEST}));
}

TEST(StatisticsTest, NegativeZeroIsBeforeZero) {
  const BenchResult result = statistics_of({0.0, -0.0, 0.0});
  EXPECT_TRUE(std::signbit(result.min_ns));
  EXPECT_FALSE(std::signbit(result.median_ns));
  EXPECT_FALSE(std::signbit(result.max_ns));
}

}  // namespace
