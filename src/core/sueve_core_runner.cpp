#include "core/sueve_core_runner.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <list>
#include <map>
#include <optional>
#include <random>
#include <set>
#include <source_location>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "bench/sueve_bench_baseline.hpp"
#include "core/sueve_core_context_impl.hpp"
#include "core/sueve_core_exceptions.hpp"
#include "core/sueve_core_filter.hpp"
#include "core/sueve_core_gate.hpp"
#include "core/sueve_core_ndebug.hpp"
#include "core/sueve_core_run_minimums.hpp"
#include "sueve/sueve_core_context.hpp"
#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_core_run_config.hpp"
#include "sueve/sueve_core_test_case.hpp"
#include "sueve/sueve_host.hpp"

namespace sueve::detail {

namespace {

constexpr int EXIT_CODE_PASSED = 0;
constexpr int EXIT_CODE_FAILED = 1;
constexpr int EXIT_CODE_USAGE_ERROR = 2;
constexpr int EXIT_CODE_REGISTRATION_ERROR = 2;
constexpr int EXIT_CODE_NO_TESTS = 3;

constexpr std::int64_t NS_PER_MS = 1'000'000;

constexpr std::string_view NO_TESTS_WARNING =
    "No tests registered. Check that the test sources are linked into this "
    "executable.";
constexpr std::string_view NO_BENCHMARKS_WARNING = "No benchmarks registered.";
constexpr std::string_view WITHOUT_NDEBUG_WARNING =
    "A benchmark is built without NDEBUG: its times can be longer than in a "
    "release build.";
constexpr std::string_view OTHER_BUILD_WARNING =
    "The baseline has a different compiler, pointer size or NDEBUG. The "
    "benchmarks are not compared.";
constexpr std::string_view FAIL_FAST_REASON = "fail-fast";
constexpr std::string_view SUITE_SET_UP_FAILED_MESSAGE =
    "Not run: set_up_test_suite() has a fatal failure.";
constexpr std::string_view SET_UP_SUITE_STEP = "set_up_test_suite()";
constexpr std::string_view TEAR_DOWN_SUITE_STEP = "tear_down_test_suite()";
// TestCase::run() guards each test step, so in practice only the fixture
// constructor lets an exception escape it: a fixture destructor is noexcept,
// and a throw from it calls std::terminate.
constexpr std::string_view FIXTURE_LIFETIME_STEP =
    "the test fixture's constructor or destructor";

using Reporters = std::span<Reporter* const>;

template <typename... Params, typename... Args>
void notify(Reporters reporters, void (Reporter::*event)(Params...),
            const Args&... args) {
  for (Reporter* reporter : reporters) {
    (reporter->*event)(args...);
  }
}

template <typename... Parts>
std::string concat(const Parts&... parts) {
  std::string text;
  (text.append(std::string_view{parts}), ...);
  return text;
}

void add_duplicate_name_errors(std::span<const TestCase> tests,
                               std::vector<std::string>& errors) {
  std::map<std::pair<std::string_view, std::string_view>, int> count_of_name;
  for (const TestCase& test_case : tests) {
    if (++count_of_name[{test_case.suite, test_case.name}] == 2) {
      errors.push_back(concat("The test name '", test_case.suite, ".",
                              test_case.name,
                              "' is registered more than once."));
    }
  }
}

void add_mixed_fixture_errors(std::span<const TestCase> tests,
                              std::vector<std::string>& errors) {
  std::map<std::string_view, const void*> fixture_of_suite;
  std::set<std::string_view> reported;
  for (const TestCase& test_case : tests) {
    const auto [entry, inserted] =
        fixture_of_suite.try_emplace(test_case.suite, test_case.fixture_id);
    if (!inserted && entry->second != test_case.fixture_id &&
        reported.insert(test_case.suite).second) {
      errors.push_back(concat("The test suite '", test_case.suite,
                              "' uses more than one base class."));
    }
  }
}

void add_missing_run_errors(std::span<const TestCase> tests,
                            std::vector<std::string>& errors) {
  for (const TestCase& test_case : tests) {
    if (test_case.run == nullptr) {
      errors.push_back(concat("The test '", test_case.suite, ".",
                              test_case.name, "' has no run function."));
    }
  }
}

std::vector<std::string> registration_errors(std::span<const TestCase> tests) {
  std::vector<std::string> errors;
  add_duplicate_name_errors(tests, errors);
  add_mixed_fixture_errors(tests, errors);
  add_missing_run_errors(tests, errors);
  return errors;
}

struct Suite {
  std::string_view name;
  SuiteHooks hooks;
  std::vector<const TestCase*> tests;
};

using Plan = std::vector<Suite>;

bool selects_kind(const RunConfig& config, Kind kind) {
  return !config.bench || kind == Kind::BENCH;
}

Plan plan_suites(std::span<const TestCase> tests, const RunConfig& config) {
  const Filter filter{config.filter};
  Plan plan;
  std::map<std::string_view, std::size_t> index_of_suite;
  for (const TestCase& test_case : tests) {
    const auto [entry, inserted] =
        index_of_suite.try_emplace(test_case.suite, plan.size());
    if (inserted) {
      plan.push_back(
          Suite{.name = test_case.suite, .hooks = test_case.suite_hooks});
    }
    if (selects_kind(config, test_case.kind) &&
        filter.selects(test_case.suite, test_case.name)) {
      plan[entry->second].tests.push_back(&test_case);
    }
  }
  std::erase_if(plan, [](const Suite& suite) { return suite.tests.empty(); });
  return plan;
}

std::size_t test_count(const Plan& plan) {
  std::size_t count = 0;
  for (const Suite& suite : plan) {
    count += suite.tests.size();
  }
  return count;
}

// A hand-written Fisher-Yates shuffle: std::shuffle may give another order
// for the same seed with another standard library.
template <typename T>
void shuffle_items(std::vector<T>& items, std::mt19937_64& engine) {
  for (std::size_t last = items.size(); last > 1; --last) {
    const auto pick = static_cast<std::size_t>(engine() % last);
    std::swap(items[last - 1], items[pick]);
  }
}

Plan shuffled_plan(Plan plan, std::uint64_t seed) {
  std::mt19937_64 engine{seed};
  shuffle_items(plan, engine);
  for (Suite& suite : plan) {
    shuffle_items(suite.tests, engine);
  }
  return plan;
}

Plan iteration_plan(const Plan& plan, const RunConfig& config,
                    std::uint64_t seed, int iteration_index) {
  if (!config.shuffle) {
    return plan;
  }
  return shuffled_plan(plan,
                       seed + static_cast<std::uint64_t>(iteration_index));
}

std::uint64_t random_seed() {
  std::random_device device;
  const std::uint64_t seed =
      (static_cast<std::uint64_t>(device()) << 32U) ^ device();
  return seed == 0 ? 1 : seed;
}

template <typename Predicate>
bool any_test(const Plan& plan, Predicate predicate) {
  return std::ranges::any_of(plan, [&predicate](const Suite& suite) {
    return std::ranges::any_of(suite.tests, predicate);
  });
}

bool has_property(const Plan& plan) {
  return any_test(plan, [](const TestCase* test_case) {
    return test_case->kind == Kind::PROPERTY;
  });
}

bool is_without_ndebug(const TestCase* test_case) {
  return recorded_ndebug(*test_case) == false;
}

bool has_benchmark_without_ndebug(const Plan& plan) {
  return any_test(plan, is_without_ndebug);
}

std::uint64_t effective_seed(const Plan& plan, const RunConfig& config) {
  if (config.seed == 0 && (config.shuffle || has_property(plan))) {
    return random_seed();
  }
  return config.seed;
}

Plan first_plan(const Plan& plan, const RunConfig& config) {
  return config.shuffle ? shuffled_plan(plan, effective_seed(plan, config))
                        : plan;
}

void list_tests(const Plan& plan, OutputSink& output) {
  for (const Suite& suite : plan) {
    for (const TestCase* test_case : suite.tests) {
      output.write(concat(test_case->suite, ".", test_case->name, "\n"));
    }
  }
  output.flush();
}

struct Tally {
  std::size_t passed = 0;
  std::vector<const TestCase*> failed;
  std::vector<const TestCase*> skipped;
};

struct RunTools {
  Host& host;
  Reporters reporters;
  RunExtras extras;
};

class Runner {
 public:
  Runner(const RunConfig& config, std::uint64_t seed, const RunTools& tools)
      : _config(config),
        _seed(seed),
        _host(tools.host),
        _reporters(tools.reporters),
        _baseline(tools.extras.baseline),
        _gate(tools.extras.gate) {}

