#include <algorithm>
#include <array>
#include <atomic>
#include <iomanip>
#include <locale>
#include <ostream>
#include <source_location>
#include <sstream>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

// C linkage, because clang-tidy permits arrays only there.
extern "C" {
struct DigestHolder {
  unsigned char digest[11];
};

struct GuardedChars {
  char text[2];
  char guard[2];
};

struct GuardedSignedChars {
  signed char text[2];
  signed char guard[2];
};

struct GuardedUnsignedChars {
  unsigned char text[2];
  unsigned char guard[2];
};

extern const char UNSIZED_MESSAGE_TEXT[];
}

using Digest = decltype(DigestHolder::digest);

// Before the header, so that Message finds it.
inline std::ostream& operator<<(std::ostream& os, const Digest& digest) {
  return os << "digest " << +digest[0];
}

#include "core/test_core_event_recorder.hpp"
#include "core/test_core_fake_host.hpp"
#include "sueve/sueve_core_context.hpp"
#include "sueve/sueve_core_entry.hpp"
#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_core_run_config.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

using sueve::detail::CheckResult;
using sueve::detail::FailureBuilder;
using sueve::detail::Message;
using sueve::detail::NearExpressions;
using sueve::detail::SkipBuilder;

constexpr NearExpressions NEAR_EXPRESSIONS{
    .a = "a", .b = "b", .abs_error = "e"};

TEST(UnitCompareMessages, BooleanFailure) {
  const CheckResult not_true = sueve::detail::check_true("value", false);
  EXPECT_FALSE(not_true.passed);
  EXPECT_EQ(not_true.message,
            "Value of: value\n  Actual: false\nExpected: true");
  const CheckResult not_false = sueve::detail::check_false("value", true);
  EXPECT_FALSE(not_false.passed);
  EXPECT_EQ(not_false.message,
            "Value of: value\n  Actual: true\nExpected: false");
}

TEST(UnitCompareMessages, EqualityFailure) {
  const CheckResult result = sueve::detail::check_eq("a", "b", 1, 2);
  EXPECT_FALSE(result.passed);
  EXPECT_EQ(result.message,
            "Expected equality of these values:\n"
            "  a\n    Which is: 1\n"
            "  b\n    Which is: 2");
}

TEST(UnitCompareMessages, EqualityHidesAValueThatIsTheExpression) {
  EXPECT_EQ(sueve::detail::check_eq("1", "b", 1, 2).message,
            "Expected equality of these values:\n"
            "  1\n"
            "  b\n    Which is: 2");
  EXPECT_EQ(sueve::detail::check_eq("a", "2", 1, 2).message,
            "Expected equality of these values:\n"
            "  a\n    Which is: 1\n"
            "  2");
  EXPECT_EQ(sueve::detail::check_eq("1", "2", 1, 2).message,
            "Expected equality of these values:\n  1\n  2");
}

TEST(UnitCompareMessages, EachOtherComparisonShowsItsOperator) {
  EXPECT_EQ(sueve::detail::check_ne("a", "b", 1, 1).message,
            "Expected: (a) != (b), actual: 1 vs 1");
  EXPECT_EQ(sueve::detail::check_lt("a", "b", 2, 1).message,
            "Expected: (a) < (b), actual: 2 vs 1");
  EXPECT_EQ(sueve::detail::check_le("a", "b", 2, 1).message,
            "Expected: (a) <= (b), actual: 2 vs 1");
  EXPECT_EQ(sueve::detail::check_gt("a", "b", 1, 2).message,
            "Expected: (a) > (b), actual: 1 vs 2");
  EXPECT_EQ(sueve::detail::check_ge("a", "b", 1, 2).message,
            "Expected: (a) >= (b), actual: 1 vs 2");
}

TEST(UnitCompareMessages, AComparisonShowsTheValuesAlsoWhenTheyAreTheText) {
  EXPECT_EQ(sueve::detail::check_lt("2", "1", 2, 1).message,
            "Expected: (2) < (1), actual: 2 vs 1");
}

