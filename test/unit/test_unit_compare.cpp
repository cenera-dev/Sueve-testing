#include <array>
#include <atomic>
#include <bit>
#include <cfenv>
#include <cmath>
#include <concepts>
#include <cstdint>
#include <functional>
#include <limits>
#include <ostream>
#include <source_location>
#include <string>
#include <string_view>
#include <type_traits>

#include "core/test_core_fake_host.hpp"
#include "sueve/sueve_core_context.hpp"
#include "sueve/sueve_core_entry.hpp"
#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_core_run_config.hpp"
#include "sueve/sueve_unit.hpp"

namespace unit_compare_test {

struct Point {
  int x;
};

inline void print_to(const Point* /*points*/, std::ostream& os) {
  os << "points";
}

}  // namespace unit_compare_test

// C linkage, because clang-tidy permits arrays only there.
extern "C" {
extern const int UNSIZED_NUMBERS[];
extern const char UNSIZED_TEXT[];
extern const unit_compare_test::Point UNSIZED_POINTS[];
extern const int SIZED_NUMBERS[2];
}

namespace {

using sueve::detail::check_double_eq;
using sueve::detail::check_eq;
using sueve::detail::check_false;
using sueve::detail::check_float_eq;
using sueve::detail::check_ge;
using sueve::detail::check_gt;
using sueve::detail::check_le;
using sueve::detail::check_lt;
using sueve::detail::check_ne;
using sueve::detail::check_near;
using sueve::detail::check_no_fatal_failure;
using sueve::detail::check_streq;
using sueve::detail::check_strne;
using sueve::detail::check_that;
using sueve::detail::check_true;

template <typename A, typename B>
std::string passing_checks(const A& a, const B& b) {
  std::string names;
  names += check_eq("a", "b", a, b).passed ? "EQ " : "";
  names += check_ne("a", "b", a, b).passed ? "NE " : "";
  names += check_lt("a", "b", a, b).passed ? "LT " : "";
  names += check_le("a", "b", a, b).passed ? "LE " : "";
  names += check_gt("a", "b", a, b).passed ? "GT " : "";
  names += check_ge("a", "b", a, b).passed ? "GE " : "";
  return names;
}

constexpr std::string_view EQUAL = "EQ LE GE ";
constexpr std::string_view LESS = "NE LT LE ";
constexpr std::string_view GREATER = "NE GT GE ";

class ExplicitBool {
 public:
  explicit ExplicitBool(bool value) : _value(value) {}
  explicit operator bool() const { return _value; }

 private:
  bool _value;
};

TEST(UnitCompareBoolean, TrueAndFalseConvertWithACast) {
  EXPECT_TRUE(check_true("e", ExplicitBool(true)).passed);
  EXPECT_FALSE(check_true("e", ExplicitBool(false)).passed);
  EXPECT_FALSE(check_false("e", ExplicitBool(true)).passed);
  EXPECT_TRUE(check_false("e", ExplicitBool(false)).passed);
  EXPECT_TRUE(check_true("e", 2).passed);
  EXPECT_TRUE(check_false("e", nullptr).passed);
}

TEST(UnitCompareIntegers, ComparesTheValuesOfMixedSigns) {
  constexpr unsigned unsigned_max = std::numeric_limits<unsigned>::max();
  EXPECT_EQ(passing_checks(-1, unsigned_max), LESS);
  EXPECT_EQ(passing_checks(unsigned_max, -1), GREATER);
  EXPECT_EQ(passing_checks(-1, 0U), LESS);
  EXPECT_EQ(passing_checks(7, 7U), EQUAL);
  EXPECT_EQ(passing_checks(std::int8_t{-1}, std::uint64_t{255}), LESS);
}

TEST(UnitCompareIntegers, ComparesBoolAsAnInteger) {
  EXPECT_EQ(passing_checks(true, 1U), EQUAL);
  EXPECT_EQ(passing_checks(true, 2), LESS);
  EXPECT_EQ(passing_checks(false, -1), GREATER);
  EXPECT_EQ(passing_checks(true, false), GREATER);
}

TEST(UnitCompareIntegers, ComparesEachCharacterType) {
  EXPECT_EQ(passing_checks('a', 97U), EQUAL);
  EXPECT_EQ(passing_checks(u8'a', 97), EQUAL);
  EXPECT_EQ(passing_checks(u'a', 98), LESS);
  EXPECT_EQ(passing_checks(U'a', -1), GREATER);
  EXPECT_EQ(passing_checks(L'a', 97ULL), EQUAL);
  EXPECT_EQ(passing_checks(char32_t{0xFFFFFFFF}, -1), GREATER);
  EXPECT_EQ(passing_checks(static_cast<signed char>(-1), 255U), LESS);
}

TEST(UnitCompareIntegers, ReadsAnOperandAfterAllOperandsHaveTheirValues) {
  int count = 0;
  const auto increment = [&count] { return ++count; };
  EXPECT_TRUE(check_eq("count", "increment()", count, increment()).passed);
  EXPECT_TRUE(check_eq("increment()", "count", increment(), count).passed);
}

class OnlyOperator {
 public:
  explicit OnlyOperator(std::string_view name) : _name(name) {}

