#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <locale>
#include <string>
#include <string_view>
#include <utility>

#include "report/sueve_report_json_text.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

using sueve::detail::JsonText;

using DoubleLimits = std::numeric_limits<double>;

template <typename T>
concept has_integer =
    requires(JsonText& json, T value) { json.integer(value); };

static_assert(has_integer<std::uint64_t>);
static_assert(!has_integer<bool>);
static_assert(!has_integer<double>);

template <typename T>
concept has_number_text =
    requires(T value) { sueve::detail::number_text(value); };

static_assert(has_number_text<double>);
static_assert(has_number_text<std::int64_t>);
static_assert(!has_number_text<decltype(0.0L)>);
static_assert(!has_number_text<bool>);

std::string string_text(std::string_view text) {
  JsonText json;
  json.string(text);
  return std::move(json).take();
}

std::string number_text(double value) {
  JsonText json;
  json.number(value);
  return std::move(json).take();
}

template <typename T>
std::string integer_text(T value) {
  JsonText json;
  json.integer(value);
  return std::move(json).take();
}

std::string quoted(std::string_view text) {
  return '"' + std::string{text} + '"';
}

// One "?" in the expected text is one replacement character.
void expect_replaced(std::string_view bytes, std::string_view expected) {
  std::string text;
  for (const char character : expected) {
    if (character == '?') {
      text += "\xEF\xBF\xBD";
    } else {
      text += character;
    }
  }
  EXPECT_EQ(string_text(bytes), quoted(text));
}

void expect_kept(std::string_view text) {
  EXPECT_EQ(string_text(text), quoted(text));
}

// Not a std::numpunct: libstdc++ needs RTTI to install one.
class UserNumbers final : public std::num_put<char> {
 protected:
  using std::num_put<char>::do_put;

  iter_type do_put(iter_type out, std::ios_base& /*stream*/, char /*fill*/,
                   decltype(0L) /*value*/) const override {
    return write("<long>", out);
  }
  iter_type do_put(iter_type out, std::ios_base& /*stream*/, char /*fill*/,
                   double /*value*/) const override {
    return write("<double>", out);
  }

 private:
  static iter_type write(std::string_view text, iter_type out) {
    return std::ranges::copy(text, out).out;
  }
};

class UserLocale {
 public:
  UserLocale()
      : _previous(std::locale::global(
            std::locale(std::locale::classic(), new UserNumbers))) {}
  UserLocale(const UserLocale&) = delete;
  UserLocale& operator=(const UserLocale&) = delete;
  ~UserLocale() { std::locale::global(_previous); }

 private:
  std::locale _previous;
};

TEST(JsonTextTest, AnEmptyObjectHasNoMember) {
  JsonText json;
  json.begin_object();
  json.end_object();
  EXPECT_EQ(std::move(json).take(), "{}");
}

TEST(JsonTextTest, AnEmptyListHasNoElement) {
  JsonText json;
  json.begin_array();
  json.end_array();
  EXPECT_EQ(std::move(json).take(), "[]");
}

TEST(JsonTextTest, CommasSeparateMembersAndElements) {
  JsonText json;
  json.begin_object();
  json.key("a").begin_array();
  json.integer(1);
  json.string("x");
  json.begin_object();
  json.end_object();
  json.begin_object();
  json.key("in").null();
  json.end_object();
  json.begin_array();
  json.end_array();
  json.begin_array();
  json.boolean(true);
  json.number(0.5);
  json.end_array();
  json.null();
  json.end_array();
  json.key("b").boolean(false);
  json.key("c").begin_object();
  json.end_object();
  json.key("d").integer(2);
  json.end_object();
  EXPECT_EQ(std::move(json).take(),
            "{\"a\":[1,\"x\",{},{\"in\":null},[],[true,0.5],null],"
            "\"b\":false,\"c\":{},\"d\":2}");
}

TEST(JsonTextTest, AKeyHasEscapes) {
  JsonText json;
  json.begin_object();
  json.key("a\"\n\xFF").null();
  json.end_object();
  EXPECT_EQ(std::move(json).take(), "{\"a\\\"\\u000a\xEF\xBF\xBD\":null}");
}

TEST(JsonTextTest, QuotesAndBackslashesHaveABackslash) {
  EXPECT_EQ(string_text("a\"b\\c/"), "\"a\\\"b\\\\c/\"");
}

TEST(JsonTextTest, EachControlCharacterBecomesAnEscape) {
  for (unsigned code = 0; code < 0x20; ++code) {
    const std::string_view digits = "0123456789abcdef";
    const std::string expected =
        std::string{"a\\u00"} + digits[code / 16] + digits[code % 16] + "b";
    const std::string text{'a', static_cast<char>(code), 'b'};
    EXPECT_EQ(string_text(text), quoted(expected));
  }
}

TEST(JsonTextTest, PrintableCharactersStay) {
  expect_kept("");
  expect_kept(" !#[]~");
  expect_kept("\x7F");
}

TEST(JsonTextTest, TheFirstAndLastCharacterOfEachUtf8SizeStay) {
  expect_kept("\xC2\x80");
  expect_kept("\xDF\xBF");
  expect_kept("\xE0\xA0\x80");
  expect_kept("\xE0\xBF\xBF");
  expect_kept("\xE1\x80\x80");
  expect_kept("\xEC\xBF\xBF");
  expect_kept("\xEF\xBF\xBF");
  expect_kept("\xF0\x90\x80\x80");
  expect_kept("\xF0\xBF\xBF\xBF");
  expect_kept("\xF1\x80\x80\x80");
  expect_kept("\xF3\xBF\xBF\xBF");
  expect_kept("\xF4\x8F\xBF\xBF");
}

