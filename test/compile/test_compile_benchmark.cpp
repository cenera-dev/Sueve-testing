#define SUEVE_NO_SHORT_MACROS

#include <string_view>

#include "sueve/sueve_bench.hpp"

#define SUEVE_TEXT_OF(...) #__VA_ARGS__
#define SUEVE_EXPANDED_TEXT(...) std::string_view(SUEVE_TEXT_OF(__VA_ARGS__))

static_assert(SUEVE_EXPANDED_TEXT(BENCHMARK(A, B)) == "BENCHMARK(A, B)");

// The equal_benchmarks targets link two copies of this benchmark.
SUEVE_BENCHMARK(EqualBenchmarks, Linked) {
  while (bench.keep_running()) {
    sueve::do_not_optimize(bench);
  }
}

namespace {

// COMPILE_ERROR EMPTY_SUITE: empty suite name
#ifdef EMPTY_SUITE
SUEVE_BENCHMARK(, Name) { SUEVE_SUCCEED(); }
#endif

// COMPILE_ERROR EMPTY_NAME: empty benchmark name
#ifdef EMPTY_NAME
SUEVE_BENCHMARK(Suite, ) { SUEVE_SUCCEED(); }
#endif

SUEVE_TEST(EqualNames, InOneSource) { SUEVE_SUCCEED(); }

// COMPILE_ERROR EQUAL_TEST: redefinition
#ifdef EQUAL_TEST
SUEVE_BENCHMARK(EqualNames, InOneSource) { SUEVE_SUCCEED(); }
#else
SUEVE_BENCHMARK(EqualNames, InOneSourceToo) { SUEVE_SUCCEED(); }
#endif

// COMPILE_ERROR EQUAL_BENCHMARK: redefinition
#ifdef EQUAL_BENCHMARK
SUEVE_BENCHMARK(EqualNames, InOneSourceToo) { SUEVE_SUCCEED(); }
#endif

}  // namespace
