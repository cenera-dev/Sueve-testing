#include <array>
#include <bit>
#include <cfenv>
#include <clocale>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <ios>
#include <limits>
#include <locale>
#include <optional>
#include <ranges>
#include <sstream>
#include <string>
#include <string_view>

#include "core/sueve_core_finite.hpp"
#include "core/sueve_core_number.hpp"
#include "report/sueve_report_json_text.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

using sueve::detail::parse_number;

constexpr double MAX_DOUBLE = std::numeric_limits<double>::max();
constexpr double MIN_NORMAL = std::numeric_limits<double>::min();
constexpr double MIN_SUBNORMAL = std::numeric_limits<double>::denorm_min();

template <typename Number>
std::optional<Number> parsed(std::string_view text) {
  Number number{};
  return parse_number(text, number) ? std::optional{number} : std::nullopt;
}

// The bits show the sign of zero, and no conversion to text hides a digit.
void expect_double(std::string_view text, double expected) {
  const std::optional<double> number = parsed<double>(text);
  ASSERT_TRUE(number.has_value()) << text;
  EXPECT_EQ(std::bit_cast<std::uint64_t>(*number),
            std::bit_cast<std::uint64_t>(expected))
      << text;
}

void expect_refused(std::string_view text) {
  EXPECT_EQ(parsed<double>(text), std::nullopt) << text;
}

std::string zeros(std::size_t count) {
  std::string text(count, '0');
  return text;
}

constexpr double READ_BY_USER_LOCALE = 7;

// Not a std::numpunct: libstdc++ uses dynamic_cast to install one, so a test
// without RTTI would crash.
class UserNumberReader final : public std::num_get<char> {
 protected:
  using std::num_get<char>::do_get;

  iter_type do_get(iter_type in, iter_type /*end*/, std::ios_base& /*stream*/,
                   std::ios_base::iostate& /*state*/,
                   float& value) const override {
    value = READ_BY_USER_LOCALE;
    return in;
  }
  iter_type do_get(iter_type in, iter_type /*end*/, std::ios_base& /*stream*/,
                   std::ios_base::iostate& /*state*/,
                   double& value) const override {
    value = READ_BY_USER_LOCALE;
    return in;
  }
};

// A platform without a C locale with a decimal comma changes only the locale
// of the C++ library.
class UserLocale {
 public:
  UserLocale()
      : _previous_c(std::setlocale(LC_ALL, nullptr)),
        _previous(std::locale::global(
            std::locale(std::locale::classic(), new UserNumberReader))) {
    for (const char* const name : {"de-DE", "de_DE.UTF-8", "de_DE.utf8"}) {
      if (std::setlocale(LC_ALL, name) != nullptr) {
        break;
      }
    }
  }
  UserLocale(const UserLocale&) = delete;
  UserLocale& operator=(const UserLocale&) = delete;
  ~UserLocale() {
    std::locale::global(_previous);
    std::setlocale(LC_ALL, _previous_c.c_str());
  }

 private:
  std::string _previous_c;
  std::locale _previous;
};

class Rounding {
 public:
  explicit Rounding(int mode)
      : _previous(std::fegetround()), _is_set(std::fesetround(mode) == 0) {}
  Rounding(const Rounding&) = delete;
  Rounding& operator=(const Rounding&) = delete;
  ~Rounding() { std::fesetround(_previous); }

  [[nodiscard]] bool is_set() const { return _is_set; }

 private:
  int _previous;
  bool _is_set;
};

TEST(NumberTest, AnIntegerIsReadCompletely) {
  EXPECT_EQ(parsed<int>("-2147483648"), std::numeric_limits<int>::min());
  EXPECT_EQ(parsed<std::uint64_t>("18446744073709551615"),
            std::numeric_limits<std::uint64_t>::max());
  EXPECT_EQ(parsed<int>("007"), 7);
}

TEST(NumberTest, OtherTextIsNotAnInteger) {
  for (const std::string_view text : {"", " 1", "1 ", "+1", "1x", "1.0", "1e0",
                                      "0x10", "2147483648", "-", "--1"}) {
    EXPECT_EQ(parsed<int>(text), std::nullopt) << text;
  }
  EXPECT_EQ(parsed<unsigned>("-1"), std::nullopt);
  EXPECT_EQ(parsed<int>(std::string_view{}), std::nullopt);
}

