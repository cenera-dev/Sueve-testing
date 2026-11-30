#ifndef SUEVE_CORE_RUNNER_HPP
#define SUEVE_CORE_RUNNER_HPP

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

// Runs with a copy of config: a test case can change the object of the caller.
int run_tests(std::span<const TestCase> tests, const RunConfig& config,
              Host& host, std::span<Reporter* const> reporters);

// Runs no test case, but still checks the filter and the test cases, so that
// the errors do not hide other messages. Gives the exit code of a usage error.
int stop_at_setup_errors(std::span<const TestCase> tests, const CurrentRun& run,
                         std::span<Reporter* const> reporters,
                         const std::vector<std::string>& errors);

// Sends an error that a run found only after its end.
void report_error_after_run(const RunConfig& config, Host& host,
                            std::span<Reporter* const> reporters,
                            const std::string& error);

}  // namespace sueve::detail

#endif  // SUEVE_CORE_RUNNER_HPP
