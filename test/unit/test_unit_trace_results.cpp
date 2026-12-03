#include <string>

#include "bench/test_bench_baseline_host.hpp"
#include "core/sueve_core_entry_impl.hpp"
#include "core/test_core_empty_registry.hpp"
#include "sueve/sueve_core_registry.hpp"
#include "sueve/sueve_core_run_config.hpp"
#include "sueve/sueve_core_test_case.hpp"
#include "sueve/sueve_unit.hpp"

// The assertions come after the end of the tested run: in the run, an
// assertion counts for the tested test case.

namespace {

void fail_in_a_trace() {
  const sueve::ScopedTrace trace("trace_file.cpp", 7, "explicit");
  ADD_FAILURE();
}

TEST(TraceResultsTest, TheResultsFileHasTheTraceInTheMessage) {
  sueve_test::MemoryHost host;
  {
    const sueve_test::EmptyRegistry registry;
    sueve::register_test({.suite = "Trace",
                          .name = "Fails",
                          .location = {},
                          .run = fail_in_a_trace,
                          .suite_hooks = {}});
    sueve::detail::run_and_write_results({.results_path = "r.json"}, host, {},
                                         sueve::detail::RunPlace::OUTERMOST);
  }
  const std::string results = host.files().file("r.json");
  EXPECT_NE(
      results.find(
          "\"message\":\"Failed\\u000atrace_file.cpp:7: trace: explicit\""),
      std::string::npos)
      << results;
}

}  // namespace