TEST(NumberTest, ARefusedTextKeepsTheNumber) {
  int integer = 7;
  double number = 7;
  EXPECT_FALSE(parse_number("1x", integer));
  EXPECT_FALSE(parse_number("1x", number));
  EXPECT_FALSE(parse_number("1e400", number));
  EXPECT_FALSE(parse_number("1e-400", number));
  EXPECT_EQ(integer, 7);
  EXPECT_EQ(number, 7.0);
}

TEST(NumberTest, ANumberHasAnOptionalSignFractionAndExponent) {
  expect_double("1", 1.0);
  expect_double("-1", -1.0);
  expect_double("1.5", 1.5);
  expect_double("1.", 1.0);
  expect_double(".5", 0.5);
  expect_double("-.5", -0.5);
  expect_double("1.e2", 100.0);
  expect_double("1e2", 100.0);
  expect_double("1E2", 100.0);
  expect_double("1e+2", 100.0);
  expect_double("125e-3", 0.125);
  expect_double("007.50", 7.5);
  expect_double("1e007", 1e7);
}

TEST(NumberTest, AZeroKeepsItsSign) {
  for (const std::string_view text : {"0", "0.", ".0", "000.000", "0e400",
                                      "0e-400", "0e99999999999999999999"}) {
    expect_double(text, 0.0);
    expect_double("-" + std::string{text}, -0.0);
  }
}

void expect_usual_refusals() {
  for (const std::string_view text :
       {"",      " ",        "1 ",    " 1",    "\t1",  "1\n",   "\v1",
        "+1",    "+",        "-",     "--1",   "-+1",  "- 1",   ".",
        "-.",    ".e1",      "e1",    "E",     "1e",   "1e+",   "1e-",
        "0e",    "0e+",      "0e-",   "1e+-1", "1e1.", "1e 1",  "1e1e1",
        "1.2.3", "1..2",     "1,5",   "1'000", "1.5f", "1a",    "a",
        "5%",    "0x10",     "0x1p3", "1p3",   "1d3",  "inf",   "INF",
        "-inf",  "infinity", "nan",   "NaN",   "-nan", "nan(1)"}) {
    expect_refused(text);
  }
}

TEST(NumberTest, OtherTextIsNotANumber) {
  expect_usual_refusals();
  expect_refused({});
  expect_refused({"1\0", 2});
  expect_refused({"\0", 1});
  expect_refused({"1\0.5", 4});
}

TEST(NumberTest, OnlyTheGivenTextIsRead) {
  expect_double(std::string_view{"12345"}.substr(1, 2), 23.0);
  expect_double(std::string_view{"1.5"}.substr(0, 2), 1.0);
  expect_refused(std::string_view{"1e5"}.substr(0, 2));
}

TEST(NumberTest, AValueThatBecomesInfinityIsRefused) {
  expect_double("1.7976931348623157e308", MAX_DOUBLE);
  expect_double("-1.7976931348623157e308", -MAX_DOUBLE);
  expect_double("1.7976931348623158e308", MAX_DOUBLE);
  for (const std::string_view text :
       {"1.7976931348623159e308", "2e308", "1e309", "1e310", "1e311", "1e400",
        "-1e400", "1e2147483648", "1e99999999999999999999"}) {
    expect_refused(text);
  }
}

TEST(NumberTest, AValueThatBecomesZeroIsRefused) {
  expect_double("5e-324", MIN_SUBNORMAL);
  expect_double("-5e-324", -MIN_SUBNORMAL);
  expect_double("2.4703282292062328e-324", MIN_SUBNORMAL);
  for (const std::string_view text :
       {"2.4703282292062327e-324", "-1e-324", "1e-330", "1e-331", "1e-400",
        "-1e-400", "1e-2147483648", "1e-99999999999999999999"}) {
    expect_refused(text);
  }
}

TEST(NumberTest, SubnormalNumbersKeepTheirBits) {
  expect_double("2.2250738585072014e-308", MIN_NORMAL);
  expect_double("2.2250738585072009e-308", MIN_NORMAL - MIN_SUBNORMAL);
  expect_double("2.2250738585072011e-308", MIN_NORMAL - MIN_SUBNORMAL);
  expect_double("2.2250738585072012e-308", MIN_NORMAL);
  expect_double("7.4e-324", MIN_SUBNORMAL);
  expect_double("7.5e-324", 2 * MIN_SUBNORMAL);
}

TEST(NumberTest, AValueBetweenTwoDoublesRoundsToTheEvenOne) {
  expect_double("9007199254740992", 0x1p53);
  expect_double("9007199254740993", 0x1p53);
  expect_double("9007199254740993.0000000000000001", 0x1p53 + 2);
  expect_double("9007199254740995", 0x1p53 + 4);
  expect_double("9007199254740994.9999999999999999", 0x1p53 + 2);
  expect_double("18014398509481983", 0x1p54);
}

