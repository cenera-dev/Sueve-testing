#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

#include "host/sueve_host_std_file_system.hpp"
#include "report/sueve_report_json_reader.hpp"
#include "report/sueve_report_json_text.hpp"
#include "report/sueve_report_json_value.hpp"
#include "report/test_report_json_fixed_text.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

using sueve::detail::JsonDocument;
using sueve::detail::JsonError;
using sueve::detail::JsonErrorKind;
using sueve::detail::JsonKind;
using sueve::detail::JsonResult;
using sueve::detail::JsonText;
using sueve::detail::JsonValue;
using sueve::detail::MAX_JSON_DEPTH;
using sueve::detail::MAX_JSON_SIZE;
using sueve::detail::read_json;
using sueve_test::ExactText;
using sueve_test::with_double_quotes;

static_assert(MAX_JSON_DEPTH == 64);
static_assert(MAX_JSON_SIZE == 268435456);
static_assert(MAX_JSON_SIZE == sueve::detail::MAX_FILE_SIZE);
static_assert(sueve::detail::MAX_JSON_VALUES == 33554432);

template <typename Document>
concept has_root =
    requires(Document&& document) { std::forward<Document>(document).root(); };

static_assert(has_root<const JsonDocument&>);
static_assert(!has_root<JsonDocument>);

static_assert(!std::is_constructible_v<JsonDocument, std::string,
                                       std::vector<sueve::detail::JsonNode>>);
static_assert(
    !std::is_constructible_v<JsonValue, const JsonDocument&, std::size_t>);

constexpr std::string_view SMALL_TEXT =
    " { 'a' : [ null , true , false , -1.5e+3 , 0 ] , 'b' : { } , "
    "'c' : '\\n\\u00e9\\ud83d\\ude00\xC3\xA9\xE2\x82\xAC\xF0\x9F\x98\x80' }";

JsonResult read_exact(std::string_view text) {
  const ExactText exact{text};
  return read_json(exact.view());
}

void expect_error_in(const JsonResult& result, std::string_view text,
                     JsonErrorKind kind, std::size_t offset) {
  const auto* const error = std::get_if<JsonError>(&result);
  ASSERT_NE(error, nullptr) << text;
  EXPECT_EQ(error->kind, kind) << text;
  EXPECT_EQ(error->offset, offset) << text;
}

void expect_error(std::string_view text, JsonErrorKind kind,
                  std::size_t offset) {
  expect_error_in(read_exact(text), text, kind, offset);
}

void expect_duplicate_key(std::string_view text, std::size_t offset) {
  expect_error(with_double_quotes(std::string{text}),
               JsonErrorKind::DUPLICATE_KEY, offset);
}

void expect_invalid_escape(std::string_view text, std::size_t offset) {
  expect_error(with_double_quotes(std::string{text}),
               JsonErrorKind::INVALID_ESCAPE, offset);
}

void expect_unexpected_end(std::string_view text) {
  expect_error(text, JsonErrorKind::UNEXPECTED_END, text.size());
}

void expect_unexpected_character(std::string_view text, std::size_t offset) {
  expect_error(text, JsonErrorKind::UNEXPECTED_CHARACTER, offset);
}

std::string rewritten(const JsonValue& value);

// Reads through the public functions of a value only.
std::string rewritten_array(const JsonValue& array) {
  std::string text = "[";
  const bool complete = array.all_elements([&text](const JsonValue& element) {
    text += rewritten(element);
    text += ';';
    return true;
  });
  return text + (complete ? "]" : "?");
}

std::string rewritten(const JsonValue& value) {
  switch (value.kind()) {
    case JsonKind::NULL_VALUE:
      return "null";
    case JsonKind::BOOLEAN:
      return value.boolean().value_or(false) ? "true" : "false";
    case JsonKind::NUMBER:
      return sueve::detail::number_text(value.number<double>().value_or(-99));
    case JsonKind::STRING:
      return "<" + std::string{value.string().value_or("?")} + ">";
    case JsonKind::ARRAY:
      return rewritten_array(value);
    default:
      return "{}";
  }
}

void expect_value(std::string_view text, std::string_view expected) {
  const JsonResult result = read_exact(text);
  const auto* const document = std::get_if<JsonDocument>(&result);
  ASSERT_NE(document, nullptr) << text;
  EXPECT_EQ(rewritten(document->root()), expected) << text;
}

