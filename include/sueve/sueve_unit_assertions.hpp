#ifndef SUEVE_UNIT_ASSERTIONS_HPP
#define SUEVE_UNIT_ASSERTIONS_HPP

#include <source_location>

#include "sueve/sueve_unit_compare.hpp"

#define SUEVE_DETAIL_CHECK(check_expr, on_failure, fatal)                   \
  if (const ::sueve::detail::CheckResult sueve_detail_check = (check_expr); \
      ::sueve::detail::count_and_test(sueve_detail_check))                  \
    ;                                                                       \
  else                                                                      \
    on_failure ::sueve::detail::FailureBuilder(                             \
        sueve_detail_check, ::std::source_location::current(), fatal) =     \
        ::sueve::detail::Message()

#define SUEVE_DETAIL_EXPECT(check_expr) SUEVE_DETAIL_CHECK(check_expr, , false)
#define SUEVE_DETAIL_ASSERT(check_expr) \
  SUEVE_DETAIL_CHECK(check_expr, return, true)

#define SUEVE_EXPECT_TRUE(condition) \
  SUEVE_DETAIL_EXPECT(::sueve::detail::check_true(#condition, (condition)))
#define SUEVE_ASSERT_TRUE(condition) \
  SUEVE_DETAIL_ASSERT(::sueve::detail::check_true(#condition, (condition)))

#define SUEVE_EXPECT_FALSE(condition) \
  SUEVE_DETAIL_EXPECT(::sueve::detail::check_false(#condition, (condition)))
#define SUEVE_ASSERT_FALSE(condition) \
  SUEVE_DETAIL_ASSERT(::sueve::detail::check_false(#condition, (condition)))

#define SUEVE_EXPECT_EQ(a, b) \
  SUEVE_DETAIL_EXPECT(::sueve::detail::check_eq(#a, #b, (a), (b)))
#define SUEVE_ASSERT_EQ(a, b) \
  SUEVE_DETAIL_ASSERT(::sueve::detail::check_eq(#a, #b, (a), (b)))

#define SUEVE_EXPECT_NE(a, b) \
  SUEVE_DETAIL_EXPECT(::sueve::detail::check_ne(#a, #b, (a), (b)))
#define SUEVE_ASSERT_NE(a, b) \
  SUEVE_DETAIL_ASSERT(::sueve::detail::check_ne(#a, #b, (a), (b)))

#define SUEVE_EXPECT_LT(a, b) \
  SUEVE_DETAIL_EXPECT(::sueve::detail::check_lt(#a, #b, (a), (b)))
#define SUEVE_ASSERT_LT(a, b) \
  SUEVE_DETAIL_ASSERT(::sueve::detail::check_lt(#a, #b, (a), (b)))

#define SUEVE_EXPECT_LE(a, b) \
  SUEVE_DETAIL_EXPECT(::sueve::detail::check_le(#a, #b, (a), (b)))
#define SUEVE_ASSERT_LE(a, b) \
  SUEVE_DETAIL_ASSERT(::sueve::detail::check_le(#a, #b, (a), (b)))

#define SUEVE_EXPECT_GT(a, b) \
  SUEVE_DETAIL_EXPECT(::sueve::detail::check_gt(#a, #b, (a), (b)))
#define SUEVE_ASSERT_GT(a, b) \
  SUEVE_DETAIL_ASSERT(::sueve::detail::check_gt(#a, #b, (a), (b)))

#define SUEVE_EXPECT_GE(a, b) \
  SUEVE_DETAIL_EXPECT(::sueve::detail::check_ge(#a, #b, (a), (b)))
#define SUEVE_ASSERT_GE(a, b) \
  SUEVE_DETAIL_ASSERT(::sueve::detail::check_ge(#a, #b, (a), (b)))

#define SUEVE_EXPECT_STREQ(a, b) \
  SUEVE_DETAIL_EXPECT(::sueve::detail::check_streq(#a, #b, (a), (b)))
#define SUEVE_ASSERT_STREQ(a, b) \
  SUEVE_DETAIL_ASSERT(::sueve::detail::check_streq(#a, #b, (a), (b)))

#define SUEVE_EXPECT_STRNE(a, b) \
  SUEVE_DETAIL_EXPECT(::sueve::detail::check_strne(#a, #b, (a), (b)))
#define SUEVE_ASSERT_STRNE(a, b) \
  SUEVE_DETAIL_ASSERT(::sueve::detail::check_strne(#a, #b, (a), (b)))

#define SUEVE_EXPECT_FLOAT_EQ(a, b) \
  SUEVE_DETAIL_EXPECT(::sueve::detail::check_float_eq(#a, #b, (a), (b)))
#define SUEVE_ASSERT_FLOAT_EQ(a, b) \
  SUEVE_DETAIL_ASSERT(::sueve::detail::check_float_eq(#a, #b, (a), (b)))

#define SUEVE_EXPECT_DOUBLE_EQ(a, b) \
  SUEVE_DETAIL_EXPECT(::sueve::detail::check_double_eq(#a, #b, (a), (b)))
#define SUEVE_ASSERT_DOUBLE_EQ(a, b) \
  SUEVE_DETAIL_ASSERT(::sueve::detail::check_double_eq(#a, #b, (a), (b)))

#define SUEVE_EXPECT_NEAR(a, b, abs_error)                                   \
  SUEVE_DETAIL_EXPECT(::sueve::detail::check_near({#a, #b, #abs_error}, (a), \
                                                  (b), (abs_error)))
#define SUEVE_ASSERT_NEAR(a, b, abs_error)                                   \
  SUEVE_DETAIL_ASSERT(::sueve::detail::check_near({#a, #b, #abs_error}, (a), \
                                                  (b), (abs_error)))

#define SUEVE_EXPECT_THAT(value, value_matcher) \
  SUEVE_DETAIL_EXPECT(                          \
      ::sueve::detail::check_that(#value, (value), (value_matcher)))
#define SUEVE_ASSERT_THAT(value, value_matcher) \
  SUEVE_DETAIL_ASSERT(                          \
      ::sueve::detail::check_that(#value, (value), (value_matcher)))

#define SUEVE_EXPECT_NO_FATAL_FAILURE(statement) \
  SUEVE_DETAIL_EXPECT(                           \
      ::sueve::detail::check_no_fatal_failure(#statement, [&] { statement; }))
#define SUEVE_ASSERT_NO_FATAL_FAILURE(statement) \
  SUEVE_DETAIL_ASSERT(                           \
      ::sueve::detail::check_no_fatal_failure(#statement, [&] { statement; }))

#define SUEVE_SUCCEED() SUEVE_DETAIL_EXPECT(::sueve::detail::declared_check())
#define SUEVE_ADD_FAILURE() SUEVE_DETAIL_EXPECT(::sueve::detail::failed_check())
#define SUEVE_FAIL() SUEVE_DETAIL_ASSERT(::sueve::detail::failed_check())
#define SUEVE_SKIP(reason)                                               \
  return ::sueve::detail::SkipBuilder(::std::source_location::current(), \
                                      reason) = ::sueve::detail::Message()

#ifndef SUEVE_NO_SHORT_MACROS
// Object-like on purpose: a function-like alias would expand macros in the
// arguments before the real macro turns them into text.
#define EXPECT_TRUE SUEVE_EXPECT_TRUE
#define EXPECT_FALSE SUEVE_EXPECT_FALSE
#define EXPECT_EQ SUEVE_EXPECT_EQ
#define EXPECT_NE SUEVE_EXPECT_NE
#define EXPECT_LT SUEVE_EXPECT_LT
#define EXPECT_LE SUEVE_EXPECT_LE
#define EXPECT_GT SUEVE_EXPECT_GT
#define EXPECT_GE SUEVE_EXPECT_GE
#define EXPECT_STREQ SUEVE_EXPECT_STREQ
#define EXPECT_STRNE SUEVE_EXPECT_STRNE
#define EXPECT_FLOAT_EQ SUEVE_EXPECT_FLOAT_EQ
#define EXPECT_DOUBLE_EQ SUEVE_EXPECT_DOUBLE_EQ
#define EXPECT_NEAR SUEVE_EXPECT_NEAR
#define EXPECT_THAT SUEVE_EXPECT_THAT
#define EXPECT_NO_FATAL_FAILURE SUEVE_EXPECT_NO_FATAL_FAILURE
#define ASSERT_TRUE SUEVE_ASSERT_TRUE
#define ASSERT_FALSE SUEVE_ASSERT_FALSE
#define ASSERT_EQ SUEVE_ASSERT_EQ
#define ASSERT_NE SUEVE_ASSERT_NE
#define ASSERT_LT SUEVE_ASSERT_LT
#define ASSERT_LE SUEVE_ASSERT_LE
#define ASSERT_GT SUEVE_ASSERT_GT
#define ASSERT_GE SUEVE_ASSERT_GE
#define ASSERT_STREQ SUEVE_ASSERT_STREQ
#define ASSERT_STRNE SUEVE_ASSERT_STRNE
#define ASSERT_FLOAT_EQ SUEVE_ASSERT_FLOAT_EQ
#define ASSERT_DOUBLE_EQ SUEVE_ASSERT_DOUBLE_EQ
#define ASSERT_NEAR SUEVE_ASSERT_NEAR
#define ASSERT_THAT SUEVE_ASSERT_THAT
#define ASSERT_NO_FATAL_FAILURE SUEVE_ASSERT_NO_FATAL_FAILURE
#define SUCCEED() SUEVE_SUCCEED()
#define ADD_FAILURE() SUEVE_ADD_FAILURE()
#define FAIL() SUEVE_FAIL()
#define SKIP(reason) SUEVE_SKIP(reason)
#endif

#endif  // SUEVE_UNIT_ASSERTIONS_HPP
