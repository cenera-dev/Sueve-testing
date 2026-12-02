#include <array>
#include <cstdint>
#include <ostream>
#include <source_location>
#include <string_view>

#include "core/test_core_fake_host.hpp"
#include "sueve/sueve_core_entry.hpp"
#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_core_run_config.hpp"
#include "sueve/sueve_unit.hpp"
#include "unit/test_unit_expanded_text.hpp"
#include "unit/test_unit_result_recorder.hpp"

#define SUEVE_BODY(...)    \
  [] {                     \
    __VA_ARGS__ << text(); \
    end_body();            \
  }
// The linter asks for braces here, and the missing braces are the test.
#define SUEVE_IF_WITHOUT_BRACES(condition, first, ...) \
  if (condition)                                       \
    first;                                             \
  else                                                 \
    __VA_ARGS__
#define SUEVE_LIMIT operand(3)

namespace {

static_assert(SUEVE_EXPANDED_TEXT(EXPECT_TRUE) == "SUEVE_EXPECT_TRUE");
static_assert(SUEVE_EXPANDED_TEXT(EXPECT_FALSE) == "SUEVE_EXPECT_FALSE");
static_assert(SUEVE_EXPANDED_TEXT(EXPECT_EQ) == "SUEVE_EXPECT_EQ");
static_assert(SUEVE_EXPANDED_TEXT(EXPECT_NE) == "SUEVE_EXPECT_NE");
static_assert(SUEVE_EXPANDED_TEXT(EXPECT_LT) == "SUEVE_EXPECT_LT");
static_assert(SUEVE_EXPANDED_TEXT(EXPECT_LE) == "SUEVE_EXPECT_LE");
static_assert(SUEVE_EXPANDED_TEXT(EXPECT_GT) == "SUEVE_EXPECT_GT");
static_assert(SUEVE_EXPANDED_TEXT(EXPECT_GE) == "SUEVE_EXPECT_GE");
static_assert(SUEVE_EXPANDED_TEXT(EXPECT_STREQ) == "SUEVE_EXPECT_STREQ");
static_assert(SUEVE_EXPANDED_TEXT(EXPECT_STRNE) == "SUEVE_EXPECT_STRNE");
static_assert(SUEVE_EXPANDED_TEXT(EXPECT_FLOAT_EQ) == "SUEVE_EXPECT_FLOAT_EQ");
static_assert(SUEVE_EXPANDED_TEXT(EXPECT_DOUBLE_EQ) ==
              "SUEVE_EXPECT_DOUBLE_EQ");
static_assert(SUEVE_EXPANDED_TEXT(EXPECT_NEAR) == "SUEVE_EXPECT_NEAR");
static_assert(SUEVE_EXPANDED_TEXT(EXPECT_THAT) == "SUEVE_EXPECT_THAT");
static_assert(SUEVE_EXPANDED_TEXT(EXPECT_NO_FATAL_FAILURE) ==
              "SUEVE_EXPECT_NO_FATAL_FAILURE");
static_assert(SUEVE_EXPANDED_TEXT(ASSERT_TRUE) == "SUEVE_ASSERT_TRUE");
static_assert(SUEVE_EXPANDED_TEXT(ASSERT_FALSE) == "SUEVE_ASSERT_FALSE");
static_assert(SUEVE_EXPANDED_TEXT(ASSERT_EQ) == "SUEVE_ASSERT_EQ");
static_assert(SUEVE_EXPANDED_TEXT(ASSERT_NE) == "SUEVE_ASSERT_NE");
static_assert(SUEVE_EXPANDED_TEXT(ASSERT_LT) == "SUEVE_ASSERT_LT");
static_assert(SUEVE_EXPANDED_TEXT(ASSERT_LE) == "SUEVE_ASSERT_LE");
static_assert(SUEVE_EXPANDED_TEXT(ASSERT_GT) == "SUEVE_ASSERT_GT");
static_assert(SUEVE_EXPANDED_TEXT(ASSERT_GE) == "SUEVE_ASSERT_GE");
static_assert(SUEVE_EXPANDED_TEXT(ASSERT_STREQ) == "SUEVE_ASSERT_STREQ");
static_assert(SUEVE_EXPANDED_TEXT(ASSERT_STRNE) == "SUEVE_ASSERT_STRNE");
static_assert(SUEVE_EXPANDED_TEXT(ASSERT_FLOAT_EQ) == "SUEVE_ASSERT_FLOAT_EQ");
static_assert(SUEVE_EXPANDED_TEXT(ASSERT_DOUBLE_EQ) ==
              "SUEVE_ASSERT_DOUBLE_EQ");
static_assert(SUEVE_EXPANDED_TEXT(ASSERT_NEAR) == "SUEVE_ASSERT_NEAR");
static_assert(SUEVE_EXPANDED_TEXT(ASSERT_THAT) == "SUEVE_ASSERT_THAT");
static_assert(SUEVE_EXPANDED_TEXT(ASSERT_NO_FATAL_FAILURE) ==
              "SUEVE_ASSERT_NO_FATAL_FAILURE");
static_assert(SUEVE_EXPANDED_TEXT(SUCCEED) == "SUCCEED");
static_assert(SUEVE_EXPANDED_TEXT(ADD_FAILURE) == "ADD_FAILURE");
static_assert(SUEVE_EXPANDED_TEXT(FAIL) == "FAIL");
static_assert(SUEVE_EXPANDED_TEXT(SKIP) == "SKIP");

static_assert(SUEVE_EXPANDED_TEXT(EXPECT_TRUE(A))
                  .find(" sueve_detail_check = ") != std::string_view::npos);

using Body = void (*)();

struct Trace {
  int operands = 0;
  int texts = 0;
  int ends = 0;
};

Body nested_body = nullptr;
Trace trace;

template <typename T>
T operand(T value) {
  ++trace.operands;
  return value;
}

// Outside the nested run, the control case: a check that passes evaluates its
// operand one time.
TEST(AssertionsTarget, RunsTheBody) {
  if (nested_body != nullptr) {
    nested_body();
    return;
  }
  const int operands_before = trace.operands;
  EXPECT_EQ(operand(1), 1);
  EXPECT_EQ(trace.operands, operands_before + 1);
}

sueve::TestResult run_body(Body body) {
  sueve_test::FakeHost host;
  sueve_test::ResultRecorder recorder;
  const std::array<sueve::Reporter*, 1> reporters{&recorder};
  trace = {};
  nested_body = body;
  sueve::run_all(sueve::RunConfig{.filter = "AssertionsTarget.RunsTheBody"},
                 host, reporters);
  nested_body = nullptr;
  return recorder.last_result();
}

std::string_view text() {
  ++trace.texts;
  return "text";
}

// A FAIL() or SKIP() without a condition makes the rest unreachable code.
bool body_is_running() { return nested_body != nullptr; }

void end_body() { ++trace.ends; }

class IsMatcher {
 public:
  explicit constexpr IsMatcher(int expected) : _expected(expected) {}