void expect_string(std::string_view quoted, std::string_view expected) {
  const JsonResult result = read_exact(with_double_quotes(std::string{quoted}));
  const auto* const document = std::get_if<JsonDocument>(&result);
  ASSERT_NE(document, nullptr) << quoted;
  EXPECT_EQ(document->root().string(), expected) << quoted;
}

void expect_read_up_to(std::string_view quoted, std::size_t max_values) {
  const std::string text = with_double_quotes(std::string{quoted});
  EXPECT_TRUE(std::holds_alternative<JsonDocument>(read_json(text, max_values)))
      << text;
}

void expect_above_limit(std::string_view quoted, std::size_t max_values,
                        std::string_view read_part) {
  const std::string text = with_double_quotes(std::string{quoted});
  expect_error_in(read_json(text, max_values), text, JsonErrorKind::TOO_LARGE,
                  read_part.size());
}

template <typename T>
std::optional<T> number_of(std::string_view text) {
  const JsonResult result = read_exact(text);
  const auto* const document = std::get_if<JsonDocument>(&result);
  if (document == nullptr) {
    ADD_FAILURE() << "not read: " << text;
    return std::nullopt;
  }
  return document->root().number<T>();
}

void use_each_value(const JsonValue& value);

void use_each_element(const JsonValue& array) {
  EXPECT_TRUE(array.all_elements([](const JsonValue& element) {
    use_each_value(element);
    return true;
  }));
}

void use_each_value(const JsonValue& value) {
  if (value.kind() == JsonKind::ARRAY) {
    use_each_element(value);
  }
  for (const std::string_view key : {"a", "b", "c"}) {
    const std::optional<JsonValue> member = value.member(key);
    if (member.has_value()) {
      use_each_value(*member);
    }
  }
}

bool is_read_and_used(std::string_view text) {
  const JsonResult result = read_exact(text);
  const auto* const document = std::get_if<JsonDocument>(&result);
  if (document != nullptr) {
    use_each_value(document->root());
  }
  return document != nullptr;
}

std::string repeated(std::string_view text, std::size_t count) {
  std::string result;
  for (std::size_t index = 0; index < count; ++index) {
    result += text;
  }
  return result;
}

std::string nested(std::string_view open, std::string_view inner,
                   std::string_view close, std::size_t depth) {
  return repeated(open, depth) + std::string{inner} + repeated(close, depth);
}

TEST(JsonReaderTest, LiteralsAreRead) {
  expect_value("null", "null");
  expect_value("true", "true");
  expect_value("false", "false");
}

TEST(JsonReaderTest, OtherLiteralsAreErrors) {
  expect_unexpected_character("nulL", 3);
  expect_unexpected_character("True", 0);
  expect_unexpected_character("fa1se", 2);
  expect_unexpected_character("truex", 4);
  expect_unexpected_character("NaN", 0);
  expect_unexpected_character("Infinity", 0);
  expect_unexpected_end("tru");
  expect_unexpected_end("f");
  expect_unexpected_end("nul");
}

TEST(JsonReaderTest, EmptyTextIsAnError) {
  expect_unexpected_end("");
  expect_unexpected_end(" \t\r\n");
  expect_unexpected_end(std::string_view{});
}

TEST(JsonReaderTest, SpacesAreAcceptedBetweenAllTokens) {
  expect_value(" \t\r\n[ \t\r\n] \t\r\n", "[]");
  expect_value(" [ 1 , [ ] , 2 ] ", "[1;[];2;]");
  expect_value(with_double_quotes("\n{\n'a'\n:\n1\n,\r'b'\t:\r\n2\n}\n"), "{}");
}

TEST(JsonReaderTest, OtherSpacesAreErrors) {
  expect_unexpected_character("\v1", 0);
  expect_unexpected_character("\f1", 0);
  expect_unexpected_character("1\v", 1);
  expect_unexpected_character(
      "\xC2\xA0"
      "1",
      0);
  expect_unexpected_character(std::string_view{"1\0", 2}, 1);
  expect_unexpected_character(std::string_view{"\0", 1}, 0);
}

TEST(JsonReaderTest, TextAfterTheValueIsAnError) {
  expect_unexpected_character("1 2", 2);
  expect_unexpected_character("[]]", 2);
  expect_unexpected_character("{},", 2);
  expect_unexpected_character("null//", 4);
}

TEST(JsonReaderTest, ByteOrderMarkIsAnError) {
  expect_unexpected_character("\xEF\xBB\xBF{}", 0);
}