  bool operator==(const OnlyOperator& /*other*/) const { return is("=="); }
  bool operator!=(const OnlyOperator& /*other*/) const { return is("!="); }
  bool operator<(const OnlyOperator& /*other*/) const { return is("<"); }
  bool operator<=(const OnlyOperator& /*other*/) const { return is("<="); }
  bool operator>(const OnlyOperator& /*other*/) const { return is(">"); }
  bool operator>=(const OnlyOperator& /*other*/) const { return is(">="); }

 private:
  bool is(std::string_view name) const { return name == _name; }

  std::string_view _name;
};

std::string checks_that_use(std::string_view name) {
  const OnlyOperator value(name);
  return passing_checks(value, value);
}

TEST(UnitCompareOperators, EachCheckUsesItsOperator) {
  EXPECT_EQ(checks_that_use("=="), "EQ ");
  EXPECT_EQ(checks_that_use("!="), "NE ");
  EXPECT_EQ(checks_that_use("<"), "LT ");
  EXPECT_EQ(checks_that_use("<="), "LE ");
  EXPECT_EQ(checks_that_use(">"), "GT ");
  EXPECT_EQ(checks_that_use(">="), "GE ");
}

struct ExplicitResult {
  int value;

  ExplicitBool operator==(const ExplicitResult& other) const {
    return ExplicitBool(value == other.value);
  }
  ExplicitBool operator!=(const ExplicitResult& other) const {
    return ExplicitBool(value != other.value);
  }
  ExplicitBool operator<(const ExplicitResult& other) const {
    return ExplicitBool(value < other.value);
  }
  ExplicitBool operator<=(const ExplicitResult& other) const {
    return ExplicitBool(value <= other.value);
  }
  ExplicitBool operator>(const ExplicitResult& other) const {
    return ExplicitBool(value > other.value);
  }
  ExplicitBool operator>=(const ExplicitResult& other) const {
    return ExplicitBool(value >= other.value);
  }
};

TEST(UnitCompareOperators, AcceptsAResultThatConvertsOnlyExplicitly) {
  EXPECT_EQ(passing_checks(ExplicitResult{1}, ExplicitResult{1}), EQUAL);
  EXPECT_EQ(passing_checks(ExplicitResult{1}, ExplicitResult{2}), LESS);
  EXPECT_EQ(passing_checks(ExplicitResult{2}, ExplicitResult{1}), GREATER);
}

constexpr int ZERO = 0;
constexpr int ONE = 1;

// The base class has an implicit conversion to int.
class TwoConversions : public std::reference_wrapper<const int> {
 public:
  explicit TwoConversions(bool equal)
      : std::reference_wrapper<const int>(equal ? ONE : ZERO) {}

  explicit operator bool() const { return get() == 0; }
};

struct TwoConversionsResult {
  int value;

