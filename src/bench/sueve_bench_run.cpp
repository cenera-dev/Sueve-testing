#include "bench/sueve_bench_measure.hpp"
#include "bench/sueve_bench_sample.hpp"
#include "core/sueve_core_context_impl.hpp"
#include "sueve/sueve_bench_benchmark.hpp"
#include "sueve/sueve_host.hpp"

namespace sueve::detail {

void run_benchmark(BenchBody body) {
  const CurrentRun* const run = current_run();
  if (run == nullptr) {
    run_bench_pass(body, CurrentRun{.config = {}, .host = default_host()});
  } else if (run->config.bench) {
    measure_bench(body, *run);
  } else {
    run_bench_pass(body, *run);
  }
}

}  // namespace sueve::detail