TEST(JsonReaderTest, ArraysKeepTheirElementsInOrder) {
  expect_value("[]", "[]");
  expect_value("[1]", "[1;]");
  expect_value("[1,[2,[3,4],5],6]", "[1;[2;[3;4;];5;];6;]");
  expect_value("[[],[[]],{}]", "[[];[[];];{};]");
}

TEST(JsonReaderTest, WrongArraysAreErrors) {
  expect_unexpected_character("[,]", 1);
  expect_unexpected_character("[1,]", 3);
  expect_unexpected_character("[1 2]", 3);
  expect_unexpected_character("[1}", 2);
  expect_unexpected_character("]", 0);
  expect_unexpected_end("[");
  expect_unexpected_end("[1");
  expect_unexpected_end("[1,");
}

TEST(JsonReaderTest, WrongObjectsAreErrors) {
  expect_unexpected_character("{,}", 1);
  expect_unexpected_character("{1:2}", 1);
  expect_unexpected_character("{\"a\"}", 4);
  expect_unexpected_character("{\"a\",1}", 4);
  expect_unexpected_character("{\"a\":}", 5);
  expect_unexpected_character("{\"a\":1,}", 7);
  expect_unexpected_character("{\"a\":1]", 6);
  expect_unexpected_character("{'a':1}", 1);
  expect_unexpected_end("{");
  expect_unexpected_end("{\"a\"");
  expect_unexpected_end("{\"a\":");
  expect_unexpected_end("{\"a\":1");
  expect_unexpected_end("{\"a\":1,");
}

TEST(JsonReaderTest, MembersAreFoundByTheirKey) {
  const JsonResult result = read_exact(with_double_quotes(
      "{'a':[1,{'x':2}],'b':{'a':3},'':4,'k\\u0065y':5,'n\\u0000':6}"));
  const auto* const document = std::get_if<JsonDocument>(&result);
  ASSERT_NE(document, nullptr);
  const JsonValue root = document->root();
  const auto text_of = [&root](std::string_view key) {
    const std::optional<JsonValue> member = root.member(key);
    return member.has_value() ? rewritten(*member) : "none";
  };
  EXPECT_EQ(text_of("a"), "[1;{};]");
  EXPECT_EQ(text_of("b"), "{}");
  EXPECT_EQ(text_of(""), "4");
  EXPECT_EQ(text_of("key"), "5");
  EXPECT_EQ(text_of(std::string_view{"n\0", 2}), "6");
  EXPECT_EQ(text_of("n"), "none");
  EXPECT_EQ(text_of("x"), "none");
  EXPECT_EQ(text_of("ke"), "none");
}

TEST(JsonReaderTest, TextOfAValueIsNotFoundAsAKey) {
  const JsonResult result =
      read_exact(with_double_quotes("{'a':'b','c':['d',1]}"));
  const auto* const document = std::get_if<JsonDocument>(&result);
  ASSERT_NE(document, nullptr);
  EXPECT_FALSE(document->root().member("b").has_value());
  EXPECT_FALSE(document->root().member("d").has_value());
}

TEST(JsonReaderTest, EqualKeysOfOneObjectAreAnError) {
  expect_duplicate_key("{'a':1,'a':1}", 13);
  expect_duplicate_key("{'b':1,'a':[{}],'b':2}", 22);
  expect_duplicate_key("{'':1,'':2}", 11);
  expect_duplicate_key("{'a':1,'\\u0061':2}", 18);
  expect_duplicate_key("[{'a':{'b':1,'c':2,'b':3}}]", 25);
}

TEST(JsonReaderTest, EqualKeysOfDifferentObjectsAreAccepted) {
  expect_value(
      with_double_quotes("[{'a':{'a':'a'},'b':['a',{'a':1}]},{'a':1}]"),
      "[{};{};]");
  expect_value(with_double_quotes("{'a':1,'A':2,'aa':3}"), "{}");
}

