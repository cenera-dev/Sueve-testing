#include <algorithm>
#include <bit>
#include <cfenv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <random>
#include <vector>

#include "property/sueve_property_choices.hpp"
#include "property/sueve_property_draw.hpp"
#include "property/sueve_property_real.hpp"
#include "property/test_property_engine.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

using sueve::detail::Choices;
using sueve::detail::ChoiceStream;
using sueve::detail::draw_boolean;
using sueve::detail::draw_real;
using sueve::detail::draw_signed;
using sueve::detail::draw_size;
using sueve::detail::draw_unsigned;
using sueve::detail::narrowed;
using sueve::detail::ordered_key;
using sueve::detail::placed_in_range;
using sueve::detail::widened;
using sueve::detail::without_sign_of_zero;
using sueve_test::engine_with;

constexpr std::int64_t LOWEST = std::numeric_limits<std::int64_t>::min();
constexpr std::int64_t HIGHEST = std::numeric_limits<std::int64_t>::max();
constexpr std::uint64_t LARGEST = std::numeric_limits<std::uint64_t>::max();
constexpr double MAX_REAL = std::numeric_limits<double>::max();
constexpr double TINY = std::numeric_limits<double>::denorm_min();
constexpr std::uint64_t REAL_STEPS = std::uint64_t{1} << 53U;

std::int64_t signed_of(std::uint64_t choice, std::int64_t low,
                       std::int64_t high) {
  ChoiceStream choices(Choices{choice});
  return draw_signed(choices, low, high);
}

std::uint64_t largest_choice_of_signed(std::int64_t low, std::int64_t high) {
  ChoiceStream choices(Choices{LARGEST});
  draw_signed(choices, low, high);
  return choices.recorded().at(0);
}

// A draw that permits too many choices must fail the test, not fill the memory.
std::vector<std::int64_t> each_signed(std::int64_t low, std::int64_t high) {
  const std::uint64_t largest =
      std::min(largest_choice_of_signed(low, high), std::uint64_t{20});
  std::vector<std::int64_t> values;
  for (std::uint64_t choice = 0; choice <= largest; ++choice) {
    values.push_back(signed_of(choice, low, high));
  }
  return values;
}

std::uint64_t unsigned_of(std::uint64_t choice, std::uint64_t low,
                          std::uint64_t high) {
  ChoiceStream choices(Choices{choice});
  return draw_unsigned(choices, low, high);
}

double real_of(std::uint64_t choice, double low, double high) {
  ChoiceStream choices(Choices{choice});
  return draw_real(choices, low, high);
}

std::uint64_t largest_choice_of_real(double low, double high) {
  ChoiceStream choices(Choices{LARGEST});
  draw_real(choices, low, high);
  return choices.recorded().at(0);
}

void expect_positive_zero(double value) {
  EXPECT_EQ(value, 0.0);
  EXPECT_FALSE(std::signbit(value));
}

using Values = std::vector<std::int64_t>;

TEST(PropertyDrawTest, BooleanUsesAllChoices) {
  ChoiceStream choices(Choices{0, 1, LARGEST});
  EXPECT_FALSE(draw_boolean(choices));
  EXPECT_TRUE(draw_boolean(choices));
  EXPECT_TRUE(draw_boolean(choices));
  EXPECT_EQ(choices.recorded(), (Choices{0, 1, 1}));
}

TEST(PropertyDrawTest, SizeIsTheChoice) {
  constexpr std::size_t max_size = std::numeric_limits<std::size_t>::max();
  ChoiceStream choices(Choices{0, 32, 33, LARGEST, 7});
  EXPECT_EQ(draw_size(choices, 32), 0U);
  EXPECT_EQ(draw_size(choices, 32), 32U);
  EXPECT_EQ(draw_size(choices, 32), 32U);
  EXPECT_EQ(draw_size(choices, max_size), max_size);
  EXPECT_EQ(draw_size(choices, 0), 0U);
  EXPECT_EQ(choices.recorded(), (Choices{0, 32, 32, max_size, 0}));
}