TEST(UnitCompareMessages, StringFailures) {
  EXPECT_EQ(sueve::detail::check_streq("a", "b", "x", nullptr).message,
            "Expected equality of these values:\n"
            "  a\n    Which is: \"x\"\n"
            "  b\n    Which is: NULL");
  EXPECT_EQ(sueve::detail::check_streq("\"x\"", "b", "x", "y").message,
            "Expected equality of these values:\n"
            "  \"x\"\n"
            "  b\n    Which is: \"y\"");
  EXPECT_EQ(sueve::detail::check_strne("a", "b", "x", "x").message,
            "Expected: (a) != (b), actual: \"x\" vs \"x\"");
}

TEST(UnitCompareMessages, UlpFailures) {
  EXPECT_EQ(sueve::detail::check_float_eq("a", "b", 0.1F, 1.0F).message,
            "Expected equality of these values:\n"
            "  a\n    Which is: 0.1\n"
            "  b\n    Which is: 1");
  EXPECT_EQ(sueve::detail::check_double_eq("a", "2", 0.1, 2.0).message,
            "Expected equality of these values:\n"
            "  a\n    Which is: 0.1\n"
            "  2");
}

TEST(UnitCompareMessages, NearFailure) {
  EXPECT_EQ(sueve::detail::check_near(NEAR_EXPRESSIONS, 2.0, 0.5, 0.25).message,
            "The difference between a and b is 1.5, which exceeds e, where\n"
            "a evaluates to 2,\n"
            "b evaluates to 0.5, and\n"
            "e evaluates to 0.25.");
  EXPECT_EQ(sueve::detail::check_near(NEAR_EXPRESSIONS, 0.5, 2.0, 0.25).message,
            "The difference between a and b is 1.5, which exceeds e, where\n"
            "a evaluates to 0.5,\n"
            "b evaluates to 2, and\n"
            "e evaluates to 0.25.");
}

class IsMoreThan {
 public:
  explicit IsMoreThan(int limit) : _limit(limit) {}

  bool matches(int value) const { return value > _limit; }
  void describe(std::ostream& os) const { os << "is more than " << _limit; }

 private:
  int _limit;
};

TEST(UnitCompareMessages, MatcherFailure) {
  const CheckResult result =
      sueve::detail::check_that("value", 7, IsMoreThan(5000));
  EXPECT_FALSE(result.passed);
  EXPECT_EQ(result.message,
            "Value of: value\nExpected: is more than 5000\n  Actual: 7");
}

TEST(UnitCompareMessages, FatalFailureAdded) {
  const CheckResult result = sueve::detail::fatal_failure_added("run()");
  EXPECT_FALSE(result.passed);
  EXPECT_EQ(result.message,
            "Expected: run() doesn't generate new fatal failures in the "
            "current thread.\n  Actual: it does.");
}

TEST(UnitCompareMessages, ExplicitOutcomes) {
  EXPECT_TRUE(sueve::detail::passed_check().passed);
  EXPECT_EQ(sueve::detail::passed_check().message, "");
  EXPECT_FALSE(sueve::detail::failed_check().passed);
  EXPECT_EQ(sueve::detail::failed_check().message, "Failed");
}

// Not a std::numpunct: libstdc++ uses dynamic_cast to install one, so a test
// without RTTI would crash.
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
  iter_type do_put(iter_type out, std::ios_base& /*stream*/, char /*fill*/,
                   bool /*value*/) const override {
    return write("<bool>", out);
  }

 private:
  static iter_type write(std::string_view text, iter_type out) {
    return std::ranges::copy(text, out).out;
  }
};

class UserLetters final : public std::ctype<char> {
 protected:
  using std::ctype<char>::do_toupper;

  char do_toupper(char /*letter*/) const override { return '$'; }
};

class UserLocale {
 public:
  UserLocale()
      : _previous(std::locale::global(std::locale(
            std::locale(std::locale(), new UserNumbers), new UserLetters))) {}
  UserLocale(const UserLocale&) = delete;
  UserLocale& operator=(const UserLocale&) = delete;
  ~UserLocale() { std::locale::global(_previous); }

 private:
  std::locale _previous;
};

std::string text_of(const Message& message) {
  return std::string(message.text());
}