  bool matches(int value) const { return value == _expected; }
  void describe(std::ostream& os) const { os << "is " << _expected; }

 private:
  int _expected;
};

// Equal texts with different addresses: STREQ must compare the characters.
constexpr std::array<char, 2> FIRST_TEXT{'a', '\0'};
constexpr std::array<char, 2> SECOND_TEXT{'a', '\0'};

const char* first_text() { return operand(FIRST_TEXT.data()); }
const char* second_text() { return operand(SECOND_TEXT.data()); }

void fail_in_helper() {
  ++trace.operands;
  FAIL();
}

struct FailingCheck {
  Body expect = nullptr;
  Body assert_body = nullptr;
  int operands = 0;
  int failures = 1;
  std::string_view message;
};

constexpr std::array FAILING_CHECKS{
    FailingCheck{.expect = SUEVE_BODY(EXPECT_TRUE(operand(false))),
                 .assert_body = SUEVE_BODY(ASSERT_TRUE(operand(false))),
                 .operands = 1,
                 .message = "Value of: operand(false)\n"
                            "  Actual: false\n"
                            "Expected: true\n"
                            "text"},
    FailingCheck{.expect = SUEVE_BODY(EXPECT_FALSE(operand(true))),
                 .assert_body = SUEVE_BODY(ASSERT_FALSE(operand(true))),
                 .operands = 1,
                 .message = "Value of: operand(true)\n"
                            "  Actual: true\n"
                            "Expected: false\n"
                            "text"},
    FailingCheck{.expect = SUEVE_BODY(EXPECT_EQ(operand(1), operand(2))),
                 .assert_body = SUEVE_BODY(ASSERT_EQ(operand(1), operand(2))),
                 .operands = 2,
                 .message = "Expected equality of these values:\n"
                            "  operand(1)\n"
                            "    Which is: 1\n"
                            "  operand(2)\n"
                            "    Which is: 2\n"
                            "text"},
    FailingCheck{.expect = SUEVE_BODY(EXPECT_NE(operand(1), operand(1))),
                 .assert_body = SUEVE_BODY(ASSERT_NE(operand(1), operand(1))),
                 .operands = 2,
                 .message =
                     "Expected: (operand(1)) != (operand(1)), actual: 1 vs 1\n"
                     "text"},
    FailingCheck{.expect = SUEVE_BODY(EXPECT_LT(operand(1), operand(1))),
                 .assert_body = SUEVE_BODY(ASSERT_LT(operand(1), operand(1))),
                 .operands = 2,
                 .message =
                     "Expected: (operand(1)) < (operand(1)), actual: 1 vs 1\n"
                     "text"},
    FailingCheck{.expect = SUEVE_BODY(EXPECT_LE(operand(2), operand(1))),
                 .assert_body = SUEVE_BODY(ASSERT_LE(operand(2), operand(1))),
                 .operands = 2,
                 .message =
                     "Expected: (operand(2)) <= (operand(1)), actual: 2 vs 1\n"
                     "text"},
    FailingCheck{.expect = SUEVE_BODY(EXPECT_GT(operand(1), operand(1))),
                 .assert_body = SUEVE_BODY(ASSERT_GT(operand(1), operand(1))),
                 .operands = 2,
                 .message =
                     "Expected: (operand(1)) > (operand(1)), actual: 1 vs 1\n"
                     "text"},
    FailingCheck{.expect = SUEVE_BODY(EXPECT_GE(operand(1), operand(2))),
                 .assert_body = SUEVE_BODY(ASSERT_GE(operand(1), operand(2))),
                 .operands = 2,
                 .message =
                     "Expected: (operand(1)) >= (operand(2)), actual: 1 vs 2\n"
                     "text"},
    FailingCheck{
        .expect = SUEVE_BODY(EXPECT_STREQ(operand("a"), operand("b"))),
        .assert_body = SUEVE_BODY(ASSERT_STREQ(operand("a"), operand("b"))),
        .operands = 2,
        .message = "Expected equality of these values:\n"
                   "  operand(\"a\")\n"
                   "    Which is: \"a\"\n"
                   "  operand(\"b\")\n"
                   "    Which is: \"b\"\n"
                   "text"},
    FailingCheck{
        .expect = SUEVE_BODY(EXPECT_STRNE(first_text(), second_text())),
        .assert_body = SUEVE_BODY(ASSERT_STRNE(first_text(), second_text())),
        .operands = 2,
        .message = "Expected: (first_text()) != (second_text()), actual: "
                   "\"a\" vs \"a\"\n"
                   "text"},
    FailingCheck{
        .expect = SUEVE_BODY(EXPECT_FLOAT_EQ(operand(1.0F), operand(2.0F))),
        .assert_body =
            SUEVE_BODY(ASSERT_FLOAT_EQ(operand(1.0F), operand(2.0F))),
        .operands = 2,
        .message = "Expected equality of these values:\n"
                   "  operand(1.0F)\n"
                   "    Which is: 1\n"
                   "  operand(2.0F)\n"
                   "    Which is: 2\n"
                   "text"},
    FailingCheck{.expect = SUEVE_BODY(EXPECT_DOUBLE_EQ(operand(16777216.0),
                                                       operand(16777217.0))),
                 .assert_body = SUEVE_BODY(ASSERT_DOUBLE_EQ(
                     operand(16777216.0), operand(16777217.0))),
                 .operands = 2,
                 .message = "Expected equality of these values:\n"
                            "  operand(16777216.0)\n"
                            "    Which is: 16777216\n"
                            "  operand(16777217.0)\n"
                            "    Which is: 16777217\n"
                            "text"},
    FailingCheck{
        .expect =
            SUEVE_BODY(EXPECT_NEAR(operand(1.0), operand(3.0), operand(0.5))),
        .assert_body =
            SUEVE_BODY(ASSERT_NEAR(operand(1.0), operand(3.0), operand(0.5))),
        .operands = 3,
        .message = "The difference between operand(1.0) and operand(3.0) is 2, "
                   "which exceeds operand(0.5), where\n"
                   "operand(1.0) evaluates to 1,\n"
                   "operand(3.0) evaluates to 3, and\n"
                   "operand(0.5) evaluates to 0.5.\n"
                   "text"},
    FailingCheck{
        .expect = SUEVE_BODY(EXPECT_THAT(operand(1), operand(IsMatcher(2)))),
        .assert_body =
            SUEVE_BODY(ASSERT_THAT(operand(1), operand(IsMatcher(2)))),
        .operands = 2,
        .message = "Value of: operand(1)\n"
                   "Expected: is 2\n"
                   "  Actual: 1\n"
                   "text"},
    FailingCheck{
        .expect = SUEVE_BODY(EXPECT_NO_FATAL_FAILURE(fail_in_helper())),
        .assert_body = SUEVE_BODY(ASSERT_NO_FATAL_FAILURE(fail_in_helper())),
        .operands = 1,
        .failures = 2,
        .message = "Expected: fail_in_helper() doesn't generate new fatal "
                   "failures in the current thread.\n"
                   "  Actual: it does.\n"
                   "text"},
};

void expect_failed_check(const sueve::TestResult& result,
                         const FailingCheck& check, bool fatal) {
  ASSERT_EQ(result.failures.size(), check.failures) << check.message;
  const sueve::Failure& failure = result.failures.back();
  EXPECT_EQ(failure.message, check.message);
  EXPECT_EQ(failure.fatal, fatal) << check.message;
  EXPECT_EQ(trace.operands, check.operands) << check.message;
  EXPECT_EQ(trace.texts, 1) << check.message;
}

TEST(AssertionsTest, EachExpectFailsAndContinues) {
  for (const FailingCheck& check : FAILING_CHECKS) {
    expect_failed_check(run_body(check.expect), check, false);
    EXPECT_EQ(trace.ends, 1) << check.message;
  }
}

TEST(AssertionsTest, EachAssertFailsAndReturns) {
  for (const FailingCheck& check : FAILING_CHECKS) {
    expect_failed_check(run_body(check.assert_body), check, true);
    EXPECT_EQ(trace.ends, 0) << check.message;
  }
}

struct PassingCheck {
  Body expect = nullptr;
  Body assert_body = nullptr;
  int operands = 0;
  std::string_view name;
};

constexpr std::array PASSING_CHECKS{
    PassingCheck{.expect = SUEVE_BODY(EXPECT_TRUE(operand(true))),
                 .assert_body = SUEVE_BODY(ASSERT_TRUE(operand(true))),
                 .operands = 1,
                 .name = "TRUE"},
    PassingCheck{.expect = SUEVE_BODY(EXPECT_FALSE(operand(false))),
                 .assert_body = SUEVE_BODY(ASSERT_FALSE(operand(false))),
                 .operands = 1,
                 .name = "FALSE"},
    PassingCheck{.expect = SUEVE_BODY(EXPECT_EQ(operand(1), operand(1))),
                 .assert_body = SUEVE_BODY(ASSERT_EQ(operand(1), operand(1))),
                 .operands = 2,
                 .name = "EQ"},
    PassingCheck{.expect = SUEVE_BODY(EXPECT_NE(operand(1), operand(2))),
                 .assert_body = SUEVE_BODY(ASSERT_NE(operand(1), operand(2))),
                 .operands = 2,
                 .name = "NE"},
    PassingCheck{.expect = SUEVE_BODY(EXPECT_LT(operand(1), operand(2))),
                 .assert_body = SUEVE_BODY(ASSERT_LT(operand(1), operand(2))),
                 .operands = 2,
                 .name = "LT"},
    PassingCheck{.expect = SUEVE_BODY(EXPECT_LE(operand(1), operand(1))),
                 .assert_body = SUEVE_BODY(ASSERT_LE(operand(1), operand(1))),
                 .operands = 2,
                 .name = "LE"},
    PassingCheck{.expect = SUEVE_BODY(EXPECT_GT(operand(2), operand(1))),
                 .assert_body = SUEVE_BODY(ASSERT_GT(operand(2), operand(1))),
                 .operands = 2,
                 .name = "GT"},
    PassingCheck{.expect = SUEVE_BODY(EXPECT_GE(operand(1), operand(1))),
                 .assert_body = SUEVE_BODY(ASSERT_GE(operand(1), operand(1))),
                 .operands = 2,
                 .name = "GE"},
    PassingCheck{
        .expect = SUEVE_BODY(EXPECT_STREQ(first_text(), second_text())),
        .assert_body = SUEVE_BODY(ASSERT_STREQ(first_text(), second_text())),
        .operands = 2,
        .name = "STREQ"},
    PassingCheck{
        .expect = SUEVE_BODY(EXPECT_STRNE(operand("a"), operand("b"))),
        .assert_body = SUEVE_BODY(ASSERT_STRNE(operand("a"), operand("b"))),
        .operands = 2,
        .name = "STRNE"},
    PassingCheck{.expect = SUEVE_BODY(
                     EXPECT_FLOAT_EQ(operand(1.0F), operand(1.0000001F))),
                 .assert_body = SUEVE_BODY(
                     ASSERT_FLOAT_EQ(operand(1.0F), operand(1.0000001F))),
                 .operands = 2,
                 .name = "FLOAT_EQ"},
    PassingCheck{.expect = SUEVE_BODY(EXPECT_DOUBLE_EQ(
                     operand(1.0), operand(1.0000000000000002))),
                 .assert_body = SUEVE_BODY(ASSERT_DOUBLE_EQ(
                     operand(1.0), operand(1.0000000000000002))),
                 .operands = 2,
                 .name = "DOUBLE_EQ"},
    PassingCheck{.expect = SUEVE_BODY(
                     EXPECT_NEAR(operand(1.0), operand(1.5), operand(0.5))),
                 .assert_body = SUEVE_BODY(
                     ASSERT_NEAR(operand(1.0), operand(1.5), operand(0.5))),
                 .operands = 3,
                 .name = "NEAR"},
    PassingCheck{
        .expect = SUEVE_BODY(EXPECT_THAT(operand(1), operand(IsMatcher(1)))),
        .assert_body =
            SUEVE_BODY(ASSERT_THAT(operand(1), operand(IsMatcher(1)))),
        .operands = 2,
        .name = "THAT"},
    PassingCheck{.expect = SUEVE_BODY(EXPECT_NO_FATAL_FAILURE(operand(1))),
                 .assert_body = SUEVE_BODY(ASSERT_NO_FATAL_FAILURE(operand(1))),
                 .operands = 1,
                 .name = "NO_FATAL_FAILURE"},
};

void expect_passed_check(Body body, const PassingCheck& check) {
  const sueve::TestResult result = run_body(body);
  EXPECT_EQ(result.status, sueve::TestStatus::PASSED) << check.name;
  EXPECT_EQ(trace.operands, check.operands) << check.name;
  EXPECT_EQ(trace.texts, 0) << check.name;
  EXPECT_EQ(trace.ends, 1) << check.name;
}

TEST(AssertionsTest, EachPassingCheckReportsNothingAndContinues) {
  for (const PassingCheck& check : PASSING_CHECKS) {
    expect_passed_check(check.expect, check);
    expect_passed_check(check.assert_body, check);
  }
}

TEST(AssertionsTest, SucceedReportsNothingAndContinues) {
  const sueve::TestResult result = run_body([] {
    SUCCEED() << text();
    end_body();
  });
  EXPECT_EQ(result.status, sueve::TestStatus::PASSED);
  EXPECT_EQ(trace.texts, 0);
  EXPECT_EQ(trace.ends, 1);
}

void expect_one_failure(Body body, bool fatal, std::string_view message) {
  const sueve::TestResult result = run_body(body);
  ASSERT_EQ(result.failures.size(), 1) << message;
  EXPECT_EQ(result.failures[0].message, message);
  EXPECT_EQ(result.failures[0].fatal, fatal) << message;
}

TEST(AssertionsTest, AddFailureReportsAFailureAndContinues) {
  constexpr Body without_text = [] {
    ADD_FAILURE();
    end_body();
  };
  expect_one_failure(without_text, false, "Failed");
  EXPECT_EQ(trace.ends, 1);
  constexpr Body with_text = [] { ADD_FAILURE() << text(); };
  expect_one_failure(with_text, false, "Failed\ntext");
}

TEST(AssertionsTest, FailReportsAFatalFailureAndReturns) {
  constexpr Body without_text = [] {
    if (body_is_running()) {
      FAIL();
    }
    end_body();
  };
  expect_one_failure(without_text, true, "Failed");
  EXPECT_EQ(trace.ends, 0);
  constexpr Body with_text = [] { FAIL() << text(); };
  expect_one_failure(with_text, true, "Failed\ntext");
}

TEST(AssertionsTest, SkipGivesTheReasonAndReturns) {
  const sueve::TestResult result = run_body([] {
    if (body_is_running()) {
      SKIP("reason");
    }
    end_body();
  });
  EXPECT_EQ(result.status, sueve::TestStatus::SKIPPED);
  EXPECT_EQ(result.skip_reason, "reason");
  EXPECT_EQ(trace.ends, 0);
}

TEST(AssertionsTest, SkipAddsTheStreamedText) {
  const sueve::TestResult result =
      run_body([] { SKIP(operand("reason")) << text() << ' ' << 1; });
  EXPECT_EQ(result.skip_reason, "reason\ntext 1");
  EXPECT_EQ(trace.operands, 1);
  EXPECT_EQ(trace.texts, 1);
}

TEST(AssertionsTest, SkipKeepsAnEarlierFailure) {
  const sueve::TestResult result = run_body([] {
    ADD_FAILURE();
    SKIP("reason");
  });
  EXPECT_EQ(result.status, sueve::TestStatus::FAILED);
}

std::uint_least32_t macro_line = 0;

void macro_is_on_next_line(
    const std::source_location& location = std::source_location::current()) {
  macro_line = location.line() + 1;
}

void expect_location_of_macro(Body body) {
  const sueve::TestResult result = run_body(body);
  ASSERT_EQ(result.failures.size(), 1);
  EXPECT_EQ(result.failures[0].line, macro_line);
  EXPECT_EQ(result.failures[0].file,
            std::source_location::current().file_name());
}

TEST(AssertionsTest, AFailureHasTheLocationOfTheMacro) {
  expect_location_of_macro([] {
    macro_is_on_next_line();
    EXPECT_EQ(1, 2);
  });
  expect_location_of_macro([] {
    macro_is_on_next_line();
    ASSERT_EQ(1, 2);
  });
  expect_location_of_macro([] {
    macro_is_on_next_line();
    ADD_FAILURE();
  });
  expect_location_of_macro([] {
    macro_is_on_next_line();
    FAIL();
  });
}

TEST(AssertionsTest, ASkipHasTheLocationOfTheMacro) {
  const sueve::TestResult result = run_body([] {
    macro_is_on_next_line();
    SKIP("reason");
  });
  EXPECT_EQ(result.skip_line, macro_line);
  EXPECT_EQ(result.skip_file, std::source_location::current().file_name());
}

void check_without_braces(bool first) {
  SUEVE_IF_WITHOUT_BRACES(first, EXPECT_TRUE(operand(true)),
                          EXPECT_TRUE(operand(false)) << "else");
}

TEST(AssertionsTest, ACheckWithoutBracesKeepsItsElse) {
  const sueve::TestResult passed = run_body([] { check_without_braces(true); });
  EXPECT_EQ(passed.status, sueve::TestStatus::PASSED);
  EXPECT_EQ(trace.operands, 1);
  const sueve::TestResult failed =
      run_body([] { check_without_braces(false); });
  EXPECT_EQ(failed.status, sueve::TestStatus::FAILED);
  EXPECT_EQ(trace.operands, 1);
}

void assert_without_braces(bool first) {
  SUEVE_IF_WITHOUT_BRACES(first, ASSERT_TRUE(operand(true)), FAIL());
  end_body();
}

TEST(AssertionsTest, AnAssertWithoutBracesKeepsItsElse) {
  const sueve::TestResult passed =
      run_body([] { assert_without_braces(true); });
  EXPECT_EQ(passed.status, sueve::TestStatus::PASSED);
  EXPECT_EQ(trace.ends, 1);
  const sueve::TestResult failed =
      run_body([] { assert_without_braces(false); });
  EXPECT_EQ(failed.status, sueve::TestStatus::FAILED);
  EXPECT_EQ(trace.ends, 0);
}

TEST(AssertionsTest, AnOperandAndATextCanUseTheNameSueveCheck) {
  constexpr Body body = [] {
    const int sueve_check = 2;
    EXPECT_LT(sueve_check, 1) << sueve_check + 5;
  };
  expect_one_failure(body, false,
                     "Expected: (sueve_check) < (1), actual: 2 vs 1\n7");
}

int checked_value() {
  EXPECT_TRUE(false) << "inner";
  return 2;
}

TEST(AssertionsTest, ACheckInAnOperandReportsFirst) {
  const sueve::TestResult result =
      run_body([] { EXPECT_LT(checked_value(), 1) << "outer"; });
  ASSERT_EQ(result.failures.size(), 2);
  EXPECT_TRUE(result.failures[0].message.ends_with("\ninner"));
  EXPECT_TRUE(result.failures[1].message.ends_with("\nouter"));
}

TEST(AssertionsTest, AMacroOperandKeepsItsWrittenText) {
  constexpr std::string_view message =
      "Expected: (operand(2)) > (SUEVE_LIMIT), actual: 2 vs 3";
  expect_one_failure([] { EXPECT_GT(operand(2), SUEVE_LIMIT); }, false,
                     message);
  expect_one_failure([] { SUEVE_EXPECT_GT(operand(2), SUEVE_LIMIT); }, false,
                     message);
}

TEST(AssertionsTest, NoFatalFailureChangesTheLocalsOfTheTest) {
  int count = 0;
  EXPECT_NO_FATAL_FAILURE(++count);
  ASSERT_NO_FATAL_FAILURE(++count);
  EXPECT_EQ(count, 2);
}

TEST(AssertionsTest, NoFatalFailureLooksOnlyAtItsStatement) {
  const sueve::TestResult result = run_body([] {
    fail_in_helper();
    ASSERT_NO_FATAL_FAILURE(end_body());
    EXPECT_NO_FATAL_FAILURE(ADD_FAILURE());
    end_body();
  });
  EXPECT_EQ(result.failures.size(), 2);
  EXPECT_EQ(trace.ends, 2);
}

TEST(AssertionsTest, ASkipInNoFatalFailureLeavesOnlyTheStatement) {
  const sueve::TestResult result = run_body([] {
    EXPECT_NO_FATAL_FAILURE(SKIP("reason"));
    end_body();
  });
  EXPECT_EQ(result.status, sueve::TestStatus::SKIPPED);
  EXPECT_EQ(trace.ends, 1);
}

}  // namespace
