#ifndef SUEVE_CORE_RUNNER_HPP
#define SUEVE_CORE_RUNNER_HPP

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

// Runs with a copy of config: a test case can change the object of the caller.
int run_tests(std::span<const TestCase> tests, const RunConfig& config,
              Host& host, std::span<Reporter* const> reporters);

// The baseline can be null.
int run_tests_with_baseline(std::span<const TestCase> tests,
                            const CurrentRun& run,
                            std::span<Reporter* const> reporters,
                            const Baseline* baseline);

// Runs no test case, but still checks the filter and the test cases, so that
// the errors do not hide other messages. Gives the exit code of a usage error.
int stop_at_setup_errors(std::span<const TestCase> tests, const CurrentRun& run,
                         std::span<Reporter* const> reporters,
                         const std::vector<std::string>& errors);

// Sends the failures and the error that came after the end of a run. True when
// there was one of them. Do not call it inside another run: the outer context
// would not get the failures that a reporter causes in these events.
bool report_after_run(const CurrentRun& run,
                      std::span<Reporter* const> reporters,
                      const std::optional<std::string>& error);

}  // namespace sueve::detail

#endif  // SUEVE_CORE_RUNNER_HPP