  int run(const Plan& plan) {
    set_run_seed(_seed);
    const RunInfo info = run_info(plan);
    notify(_reporters, &Reporter::on_run_start, info);
    if (_config.bench && has_benchmark_without_ndebug(plan)) {
      add_benchmarks_to_gate(plan);
      warn(WITHOUT_NDEBUG_WARNING);
    }
    if (_baseline != nullptr && !_baseline->is_comparable()) {
      warn(OTHER_BUILD_WARNING);
    }
    report_run_level_failures();
    RunSummary summary;
    for (int index = 0; index < info.repeat && !_fail_fast_stopped; ++index) {
      summary = run_iteration(plan, index, info);
    }
    if (_gate != nullptr && !_fail_fast_stopped) {
      _gate->complete();
    }
    report_run_level_failures();
    summary.exit_code = exit_code();
    notify(_reporters, &Reporter::on_run_end, summary);
    report_run_level_failures();
    return exit_code();
  }

 private:
  RunInfo run_info(const Plan& plan) const {
    return RunInfo{.test_count = test_count(plan),
                   .suite_count = plan.size(),
                   .repeat = std::max(_config.repeat, MIN_REPEAT),
                   .shuffle = _config.shuffle,
                   .seed = _seed,
                   .filter = _config.filter};
  }