TEST(JsonReaderTest, ValueOfAnotherKindHasNoValue) {
  for (const std::string_view text :
       {"null", "true", "1", "\"1\"", "[1]", "{\"a\":1}"}) {
    const JsonResult result = read_exact(text);
    const auto* const document = std::get_if<JsonDocument>(&result);
    ASSERT_NE(document, nullptr) << text;
    const JsonValue root = document->root();
    const JsonKind kind = root.kind();
    EXPECT_EQ(root.boolean().has_value(), kind == JsonKind::BOOLEAN) << text;
    EXPECT_EQ(root.number<int>().has_value(), kind == JsonKind::NUMBER) << text;
    EXPECT_EQ(root.number<double>().has_value(), kind == JsonKind::NUMBER)
        << text;
    EXPECT_EQ(root.string().has_value(), kind == JsonKind::STRING) << text;
    EXPECT_EQ(
        root.all_elements([](const JsonValue& /*element*/) { return true; }),
        kind == JsonKind::ARRAY)
        << text;
    EXPECT_EQ(root.member("a").has_value(), kind == JsonKind::OBJECT) << text;
  }
}

TEST(JsonReaderTest, TheFirstElementThatIsNotAcceptedStops) {
  const JsonResult result = read_exact("[1,2,3]");
  const auto* const document = std::get_if<JsonDocument>(&result);
  ASSERT_NE(document, nullptr);
  int seen = 0;
  EXPECT_FALSE(document->root().all_elements([&seen](const JsonValue& element) {
    ++seen;
    return element.number<int>() != 2;
  }));
  EXPECT_EQ(seen, 2);
}

TEST(JsonReaderTest, EachSimpleEscapeIsRead) {
  expect_string("'\\\\'", "\\");
  expect_string("'\\/'", "/");
  expect_string("'\\b'", "\b");
  expect_string("'\\f'", "\f");
  expect_string("'\\n'", "\n");
  expect_string("'\\r'", "\r");
  expect_string("'\\t'", "\t");
  expect_string("'a\\\\nb/c'", "a\\nb/c");
  expect_string("'\\''", "\"");
}

TEST(JsonReaderTest, OtherEscapesAreErrors) {
  for (int code = 0; code < 256; ++code) {
    const char name = static_cast<char>(code);
    if (std::string_view{"\"\\/bfnrtu"}.find(name) != std::string_view::npos) {
      continue;
    }
    expect_error(std::string{"\"\\"} + name + "\"",
                 JsonErrorKind::INVALID_ESCAPE, 2);
  }
}

TEST(JsonReaderTest, EscapeWithoutACharacterIsAnError) {
  expect_unexpected_end("\"\\");
}

TEST(JsonReaderTest, UnicodeEscapesAreReadAtTheLimitsOfEachForm) {
  expect_string("'\\u0000'", std::string_view{"\0", 1});
  expect_string("'\\u0041\\u007f'", "A\x7F");
  expect_string("'\\u0080'", "\xC2\x80");
  expect_string("'\\u00e9'", "\xC3\xA9");
  expect_string("'\\u07FF'", "\xDF\xBF");
  expect_string("'\\u0800'", "\xE0\xA0\x80");
  expect_string("'\\u20AC'", "\xE2\x82\xAC");
  expect_string("'\\uD7fF'", "\xED\x9F\xBF");
  expect_string("'\\ue000'", "\xEE\x80\x80");
  expect_string("'\\uFFFF'", "\xEF\xBF\xBF");
  expect_string("'\\u00410'", "A0");
}

TEST(JsonReaderTest, SurrogatePairsAreReadAtTheirLimits) {
  expect_string("'\\ud800\\udc00'", "\xF0\x90\x80\x80");
  expect_string("'\\uD83D\\uDE00'", "\xF0\x9F\x98\x80");
  expect_string("'\\uD800\\uDFFF'", "\xF0\x90\x8F\xBF");
  expect_string("'\\uDBFF\\uDC00'", "\xF4\x8F\xB0\x80");
  expect_string("'\\udbff\\udfff'", "\xF4\x8F\xBF\xBF");
}

TEST(JsonReaderTest, LoneSurrogatesAreErrors) {
  expect_invalid_escape("'\\ud800'", 7);
  expect_invalid_escape("'\\udbff'", 7);
  expect_invalid_escape("'\\udc00'", 7);
  expect_invalid_escape("'\\udfff'", 7);
  expect_invalid_escape("'\\ud800x'", 7);
  expect_invalid_escape("'\\ud800\\n'", 8);
  expect_invalid_escape("'\\ud800\\u0041'", 13);
  expect_invalid_escape("'\\ud800\\ud800'", 13);
  expect_invalid_escape("'\\ud800\\udbff'", 13);
  expect_invalid_escape("'\\ud800\\ue000'", 13);
  expect_invalid_escape("'\\ud800udc00'", 7);
  expect_invalid_escape("'\\ud800\\udc0'", 9);
}

