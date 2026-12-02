#ifndef SUEVE_CORE_RUNNER_HPP
#define SUEVE_CORE_RUNNER_HPP

#include <functional>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "core/sueve_core_context_impl.hpp"
#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_core_run_config.hpp"
#include "sueve/sueve_core_test_case.hpp"
#include "sueve/sueve_host.hpp"

namespace sueve::detail {

bool selects_property(std::span<const TestCase> tests, const RunConfig& config);

class Baseline;
class Gate;

// Each of them can be null. Only a strict run has a gate.
struct RunExtras {
  const Baseline* baseline = nullptr;
  Gate* gate = nullptr;
};

// Runs with a copy of config: a test case can change the object of the caller.
int run_tests(std::span<const TestCase> tests, const RunConfig& config,
              Host& host, std::span<Reporter* const> reporters);

int run_tests_with_extras(std::span<const TestCase> tests,
                          const CurrentRun& run,
                          std::span<Reporter* const> reporters,
                          const RunExtras& extras);

// Runs no test case, but still checks the filter and the test cases, so that
// the errors do not hide other messages. Gives the exit code of a usage error.
int stop_at_setup_errors(std::span<const TestCase> tests, const CurrentRun& run,
                         std::span<Reporter* const> reporters,
                         const std::vector<std::string>& errors);

// Calls print, which writes to the sink after the run, for example the gate.
// The context of a run keeps the checks of the sink away from the test case
// that called a nested run. The outer context still gets the failures of the
// sink. True when there was one of them.
[[nodiscard]] bool print_after_run(const CurrentRun& run,
                                   std::span<Reporter* const> reporters,
                                   const std::function<void()>& print);

// Sends the failures and the error that came after the end of a run. True when
// there was one of them. Do not call it inside another run: the outer context
// would not get the failures that a reporter causes in these events.
bool report_after_run(const CurrentRun& run,
                      std::span<Reporter* const> reporters,
                      const std::optional<std::string>& error);

}  // namespace sueve::detail

#endif  // SUEVE_CORE_RUNNER_HPP