  bool gate_failed() const {
    return _gate != nullptr && !_gate->reasons().empty();
  }

  int exit_code() const {
    if (_failed || gate_failed()) {
      return EXIT_CODE_FAILED;
    }
    return _skipped ? _config.skip_exit_code : EXIT_CODE_PASSED;
  }

  void add_benchmarks_to_gate(const Plan& plan) const {
    if (_gate == nullptr) {
      return;
    }
    for (const Suite& suite : plan) {
      for (const TestCase* test_case : suite.tests) {
        if (is_without_ndebug(test_case)) {
          _gate->add(GateReasonKind::BENCH_WITHOUT_NDEBUG, *test_case);
        }
      }
    }
  }

  void add_iteration_to_gate() const {
    if (_gate != nullptr && _tally.passed == 0 && _tally.failed.empty()) {
      _gate->add(GateReasonKind::NO_TESTS_RAN);
    }
  }

  RunSummary take_iteration_summary(const RunInfo& info,
                                    std::int64_t duration_ns) {
    return RunSummary{.test_count = info.test_count,
                      .suite_count = info.suite_count,
                      .passed = _tally.passed,
                      .failed = std::move(_tally.failed),
                      .skipped = std::move(_tally.skipped),
                      .duration_ms = duration_ns / NS_PER_MS,
                      .exit_code = exit_code(),
                      .duration_ns = duration_ns};
  }

  RunSummary run_iteration(const Plan& plan, int index, const RunInfo& info) {
    const int iteration = index + 1;
    set_repeat_index(index);
    const std::int64_t start_ns = now_ns();
    _tally = Tally{};
    notify(_reporters, &Reporter::on_iteration_start, iteration, info);
    for (const Suite& suite : iteration_plan(plan, _config, _seed, index)) {
      run_suite(suite);
    }
    report_run_level_failures();
    add_iteration_to_gate();
    RunSummary summary = take_iteration_summary(info, now_ns() - start_ns);
    notify(_reporters, &Reporter::on_iteration_end, iteration, summary);
    return summary;
  }

  void run_suite(const Suite& suite) {
    const std::int64_t start_ns = now_ns();
    notify(_reporters, &Reporter::on_suite_start,
           SuiteInfo{.name = suite.name, .test_count = suite.tests.size()});
    const bool hooks_run = !_fail_fast_stopped;
    const bool set_up_failed =
        hooks_run && run_suite_hook(suite.hooks.set_up, SET_UP_SUITE_STEP);
    for (const TestCase* test_case : suite.tests) {
      run_test_case(*test_case, set_up_failed);
    }
    if (hooks_run) {
      run_suite_hook(suite.hooks.tear_down, TEAR_DOWN_SUITE_STEP);
    }
    notify(_reporters, &Reporter::on_suite_end,
           SuiteResult{.name = suite.name,
                       .test_count = suite.tests.size(),
                       .duration_ms = elapsed_ms(start_ns)});
  }

  bool run_suite_hook(HookFn hook, std::string_view step_name) {
    if (hook == nullptr) {
      return false;
    }
    begin_suite_scope(_reporters);
    run_guarded(hook, step_name);
    const std::vector<Failure> failures = end_suite_scope();
    _failed = _failed || !failures.empty();
    return std::ranges::any_of(failures, &Failure::fatal);
  }

  void run_body(const TestCase& test_case, bool suite_set_up_failed) const {
    if (_fail_fast_stopped) {
      report_skip(std::source_location{}, std::string{FAIL_FAST_REASON});
    } else if (suite_set_up_failed) {
      report_failure(std::source_location{}, true,
                     std::string{SUITE_SET_UP_FAILED_MESSAGE});
    } else {
      run_guarded(test_case.run, FIXTURE_LIFETIME_STEP);
    }
  }