  TwoConversions operator==(const TwoConversionsResult& other) const {
    return TwoConversions(value == other.value);
  }
};

TEST(UnitCompareOperators, PrefersTheImplicitConversionOfAResult) {
  const TwoConversionsResult one{1};
  EXPECT_TRUE(check_eq("a", "b", one, TwoConversionsResult{1}).passed);
  EXPECT_FALSE(check_eq("a", "b", one, TwoConversionsResult{2}).passed);
}

struct AtomicResult {
  int value;

  std::atomic<bool> operator==(const AtomicResult& other) const {
    return {value == other.value};
  }
};

TEST(UnitCompareOperators, AcceptsAResultThatHasNoCopy) {
  const AtomicResult one{1};
  EXPECT_TRUE(check_eq("a", "b", one, AtomicResult{1}).passed);
  EXPECT_FALSE(check_eq("a", "b", one, AtomicResult{2}).passed);
}

float float_from_bits(std::uint32_t bits) { return std::bit_cast<float>(bits); }
double double_from_bits(std::uint64_t bits) {
  return std::bit_cast<double>(bits);
}

constexpr float FLOAT_NAN = std::numeric_limits<float>::quiet_NaN();
constexpr double DOUBLE_NAN = std::numeric_limits<double>::quiet_NaN();
constexpr float FLOAT_INFINITY = std::numeric_limits<float>::infinity();
constexpr double DOUBLE_INFINITY = std::numeric_limits<double>::infinity();

TEST(UnitCompareNan, OnlyNotEqualPasses) {
  EXPECT_EQ(passing_checks(FLOAT_NAN, FLOAT_NAN), "NE ");
  EXPECT_EQ(passing_checks(FLOAT_NAN, 1.0F), "NE ");
  EXPECT_EQ(passing_checks(1.0, DOUBLE_NAN), "NE ");
  EXPECT_EQ(passing_checks(DOUBLE_NAN, 1), "NE ");
  EXPECT_EQ(passing_checks('a', FLOAT_NAN), "NE ");
  EXPECT_EQ(passing_checks(std::numeric_limits<long double>::quiet_NaN(), 1.0L),
            "NE ");
  EXPECT_EQ(passing_checks(1.0F, 2.0), LESS);
  EXPECT_EQ(passing_checks(2.5L, 2), GREATER);
}

TEST(UnitCompareNan, AnInfinityIsNotNan) {
  EXPECT_EQ(passing_checks(FLOAT_INFINITY, FLOAT_INFINITY), EQUAL);
  EXPECT_EQ(passing_checks(-FLOAT_INFINITY, FLOAT_INFINITY), LESS);
  EXPECT_EQ(passing_checks(DOUBLE_INFINITY, DOUBLE_INFINITY), EQUAL);
  EXPECT_EQ(passing_checks(DOUBLE_INFINITY, 1), GREATER);
}

// The comparison operators of the processor also find NaN. Only the bit test
// finds it with fast math.
TEST(UnitCompareNan, TheBitTestFindsEachPattern) {
  EXPECT_TRUE(sueve::detail::is_nan(float_from_bits(0x7F800001)));
  EXPECT_TRUE(sueve::detail::is_nan(float_from_bits(0xFFFFFFFF)));
  EXPECT_TRUE(sueve::detail::is_nan(double_from_bits(0x7FF0000000000001)));
  EXPECT_TRUE(sueve::detail::is_nan(double_from_bits(0xFFF0000000000001)));
  EXPECT_TRUE(
      sueve::detail::is_nan(std::numeric_limits<long double>::quiet_NaN()));
  EXPECT_FALSE(sueve::detail::is_nan(FLOAT_INFINITY));
  EXPECT_FALSE(sueve::detail::is_nan(-DOUBLE_INFINITY));
  EXPECT_FALSE(sueve::detail::is_nan(0.0L));
}

template <typename Comparison>
bool raises_invalid(const Comparison& comparison) {
  std::feclearexcept(FE_INVALID);
  [[maybe_unused]] const volatile bool result = comparison();
  return std::fetestexcept(FE_INVALID) != 0;
}

template <std::floating_point Float>
bool check_compares(Float a, Float b) {
  const volatile Float runtime_a = a;
  const volatile Float runtime_b = b;
  return raises_invalid([&] {
    return sueve::detail::values_compare<sueve::detail::Comparison::LT, Float,
                                         Float>(static_cast<Float>(runtime_a),
                                                static_cast<Float>(runtime_b));
  });
}

constexpr float FLOAT_SIGNALING_NAN =
    std::numeric_limits<float>::signaling_NaN();
constexpr double DOUBLE_SIGNALING_NAN =
    std::numeric_limits<double>::signaling_NaN();

// Each comparison instruction raises FE_INVALID for a signaling NaN, so the
// flag shows a lost NaN test. For a quiet NaN, Clang uses a comparison that
// raises nothing.
TEST(UnitCompareNan, TheBitTestComesBeforeTheOperator) {
  const volatile float nan = FLOAT_SIGNALING_NAN;
  ASSERT_TRUE(raises_invalid([&] { return nan < 1.0F; }));
  EXPECT_FALSE(check_compares(FLOAT_SIGNALING_NAN, 1.0F));
  EXPECT_FALSE(check_compares(1.0F, FLOAT_SIGNALING_NAN));
  EXPECT_FALSE(check_compares(DOUBLE_SIGNALING_NAN, 1.0));
  EXPECT_FALSE(check_compares(1.0, DOUBLE_SIGNALING_NAN));
}

struct AlwaysEqual {
  double value;