TEST(PropertyDrawTest, SignedStartsAtZero) {
  EXPECT_EQ(each_signed(-2, 2), (Values{0, 1, -1, 2, -2}));
}

TEST(PropertyDrawTest, SignedContinuesOnTheLongerSide) {
  EXPECT_EQ(each_signed(-2, 5), (Values{0, 1, -1, 2, -2, 3, 4, 5}));
  EXPECT_EQ(each_signed(-5, 2), (Values{0, 1, -1, 2, -2, -3, -4, -5}));
}

TEST(PropertyDrawTest, SignedWithoutZeroStartsAtTheBoundNearestToZero) {
  EXPECT_EQ(each_signed(5, 8), (Values{5, 6, 7, 8}));
  EXPECT_EQ(each_signed(-8, -5), (Values{-5, -6, -7, -8}));
}

TEST(PropertyDrawTest, SignedWithZeroAsABound) {
  EXPECT_EQ(each_signed(0, 2), (Values{0, 1, 2}));
  EXPECT_EQ(each_signed(-2, 0), (Values{0, -1, -2}));
}

TEST(PropertyDrawTest, SignedWithOneValue) {
  EXPECT_EQ(each_signed(0, 0), Values{0});
  EXPECT_EQ(each_signed(LOWEST, LOWEST), Values{LOWEST});
  EXPECT_EQ(each_signed(HIGHEST, HIGHEST), Values{HIGHEST});
}

TEST(PropertyDrawTest, SignedWithTheFullRange) {
  EXPECT_EQ(largest_choice_of_signed(LOWEST, HIGHEST), LARGEST);
  EXPECT_EQ(signed_of(0, LOWEST, HIGHEST), 0);
  EXPECT_EQ(signed_of(1, LOWEST, HIGHEST), 1);
  EXPECT_EQ(signed_of(LARGEST - 2, LOWEST, HIGHEST), HIGHEST);
  EXPECT_EQ(signed_of(LARGEST - 1, LOWEST, HIGHEST), -HIGHEST);
  EXPECT_EQ(signed_of(LARGEST, LOWEST, HIGHEST), LOWEST);
}

TEST(PropertyDrawTest, SignedAtTheEndsOfTheType) {
  EXPECT_EQ(signed_of(LARGEST, LOWEST, 0), LOWEST);
  EXPECT_EQ(signed_of(LARGEST, 0, HIGHEST), HIGHEST);
  EXPECT_EQ(signed_of(LARGEST, LOWEST, 1), LOWEST);
  EXPECT_EQ(signed_of(LARGEST, -1, HIGHEST), HIGHEST);
  EXPECT_EQ(each_signed(LOWEST, LOWEST + 2),
            (Values{LOWEST + 2, LOWEST + 1, LOWEST}));
  EXPECT_EQ(each_signed(HIGHEST - 2, HIGHEST),
            (Values{HIGHEST - 2, HIGHEST - 1, HIGHEST}));
}

TEST(PropertyDrawTest, UnsignedStartsAtTheLowBound) {
  EXPECT_EQ(unsigned_of(0, 5, 8), 5U);
  EXPECT_EQ(unsigned_of(1, 5, 8), 6U);
  EXPECT_EQ(unsigned_of(LARGEST, 5, 8), 8U);
}

TEST(PropertyDrawTest, UnsignedAtTheEndsOfTheType) {
  EXPECT_EQ(unsigned_of(0, 0, LARGEST), 0U);
  EXPECT_EQ(unsigned_of(LARGEST, 0, LARGEST), LARGEST);
  EXPECT_EQ(unsigned_of(LARGEST, LARGEST, LARGEST), LARGEST);
  EXPECT_EQ(unsigned_of(0, LARGEST - 1, LARGEST), LARGEST - 1);
}