  void run_test_case(const TestCase& test_case, bool suite_set_up_failed) {
    notify(_reporters, &Reporter::on_test_start, test_case);
    const std::int64_t start_ns = now_ns();
    begin_test_case(test_case, _reporters);
    run_body(test_case, suite_set_up_failed);
    TestResult result = end_test_case();
    result.duration_ns = now_ns() - start_ns;
    result.duration_ms = result.duration_ns / NS_PER_MS;
    add_result_to_gate(result);
    record(result);
    compare_with_baseline(result);
    notify_bench_result(result);
    notify(_reporters, &Reporter::on_test_end, result);
  }

  void add_result_to_gate(const TestResult& result) const {
    if (_gate != nullptr && !_fail_fast_stopped) {
      _gate->judge(result);
    }
  }

  void compare_with_baseline(TestResult& result) {
    if (_baseline == nullptr || !result.bench.has_value()) {
      return;
    }
    _baseline->compare(*result.test_case, *result.bench);
    if (_config.fail_on_regression &&
        result.bench->verdict == BenchVerdict::REGRESSION) {
      _failed = true;
    }
  }

  void notify_bench_result(const TestResult& result) const {
    if (_config.bench && result.bench.has_value()) {
      notify(_reporters, &Reporter::on_bench_result, *result.test_case,
             *result.bench);
    }
  }

  void record(const TestResult& result) {
    switch (result.status) {
      case TestStatus::PASSED:
        ++_tally.passed;
        return;
      case TestStatus::FAILED:
        _tally.failed.push_back(result.test_case);
        _failed = true;
        _fail_fast_stopped = _config.fail_fast;
        return;
      case TestStatus::SKIPPED:
        _tally.skipped.push_back(result.test_case);
        _skipped = true;
        return;
    }
  }

  // The outer context gets only the failures of the warning, and the warning
  // comes before the failures that already wait.
  void warn(std::string_view warning) const {
    const std::size_t waiting = waiting_run_level_failures();
    notify(_reporters, &Reporter::on_warning, warning);
    copy_run_level_failures_for_outer_context(waiting);
  }

  void report_run_level_failures() {
    if (send_run_level_failures(_reporters)) {
      _failed = true;
    }
  }

  std::int64_t now_ns() const { return _host.timer().now_ns(); }

  std::int64_t elapsed_ms(std::int64_t start_ns) const {
    return (now_ns() - start_ns) / NS_PER_MS;
  }