  bool operator==(const AlwaysEqual& /*other*/) const { return true; }
  bool operator==(double /*other*/) const { return true; }
};

TEST(UnitCompareNan, AUserTypeUsesItsOperator) {
  const AlwaysEqual value{DOUBLE_NAN};
  EXPECT_TRUE(check_eq("a", "b", value, value).passed);
  EXPECT_TRUE(check_eq("a", "b", value, DOUBLE_NAN).passed);
}

TEST(UnitComparePointers, CStringsCompareAsPointers) {
  const std::string first = "a";
  const std::string second = "a";
  EXPECT_FALSE(check_eq("a", "b", first.c_str(), second.c_str()).passed);
  EXPECT_TRUE(check_ne("a", "b", first.c_str(), second.c_str()).passed);
  EXPECT_TRUE(check_eq("a", "b", first.c_str(), first.c_str()).passed);
}

TEST(UnitComparePointers, CharArraysCompareAsPointers) {
  using Text = std::remove_reference_t<decltype("a")>;
  const Text first{'a', '\0'};
  const Text second{'a', '\0'};
  EXPECT_FALSE(check_eq("a", "b", first, second).passed);
  EXPECT_TRUE(check_ne("a", "b", first, second).passed);
  EXPECT_TRUE(check_eq("a", "b", first, first).passed);
}

TEST(UnitComparePointers, NullComparesWithNullptr) {
  const int value = 0;
  const int* const null = nullptr;
  EXPECT_TRUE(check_eq("a", "b", null, nullptr).passed);
  EXPECT_FALSE(check_eq("a", "b", &value, nullptr).passed);
  EXPECT_TRUE(check_ne("a", "b", nullptr, &value).passed);
  EXPECT_FALSE(check_ne("a", "b", nullptr, null).passed);
}

TEST(UnitComparePointers, AnArrayComparesWithAPointer) {
  const int* const first = SIZED_NUMBERS;
  EXPECT_TRUE(check_eq("a", "b", SIZED_NUMBERS, first).passed);
  EXPECT_FALSE(check_eq("a", "b", first + 1, SIZED_NUMBERS).passed);
}

TEST(UnitComparePointers, AnArrayOfUnknownBoundPrintsItsAddress) {
  const int* const first = UNSIZED_NUMBERS;
  const void* const text = UNSIZED_TEXT;
  const std::string address = sueve::detail::printed_value(first);
  const std::string text_address = sueve::detail::printed_value(text);
  EXPECT_TRUE(check_eq("a", "b", UNSIZED_NUMBERS, first).passed);
  EXPECT_EQ(check_ne("a", "b", UNSIZED_NUMBERS, first).message,
            "Expected: (a) != (b), actual: " + address + " vs " + address);
  EXPECT_EQ(
      check_ne("a", "b", UNSIZED_TEXT, UNSIZED_TEXT).message,
      "Expected: (a) != (b), actual: " + text_address + " vs " + text_address);
}

TEST(UnitComparePointers, AnArrayOfUnknownBoundKeepsItsCustomPrint) {
  EXPECT_EQ(sueve::detail::printed_operand("a", UNSIZED_POINTS).value,
            "points");
}

struct IsAddress {
  const int* address;

