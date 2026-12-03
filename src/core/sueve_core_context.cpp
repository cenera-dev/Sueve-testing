#include "sueve/sueve_core_context.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <iterator>
#include <list>
#include <optional>
#include <ranges>
#include <set>
#include <source_location>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "core/sueve_core_console_reporter.hpp"
#include "core/sueve_core_context_impl.hpp"
#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_core_run_config.hpp"
#include "sueve/sueve_core_test_case.hpp"
#include "sueve/sueve_host.hpp"

namespace sueve {

namespace detail {

struct ActiveTest {
  std::span<Reporter* const> reporters;
  TestResult result;
  bool skipped = false;
  Trial* trial = nullptr;
};

struct SuiteScope {
  bool active = false;
  std::span<Reporter* const> reporters;
  std::vector<Failure> failures;
};

struct TraceLine {
  std::string file;
  std::uint_least32_t line = 0;
  std::string message;
};

struct ContextState {
  ActiveTest active;
  SuiteScope suite;
  std::list<Failure> run_level_failures;
  bool sending_failure = false;
  bool breaking = false;
  bool nested = false;
  std::list<Failure> suppressed_failures;
  std::size_t recorded_fatal_failures = 0;
  std::optional<CurrentRun> run;
  std::vector<TraceLine> traces;
};

}  // namespace detail

namespace {

using detail::ActiveTest;
using detail::ContextState;

// The last state is the current one. A list keeps the address of the outer
// state when a nested run adds its own. The list is never destroyed, because a
// static object that is older than the list can use it in its destructor.
std::list<ContextState>& context_states() {
  static auto& states = *new std::list<ContextState>(1);
  return states;
}

ContextState& context_state() { return context_states().back(); }

// Null in a thread that runs no test cases: a passing check or a trace there
// must not touch the state of the run, because it has no lock.
ContextState*& run_state_of_this_thread() {
  thread_local ContextState* state = nullptr;
  return state;
}

bool in_test_case(const ContextState& state) {
  return state.active.result.test_case != nullptr;
}

std::span<const Failure> current_failures(const ContextState& state) {
  if (!in_test_case(state) && state.suite.active) {
    return state.suite.failures;
  }
  if (state.active.trial != nullptr) {
    return state.active.trial->failures;
  }
  return state.active.result.failures;
}

template <std::ranges::input_range Failures>
std::size_t fatal_count(const Failures& failures) {
  return static_cast<std::size_t>(
      std::ranges::count_if(failures, &Failure::fatal));
}

Failure make_failure(const std::source_location& location, bool fatal,
                     std::string message) {
  return Failure{.file = detail::kept_file_name(location.file_name()),
                 .line = location.line(),
                 .fatal = fatal,
                 .message = std::move(message)};
}

LocationStyle trace_location_style() {
  const detail::CurrentRun* const run = detail::current_run();
  return run == nullptr ? LocationStyle::GCC
                        : detail::main_location_style(run->config, run->host);
}

std::string with_traces(std::string message) {
  const ContextState* const state = run_state_of_this_thread();
  if (state == nullptr || state->traces.empty()) {
    return message;
  }
  const LocationStyle style = trace_location_style();
  for (const detail::TraceLine& trace : std::views::reverse(state->traces)) {
    if (!message.empty() && !message.ends_with('\n')) {
      message += '\n';
    }
    message += detail::location_text(trace.file, trace.line, style);
    message += ": trace: ";
    message += trace.message;
  }
  return message;
}

class SendingFailure {
 public:
  explicit SendingFailure(ContextState& state) : _state(state) {
    _state.sending_failure = true;
  }
  ~SendingFailure() { _state.sending_failure = false; }
  SendingFailure(const SendingFailure&) = delete;
  SendingFailure& operator=(const SendingFailure&) = delete;

 private:
  ContextState& _state;
};

class Breaking {
 public:
  explicit Breaking(ContextState& state) : _state(state) {
    _state.breaking = true;
  }
  ~Breaking() { _state.breaking = false; }
  Breaking(const Breaking&) = delete;
  Breaking& operator=(const Breaking&) = delete;

