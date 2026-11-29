#ifndef SUEVE_CORE_CONTEXT_IMPL_HPP
#define SUEVE_CORE_CONTEXT_IMPL_HPP

#include <cstdint>
#include <list>
#include <span>
#include <vector>

#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_core_run_config.hpp"
#include "sueve/sueve_core_test_case.hpp"
#include "sueve/sueve_host.hpp"

namespace sueve::detail {

struct ContextState;

// KEEP leaves the failures from before the run for the next run.
enum class EarlierFailures : std::uint8_t { TAKE, KEEP };

// A run inside another run gets its own context. The outer context is current
// again when the scope ends.
class RunScope {
 public:
  explicit RunScope(EarlierFailures earlier);
  ~RunScope();
  RunScope(const RunScope&) = delete;
  RunScope& operator=(const RunScope&) = delete;

 private:
  std::list<ContextState>& _states;
};

// The seed is the chosen one, so it is not always the seed of the config. The
// repeat index starts at 0.
struct CurrentRun {
  RunConfig config;
  Host& host;
  std::uint64_t seed = 0;
  int repeat_index = 0;
};

// Null outside a run. The object is valid until the run ends.
const CurrentRun* current_run();

// The run and its copy of the config end with the RunScope. The host must
// outlive the scope.
const CurrentRun& begin_run(RunConfig config, Host& host);

// Each of them does nothing outside a run.
void set_run_seed(std::uint64_t seed);
void set_repeat_index(int index);

// The outer context gets these failures too when a nested run ends.
void copy_run_level_failures_for_outer_context();

// Failures of a nested run for the outer context: the copied ones, the unsent
// ones, and those that got no event because a reporter caused them while it
// handled a failure. A run that is not nested keeps none.
std::list<Failure> take_suppressed_failures();
void record_failures(const std::list<Failure>& failures);

// The context keeps test_case and reporters until end_test_case(), so both
// must outlive the test case.
void begin_test_case(const TestCase& test_case,
                     std::span<Reporter* const> reporters);
bool is_skipped();
TestResult end_test_case();

// A later result replaces the earlier one. Outside a test case, each of them
// keeps nothing and returns false.
bool attach_bench_result(BenchResult result);
bool attach_property_result(PropertyResult result);

// Between these calls, a failure outside a test case belongs to the suite
// scope, not to the run-level list, and goes to on_run_level_failure at once.
void begin_suite_scope(std::span<Reporter* const> reporters);
std::vector<Failure> end_suite_scope();

// Removes the run-level failures, also those that a reporter causes during the
// call: the failure that the reporter handles already fails the run. In a
// nested run, the failures that a reporter causes become suppressed failures.
bool send_run_level_failures(std::span<Reporter* const> reporters);

}  // namespace sueve::detail

#endif  // SUEVE_CORE_CONTEXT_IMPL_HPP