TEST(NumberTest, AllDigitsOfALongNumberCount) {
  expect_double("9007199254740993." + zeros(2000), 0x1p53);
  expect_double("9007199254740993." + zeros(2000) + "1", 0x1p53 + 2);
  expect_double("0." + std::string(3000, '3'), 1.0 / 3);
  expect_double("9007199254740992" + std::string(3000, '9') + "e-3000", 0x1p53);
  expect_double("9007199254740993" + zeros(3000) + "1e-3001", 0x1p53 + 2);
}

// With the exponent -1075, these digits give the odd multiple of 2^-1075 that
// is exactly between two subnormal numbers, or between the largest subnormal
// number and the smallest normal number.
std::string digits_of_middle(std::uint64_t odd_multiple) {
  std::string digits = std::to_string(odd_multiple);
  for (int count = 0; count < 1075; ++count) {
    int carry = 0;
    for (char& digit : std::ranges::reverse_view(digits)) {
      const int product = ((digit - '0') * 5) + carry;
      digit = static_cast<char>('0' + (product % 10));
      carry = product / 10;
    }
    if (carry != 0) {
      digits.insert(digits.begin(), static_cast<char>('0' + carry));
    }
  }
  return digits;
}

void expect_middle(std::uint64_t odd_multiple, std::size_t digit_count,
                   double below, double above) {
  const std::string middle = digits_of_middle(odd_multiple);
  ASSERT_EQ(middle.size(), digit_count);
  std::string lower = middle;
  lower.back() = static_cast<char>(lower.back() - 1);
  const double even =
      std::bit_cast<std::uint64_t>(below) % 2 == 0 ? below : above;
  expect_double(middle + "e-1075", even);
  expect_double(lower + "e-1075", below);
  expect_double(middle + "1e-1076", above);
}

TEST(NumberTest, AllDigitsOfAMiddleCount) {
  expect_middle(3, 752, MIN_SUBNORMAL, 2 * MIN_SUBNORMAL);
  expect_middle((std::uint64_t{1} << 53U) - 1, 768, MIN_NORMAL - MIN_SUBNORMAL,
                MIN_NORMAL);
}

TEST(NumberTest, ZerosDoNotLimitTheExponent) {
  expect_double("0." + zeros(30000) + "1e30001", 1.0);
  expect_double("1" + zeros(30000) + "e-30000", 1.0);
  expect_double(zeros(30000) + "1", 1.0);
  expect_double("1." + zeros(30000), 1.0);
  expect_refused("0." + zeros(400) + "1");
  expect_refused("1" + zeros(400));
}

// The multiples of this odd constant spread over the bits and the exponents.
double spread_double(std::uint64_t index) {
  constexpr std::uint64_t golden_ratio = 0x9E37'79B9'7F4A'7C15;
  return std::bit_cast<double>(index * golden_ratio);
}

std::string text_of_17_digits(double value) {
  std::array<char, 32> buffer{};
  const int size = std::snprintf(buffer.data(), buffer.size(), "%.16e", value);
  return {buffer.data(), static_cast<std::size_t>(size)};
}

TEST(NumberTest, PrintedDoublesConvertBack) {
  for (std::uint64_t index = 1; index <= 500; ++index) {
    const double value = spread_double(index);
    if (!sueve::detail::is_finite(value)) {
      continue;
    }
    expect_double(sueve::detail::number_text(value), value);
    expect_double(text_of_17_digits(value), value);
  }
}

TEST(NumberTest, TheLocaleHasNoEffect) {
  const UserLocale locale;
  std::istringstream stream("1.5");
  double read = 0;
  stream >> read;
  ASSERT_EQ(read, READ_BY_USER_LOCALE);
  expect_double("1.5", 1.5);
  expect_double("1234.5e-1", 123.45);
  expect_usual_refusals();
}

TEST(NumberTest, TheRoundingModeHasNoEffect) {
  for (const int mode : {FE_UPWARD, FE_DOWNWARD, FE_TOWARDZERO}) {
    const Rounding rounding(mode);
    ASSERT_TRUE(rounding.is_set());
    expect_double("0.1", 0x1.999999999999ap-4);
    expect_double("0.3", 0x1.3333333333333p-2);
    expect_double("-0.1", -0x1.999999999999ap-4);
    expect_double("7.4e-324", MIN_SUBNORMAL);
    expect_refused("1.7976931348623159e308");
    expect_refused("2.4703282292062327e-324");
  }
}

}  // namespace