 private:
  ContextState& _state;
};

void suppress(ContextState& state, std::list<Failure> failures) {
  if (state.nested) {
    state.suppressed_failures.splice(state.suppressed_failures.end(), failures);
  }
}

template <typename Send>
void send_failure(ContextState& state, std::span<Reporter* const> reporters,
                  const Failure& failure, Send send) {
  if (state.sending_failure) {
    suppress(state, {failure});
    return;
  }
  const SendingFailure sending(state);
  for (Reporter* reporter : reporters) {
    send(*reporter, failure);
  }
}

void send_run_level_failure(ContextState& state,
                            std::span<Reporter* const> reporters,
                            const Failure& failure) {
  send_failure(state, reporters, failure,
               [](Reporter& reporter, const Failure& sent) {
                 reporter.on_run_level_failure(sent);
               });
}

// A reporter may report again, which can reallocate the failure lists, so
// the reporters get a copy.
void record_test_failure(ContextState& state, Failure failure) {
  const Failure notified = failure;
  TestResult& result = state.active.result;
  result.failures.push_back(std::move(failure));
  send_failure(state, state.active.reporters, notified,
               [&result](Reporter& reporter, const Failure& sent) {
                 reporter.on_assertion_failed(*result.test_case, sent);
               });
}

void record_suite_failure(ContextState& state, Failure failure) {
  const Failure notified = failure;
  state.suite.failures.push_back(std::move(failure));
  send_run_level_failure(state, state.suite.reporters, notified);
}

void record_trial_failure(detail::Trial& trial, Failure failure) {
  trial.failed = trial.failed || !trial.stopped;
  trial.failures.push_back(std::move(failure));
}

void stop_trial(detail::Trial& trial) {
  if (!trial.stopped) {
    trial.stopped = true;
    trial.failures_before_stop = trial.failures.size();
  }
}

enum class DebuggerBreak : std::uint8_t { ALLOWED, SUPPRESSED };

// A failure that a reporter causes while it handles a failure does not break:
// the break of the handled failure comes after all reporters have got it. A
// failure that the host causes in the break does not break again.
void break_if_asked(ContextState& state) {
  if (!state.run.has_value() || !state.run->config.break_on_failure ||
      state.sending_failure || state.breaking) {
    return;
  }
  const Breaking breaking(state);
  state.run->host.output().flush();
  state.run->host.break_into_debugger();
}

void record_failure_outside_trial(ContextState& state, Failure failure) {
  if (in_test_case(state)) {
    record_test_failure(state, std::move(failure));
    return;
  }
  if (state.suite.active) {
    record_suite_failure(state, std::move(failure));
    return;
  }
  state.run_level_failures.push_back(std::move(failure));
}

// The reporters get a failure of a test case or a suite hook before the break.
// A run-level failure gets its event later. A failure in a trial does not
// break, so a property breaks only when it reports its shrunk case.
void record_failure(ContextState& state, Failure failure,
                    DebuggerBreak debugger_break = DebuggerBreak::ALLOWED) {
  if (failure.fatal) {
    ++state.recorded_fatal_failures;
  }
  if (state.active.trial != nullptr) {
    record_trial_failure(*state.active.trial, std::move(failure));
    return;
  }
  record_failure_outside_trial(state, std::move(failure));
  if (debugger_break == DebuggerBreak::ALLOWED) {
    break_if_asked(state);
  }
}

template <std::ranges::input_range Failures>
void record_each(const Failures& failures,
                 DebuggerBreak debugger_break = DebuggerBreak::ALLOWED) {
  for (const Failure& failure : failures) {
    record_failure(context_state(), failure, debugger_break);
  }
}

std::string skip_outside_test_case_message(const std::string& reason) {
  std::string message = "SKIP() was called outside a test case";
  if (!reason.empty()) {
    message += ": ";
    message += reason;
  }
  return message;
}

TestStatus final_status(const ActiveTest& active) {
  if (!active.result.failures.empty()) {
    return TestStatus::FAILED;
  }
  return active.skipped ? TestStatus::SKIPPED : TestStatus::PASSED;
}

const detail::CurrentRun& begin_run(ContextState& state, RunConfig&& config,
                                    Host& host) {
  const std::uint64_t seed = config.seed;
  return state.run.emplace(detail::CurrentRun{
      .config = std::move(config), .host = host, .seed = seed});
}

}  // namespace

void report_failure(const std::source_location& location, bool fatal,
                    std::string message) {
  record_failure(
      context_state(),
      make_failure(location, fatal, with_traces(std::move(message))));
}

namespace detail {

void report_failure_without_break(const std::source_location& location,
                                  bool fatal, std::string message) {
  record_failure(context_state(),
                 make_failure(location, fatal, std::move(message)),
                 DebuggerBreak::SUPPRESSED);
}

}  // namespace detail

void report_skip(const std::source_location& location, std::string reason) {
  ContextState& state = context_state();
  if (!in_test_case(state)) {
    report_failure(location, true, skip_outside_test_case_message(reason));
    return;
  }
  if (state.active.skipped) {
    return;
  }
  if (detail::Trial* const trial = state.active.trial; trial != nullptr) {
    if (trial->stopped) {
      return;
    }
    stop_trial(*trial);
  }
  state.active.result.skip_file = detail::kept_file_name(location.file_name());
  state.active.skipped = true;
  state.active.result.skip_reason = std::move(reason);
  state.active.result.skip_line = location.line();
}

bool has_fatal_failure() {
  return std::ranges::any_of(current_failures(context_state()),
                             &Failure::fatal);
}

std::size_t fatal_failure_count() {
  return fatal_count(current_failures(context_state()));
}

namespace detail {

// The set is never destroyed, because a static object that is older than the
// set can report a failure or read a name in its destructor.
std::string_view kept_file_name(std::string_view name) {
  static auto& names = *new std::set<std::string, std::less<>>;
  const auto kept = names.find(name);
  return kept != names.end() ? *kept : *names.emplace(name).first;
}

void record_check(CheckKind kind) {
  ContextState* const state = run_state_of_this_thread();
  if (state == nullptr || state->active.trial != nullptr ||
      state->sending_failure) {
    return;
  }
  ++state->active.result.checks;
  if (kind == CheckKind::DECLARED) {
    ++state->active.result.succeeds;
  }
}

std::size_t recorded_fatal_failures() {
  return context_state().recorded_fatal_failures;
}

const void* active_instance(const void* fixture_id, RunFn run) {
  const TestCase* const test_case = context_state().active.result.test_case;
  return test_case != nullptr && test_case->fixture_id == fixture_id &&
                 test_case->run == run
             ? test_case->instance
             : nullptr;
}

void push_trace(std::string_view file, std::uint_least32_t line,
                std::string message) {
  if (ContextState* const state = run_state_of_this_thread();
      state != nullptr) {
    state->traces.push_back(TraceLine{.file = std::string(file),
                                      .line = line,
                                      .message = std::move(message)});
  }
}

void pop_trace() {
  ContextState* const state = run_state_of_this_thread();
  if (state != nullptr && !state->traces.empty()) {
    state->traces.pop_back();
  }
}

RunScope::RunScope(EarlierFailures earlier)
    : _states(context_states()),
      _outer_state_of_this_thread(run_state_of_this_thread()) {
  ContextState& outer = _states.back();
  const bool nested = _states.size() > 1;
  ContextState& state = _states.emplace_back();
  run_state_of_this_thread() = &state;
  state.nested = nested;
  if (!nested && earlier == EarlierFailures::TAKE) {
    state.run_level_failures.swap(outer.run_level_failures);
  }
}

RunScope::~RunScope() {
  const auto ended = std::prev(_states.end());
  ContextState& outer = *std::prev(ended);
  // The outer context already counts the failures that this run took from it.
  outer.recorded_fatal_failures += std::min(
      ended->recorded_fatal_failures, fatal_count(ended->run_level_failures));
  std::list<Failure>& unsent = outer.run_level_failures;
  unsent.splice(unsent.end(), ended->run_level_failures);
  _states.pop_back();
  run_state_of_this_thread() = _outer_state_of_this_thread;
}

const CurrentRun* current_run() {
  const std::optional<CurrentRun>& run = context_state().run;
  return run.has_value() ? &*run : nullptr;
}

CurrentRunScope::CurrentRunScope(EarlierFailures earlier, RunConfig config,
                                 Host& host)
    : _scope(earlier),
      _run(begin_run(context_state(), std::move(config), host)) {}

const CurrentRun& CurrentRunScope::run() const { return _run; }

void set_run_seed(std::uint64_t seed) {
  if (std::optional<CurrentRun>& run = context_state().run; run.has_value()) {
    run->seed = seed;
  }
}

void set_repeat_index(int index) {
  if (std::optional<CurrentRun>& run = context_state().run; run.has_value()) {
    run->repeat_index = index;
  }
}

void begin_test_case(const TestCase& test_case,
                     std::span<Reporter* const> reporters) {
  TestResult result;
  result.test_case = &test_case;
  context_state().active =
      ActiveTest{.reporters = reporters, .result = std::move(result)};
}

std::size_t waiting_run_level_failures() {
  return context_state().run_level_failures.size();
}

void copy_run_level_failures_for_outer_context(std::size_t first) {
  ContextState& state = context_state();
  const std::list<Failure>& failures = state.run_level_failures;
  const auto begin =
      std::next(failures.begin(), static_cast<std::ptrdiff_t>(first));
  suppress(state, {begin, failures.end()});
}

std::list<Failure> take_suppressed_failures() {
  ContextState& state = context_state();
  if (state.nested) {
    suppress(state, std::exchange(state.run_level_failures, {}));
  }
  return std::exchange(state.suppressed_failures, {});
}

void record_failures(const std::list<Failure>& failures) {
  record_each(failures);
}

void record_failures(std::span<const Failure> failures) {
  record_each(failures);
}

void record_failures_of_nested_run(const std::list<Failure>& failures,
                                   bool nested_run_broke) {
  record_each(failures, nested_run_broke ? DebuggerBreak::SUPPRESSED
                                         : DebuggerBreak::ALLOWED);
}

TrialScope::TrialScope() : _state(context_state()) {
  if (in_test_case(_state) && _state.active.trial == nullptr) {
    _state.active.trial = &_trial;
  }
}

TrialScope::~TrialScope() { deactivate(); }

bool TrialScope::is_active() const { return _state.active.trial == &_trial; }

bool TrialScope::is_discarded() const { return _trial.discarded; }

bool TrialScope::has_failed() const { return _trial.failed; }

void TrialScope::deactivate() {
  if (is_active()) {
    _state.active.trial = nullptr;
  }
}

std::vector<Failure> TrialScope::end() {
  deactivate();
  std::vector<Failure> failures = std::exchange(_trial.failures, {});
  if (_trial.stopped && failures.size() > _trial.failures_before_stop) {
    failures.resize(_trial.failures_before_stop);
  }
  return failures;
}

bool discard_trial() {
  Trial* const trial = context_state().active.trial;
  if (trial == nullptr) {
    return false;
  }
  stop_trial(*trial);
  trial->discarded = true;
  return true;
}

bool is_skipped() { return context_state().active.skipped; }

bool has_failure() { return !current_failures(context_state()).empty(); }

TestResult end_test_case() {
  ActiveTest finished = std::exchange(context_state().active, ActiveTest{});
  finished.result.status = final_status(finished);
  if (finished.result.status != TestStatus::PASSED) {
    finished.result.bench.reset();
  }
  return std::move(finished.result);
}

bool attach_bench_result(BenchResult result) {
  ContextState& state = context_state();
  if (!in_test_case(state)) {
    return false;
  }
  state.active.result.bench = std::move(result);
  return true;
}

bool attach_property_result(PropertyResult result) {
  ContextState& state = context_state();
  if (!in_test_case(state)) {
    return false;
  }
  state.active.result.property = std::move(result);
  return true;
}

void begin_suite_scope(std::span<Reporter* const> reporters) {
  context_state().suite =
      SuiteScope{.active = true, .reporters = reporters, .failures = {}};
}

std::vector<Failure> end_suite_scope() {
  return std::exchange(context_state().suite, SuiteScope{}).failures;
}

bool send_run_level_failures(std::span<Reporter* const> reporters) {
  ContextState& state = context_state();
  const std::list<Failure> failures =
      std::exchange(state.run_level_failures, {});
  for (const Failure& failure : failures) {
    send_run_level_failure(state, reporters, failure);
  }
  suppress(state, std::exchange(state.run_level_failures, {}));
  return !failures.empty();
}

}  // namespace detail

}  // namespace sueve
