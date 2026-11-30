#include "sueve/sueve_bench.hpp"
#include "sueve/sueve_unit.hpp"

TEST(ProcessTest, Passes) { SUCCEED(); }

BENCHMARK(ProcessTest, Measures) {
  int value = 0;
  while (bench.keep_running()) {
    ++value;
    sueve::do_not_optimize(value);
  }
}