  const RunConfig& _config;
  std::uint64_t _seed;
  Host& _host;
  Reporters _reporters;
  const Baseline* _baseline;
  Gate* _gate;
  Tally _tally;
  bool _failed = false;
  bool _skipped = false;
  bool _fail_fast_stopped = false;
};

using MessageEvent = void (Reporter::*)(std::string_view);

bool notify_early_stop(Reporters reporters, MessageEvent event,
                       std::string_view message) {
  const bool failed_before = send_run_level_failures(reporters);
  notify(reporters, event, message);
  copy_run_level_failures_for_outer_context();
  const bool failed_in_event = send_run_level_failures(reporters);
  return failed_before || failed_in_event;
}

void report_errors(Reporters reporters,
                   const std::vector<std::string>& errors) {
  for (const std::string& error : errors) {
    notify_early_stop(reporters, &Reporter::on_error, error);
  }
}

std::string no_match_warning(std::string_view filter) {
  return concat("No tests matched the filter '", filter, "'.");
}

bool warn_about_no_match(const RunConfig& config, Reporters reporters) {
  return notify_early_stop(reporters, &Reporter::on_warning,
                           no_match_warning(config.filter));
}

int stop_without_match(const RunConfig& config, const RunTools& tools) {
  Gate* const gate = tools.extras.gate;
  if (gate != nullptr) {
    gate->add(GateReasonKind::NO_MATCH);
  }
  const bool failed = warn_about_no_match(config, tools.reporters);
  return failed || gate != nullptr ? EXIT_CODE_FAILED : EXIT_CODE_PASSED;
}

std::string invalid_filter_error(std::string_view filter) {
  return concat("invalid value '", filter,
                "' for the filter: expected a filter with at most one '-'");
}

int stop_at_invalid_filter(const RunConfig& config, Reporters reporters) {
  notify_early_stop(reporters, &Reporter::on_error,
                    invalid_filter_error(config.filter));
  return EXIT_CODE_USAGE_ERROR;
}

// Empty when the run has tests to select from. A list can be empty.
std::string_view missing_tests_warning(std::span<const TestCase> tests,
                                       const RunConfig& config) {
  if (tests.empty()) {
    return NO_TESTS_WARNING;
  }
  const bool has_tests =
      std::ranges::any_of(tests, [&config](const TestCase& test_case) {
        return selects_kind(config, test_case.kind);
      });
  return has_tests || config.list_tests ? std::string_view{}
                                        : NO_BENCHMARKS_WARNING;
}

// The exit code when the run stops.
std::optional<int> stop_before_selection(std::span<const TestCase> tests,
                                         const RunConfig& config,
                                         Reporters reporters) {
  if (!is_valid_filter(config.filter)) {
    return stop_at_invalid_filter(config, reporters);
  }
  if (const std::vector<std::string> errors = registration_errors(tests);
      !errors.empty()) {
    report_errors(reporters, errors);
    return EXIT_CODE_REGISTRATION_ERROR;
  }
  if (const std::string_view warning = missing_tests_warning(tests, config);
      !warning.empty()) {
    notify_early_stop(reporters, &Reporter::on_warning, warning);
    return EXIT_CODE_NO_TESTS;
  }
  return std::nullopt;
}

int run_in_current_context(std::span<const TestCase> tests,
                           const RunConfig& config, const RunTools& tools) {
  const Reporters reporters = tools.reporters;
  if (const std::optional<int> exit_code =
          stop_before_selection(tests, config, reporters)) {
    return *exit_code;
  }
  const Plan plan = plan_suites(tests, config);
  if (config.list_tests) {
    list_tests(first_plan(plan, config), tools.host.output());
    return EXIT_CODE_PASSED;
  }
  if (plan.empty()) {
    return stop_without_match(config, tools);
  }
  return Runner{config, effective_seed(plan, config), tools}.run(plan);
}

// The step gets a copy of the config and gives the exit code.
template <typename Step>
int run_in_new_context(const RunConfig& config, Host& host, Step step) {
  int exit_code = EXIT_CODE_PASSED;
  std::list<Failure> suppressed_failures;
  {
    const CurrentRunScope scope(
        config.list_tests ? EarlierFailures::KEEP : EarlierFailures::TAKE,
        config, host);
    exit_code = step(scope.run().config);
    suppressed_failures = take_suppressed_failures();
  }
  record_failures(suppressed_failures);
  return exit_code;
}

}  // namespace

bool selects_property(std::span<const TestCase> tests,
                      const RunConfig& config) {
  return has_property(plan_suites(tests, config));
}

int run_tests(std::span<const TestCase> tests, const RunConfig& config,
              Host& host, std::span<Reporter* const> reporters) {
  return run_tests_with_extras(tests, {.config = config, .host = host},
                               reporters, {});
}

int run_tests_with_extras(std::span<const TestCase> tests,
                          const CurrentRun& run,
                          std::span<Reporter* const> reporters,
                          const RunExtras& extras) {
  const RunTools tools{
      .host = run.host, .reporters = reporters, .extras = extras};
  return run_in_new_context(run.config, run.host, [&](const RunConfig& copy) {
    return run_in_current_context(tests, copy, tools);
  });
}

int stop_at_setup_errors(std::span<const TestCase> tests, const CurrentRun& run,
                         std::span<Reporter* const> reporters,
                         const std::vector<std::string>& errors) {
  return run_in_new_context(run.config, run.host, [&](const RunConfig& copy) {
    report_errors(reporters, errors);
    if (!stop_before_selection(tests, copy, reporters).has_value() &&
        !copy.list_tests && plan_suites(tests, copy).empty()) {
      warn_about_no_match(copy, reporters);
    }
    return EXIT_CODE_USAGE_ERROR;
  });
}

bool print_after_run(const CurrentRun& run,
                     std::span<Reporter* const> reporters,
                     const std::function<void()>& print) {
  const int exit_code =
      run_in_new_context(run.config, run.host, [&](const RunConfig& /*copy*/) {
        print();
        copy_run_level_failures_for_outer_context();
        return send_run_level_failures(reporters) ? EXIT_CODE_FAILED
                                                  : EXIT_CODE_PASSED;
      });
  return exit_code == EXIT_CODE_FAILED;
}

bool report_after_run(const CurrentRun& run,
                      std::span<Reporter* const> reporters,
                      const std::optional<std::string>& error) {
  const CurrentRunScope scope(EarlierFailures::TAKE, run.config, run.host);
  if (!error.has_value()) {
    return send_run_level_failures(reporters);
  }
  notify_early_stop(reporters, &Reporter::on_error, *error);
  return true;
}

}  // namespace sueve::detail
