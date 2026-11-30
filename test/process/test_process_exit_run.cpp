#include <cstdlib>

#include "sueve/sueve_bench.hpp"
#include "sueve/sueve_core_context.hpp"
#include "sueve/sueve_core_entry.hpp"
#include "sueve/sueve_core_registry.hpp"
#include "sueve/sueve_core_run_config.hpp"
#include "sueve/sueve_host.hpp"

namespace {

void run_at_exit() {
  sueve::run_all({.bench = true, .bench_samples = 5, .bench_time_ms = 1},
                 sueve::default_host());
}

// The registry, the host and the context are older than the exit function, so
// it can use them. The benchmark records NDEBUG later.
int register_exit_run() noexcept {
  sueve::registered_tests();
  sueve::default_host();
  sueve::has_fatal_failure();
  return std::atexit(run_at_exit);
}

[[maybe_unused]] const int EXIT_RUN = register_exit_run();

}  // namespace

#undef NDEBUG

BENCHMARK(ProcessTest, MeasuresWithANameThatIsNotStoredInTheStringItself) {
  while (bench.keep_running()) {
  }
}
