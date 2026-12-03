#ifndef SUEVE_CORE_CONTEXT_IMPL_HPP
#define SUEVE_CORE_CONTEXT_IMPL_HPP

#include <cstddef>
#include <cstdint>
#include <list>
#include <source_location>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_core_run_config.hpp"
#include "sueve/sueve_core_test_case.hpp"
#include "sueve/sueve_host.hpp"

namespace sueve::detail {

struct ContextState;

// As report_failure(), but break_on_failure does not break at it: for a failure
// that only repeats an earlier one, where the run broke already.
void report_failure_without_break(const std::source_location& location,
                                  bool fatal, std::string message);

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
  ContextState* _outer_state_of_this_thread;
};

// From on_run_start, the seed is the chosen one. An early stop and a list have
// only the seed of the config. The repeat index starts at 0.
struct CurrentRun {
  RunConfig config;
  Host& host;
  std::uint64_t seed = 0;
  int repeat_index = 0;
};

// Null outside a run. The object is valid until the run ends.
const CurrentRun* current_run();

// The run and its copy of the config end with the scope. The host must outlive
// the scope.
class CurrentRunScope {
 public:
  CurrentRunScope(EarlierFailures earlier, RunConfig config, Host& host);

  const CurrentRun& run() const;

 private:
  RunScope _scope;
  const CurrentRun& _run;
};

// Each of them does nothing outside a run.
void set_run_seed(std::uint64_t seed);
void set_repeat_index(int index);

// The number of run-level failures that no event has sent yet.
std::size_t waiting_run_level_failures();

// The outer context gets these failures too when a nested run ends: the waiting
// ones, without the first ones. There must be that many.
void copy_run_level_failures_for_outer_context(std::size_t first = 0);

// Failures of a nested run for the outer context: the copied ones, the unsent
// ones, and those that got no event because a reporter caused them while it
// handled a failure. A run that is not nested keeps none.
std::list<Failure> take_suppressed_failures();
void record_failures(const std::list<Failure>& failures);
void record_failures(std::span<const Failure> failures);
// A nested run that uses break_on_failure broke at its failures already, or a
// reporter caused them while it handled a failure: they do not break again.
void record_failures_of_nested_run(const std::list<Failure>& failures,
                                   bool nested_run_broke);

// A copy of the name that stays valid until the process ends, also when the
// module that has the name is unloaded. Equal names share one copy.
std::string_view kept_file_name(std::string_view name);

// The context keeps test_case and reporters until end_test_case(), so both
// must outlive the test case.
void begin_test_case(const TestCase& test_case,
                     std::span<Reporter* const> reporters);
bool is_skipped();
// Also true for a failure that is not fatal.
bool has_failure();
TestResult end_test_case();

// A later result replaces the earlier one. Outside a test case, each of them
// keeps nothing and returns false. A test case that did not pass keeps no bench
// result.
bool attach_bench_result(BenchResult result);
bool attach_property_result(PropertyResult result);

struct Trial {
  std::vector<Failure> failures;
  bool failed = false;
  bool stopped = false;
  bool discarded = false;
  std::size_t failures_before_stop = 0;
};

// While a trial is active, the failures of the test case go to the trial
// without events, and the trial is the source of has_fatal_failure() and
// fatal_failure_count(). To report the failures of an ended trial, give them to
// record_failures(): recorded_fatal_failures() then counts them again.
//
// A skip in a trial skips the test case, so stop the trials at is_skipped().
// The first skip or discard stops a trial. Until its end, the later failures
// are visible to has_fatal_failure(), but the trial does not fail for them and
// end() does not give them. A later skip does nothing.
//
// A trial outside a test case or in another trial is not active and changes
// nothing. A trial that is destroyed before its end() drops its failures.
// end_test_case() makes the trial inactive. end() gives the failures of the
// trial one time, also then. Destroy a trial before its RunScope ends.
class TrialScope {
 public:
  TrialScope();
  ~TrialScope();
  TrialScope(const TrialScope&) = delete;
  TrialScope& operator=(const TrialScope&) = delete;

  bool is_active() const;
  // Both stay the same after end().
  bool is_discarded() const;
  bool has_failed() const;
  std::vector<Failure> end();

 private:
  void deactivate();

  ContextState& _state;
  Trial _trial;
};

// False when the current context has no active trial. It then does nothing.
bool discard_trial();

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
