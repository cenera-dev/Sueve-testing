#include <source_location>

#include "bench/sueve_bench_measure.hpp"
#include "bench/sueve_bench_sample.hpp"
#include "core/sueve_core_context_impl.hpp"
#include "core/sueve_core_ndebug.hpp"
#include "sueve/sueve_bench_benchmark.hpp"
#include "sueve/sueve_core_registry.hpp"
#include "sueve/sueve_core_test_case.hpp"
#include "sueve/sueve_host.hpp"

namespace sueve::detail {

void run_benchmark(BenchBody body, const std::source_location& location) {
  const Benchmark benchmark{.body = body, .location = location};
  const CurrentRun* const run = current_run();
  if (run == nullptr) {
    run_bench_pass(benchmark, CurrentRun{.config = {}, .host = default_host()});
  } else if (run->config.bench) {
    measure_bench(benchmark, *run);
  } else {
    run_bench_pass(benchmark, *run);
  }
}

bool register_benchmark(const TestCase& benchmark, bool has_ndebug) {
  record_ndebug(benchmark, has_ndebug);
  return register_test(benchmark);
}

}  // namespace sueve::detail