TEST(JsonReaderTest, UnicodeEscapeNeedsFourHexadecimalDigits) {
  for (const std::string_view digits :
       {"", "1", "12", "123", "123g", "g123", "12g4", "-123", "+123", " 123",
        "0x12", "12 4"}) {
    expect_invalid_escape("'\\u" + std::string{digits} + "'", 3);
  }
  for (const std::string_view digits : {"", "1", "12", "123"}) {
    expect_invalid_escape("'\\u" + std::string{digits}, 3);
  }
}

TEST(JsonReaderTest, ControlCharactersInAStringAreErrors) {
  for (int code = 0; code < 0x20; ++code) {
    expect_unexpected_character(
        std::string{"\"a"} + static_cast<char>(code) + "\"", 2);
  }
  expect_string("' \x7F'", " \x7F");
}

TEST(JsonReaderTest, StringWithoutAnEndIsAnError) {
  expect_unexpected_end("\"");
  expect_unexpected_end("\"abc");
  expect_unexpected_end(with_double_quotes("'abc\\'"));
}

TEST(JsonReaderTest, Utf8IsKept) {
  expect_string("'\xC2\x80\xDF\xBF\xE0\xA0\x80\xEF\xBF\xBF'",
                "\xC2\x80\xDF\xBF\xE0\xA0\x80\xEF\xBF\xBF");
  expect_string("'\xF0\x90\x80\x80\xF4\x8F\xBF\xBF'",
                "\xF0\x90\x80\x80\xF4\x8F\xBF\xBF");
}

TEST(JsonReaderTest, InvalidUtf8IsAnError) {
  for (const std::string_view bytes :
       {"\x80", "\xBF", "\xC0\x80", "\xC1\xBF", "\xC2", "\xC2\"",
        "\xE0\x9F\xBF", "\xE2\x82", "\xED\xA0\x80", "\xED\xBF\xBF",
        "\xF0\x8F\xBF\xBF", "\xF0\x9F\x98", "\xF4\x90\x80\x80",
        "\xF5\x80\x80\x80", "\xFF"}) {
    expect_error("\"a" + std::string{bytes} + "\"", JsonErrorKind::INVALID_UTF8,
                 2);
    expect_error("\"a" + std::string{bytes}, JsonErrorKind::INVALID_UTF8, 2);
    expect_error("{\"" + std::string{bytes} + "\":1}",
                 JsonErrorKind::INVALID_UTF8, 2);
  }
}

TEST(JsonReaderTest, WrongNumbersAreErrors) {
  expect_unexpected_character("+1", 0);
  expect_unexpected_character(".5", 0);
  expect_unexpected_character("-.5", 1);
  expect_unexpected_character("--1", 1);
  expect_unexpected_character("-a", 1);
  expect_unexpected_character("01", 1);
  expect_unexpected_character("-01", 2);
  expect_unexpected_character("00", 1);
  expect_unexpected_character("1.e5", 2);
  expect_unexpected_character("1.x", 2);
  expect_unexpected_character("1ex", 2);
  expect_unexpected_character("1e+-1", 3);
  expect_unexpected_character("1e-+1", 3);
  expect_unexpected_character("1.5.5", 3);
  expect_unexpected_character("1e5e5", 3);
  expect_unexpected_character("1e5.5", 3);
  expect_unexpected_character("0x1", 1);
  expect_unexpected_character("1,5", 1);
  expect_unexpected_character("-Infinity", 1);
  expect_unexpected_end("-");
  expect_unexpected_end("1.");
  expect_unexpected_end("1e");
  expect_unexpected_end("1E+");
  expect_unexpected_end("1e-");
}

TEST(JsonReaderTest, EachFormOfANumberIsRead) {
  EXPECT_EQ(number_of<double>("0"), 0.0);
  EXPECT_EQ(number_of<double>("10"), 10.0);
  EXPECT_EQ(number_of<double>("-12.25"), -12.25);
  EXPECT_EQ(number_of<double>("0.5"), 0.5);
  EXPECT_EQ(number_of<double>("5e2"), 500.0);
  EXPECT_EQ(number_of<double>("5E+2"), 500.0);
  EXPECT_EQ(number_of<double>("5.5e-1"), 0.55);
  EXPECT_EQ(number_of<double>("0e0"), 0.0);
  EXPECT_EQ(number_of<double>("1e007"), 1e7);
  EXPECT_TRUE(std::signbit(number_of<double>("-0").value_or(1)));
}