  bool matches(const int* value) const { return value == address; }
  void describe(std::ostream& os) const { sueve::print_value(os, address); }
};

TEST(UnitComparePointers, AMatcherFailurePrintsAnArrayOfUnknownBound) {
  const int* const first = UNSIZED_NUMBERS;
  EXPECT_TRUE(check_that("v", UNSIZED_NUMBERS, IsAddress{first}).passed);
  EXPECT_EQ(check_that("v", UNSIZED_NUMBERS, IsAddress{nullptr}).message,
            "Value of: v\nExpected: (nullptr)\n  Actual: " +
                sueve::detail::printed_value(first));
}

template <typename T>
constexpr bool NON_CHAR_ARRAY =
    sueve::detail::non_char_array<std::remove_reference_t<T>>;

static_assert(NON_CHAR_ARRAY<decltype(SIZED_NUMBERS)>);
static_assert(NON_CHAR_ARRAY<decltype(UNSIZED_NUMBERS)>);
static_assert(NON_CHAR_ARRAY<decltype(L"a")>);
static_assert(NON_CHAR_ARRAY<decltype(u8"a")>);
static_assert(!NON_CHAR_ARRAY<decltype("a")>);
static_assert(!NON_CHAR_ARRAY<decltype(UNSIZED_TEXT)>);
static_assert(!NON_CHAR_ARRAY<const int*>);

class CountsPrints {
 public:
  explicit CountsPrints(int* count) : _count(count) {}
  bool operator==(const CountsPrints& /*other*/) const { return true; }
  bool operator!=(const CountsPrints& /*other*/) const { return false; }
  friend void print_to(const CountsPrints& value, std::ostream& os) {
    ++*value._count;
    os << "printed";
  }

 private:
  int* _count;
};

struct MatcherCounts {
  int matches = 0;
  int descriptions = 0;
};

class CountingMatcher {
 public:
  CountingMatcher(bool result, MatcherCounts* counts)
      : _result(result), _counts(counts) {}

  bool matches(const CountsPrints& /*value*/) const {
    ++_counts->matches;
    return _result;
  }
  void describe(std::ostream& os) const {
    ++_counts->descriptions;
    os << "is counted";
  }

