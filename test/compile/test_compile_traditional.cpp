#include <string_view>

#include "sueve/sueve_bench.hpp"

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