TEST(JsonReaderTest, DoublesAreReadAtTheirLimits) {
  using Limits = std::numeric_limits<double>;
  for (const double value : {Limits::max(), Limits::lowest(), Limits::min(),
                             Limits::denorm_min(), 0.1, 1.0 / 3.0}) {
    EXPECT_EQ(number_of<double>(sueve::detail::number_text(value)), value);
  }
}

TEST(JsonReaderTest, NumberThatNoDoubleCanHoldHasNoValue) {
  EXPECT_FALSE(number_of<double>("1e309").has_value());
  EXPECT_FALSE(number_of<double>("-1e309").has_value());
  EXPECT_FALSE(number_of<double>("1e999999999999999999999").has_value());
  EXPECT_FALSE(number_of<double>("1" + repeated("0", 400)).has_value());
}

TEST(JsonReaderTest, NumberThatIsTooNearToZeroHasNoValue) {
  EXPECT_FALSE(number_of<double>("1e-400").has_value());
  EXPECT_FALSE(number_of<double>("-1e-999999999999999999999").has_value());
}

TEST(JsonReaderTest, IntegersAreExactAtTheirLimits) {
  EXPECT_EQ(number_of<std::uint64_t>("18446744073709551615"),
            std::numeric_limits<std::uint64_t>::max());
  EXPECT_EQ(number_of<std::int64_t>("9223372036854775807"),
            std::numeric_limits<std::int64_t>::max());
  EXPECT_EQ(number_of<std::int64_t>("-9223372036854775808"),
            std::numeric_limits<std::int64_t>::min());
  EXPECT_EQ(number_of<std::uint64_t>("9007199254740993"), 9007199254740993U);
  EXPECT_EQ(number_of<int>("0"), 0);
}

TEST(JsonReaderTest, NumberThatIsNotAnIntegerOfTheTypeHasNoValue) {
  EXPECT_FALSE(number_of<std::uint64_t>("18446744073709551616").has_value());
  EXPECT_FALSE(number_of<std::int64_t>("9223372036854775808").has_value());
  EXPECT_FALSE(number_of<std::int64_t>("-9223372036854775809").has_value());
  EXPECT_FALSE(number_of<std::uint64_t>("-1").has_value());
  EXPECT_FALSE(number_of<int>("1.0").has_value());
  EXPECT_FALSE(number_of<int>("1e0").has_value());
  EXPECT_FALSE(number_of<int>(repeated("9", 1000)).has_value());
}

TEST(JsonReaderTest, LongNumbersAreRead) {
  EXPECT_EQ(number_of<double>("0." + repeated("0", 5000) + "1e5001"), 1.0);
  EXPECT_EQ(number_of<double>("1." + repeated("0", 5000)), 1.0);
}

TEST(JsonReaderTest, MaximumDepthIsAccepted) {
  EXPECT_TRUE(is_read_and_used(nested("[", "", "]", 64)));
  EXPECT_TRUE(is_read_and_used(nested("[", "1", "]", 64)));
  EXPECT_TRUE(is_read_and_used(nested("{\"a\":", "1", "}", 64)));
  EXPECT_TRUE(is_read_and_used(nested("[{\"a\":", "\"\"", "}]", 32)));
}

TEST(JsonReaderTest, MoreThanTheMaximumDepthIsAnError) {
  expect_error(nested("[", "", "]", 65), JsonErrorKind::TOO_DEEP, 64);
  expect_error(nested("{\"a\":", "{}", "}", 64), JsonErrorKind::TOO_DEEP, 320);
  expect_error(nested("[{\"a\":", "[]", "}]", 32), JsonErrorKind::TOO_DEEP,
               192);
  expect_error(repeated("[", 1000000), JsonErrorKind::TOO_DEEP, 64);
  expect_error(repeated("{\"a\":", 1000000), JsonErrorKind::TOO_DEEP, 320);
}

TEST(JsonReaderTest, ContainersSideBySideDoNotAddToTheDepth) {
  EXPECT_TRUE(is_read_and_used("[[]" + repeated(",[]", 200) + "]"));
  EXPECT_TRUE(is_read_and_used("[[]" + repeated(",{}", 200) + "]"));
  EXPECT_TRUE(is_read_and_used("[0" + repeated(",{\"a\":[1]}", 200) + "]"));
}