TEST(PropertyDrawTest, EachDrawMakesOneChoice) {
  std::mt19937_64 engine = engine_with(7);
  ChoiceStream choices(engine);
  draw_boolean(choices);
  draw_size(choices, 0);
  draw_signed(choices, 3, 3);
  draw_unsigned(choices, 3, 3);
  draw_real(choices, 3.0, 3.0);
  draw_real(choices, -1.0, 1.0);
  EXPECT_EQ(choices.recorded().size(), 6U);
}

TEST(PropertyDrawTest, RealStartsAtTheValueNearestToZero) {
  EXPECT_EQ(real_of(0, 1.5, 2.5), 1.5);
  EXPECT_EQ(real_of(0, -2.5, -1.5), -1.5);
  expect_positive_zero(real_of(0, -2.5, 1.5));
  expect_positive_zero(real_of(0, 0.0, 1.5));
  expect_positive_zero(real_of(0, -2.5, 0.0));
}

TEST(PropertyDrawTest, RealZeroHasNoSign) {
  expect_positive_zero(real_of(0, -0.0, 1.5));
  expect_positive_zero(real_of(0, -2.5, -0.0));
  expect_positive_zero(real_of(0, -0.0, -0.0));
  expect_positive_zero(real_of(0, -0.0, 0.0));
  expect_positive_zero(real_of(1, -TINY, 0.0));
}

template <typename T>
void expect_only_negative_zero_changes() {
  EXPECT_FALSE(std::signbit(without_sign_of_zero(-T{0})));
  EXPECT_FALSE(std::signbit(without_sign_of_zero(T{0})));
  constexpr T tiny = std::numeric_limits<T>::denorm_min();
  EXPECT_EQ(without_sign_of_zero(-tiny), -tiny);
  EXPECT_EQ(without_sign_of_zero(T{-2}), T{-2});
}

TEST(PropertyDrawTest, OnlyANegativeZeroLosesItsSign) {
  expect_only_negative_zero_changes<float>();
  expect_only_negative_zero_changes<double>();
}

template <typename T>
void expect_keys_in_the_order_of_the_numbers() {
  using Limits = std::numeric_limits<T>;
  const std::vector<T> positive{Limits::denorm_min(), 2 * Limits::denorm_min(),
                                Limits::min(), T{1}, Limits::max()};
  std::int64_t last = ordered_key(T{0});
  EXPECT_EQ(last, 0);
  EXPECT_EQ(ordered_key(-T{0}), 0);
  for (const T value : positive) {
    EXPECT_LT(last, ordered_key(value));
    last = ordered_key(value);
    EXPECT_EQ(ordered_key(-value), -last);
  }
}

TEST(PropertyDrawTest, KeysHaveTheOrderOfTheNumbers) {
  expect_keys_in_the_order_of_the_numbers<float>();
  expect_keys_in_the_order_of_the_numbers<double>();
}

// A processor that flushes subnormals gives 0 for each of these ranges.
template <typename T>
void expect_subnormal_range_kept() {
  constexpr T tiny = std::numeric_limits<T>::denorm_min();
  EXPECT_EQ(placed_in_range(T{0}, tiny, 2 * tiny), tiny);
  EXPECT_EQ(placed_in_range(T{0}, -2 * tiny, -tiny), -tiny);
  EXPECT_EQ(placed_in_range(T{1}, tiny, 2 * tiny), 2 * tiny);
  EXPECT_EQ(placed_in_range(2 * tiny, tiny, 3 * tiny), 2 * tiny);
}

TEST(PropertyDrawTest, SubnormalRangeIsKept) {
  expect_subnormal_range_kept<float>();
  expect_subnormal_range_kept<double>();
}

template <typename T>
void expect_no_negative_zero(T value, T low, T high) {
  const T placed = placed_in_range(value, low, high);
  EXPECT_EQ(placed, T{0});
  EXPECT_FALSE(std::signbit(placed));
}

