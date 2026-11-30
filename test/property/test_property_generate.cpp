#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <source_location>
#include <type_traits>
#include <vector>

#include "core/sueve_core_context_impl.hpp"
#include "property/sueve_property_choices.hpp"
#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_property_generate.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

using sueve::Failure;
using sueve::Source;
using sueve::detail::Choices;
using sueve::detail::ChoiceStream;
using sueve::detail::TrialScope;

constexpr std::uint64_t LARGEST = std::numeric_limits<std::uint64_t>::max();

template <typename T>
void expect_complete_range() {
  constexpr T low = std::numeric_limits<T>::min();
  constexpr T high = std::numeric_limits<T>::max();
  constexpr auto distance =
      static_cast<std::uint64_t>(high) - static_cast<std::uint64_t>(low);
  constexpr std::uint64_t choice_of_high =
      std::is_signed_v<T> ? distance - 2 : distance;
  ChoiceStream choices(Choices{0, 1, LARGEST, LARGEST - 1, choice_of_high});
  Source source(choices);
  EXPECT_TRUE(source.integer(low, high) == T{0});
  EXPECT_TRUE(source.integer(low, high) == T{1});
  const T last = low < T{0} ? low : high;
  EXPECT_TRUE(source.integer(low, high) == last);
  EXPECT_TRUE(source.integer(high, high) == high);
  EXPECT_TRUE(source.integer(low, high) == high);
}

TEST(PropertyGenerateTest, BooleanAndSizeUseTheChoices) {
  ChoiceStream choices(Choices{1, 0, 5, 9});
  Source source(choices);
  EXPECT_TRUE(source.boolean());
  EXPECT_FALSE(source.boolean());
  EXPECT_EQ(source.size(7), 5U);
  EXPECT_EQ(source.size(7), 7U);
}

TEST(PropertyGenerateTest, IntegerHasTheCompleteRangeOfEachType) {
  expect_complete_range<std::int8_t>();
  expect_complete_range<std::uint8_t>();
  expect_complete_range<std::int16_t>();
  expect_complete_range<std::uint16_t>();
  expect_complete_range<std::int32_t>();
  expect_complete_range<std::uint32_t>();
  expect_complete_range<std::int64_t>();
  expect_complete_range<std::uint64_t>();
}

TEST(PropertyGenerateTest, RealUsesTheRangeOfEachType) {
  constexpr float max_float = std::numeric_limits<float>::max();
  constexpr double max_double = std::numeric_limits<double>::max();
  ChoiceStream choices(Choices{LARGEST, LARGEST, 0, LARGEST, LARGEST, LARGEST});
  Source source(choices);
  EXPECT_EQ(source.real(-max_float, max_float), -max_float);
  EXPECT_EQ(source.real(0.0F, 0.1F), 0.1F);
  EXPECT_EQ(source.real(1.5, 2.5), 1.5);
  EXPECT_EQ(source.real(1.5, 2.5), 2.5);
  EXPECT_EQ(source.real(-max_double, max_double), -max_double);
  EXPECT_EQ(source.real(0.0, 0.1), 0.1);
}

template <typename T>
void expect_zero_without_sign(std::uint64_t choice, T low, T high) {
  ChoiceStream choices(Choices{choice});
  Source source(choices);
  const T value = source.real(low, high);
  EXPECT_EQ(value, T{0});
  EXPECT_FALSE(std::signbit(value));
}

TEST(PropertyGenerateTest, RealZeroHasNoSign) {
  expect_zero_without_sign(1, -std::numeric_limits<float>::denorm_min(), 0.0F);
  expect_zero_without_sign(1, -std::numeric_limits<double>::denorm_min(), 0.0);
  expect_zero_without_sign(0, -0.0F, 1.0F);
  expect_zero_without_sign(0, -0.0, 1.0);
}

template <typename T>
struct Refused {
  T value = T{};
  std::vector<Failure> failures;
  std::size_t choices = 99;
};

template <typename T>
Refused<T> refused(T low, T high) {
  ChoiceStream choices(Choices{LARGEST});
  Source source(choices);
  TrialScope trial;
  Refused<T> result;
  if constexpr (std::is_integral_v<T>) {
    result.value = source.integer(low, high);
  } else {
    result.value = source.real(low, high);
  }
  result.failures = trial.end();
  result.choices = choices.recorded().size();
  return result;
}

template <typename T>
void expect_refused(const Refused<T>& result, T value, const char* message) {
  EXPECT_EQ(result.value, value);
  EXPECT_EQ(result.choices, 0U);
  ASSERT_EQ(result.failures.size(), 1U);
  EXPECT_TRUE(result.failures[0].fatal);
  EXPECT_EQ(result.failures[0].message, message);
}

constexpr const char* NOT_ORDERED =
    "Source: the low bound is above the high bound.";
constexpr const char* NOT_FINITE = "Source: a bound is not finite.";

TEST(PropertyGenerateTest, LowAboveHighIsAFatalFailureAndGivesLow) {
  expect_refused(refused(5, -5), 5, NOT_ORDERED);
  expect_refused(refused(LARGEST, LARGEST - 1), LARGEST, NOT_ORDERED);
  expect_refused(refused(1.5, 1.0), 1.5, NOT_ORDERED);
  expect_refused(refused(1.5F, 1.0F), 1.5F, NOT_ORDERED);
}

TEST(PropertyGenerateTest, RefusedLowBoundKeepsItsSign) {
  EXPECT_TRUE(std::signbit(refused(-0.0, -1.0).value));
  EXPECT_TRUE(std::signbit(refused(-0.0F, -1.0F).value));
}

template <typename T>
void expect_finite_bounds_only() {
  constexpr T nan = std::numeric_limits<T>::quiet_NaN();
  constexpr T infinity = std::numeric_limits<T>::infinity();
  for (const T bound : {nan, infinity, -infinity}) {
    expect_refused(refused(bound, T{2}), T{0}, NOT_FINITE);
    expect_refused(refused(T{1}, bound), T{0}, NOT_FINITE);
  }
}

TEST(PropertyGenerateTest, BoundThatIsNotFiniteIsAFatalFailureAndGivesZero) {
  expect_finite_bounds_only<float>();
  expect_finite_bounds_only<double>();
}

TEST(PropertyGenerateTest, FailureHasTheLocationOfTheCall) {
  ChoiceStream choices(Choices{});
  Source source(choices);
  TrialScope trial;
  const std::source_location before = std::source_location::current();
  source.integer(5, -5);
  source.integer(5U, 4U);
  source.real(1.5, 1.0);
  source.real(1.5F, std::numeric_limits<float>::infinity());
  const std::vector<Failure> failures = trial.end();
  ASSERT_EQ(failures.size(), 4U);
  std::uint_least32_t line = before.line();
  for (const Failure& failure : failures) {
    EXPECT_EQ(failure.file, before.file_name());
    EXPECT_EQ(failure.line, ++line);
  }
}

}  // namespace