 private:
  bool _result;
  MatcherCounts* _counts;
};

static_assert(sueve::matcher<CountingMatcher, CountsPrints>);
static_assert(!sueve::matcher<CountingMatcher, int>);

TEST(UnitComparePrint, PrintsTheOperandsOnlyOnFailure) {
  int count = 0;
  const CountsPrints value(&count);
  EXPECT_TRUE(check_eq("a", "b", value, value).passed);
  EXPECT_EQ(count, 0);
  EXPECT_FALSE(check_ne("a", "b", value, value).passed);
  EXPECT_EQ(count, 2);
}

TEST(UnitCompareThat, DescribesOnlyOnFailure) {
  int prints = 0;
  MatcherCounts counts;
  const CountsPrints value(&prints);
  EXPECT_TRUE(check_that("v", value, CountingMatcher(true, &counts)).passed);
  EXPECT_EQ(counts.matches, 1);
  EXPECT_EQ(prints + counts.descriptions, 0);
  EXPECT_FALSE(check_that("v", value, CountingMatcher(false, &counts)).passed);
  EXPECT_EQ(counts.matches, 2);
  EXPECT_EQ(prints, 1);
  EXPECT_EQ(counts.descriptions, 1);
}

TEST(UnitCompareStrings, ComparesTheCharacters) {
  const std::string first = "text";
  const std::string second = "text";
  EXPECT_TRUE(check_streq("a", "b", first.c_str(), second.c_str()).passed);
  EXPECT_FALSE(check_streq("a", "b", "text", "Text").passed);
  EXPECT_FALSE(check_streq("a", "b", "text", "texts").passed);
  EXPECT_FALSE(check_strne("a", "b", first.c_str(), second.c_str()).passed);
  EXPECT_TRUE(check_strne("a", "b", "text", "Text").passed);
}

TEST(UnitCompareStrings, NullEqualsOnlyNull) {
  EXPECT_TRUE(check_streq("a", "b", nullptr, nullptr).passed);
  EXPECT_FALSE(check_streq("a", "b", nullptr, "").passed);
  EXPECT_FALSE(check_streq("a", "b", "", nullptr).passed);
  EXPECT_FALSE(check_strne("a", "b", nullptr, nullptr).passed);
  EXPECT_TRUE(check_strne("a", "b", nullptr, "").passed);
  EXPECT_TRUE(check_strne("a", "b", "", nullptr).passed);
}

enum class Order : std::uint8_t { BOTH_PASS, BOTH_FAIL, DIFFER };

Order both_orders(bool first, bool second) {
  if (first != second) {
    return Order::DIFFER;
  }
  return first ? Order::BOTH_PASS : Order::BOTH_FAIL;
}

Order float_eq(float a, float b) {
  return both_orders(check_float_eq("a", "b", a, b).passed,
                     check_float_eq("b", "a", b, a).passed);
}

Order double_eq(double a, double b) {
  return both_orders(check_double_eq("a", "b", a, b).passed,
                     check_double_eq("b", "a", b, a).passed);
}

TEST(UnitCompareUlps, FloatsPassUpToFourUlps) {
  constexpr std::uint32_t one = 0x3F800000;
  EXPECT_EQ(float_eq(1.0F, float_from_bits(one + 4)), Order::BOTH_PASS);
  EXPECT_EQ(float_eq(1.0F, float_from_bits(one + 5)), Order::BOTH_FAIL);
  EXPECT_EQ(float_eq(-1.0F, -float_from_bits(one - 4)), Order::BOTH_PASS);
  EXPECT_EQ(float_eq(-1.0F, -float_from_bits(one - 5)), Order::BOTH_FAIL);
  EXPECT_EQ(float_eq(0.0F, -0.0F), Order::BOTH_PASS);
  EXPECT_EQ(float_eq(float_from_bits(2), -float_from_bits(2)),
            Order::BOTH_PASS);
  EXPECT_EQ(float_eq(float_from_bits(3), -float_from_bits(2)),
            Order::BOTH_FAIL);
  EXPECT_EQ(float_eq(1.0F, -1.0F), Order::BOTH_FAIL);
}

TEST(UnitCompareUlps, DoublesPassUpToFourUlps) {
  constexpr std::uint64_t one = 0x3FF0000000000000;
  EXPECT_EQ(double_eq(1.0, double_from_bits(one + 4)), Order::BOTH_PASS);
  EXPECT_EQ(double_eq(1.0, double_from_bits(one + 5)), Order::BOTH_FAIL);
  EXPECT_EQ(double_eq(-1.0, -double_from_bits(one - 4)), Order::BOTH_PASS);
  EXPECT_EQ(double_eq(-1.0, -double_from_bits(one - 5)), Order::BOTH_FAIL);
  EXPECT_EQ(double_eq(0.0, -0.0), Order::BOTH_PASS);
  EXPECT_EQ(double_eq(double_from_bits(2), -double_from_bits(2)),
            Order::BOTH_PASS);
  EXPECT_EQ(double_eq(double_from_bits(3), -double_from_bits(2)),
            Order::BOTH_FAIL);
  EXPECT_EQ(double_eq(1.0, -1.0), Order::BOTH_FAIL);
}

TEST(UnitCompareUlps, NanNeverEquals) {
  EXPECT_EQ(float_eq(FLOAT_NAN, FLOAT_NAN), Order::BOTH_FAIL);
  EXPECT_EQ(float_eq(FLOAT_NAN, 1.0F), Order::BOTH_FAIL);
  EXPECT_EQ(float_eq(float_from_bits(0x7F800001), FLOAT_INFINITY),
            Order::BOTH_FAIL);
  EXPECT_EQ(double_eq(DOUBLE_NAN, DOUBLE_NAN), Order::BOTH_FAIL);
  EXPECT_EQ(double_eq(DOUBLE_NAN, 1.0), Order::BOTH_FAIL);
  EXPECT_EQ(double_eq(double_from_bits(0x7FF0000000000001), DOUBLE_INFINITY),
            Order::BOTH_FAIL);
}

TEST(UnitCompareUlps, InfinityIsOneUlpFromTheLargestValue) {
  constexpr float float_max = std::numeric_limits<float>::max();
  constexpr double double_max = std::numeric_limits<double>::max();
  EXPECT_EQ(float_eq(FLOAT_INFINITY, FLOAT_INFINITY), Order::BOTH_PASS);
  EXPECT_EQ(float_eq(FLOAT_INFINITY, float_max), Order::BOTH_PASS);
  EXPECT_EQ(float_eq(FLOAT_INFINITY, -FLOAT_INFINITY), Order::BOTH_FAIL);
  EXPECT_EQ(double_eq(DOUBLE_INFINITY, DOUBLE_INFINITY), Order::BOTH_PASS);
  EXPECT_EQ(double_eq(DOUBLE_INFINITY, double_max), Order::BOTH_PASS);
  EXPECT_EQ(double_eq(DOUBLE_INFINITY, -DOUBLE_INFINITY), Order::BOTH_FAIL);
}

bool near_passes(double a, double b, double abs_error) {
  return check_near({.a = "a", .b = "b", .abs_error = "e"}, a, b, abs_error)
      .passed;
}

TEST(UnitCompareNear, PassesWithinTheError) {
  EXPECT_TRUE(near_passes(1.0, 1.5, 0.5));
  EXPECT_TRUE(near_passes(1.5, 1.0, 0.5));
  EXPECT_FALSE(near_passes(1.0, 1.5, std::nextafter(0.5, 0.0)));
  EXPECT_FALSE(near_passes(-1.0, 1.0, 1.5));
  EXPECT_TRUE(near_passes(1.0, 1.0, 0.0));
  EXPECT_TRUE(near_passes(1.0, 1.0, -1.0));
  EXPECT_FALSE(near_passes(1.0, 2.0, -1.0));
}

TEST(UnitCompareNear, EqualInfinitiesPass) {
  EXPECT_TRUE(near_passes(DOUBLE_INFINITY, DOUBLE_INFINITY, 0.0));
  EXPECT_TRUE(near_passes(-DOUBLE_INFINITY, -DOUBLE_INFINITY, 1.0));
  EXPECT_FALSE(near_passes(DOUBLE_INFINITY, -DOUBLE_INFINITY, 1.0));
  EXPECT_FALSE(near_passes(DOUBLE_INFINITY, 1.0, 1.0));
  EXPECT_TRUE(near_passes(1.0, 2.0, DOUBLE_INFINITY));
}

TEST(UnitCompareNear, NanFails) {
  EXPECT_FALSE(near_passes(DOUBLE_NAN, DOUBLE_NAN, 1.0));
  EXPECT_FALSE(near_passes(DOUBLE_NAN, 1.0, 1.0));
  EXPECT_FALSE(near_passes(1.0, DOUBLE_NAN, DOUBLE_INFINITY));
  EXPECT_FALSE(near_passes(1.0, 1.0, DOUBLE_NAN));
  EXPECT_FALSE(near_passes(1.0, 2.0, double_from_bits(0xFFF0000000000001)));
}

TEST(UnitCompareNear, IntegersAboveTheDoublePrecisionLoseDigits) {
  constexpr std::int64_t limit = std::int64_t{1} << 53;
  EXPECT_TRUE(near_passes(static_cast<double>(limit),
                          static_cast<double>(limit + 1), 0.0));
}

TEST(UnitCompareFloatOperands, MayBeVolatile) {
  const volatile float float_one = 1.0F;
  const volatile double double_one = 1.0;
  EXPECT_FLOAT_EQ(float_one, float_one);
  EXPECT_DOUBLE_EQ(double_one, float_one);
  EXPECT_NEAR(double_one, float_one, double_one);
}

TEST(UnitCompareFloatOperands, MayBeAConstantOutsideALambda) {
  constexpr float float_one = 1.0F;
  constexpr double double_one = 1.0;
  const auto check = [] {
    EXPECT_FLOAT_EQ(float_one, float_one);
    EXPECT_DOUBLE_EQ(double_one, double_one);
    EXPECT_NEAR(double_one, double_one, double_one);
  };
  check();
}

void fail_fatally() {
  sueve::report_failure(std::source_location::current(), true, "planted");
}

void fail_non_fatally() {
  sueve::report_failure(std::source_location::current(), false, "planted");
}

struct FatalChecks {
  int calls = 0;
  bool no_failure = false;
  bool non_fatal_failure = false;
  bool fatal_failure = true;
  bool earlier_fatal_failure = false;
};

FatalChecks run_fatal_checks() {
  FatalChecks result;
  const auto call = [&result] { ++result.calls; };
  result.no_failure = check_no_fatal_failure("s", call).passed;
  result.non_fatal_failure =
      check_no_fatal_failure("s", fail_non_fatally).passed;
  result.fatal_failure = check_no_fatal_failure("s", fail_fatally).passed;
  result.earlier_fatal_failure = check_no_fatal_failure("s", call).passed;
  return result;
}

// Its event runs outside a test case.
class CheckingReporter final : public sueve::Reporter {
 public:
  void on_iteration_start(int /*iteration*/,
                          const sueve::RunInfo& /*info*/) override {
    _checks = run_fatal_checks();
  }