TEST(PropertyDrawTest, BoundThatIsANegativeZeroLosesItsSign) {
  expect_no_negative_zero(-1.0F, -0.0F, 1.0F);
  expect_no_negative_zero(-1.0, -0.0, 1.0);
  expect_no_negative_zero(1.0F, -1.0F, -0.0F);
  expect_no_negative_zero(1.0, -1.0, -0.0);
  expect_no_negative_zero(-0.0F, -1.0F, 1.0F);
  expect_no_negative_zero(-0.0, -1.0, 1.0);
}

TEST(PropertyDrawTest, RealReachesBothBounds) {
  ASSERT_NE(0.8 + (2.9 - 0.8), 2.9);
  EXPECT_EQ(real_of(REAL_STEPS, 0.8, 2.9), 2.9);
  EXPECT_EQ(real_of(REAL_STEPS, 0.1, 0.7), 0.7);
  EXPECT_EQ(real_of(REAL_STEPS, -0.7, -0.1), -0.7);
  EXPECT_EQ(real_of(REAL_STEPS, 0.0, 0.1), 0.1);
  EXPECT_EQ(real_of(REAL_STEPS - 1, -0.1, 0.1), 0.1);
  EXPECT_EQ(real_of(REAL_STEPS, -0.1, 0.1), -0.1);
  EXPECT_EQ(real_of(REAL_STEPS, -0.1, 0.7), 0.7);
  EXPECT_EQ(real_of(REAL_STEPS, -0.7, 0.1), -0.7);
}

TEST(PropertyDrawTest, RealHasEqualSteps) {
  EXPECT_EQ(real_of(REAL_STEPS / 4, 8.0, 12.0), 9.0);
  EXPECT_EQ(real_of(REAL_STEPS / 4, -12.0, -8.0), -9.0);
  EXPECT_EQ(real_of(1, 0.0, 1.0), 1.0 / static_cast<double>(REAL_STEPS));
  EXPECT_EQ(real_of(1, -1.0, 0.0), -1.0 / static_cast<double>(REAL_STEPS));
}

TEST(PropertyDrawTest, RealDividesTheStepsByTheLengthOfEachSide) {
  EXPECT_EQ(real_of(1, -3.0, 1.0), 4.0 / static_cast<double>(REAL_STEPS));
  EXPECT_EQ(real_of(2, -3.0, 1.0), -4.0 / static_cast<double>(REAL_STEPS));
  EXPECT_EQ(real_of(REAL_STEPS / 2, -3.0, 1.0), -1.0);
  EXPECT_EQ(real_of((REAL_STEPS / 2) - 1, -1.0, 3.0), 1.0);
}

TEST(PropertyDrawTest, RealReachesAShortSide) {
  EXPECT_EQ(real_of(1, -1.0, TINY), TINY);
  EXPECT_EQ(real_of(2, -TINY, 1.0), -TINY);
  EXPECT_EQ(real_of(2, -TINY, MAX_REAL), -TINY);
}

TEST(PropertyDrawTest, RealWithTheFullRange) {
  expect_positive_zero(real_of(0, -MAX_REAL, MAX_REAL));
  EXPECT_EQ(real_of(REAL_STEPS - 1, -MAX_REAL, MAX_REAL), MAX_REAL);
  EXPECT_EQ(real_of(REAL_STEPS, -MAX_REAL, MAX_REAL), -MAX_REAL);
}

TEST(PropertyDrawTest, RealWithOneValueHasOneChoice) {
  EXPECT_EQ(largest_choice_of_real(1.5, 1.5), 0U);
  EXPECT_EQ(largest_choice_of_real(-0.0, 0.0), 0U);
  EXPECT_EQ(real_of(LARGEST, 1.5, 1.5), 1.5);
  EXPECT_EQ(real_of(LARGEST, -MAX_REAL, -MAX_REAL), -MAX_REAL);
}

TEST(PropertyDrawTest, RealHasTheSameNumberOfChoicesForEachOtherRange) {
  EXPECT_EQ(largest_choice_of_real(0.0, 1.0), REAL_STEPS);
  EXPECT_EQ(largest_choice_of_real(-1.0, 0.0), REAL_STEPS);
  EXPECT_EQ(largest_choice_of_real(-0.3, 0.7), REAL_STEPS);
}