TEST(UnitCompareLocale, TheUserLocaleChangesTheNumbersOfAStream) {
  const UserLocale user_locale;
  std::ostringstream os;
  os << 12345 << ' ' << 1.5 << ' ' << true;
  EXPECT_EQ(os.str(), "<long> <double> <bool>");
}

TEST(UnitCompareLocale, OperandsHaveClassicNumbers) {
  const UserLocale user_locale;
  EXPECT_EQ(sueve::detail::printed_value(12345), "12345");
  EXPECT_EQ(sueve::detail::check_eq("12345", "b", 12345, 1.5).message,
            "Expected equality of these values:\n"
            "  12345\n"
            "  b\n    Which is: 1.5");
}

TEST(UnitCompareLocale, MatcherDescriptionsHaveClassicNumbers) {
  const UserLocale user_locale;
  EXPECT_EQ(sueve::detail::check_that("v", 4321, IsMoreThan(5000)).message,
            "Value of: v\nExpected: is more than 5000\n  Actual: 4321");
}

TEST(UnitCompareLocale, StreamedValuesHaveClassicNumbers) {
  const UserLocale user_locale;
  EXPECT_EQ(text_of(Message() << 12345 << ' ' << 1.5), "12345 1.5");
  EXPECT_EQ(text_of(Message() << std::boolalpha << true), "true");
}

struct Price {
  int amount;
};

std::ostream& operator<<(std::ostream& os, const Price& price) {
  return os << std::use_facet<std::ctype<char>>(os.getloc()).toupper('a')
            << price.amount;
}

TEST(UnitCompareLocale, KeepsTheOtherFacetsOfTheLocale) {
  const UserLocale user_locale;
  EXPECT_EQ(sueve::detail::printed_value(Price{12345}), "$12345");
  EXPECT_EQ(text_of(Message() << Price{12345}), "$12345");
}

TEST(UnitCompareLocale, KeepsTheClassicLocale) {
  std::ostringstream os;
  os.imbue(std::locale::classic());
  sueve::detail::use_classic_numbers(os);
  EXPECT_TRUE(os.getloc() == std::locale::classic());
}

TEST(UnitCompareMessage, CollectsTheValues) {
  EXPECT_EQ(text_of(Message()), "");
  EXPECT_EQ(text_of(Message() << "a " << 1 << ' ' << std::string("b")),
            "a 1 b");
}

TEST(UnitCompareMessage, AcceptsManipulators) {
  std::ostream& (*const new_line)(std::ostream&) = std::endl;
  EXPECT_EQ(text_of(Message() << "a" << new_line << "b"), "a\nb");
  EXPECT_EQ(text_of(Message() << std::hex << 255 << std::dec << 10), "ff10");
  EXPECT_EQ(text_of(Message() << std::boolalpha << true), "true");
}

template <typename Char>
std::string text_of_null() {
  Char* const null = nullptr;
  return text_of(Message() << null);
}

TEST(UnitCompareMessage, WritesANullTextPointerAsNull) {
  EXPECT_EQ(text_of_null<char>(), "NULL");
  EXPECT_EQ(text_of_null<const char>(), "NULL");
  EXPECT_EQ(text_of_null<signed char>(), "NULL");
  EXPECT_EQ(text_of_null<const signed char>(), "NULL");
  EXPECT_EQ(text_of_null<unsigned char>(), "NULL");
  EXPECT_EQ(text_of_null<const unsigned char>(), "NULL");
}

TEST(UnitCompareMessage, WritesATextPointerAsText) {
  const std::array<unsigned char, 2> unsigned_text{'u', '\0'};
  const std::array<signed char, 2> signed_text{'s', '\0'};
  std::string text = "t";
  EXPECT_EQ(text_of(Message() << text.c_str()), "t");
  EXPECT_EQ(text_of(Message() << text.data()), "t");
  EXPECT_EQ(text_of(Message() << unsigned_text.data()), "u");
  EXPECT_EQ(text_of(Message() << signed_text.data()), "s");
}

