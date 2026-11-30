#include <cstdlib>
#include <source_location>

#include "sueve/sueve_bench.hpp"
#include "sueve/sueve_core_context.hpp"
#include "sueve/sueve_core_entry.hpp"
#include "sueve/sueve_core_registry.hpp"
#include "sueve/sueve_core_run_config.hpp"
#include "sueve/sueve_host.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

void run_at_exit() {
  sueve::run_all({.bench = true, .bench_samples = 5, .bench_time_ms = 1},
                 sueve::default_host());
}

// The registry and the host are older than the exit function, so it can use
// them. The benchmark records NDEBUG later, and main() creates the context.
int register_exit_run() noexcept {
  sueve::registered_tests();
  sueve::default_host();
  return std::atexit(run_at_exit);
}

[[maybe_unused]] const int EXIT_RUN = register_exit_run();

void report_after_the_run() {
  sueve::report_failure(std::source_location::current(), false,
                        "reported after the run");
}

}  // namespace

TEST(ProcessTest, ReportsAfterTheRun) {
  EXPECT_EQ(std::atexit(report_after_the_run), 0);
}

#undef NDEBUG

BENCHMARK(ProcessTest, MeasuresWithANameThatIsNotStoredInTheStringItself) {
  while (bench.keep_running()) {
  }
}
