#include <string_view>
#include <tuple>
#include <utility>

#include "sueve/sueve_bench.hpp"
#include "sueve/sueve_property.hpp"
#include "sueve/sueve_unit.hpp"

#ifdef SUEVE_TEST_IS_TRADITIONAL
static_assert(_MSVC_TRADITIONAL == 1,
              "the traditional preprocessor is not active");
#endif

// The other compile options can define it, for example in a release build.
#undef NDEBUG
static_assert(
    !sueve::detail::is_ndebug_defined(SUEVE_DETAIL_EXPANDED_TEXT(NDEBUG)));
BENCHMARK(CompileTraditional, WithoutNdebug) { SUCCEED(); }

#define NDEBUG
static_assert(
    sueve::detail::is_ndebug_defined(SUEVE_DETAIL_EXPANDED_TEXT(NDEBUG)));
BENCHMARK(CompileTraditional, WithEmptyNdebug) { SUCCEED(); }

#undef NDEBUG
#define NDEBUG 1
static_assert(
    sueve::detail::is_ndebug_defined(SUEVE_DETAIL_EXPANDED_TEXT(NDEBUG)));
BENCHMARK(CompileTraditional, WithNdebug) { SUCCEED(); }

class CompileTraditionalPairs
    : public sueve::TestWithParam<std::tuple<int, bool>> {};

TEST_P(CompileTraditionalPairs, HaveASmallNumber) {
  EXPECT_LT(std::get<0>(get_param()), 3);
}

INSTANTIATE_TEST_SUITE_P(Combined, CompileTraditionalPairs,
                         sueve::combine(sueve::values(1, 2),
                                        sueve::booleans()));

template <typename T>
class CompileTraditionalTyped : public sueve::Test {};

TYPED_TEST_SUITE(CompileTraditionalTyped, sueve::Types<int, double>);

TYPED_TEST(CompileTraditionalTyped, HasASize) {
  EXPECT_GT(sizeof(TypeParam), 0U);
}

PROPERTY(CompileTraditional, OneParameter, int value) { ASSUME(value == 0); }
PROPERTY(CompileTraditional, MoreParameters, const std::pair<int, bool>& pair,
         bool flag) {
  ASSUME(pair.second == flag);
}