TEST(UnitCompareMessage, StopsAtTheEndOfACharArray) {
  constexpr GuardedChars chars{.text = {'a', 'b'}, .guard = {'!', '\0'}};
  constexpr GuardedSignedChars signed_chars{.text = {'a', 'b'},
                                            .guard = {'!', '\0'}};
  constexpr GuardedUnsignedChars unsigned_chars{.text = {'a', 'b'},
                                                .guard = {'!', '\0'}};
  EXPECT_EQ(text_of(Message() << chars.text << '|'), "ab|");
  EXPECT_EQ(text_of(Message() << signed_chars.text << '|'), "ab|");
  EXPECT_EQ(text_of(Message() << unsigned_chars.text << '|'), "ab|");
}

TEST(UnitCompareMessage, StopsAtTheTerminatorOfACharArray) {
  constexpr GuardedChars chars{.text = {'a', '\0'}, .guard = {'!', '\0'}};
  EXPECT_EQ(text_of(Message() << chars.text), "a");
  EXPECT_EQ(text_of(Message() << ""), "");
}

TEST(UnitCompareMessage, ReadsAnArrayOfUnknownBoundUpToItsTerminator) {
  EXPECT_EQ(text_of(Message() << UNSIZED_MESSAGE_TEXT), "ab");
}

TEST(UnitCompareMessage, UsesTheOperatorOfACharArray) {
  constexpr DigestHolder terminated{
      .digest = {1, 2, 0, 4, 5, 6, 7, 8, 9, 10, 11}};
  constexpr DigestHolder unterminated{
      .digest = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11}};
  EXPECT_EQ(text_of(Message() << terminated.digest), "digest 1");
  EXPECT_EQ(text_of(Message() << unterminated.digest), "digest 1");
}

TEST(UnitCompareMessage, FormatsACharArrayLikeText) {
  constexpr GuardedChars chars{.text = {'a', 'b'}, .guard = {'!', '\0'}};
  EXPECT_EQ(text_of(Message() << std::setw(4) << chars.text << '|'), "  ab|");
  EXPECT_EQ(text_of(Message() << std::setw(4) << "cd" << '|'), "  cd|");
}

template <typename Text>
std::string text_of_object(Text text) {
  const std::atomic<Text> object(text);
  return text_of(Message() << object);
}

TEST(UnitCompareMessage, WritesAnObjectThatConvertsToNullTextAsNull) {
  EXPECT_EQ(text_of_object<char*>(nullptr), "NULL");
  EXPECT_EQ(text_of_object<const char*>(nullptr), "NULL");
  EXPECT_EQ(text_of_object<signed char*>(nullptr), "NULL");
  EXPECT_EQ(text_of_object<const signed char*>(nullptr), "NULL");
  EXPECT_EQ(text_of_object<unsigned char*>(nullptr), "NULL");
  EXPECT_EQ(text_of_object<const unsigned char*>(nullptr), "NULL");
  EXPECT_EQ(text_of_object<const char*>("text"), "text");
}

struct HasOperator : std::atomic<const char*> {
  friend std::ostream& operator<<(std::ostream& os,
                                  const HasOperator& /*object*/) {
    return os << "own";
  }
};

TEST(UnitCompareMessage, UsesTheOperatorOfAnObject) {
  EXPECT_EQ(text_of(Message() << HasOperator{}), "own");
}

TEST(UnitCompareMessage, StreamedTextGoesOnANewLine) {
  Message streamed_text;
  streamed_text << "more";
  EXPECT_EQ(sueve::detail::with_streamed_text("text", streamed_text),
            "text\nmore");
  EXPECT_EQ(sueve::detail::with_streamed_text("", streamed_text), "more");
  EXPECT_EQ(sueve::detail::with_streamed_text("text", Message()), "text");
  EXPECT_EQ(sueve::detail::with_streamed_text("text", Message() << ""), "text");
  EXPECT_EQ(sueve::detail::with_streamed_text("", Message()), "");
}

static_assert(std::is_void_v<decltype(std::declval<const FailureBuilder&>() =
                                          std::declval<const Message&>())>);
static_assert(std::is_void_v<decltype(std::declval<const SkipBuilder&>() =
                                          std::declval<const Message&>())>);

