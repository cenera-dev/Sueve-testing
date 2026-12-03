#define SUEVE_NO_SHORT_MACROS

#include <string_view>

#include "sueve/sueve_unit.hpp"

#define SUEVE_TEXT_OF(...) #__VA_ARGS__
#define SUEVE_EXPANDED_TEXT(...) std::string_view(SUEVE_TEXT_OF(__VA_ARGS__))

static_assert(SUEVE_EXPANDED_TEXT(TEST(A, B)) == "TEST(A, B)");
static_assert(SUEVE_EXPANDED_TEXT(TEST_F(A, B)) == "TEST_F(A, B)");
static_assert(SUEVE_EXPANDED_TEXT(TEST_P(A, B)) == "TEST_P(A, B)");
static_assert(SUEVE_EXPANDED_TEXT(INSTANTIATE_TEST_SUITE_P(A, B, C)) ==
              "INSTANTIATE_TEST_SUITE_P(A, B, C)");
static_assert(SUEVE_EXPANDED_TEXT(TYPED_TEST_SUITE(A, B)) ==
              "TYPED_TEST_SUITE(A, B)");
static_assert(SUEVE_EXPANDED_TEXT(TYPED_TEST(A, B)) == "TYPED_TEST(A, B)");
static_assert(SUEVE_EXPANDED_TEXT(SCOPED_TRACE(A)) == "SCOPED_TRACE(A)");
static_assert(SUEVE_EXPANDED_TEXT(SUCCEED()) == "SUCCEED()");
static_assert(SUEVE_EXPANDED_TEXT(ADD_FAILURE()) == "ADD_FAILURE()");
static_assert(SUEVE_EXPANDED_TEXT(FAIL()) == "FAIL()");
static_assert(SUEVE_EXPANDED_TEXT(SKIP("a")) == "SKIP(\"a\")");
static_assert(SUEVE_EXPANDED_TEXT(EXPECT_TRUE(A)) == "EXPECT_TRUE(A)");
static_assert(SUEVE_EXPANDED_TEXT(EXPECT_FALSE(A)) == "EXPECT_FALSE(A)");
static_assert(SUEVE_EXPANDED_TEXT(EXPECT_EQ(A, B)) == "EXPECT_EQ(A, B)");
static_assert(SUEVE_EXPANDED_TEXT(EXPECT_NE(A, B)) == "EXPECT_NE(A, B)");
static_assert(SUEVE_EXPANDED_TEXT(EXPECT_LT(A, B)) == "EXPECT_LT(A, B)");
static_assert(SUEVE_EXPANDED_TEXT(EXPECT_LE(A, B)) == "EXPECT_LE(A, B)");
static_assert(SUEVE_EXPANDED_TEXT(EXPECT_GT(A, B)) == "EXPECT_GT(A, B)");
static_assert(SUEVE_EXPANDED_TEXT(EXPECT_GE(A, B)) == "EXPECT_GE(A, B)");
static_assert(SUEVE_EXPANDED_TEXT(EXPECT_STREQ(A, B)) == "EXPECT_STREQ(A, B)");
static_assert(SUEVE_EXPANDED_TEXT(EXPECT_STRNE(A, B)) == "EXPECT_STRNE(A, B)");
static_assert(SUEVE_EXPANDED_TEXT(EXPECT_FLOAT_EQ(A, B)) ==
              "EXPECT_FLOAT_EQ(A, B)");
static_assert(SUEVE_EXPANDED_TEXT(EXPECT_DOUBLE_EQ(A, B)) ==
              "EXPECT_DOUBLE_EQ(A, B)");
static_assert(SUEVE_EXPANDED_TEXT(EXPECT_NEAR(A, B, C)) ==
              "EXPECT_NEAR(A, B, C)");
static_assert(SUEVE_EXPANDED_TEXT(EXPECT_THAT(A, B)) == "EXPECT_THAT(A, B)");
static_assert(SUEVE_EXPANDED_TEXT(EXPECT_NO_FATAL_FAILURE(A)) ==
              "EXPECT_NO_FATAL_FAILURE(A)");