void expect_in_range(double low, double high) {
  std::mt19937_64 engine = engine_with(7);
  ChoiceStream choices(engine);
  for (int draw = 0; draw < 1000; ++draw) {
    const double value = draw_real(choices, low, high);
    ASSERT_GE(value, low);
    ASSERT_LE(value, high);
  }
}

TEST(PropertyDrawTest, RealIsFiniteAndInTheRange) {
  expect_in_range(-MAX_REAL, MAX_REAL);
  expect_in_range(MAX_REAL / 2, MAX_REAL);
  expect_in_range(-MAX_REAL, 1.0);
  expect_in_range(-TINY, TINY);
  expect_in_range(1.0, std::nextafter(1.0, 2.0));
}

class RoundingMode {
 public:
  explicit RoundingMode(int mode) : _active(std::fesetround(mode) == 0) {}
  ~RoundingMode() { std::fesetround(_previous); }
  RoundingMode(const RoundingMode&) = delete;
  RoundingMode& operator=(const RoundingMode&) = delete;

  bool is_active() const { return _active; }

 private:
  int _previous = std::fegetround();
  bool _active;
};

double real_with_rounding(int mode, std::uint64_t choice, double low,
                          double high) {
  const RoundingMode rounding(mode);
  const double value = real_of(choice, low, high);
  return rounding.is_active() ? value : 0.0;
}

TEST(PropertyDrawTest, RealStaysInTheRangeWithAnotherRoundingMode) {
  EXPECT_EQ(real_with_rounding(FE_UPWARD, REAL_STEPS - 1, 0.6, 3.2), 3.2);
  EXPECT_EQ(real_with_rounding(FE_DOWNWARD, REAL_STEPS - 1, -3.2, -0.6), -3.2);
}

// A compiler must not calculate it before the mode changes.
std::int64_t narrowed_with_rounding(int mode, double multiple) {
  const volatile double value = multiple * 0x1p-149;
  const RoundingMode rounding(mode);
  const float result = narrowed(value);
  return rounding.is_active() ? ordered_key(result) : 99;
}

TEST(PropertyDrawTest, NarrowedUsesTheRoundingMode) {
  EXPECT_EQ(narrowed_with_rounding(FE_TOWARDZERO, 1.75), 1);
  EXPECT_EQ(narrowed_with_rounding(FE_TOWARDZERO, -1.75), -1);
  EXPECT_EQ(narrowed_with_rounding(FE_UPWARD, 1.25), 2);
  EXPECT_EQ(narrowed_with_rounding(FE_UPWARD, -1.75), -1);
  EXPECT_EQ(narrowed_with_rounding(FE_DOWNWARD, 1.75), 1);
  EXPECT_EQ(narrowed_with_rounding(FE_DOWNWARD, -1.25), -2);
}

TEST(PropertyDrawTest, WidenedFloatKeepsItsValue) {
  using Limits = std::numeric_limits<float>;
  for (const float value : {0.0F, Limits::denorm_min(), 1e-39F, Limits::min(),
                            0.1F, 1.0F, Limits::max()}) {
    EXPECT_EQ(widened(value), static_cast<double>(value));
    EXPECT_EQ(widened(-value), static_cast<double>(-value));
  }
}

void expect_narrowed_as_by_the_language(double value) {
  const auto expected = static_cast<float>(value);
  EXPECT_EQ(ordered_key(narrowed(value)), ordered_key(expected));
  EXPECT_EQ(ordered_key(narrowed(-value)), -ordered_key(expected));
}

TEST(PropertyDrawTest, NarrowedRoundsHalfToEven) {
  for (const double multiple : {0.0, 0.25, 0.5, 0.75, 1.0, 1.5, 2.5, 3.5,
                                8388606.5, 8388607.0, 8388607.5, 8388608.0}) {
    expect_narrowed_as_by_the_language(multiple * 0x1p-149);
  }
}