  const FatalChecks& checks() const { return _checks; }

 private:
  FatalChecks _checks;
};

FatalChecks* nested_checks = nullptr;

// Without nested_checks, the control case: a statement without a failure.
TEST(UnitCompareTarget, HasFatalFailures) {
  if (nested_checks == nullptr) {
    EXPECT_TRUE(check_no_fatal_failure("s", [] {}).passed);
    return;
  }
  *nested_checks = run_fatal_checks();
}

int run_target(sueve::Reporter& reporter, FatalChecks* checks) {
  sueve_test::FakeHost host;
  const std::array<sueve::Reporter*, 1> reporters{&reporter};
  nested_checks = checks;
  const int exit_code = sueve::run_all(
      sueve::RunConfig{.filter = "UnitCompareTarget.*"}, host, reporters);
  nested_checks = nullptr;
  return exit_code;
}

TEST(UnitCompareNoFatalFailure, SeesOnlyNewFatalFailuresInATestCase) {
  sueve::Reporter reporter;
  FatalChecks checks;
  EXPECT_EQ(run_target(reporter, &checks), 1);
  EXPECT_EQ(checks.calls, 2);
  EXPECT_TRUE(checks.no_failure);
  EXPECT_TRUE(checks.non_fatal_failure);
  EXPECT_FALSE(checks.fatal_failure);
  EXPECT_TRUE(checks.earlier_fatal_failure);
}

TEST(UnitCompareNoFatalFailure, SeesOnlyNewFatalFailuresOutsideATestCase) {
  CheckingReporter reporter;
  EXPECT_EQ(run_target(reporter, nullptr), 1);
  EXPECT_EQ(reporter.checks().calls, 2);
  EXPECT_TRUE(reporter.checks().no_failure);
  EXPECT_TRUE(reporter.checks().non_fatal_failure);
  EXPECT_FALSE(reporter.checks().fatal_failure);
  EXPECT_TRUE(reporter.checks().earlier_fatal_failure);
}

}  // namespace

extern "C" {
const int UNSIZED_NUMBERS[] = {1, 2};
const char UNSIZED_TEXT[] = {'t', 'e', 'x', 't'};
const unit_compare_test::Point UNSIZED_POINTS[] = {{.x = 1}};
const int SIZED_NUMBERS[2] = {1, 2};
}