TEST(JsonReaderTest, EachValueCountsForTheMaximumNumber) {
  expect_read_up_to("[null,true,1,'s',[],{},[[2]]]", 10);
  expect_above_limit("[null,true,1,'s',[],{},[[2]]]", 9,
                     "[null,true,1,'s',[],{},[[2");
}

TEST(JsonReaderTest, EachKindOfValueCountsForTheMaximumNumber) {
  for (const std::string_view text : {"null", "true", "1", "'s'"}) {
    expect_read_up_to(text, 1);
    expect_above_limit(text, 0, text);
  }
  expect_read_up_to("[]", 1);
  expect_above_limit("[]", 0, "[");
  expect_read_up_to("{}", 1);
  expect_above_limit("{}", 0, "{");
}

TEST(JsonReaderTest, EachKeyCountsForTheMaximumNumber) {
  constexpr std::string_view text = "{'a':{'b':{'c':{}}}}";
  expect_read_up_to(text, 7);
  expect_above_limit(text, 6, "{'a':{'b':{'c':{");
  expect_above_limit(text, 5, "{'a':{'b':{'c'");
  expect_above_limit(text, 1, "{'a'");
}

TEST(JsonReaderTest, KeyAndItsValueCountForTheMaximumNumber) {
  constexpr std::string_view text = "{'a':1,'b':null,'c':'s'}";
  expect_read_up_to(text, 7);
  expect_above_limit(text, 6, "{'a':1,'b':null,'c':'s'");
  expect_above_limit(text, 5, "{'a':1,'b':null,'c'");
  expect_above_limit(text, 4, "{'a':1,'b':null");
  expect_above_limit(text, 3, "{'a':1,'b'");
  expect_above_limit(text, 2, "{'a':1");
}

TEST(JsonReaderTest, WrongTextAtTheMaximumNumberIsNotTooLarge) {
  expect_error_in(read_json("[1,]", 2), "[1,]",
                  JsonErrorKind::UNEXPECTED_CHARACTER, 3);
}

TEST(JsonReaderTest, TextAboveTheMaximumSizeIsAnError) {
  const std::string text(MAX_JSON_SIZE + 1, '[');
  const JsonResult result = read_json(text);
  const auto* const error = std::get_if<JsonError>(&result);
  ASSERT_NE(error, nullptr);
  EXPECT_EQ(error->kind, JsonErrorKind::TOO_LARGE);
  EXPECT_EQ(error->offset, 0U);
}

TEST(JsonReaderTest, TextOfTheMaximumSizeIsNotTooLarge) {
  const std::string text(MAX_JSON_SIZE, '[');
  const JsonResult result = read_json(text);
  const auto* const error = std::get_if<JsonError>(&result);
  ASSERT_NE(error, nullptr);
  EXPECT_EQ(error->kind, JsonErrorKind::TOO_DEEP);
}

TEST(JsonReaderTest, EachPrefixOfATextIsAnError) {
  const std::string text = with_double_quotes(std::string{SMALL_TEXT});
  ASSERT_TRUE(is_read_and_used(text));
  for (std::size_t size = 0; size < text.size(); ++size) {
    EXPECT_FALSE(is_read_and_used(text.substr(0, size))) << size;
  }
}

TEST(JsonReaderTest, EachReplacedByteGivesAResult) {
  const std::string text = with_double_quotes(std::string{SMALL_TEXT});
  std::size_t errors = 0;
  for (std::size_t index = 0; index < text.size(); ++index) {
    for (int code = 0; code < 256; ++code) {
      std::string changed = text;
      changed[index] = static_cast<char>(code);
      errors += is_read_and_used(changed) ? 0U : 1U;
    }
  }
  EXPECT_GT(errors, text.size() * 128);
  EXPECT_LT(errors, text.size() * 256);
}

TEST(JsonReaderTest, EachStringOfTheWriterIsReadAgain) {
  for (int code = 0; code < 0x80; ++code) {
    const std::string text = std::string{"a"} + static_cast<char>(code) + "z";
    JsonText json;
    json.string(text);
    const JsonResult result = read_exact(std::move(json).take());
    const auto* const document = std::get_if<JsonDocument>(&result);
    ASSERT_NE(document, nullptr) << code;
    EXPECT_EQ(document->root().string(), std::string_view{text}) << code;
  }
}

}  // namespace