TEST(JsonTextTest, TheCharactersBesideTheSurrogatesStay) {
  expect_kept("\xED\x80\x80");
  expect_kept("\xED\x9F\xBF");
  expect_kept("\xEE\x80\x80");
}

TEST(JsonTextTest, SeveralUtf8CharactersStay) {
  expect_kept("a\xC3\xA9\xE2\x82\xAC\xF0\x9F\x98\x80z");
}

TEST(JsonTextTest, ByteThatCannotStartACharacterIsReplaced) {
  expect_replaced("a\x80z", "a?z");
  expect_replaced("a\xBFz", "a?z");
  expect_replaced("a\xFEz", "a?z");
  expect_replaced("a\xFFz", "a?z");
  expect_replaced("\x80\x80", "??");
}

TEST(JsonTextTest, TruncatedSequenceIsReplacedOnce) {
  expect_replaced("\xC3", "?");
  expect_replaced("\xE2\x82", "?");
  expect_replaced("\xF0\x9F\x98", "?");
  expect_replaced("a\xC3z", "a?z");
  expect_replaced("a\xE2z", "a?z");
  expect_replaced("a\xE2\x82z", "a?z");
  expect_replaced("a\xF0\x9F\x98z", "a?z");
  expect_replaced("\xE2\x82\xE2\x82\xAC", "?\xE2\x82\xAC");
}

TEST(JsonTextTest, TruncatedSequenceDoesNotHideTheNextCharacter) {
  EXPECT_EQ(string_text("\xE2\x82\""), "\"\xEF\xBF\xBD\\\"\"");
  EXPECT_EQ(string_text("\xF0\x9F\n"), "\"\xEF\xBF\xBD\\u000a\"");
}

TEST(JsonTextTest, BytesAfterTheEndOfTheTextAreNotRead) {
  const std::string_view euro = "\xE2\x82\xAC";
  expect_replaced(euro.substr(0, 2), "?");
  expect_replaced(euro.substr(0, 1), "?");
}

TEST(JsonTextTest, OverlongFormIsReplaced) {
  expect_replaced("\xC0\xAF", "??");
  expect_replaced("\xC1\xBF", "??");
  expect_replaced("\xE0\x9F\xBF", "???");
  expect_replaced("\xF0\x8F\xBF\xBF", "????");
}

TEST(JsonTextTest, SurrogateIsReplaced) {
  expect_replaced("\xED\xA0\x80", "???");
  expect_replaced("\xED\xBF\xBF", "???");
}

TEST(JsonTextTest, ValueAboveTheLastCodePointIsReplaced) {
  expect_replaced("\xF4\x90\x80\x80", "????");
  expect_replaced("\xF5\x80\x80\x80", "????");
}

TEST(JsonTextTest, TheFirstByteLimitsTheSecondByte) {
  expect_replaced("\xC2\x7F", "?\x7F");
  expect_replaced("\xC2\xC0", "??");
  expect_kept("\xEE\xBF\xBF");
  expect_replaced("\xE0\xC0\x80", "???");
  expect_replaced("\xED\x7F", "?\x7F");
  expect_replaced("\xF0\xC0\x80\x80", "????");
  expect_replaced("\xF4\x7F", "?\x7F");
  expect_kept("\xF4\x80\x80\x80");
}

TEST(JsonTextTest, IntegersAreExact) {
  EXPECT_EQ(integer_text(std::numeric_limits<std::int64_t>::min()),
            "-9223372036854775808");
  EXPECT_EQ(integer_text(std::numeric_limits<std::int64_t>::max()),
            "9223372036854775807");
  EXPECT_EQ(integer_text(std::numeric_limits<std::uint64_t>::max()),
            "18446744073709551615");
  EXPECT_EQ(integer_text(0), "0");
}

TEST(JsonTextTest, NumbersHaveTheShortestExactText) {
  EXPECT_EQ(number_text(0.0), "0");
  EXPECT_EQ(number_text(-0.0), "-0");
  EXPECT_EQ(number_text(12.0), "12");
  EXPECT_EQ(number_text(0.1), "0.1");
  EXPECT_EQ(number_text(0.1 + 0.2), "0.30000000000000004");
  EXPECT_EQ(number_text(-1.5), "-1.5");
  EXPECT_EQ(number_text(1e-7), "1e-07");
  EXPECT_EQ(number_text(1e22), "1e+22");
  EXPECT_EQ(number_text(1e300), "1e+300");
  EXPECT_EQ(number_text(std::ldexp(1.0, 70)), "1180591620717411303424");
}

TEST(JsonTextTest, TheLimitsOfDoubleHaveAnExactText) {
  EXPECT_EQ(number_text(DoubleLimits::max()), "1.7976931348623157e+308");
  EXPECT_EQ(number_text(DoubleLimits::lowest()), "-1.7976931348623157e+308");
  EXPECT_EQ(number_text(-DoubleLimits::min()), "-2.2250738585072014e-308");
  EXPECT_EQ(number_text(DoubleLimits::denorm_min()), "5e-324");
}

TEST(JsonTextTest, NumbersThatAreNotFiniteAreNull) {
  EXPECT_EQ(number_text(DoubleLimits::infinity()), "null");
  EXPECT_EQ(number_text(-DoubleLimits::infinity()), "null");
  EXPECT_EQ(number_text(DoubleLimits::quiet_NaN()), "null");
  EXPECT_EQ(number_text(std::copysign(DoubleLimits::quiet_NaN(), -1.0)),
            "null");
}

TEST(JsonTextTest, TheGlobalLocaleHasNoEffect) {
  const UserLocale locale;
  EXPECT_EQ(number_text(1234567.5), "1234567.5");
  EXPECT_EQ(integer_text(1234567), "1234567");
}

}  // namespace