TEST(PropertyDrawTest, NarrowedKeepsTheOtherFloats) {
  for (const double value :
       {TINY, 1e-300, 0x1p-126, 0x1p-124, 0x1p-115, 0.1, 1.0, 0x1p24 + 1.0,
        static_cast<double>(std::numeric_limits<float>::max())}) {
    expect_narrowed_as_by_the_language(value);
  }
}

TEST(PropertyDrawTest, NarrowedIsTheInverseOfWidened) {
  for (const std::uint32_t bits :
       {0x1U, 0x2U, 0x3U, 0x400000U, 0x7fffffU, 0x800000U, 0x800001U}) {
    const auto value = std::bit_cast<float>(bits);
    EXPECT_EQ(std::bit_cast<std::uint32_t>(narrowed(widened(value))), bits);
    EXPECT_EQ(std::bit_cast<std::uint32_t>(narrowed(widened(-value))),
              bits | 0x80000000U);
  }
}

TEST(PropertyDrawTest, NarrowedRoundsEachSubnormalAsTheLanguageDoes) {
  std::mt19937_64 engine = engine_with(31);
  std::size_t wrong = 0;
  for (int draw = 0; draw < 100'000; ++draw) {
    const double multiple = static_cast<double>(engine() >> 11U) * 0x1p-30;
    const double value = multiple * 0x1p-149;
    if (ordered_key(narrowed(value)) !=
        ordered_key(static_cast<float>(value))) {
      ++wrong;
    }
  }
  EXPECT_EQ(wrong, 0U);
}

TEST(PropertyDrawTest, RealOfAFloatReachesItsBounds) {
  ChoiceStream choices(Choices{LARGEST, 0, LARGEST});
  EXPECT_EQ(draw_real(choices, 1e-39F, 2e-39F), 2e-39F);
  EXPECT_EQ(draw_real(choices, 1e-39F, 2e-39F), 1e-39F);
  EXPECT_EQ(draw_real(choices, 1e-39F, 1e-39F), 1e-39F);
  EXPECT_EQ(choices.recorded(), (Choices{REAL_STEPS, 0, 0}));
}

// One rounding, as a processor with fma does it, gives the number after.
TEST(PropertyDrawTest, RealRoundsTheProductAndTheSum) {
  EXPECT_EQ(real_of(8351346556238731U, 0.1, 0.7), 0x1.50080d620e3b9p-1);
  EXPECT_EQ(real_of(4749640339480392U, 0.1, 0.7), 0x1.aa62094b1d8bcp-2);
}

// Calculated with another implementation of the engine and of the mapping.
TEST(PropertyDrawTest, EngineGivesFixedIntegers) {
  std::mt19937_64 engine = engine_with(7);
  ChoiceStream choices(engine);
  EXPECT_EQ(draw_signed(choices, -10, 10), 4);
  EXPECT_EQ(draw_signed(choices, 5, 9), 7);
  EXPECT_EQ(draw_signed(choices, -9, -5), -9);
  EXPECT_EQ(draw_signed(choices, -3, 1000), 382);
  EXPECT_EQ(draw_signed(choices, LOWEST, HIGHEST), -8307587821880615459);
}

TEST(PropertyDrawTest, EngineGivesFixedReals) {
  std::mt19937_64 engine = engine_with(7);
  ChoiceStream choices(engine);
  EXPECT_EQ(draw_real(choices, 0.0, 1.0), 0x1.f6531eb66d9a7p-1);
  EXPECT_EQ(draw_real(choices, -1.0, 1.0), -0x1.59d51e8d30588p-3);
  EXPECT_EQ(draw_real(choices, 1.5, 2.5), 0x1.f6e609034b3e7p+0);
  EXPECT_EQ(draw_real(choices, -3.0, 0.1), -0x1.e0dd451e59b4ap+0);
  EXPECT_EQ(draw_real(choices, -MAX_REAL, MAX_REAL), -0x1.a95d201fdd96bp+1023);
}

}  // namespace