void fail_fatally() {
  sueve::report_failure(std::source_location::current(), true, "planted");
}

bool in_nested_run = false;

// Outside the nested run, each target has the control case: the same checks
// pass with other values, and the builders get their texts.

void expect_each_comparison_passes() {
  const int one = 1;
  EXPECT_TRUE(one == 1);
  EXPECT_FALSE(one == 2);
  EXPECT_EQ(one, 1);
  EXPECT_NE(one, 2);
  EXPECT_LT(one, 2);
  EXPECT_LE(one, 1);
  EXPECT_GT(one, 0);
  EXPECT_GE(one, 1);
}

void expect_each_other_check_passes() {
  EXPECT_STREQ("x", "x");
  EXPECT_STRNE("x", "y");
  EXPECT_FLOAT_EQ(1.0F, 1.0F);
  EXPECT_DOUBLE_EQ(1.0, 1.0);
  EXPECT_NEAR(1.0, 1.5, 0.5);
  EXPECT_THAT(7, IsMoreThan(5));
  EXPECT_NO_FATAL_FAILURE(EXPECT_THAT(7, IsMoreThan(6)));
}

TEST(UnitCompareMessagesTarget, BooleanAndComparisonChecksFail) {
  if (!in_nested_run) {
    expect_each_comparison_passes();
    return;
  }
  const int one = 1;
  EXPECT_TRUE(one == 2);
  EXPECT_FALSE(one == 1);
  EXPECT_EQ(one, 2);
  EXPECT_NE(one, 1);
  EXPECT_LT(one, 1);
  EXPECT_LE(one, 0);
  EXPECT_GT(one, 1);
  EXPECT_GE(one, 2);
}

TEST(UnitCompareMessagesTarget, OtherChecksFail) {
  if (!in_nested_run) {
    expect_each_other_check_passes();
    return;
  }
  const char* const null = nullptr;
  EXPECT_STREQ(null, "x");
  EXPECT_STRNE("x", "x");
  EXPECT_FLOAT_EQ(1.0F, 2.0F);
  EXPECT_DOUBLE_EQ(1.0, 2.0);
  EXPECT_NEAR(1.0, 2.0, 0.5);
  EXPECT_THAT(7, IsMoreThan(5000));
  EXPECT_NO_FATAL_FAILURE(fail_fatally());
}

TEST(UnitCompareMessagesTarget, UsesTheBuilders) {
  if (!in_nested_run) {
    EXPECT_EQ(
        sueve::detail::with_streamed_text("check", Message() << "streamed"),
        "check\nstreamed");
    EXPECT_EQ(sueve::detail::with_streamed_text("check", Message()), "check");
    return;
  }
  const std::source_location location = std::source_location::current();
  const CheckResult check{.passed = false, .message = "check"};
  FailureBuilder(check, location, false) = Message() << "streamed";
  FailureBuilder(check, location, true) = Message();
}

TEST(UnitCompareMessagesTarget, SkipsWithText) {
  if (!in_nested_run) {
    EXPECT_EQ(sueve::detail::with_streamed_text("reason", Message() << "more"),
              "reason\nmore");
    return;
  }
  SkipBuilder(std::source_location::current(), "reason") = Message() << "more";
}

TEST(UnitCompareMessagesTarget, SkipsWithoutText) {
  if (!in_nested_run) {
    EXPECT_EQ(sueve::detail::with_streamed_text("reason", Message()), "reason");
    return;
  }
  SkipBuilder(std::source_location::current(), "reason") = Message();
}

class SkipReasons final : public sueve::Reporter {
 public:
  void on_test_end(const sueve::TestResult& result) override {
    _reasons.push_back(result.skip_reason);
  }

  const std::vector<std::string>& reasons() const { return _reasons; }

 private:
  std::vector<std::string> _reasons;
};

void run_target(const std::string& filter, sueve::Reporter& reporter) {
  sueve_test::FakeHost host;
  const std::array<sueve::Reporter*, 1> reporters{&reporter};
  in_nested_run = true;
  sueve::run_all(
      sueve::RunConfig{.filter = "UnitCompareMessagesTarget." + filter}, host,
      reporters);
  in_nested_run = false;
}

