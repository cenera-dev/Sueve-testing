#include "sueve/sueve_bench.hpp"

// sueve_process_equal_benchmark has a test with the same name in another
// source. Both must register, so that the run can report the equal names.
BENCHMARK(ProcessTest, Passes) {
  while (bench.keep_running()) {
  }
}