static_assert(SUEVE_EXPANDED_TEXT(ASSERT_TRUE(A)) == "ASSERT_TRUE(A)");
static_assert(SUEVE_EXPANDED_TEXT(ASSERT_FALSE(A)) == "ASSERT_FALSE(A)");
static_assert(SUEVE_EXPANDED_TEXT(ASSERT_EQ(A, B)) == "ASSERT_EQ(A, B)");
static_assert(SUEVE_EXPANDED_TEXT(ASSERT_NE(A, B)) == "ASSERT_NE(A, B)");
static_assert(SUEVE_EXPANDED_TEXT(ASSERT_LT(A, B)) == "ASSERT_LT(A, B)");
static_assert(SUEVE_EXPANDED_TEXT(ASSERT_LE(A, B)) == "ASSERT_LE(A, B)");
static_assert(SUEVE_EXPANDED_TEXT(ASSERT_GT(A, B)) == "ASSERT_GT(A, B)");
static_assert(SUEVE_EXPANDED_TEXT(ASSERT_GE(A, B)) == "ASSERT_GE(A, B)");
static_assert(SUEVE_EXPANDED_TEXT(ASSERT_STREQ(A, B)) == "ASSERT_STREQ(A, B)");
static_assert(SUEVE_EXPANDED_TEXT(ASSERT_STRNE(A, B)) == "ASSERT_STRNE(A, B)");
static_assert(SUEVE_EXPANDED_TEXT(ASSERT_FLOAT_EQ(A, B)) ==
              "ASSERT_FLOAT_EQ(A, B)");
static_assert(SUEVE_EXPANDED_TEXT(ASSERT_DOUBLE_EQ(A, B)) ==
              "ASSERT_DOUBLE_EQ(A, B)");
static_assert(SUEVE_EXPANDED_TEXT(ASSERT_NEAR(A, B, C)) ==
              "ASSERT_NEAR(A, B, C)");
static_assert(SUEVE_EXPANDED_TEXT(ASSERT_THAT(A, B)) == "ASSERT_THAT(A, B)");
static_assert(SUEVE_EXPANDED_TEXT(ASSERT_NO_FATAL_FAILURE(A)) ==
              "ASSERT_NO_FATAL_FAILURE(A)");

// The equal_names targets link two copies of this test.
SUEVE_TEST(EqualNames, Linked) { SUEVE_SUCCEED(); }

namespace {

// COMPILE_ERROR ASSERT_IN_INT: 'return' || void value not || cannot initialize
#ifdef ASSERT_IN_INT
int assertion_result() {
  SUEVE_ASSERT_TRUE(true);
  return 0;
}
#else
void assertion_result() { SUEVE_ASSERT_TRUE(true); }
#endif

// COMPILE_ERROR FAIL_IN_INT: 'return' || void value not || cannot initialize
#ifdef FAIL_IN_INT
int fail_result() { SUEVE_FAIL(); }
#else
void fail_result() { SUEVE_FAIL(); }
#endif

// COMPILE_ERROR SKIP_IN_INT: 'return' || void value not || cannot initialize
#ifdef SKIP_IN_INT
int skip_result() { SUEVE_SKIP("reason"); }
#else
void skip_result() { SUEVE_SKIP("reason"); }
#endif

SUEVE_TEST(CompileAssertions, UseVoidFunctions) {
  static_cast<void>(&assertion_result);
  static_cast<void>(&fail_result);
  static_cast<void>(&skip_result);
}

template <typename T>
class CompileTyped : public sueve::Test {};

SUEVE_TYPED_TEST_SUITE(CompileTyped, sueve::Types<int, char>);

SUEVE_TYPED_TEST(CompileTyped, UsesTheLongForms) {
  SUEVE_EXPECT_GT(sizeof(TypeParam), 0U);
}

SUEVE_TEST(CompileTrace, UsesTheLongForm) {
  SUEVE_SCOPED_TRACE("long form");
  SUEVE_SUCCEED();
}

// COMPILE_ERROR TWO_TRACES_ON_ONE_LINE: redefinition || redeclaration
#ifdef TWO_TRACES_ON_ONE_LINE
#define SUEVE_TWO_TRACES   \
  SUEVE_SCOPED_TRACE("a"); \
  SUEVE_SCOPED_TRACE("b")
SUEVE_TEST(CompileTrace, TwoOnOneLine) { SUEVE_TWO_TRACES; }
#endif

}  // namespace