std::vector<std::string> failures_of(const std::string& filter) {
  sueve_test::EventRecorder recorder;
  run_target(filter, recorder);
  std::vector<std::string> failures;
  for (const std::string& event : recorder.events()) {
    if (event.starts_with("failure ") || event.starts_with("fatal_failure ")) {
      failures.push_back(event);
    }
  }
  return failures;
}

TEST(UnitCompareMessagesExpect, EachBooleanCheckFails) {
  const std::vector<std::string> failures =
      failures_of("BooleanAndComparisonChecksFail");
  ASSERT_EQ(failures.size(), 8U);
  EXPECT_EQ(failures[0],
            "failure Value of: one == 2\n  Actual: false\nExpected: true");
  EXPECT_EQ(failures[1],
            "failure Value of: one == 1\n  Actual: true\nExpected: false");
}

TEST(UnitCompareMessagesExpect, EachComparisonCheckFails) {
  const std::vector<std::string> failures =
      failures_of("BooleanAndComparisonChecksFail");
  ASSERT_EQ(failures.size(), 8U);
  EXPECT_EQ(failures[2],
            "failure Expected equality of these values:\n"
            "  one\n    Which is: 1\n  2");
  EXPECT_EQ(failures[3], "failure Expected: (one) != (1), actual: 1 vs 1");
  EXPECT_EQ(failures[4], "failure Expected: (one) < (1), actual: 1 vs 1");
  EXPECT_EQ(failures[5], "failure Expected: (one) <= (0), actual: 1 vs 0");
  EXPECT_EQ(failures[6], "failure Expected: (one) > (1), actual: 1 vs 1");
  EXPECT_EQ(failures[7], "failure Expected: (one) >= (2), actual: 1 vs 2");
}

TEST(UnitCompareMessagesExpect, EachStringAndUlpCheckFails) {
  const std::vector<std::string> failures = failures_of("OtherChecksFail");
  ASSERT_EQ(failures.size(), 8U);
  EXPECT_EQ(failures[0],
            "failure Expected equality of these values:\n"
            "  null\n    Which is: NULL\n  \"x\"");
  EXPECT_EQ(failures[1],
            "failure Expected: (\"x\") != (\"x\"), actual: \"x\" vs \"x\"");
  EXPECT_EQ(failures[2],
            "failure Expected equality of these values:\n"
            "  1.0F\n    Which is: 1\n  2.0F\n    Which is: 2");
  EXPECT_EQ(failures[3],
            "failure Expected equality of these values:\n"
            "  1.0\n    Which is: 1\n  2.0\n    Which is: 2");
}

TEST(UnitCompareMessagesExpect, EachOtherCheckFails) {
  const std::vector<std::string> failures = failures_of("OtherChecksFail");
  ASSERT_EQ(failures.size(), 8U);
  EXPECT_EQ(failures[4],
            "failure The difference between 1.0 and 2.0 is 1, which exceeds "
            "0.5, where\n1.0 evaluates to 1,\n2.0 evaluates to 2, and\n"
            "0.5 evaluates to 0.5.");
  EXPECT_EQ(failures[5],
            "failure Value of: 7\nExpected: is more than 5000\n  Actual: 7");
  EXPECT_EQ(failures[6], "fatal_failure planted");
  EXPECT_EQ(failures[7],
            "failure Expected: fail_fatally() doesn't generate new fatal "
            "failures in the current thread.\n  Actual: it does.");
}

TEST(UnitCompareBuilders, ReportTheFailureWithTheStreamedText) {
  EXPECT_EQ(failures_of("UsesTheBuilders"),
            (std::vector<std::string>{"failure check\nstreamed",
                                      "fatal_failure check"}));
}

TEST(UnitCompareBuilders, ReportTheSkipWithTheStreamedText) {
  SkipReasons skips;
  run_target("Skips*", skips);
  EXPECT_EQ(skips.reasons(),
            (std::vector<std::string>{"reason\nmore", "reason"}));
}

}  // namespace

extern "C" {
const char UNSIZED_MESSAGE_TEXT[] = {'a', 'b', '\0', '!', '\0'};
}
