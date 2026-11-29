#ifndef SUEVE_CORE_RUNNER_HPP
#define SUEVE_CORE_RUNNER_HPP

#include <span>

#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_core_run_config.hpp"
#include "sueve/sueve_core_test_case.hpp"
#include "sueve/sueve_host.hpp"

namespace sueve::detail {

bool selects_property(std::span<const TestCase> tests, const RunConfig& config);

// Runs with a copy of config: a test case can change the object of the caller.
int run_tests(std::span<const TestCase> tests, const RunConfig& config,
              Host& host, std::span<Reporter* const> reporters);

}  // namespace sueve::detail

#endif  // SUEVE_CORE_RUNNER_HPP
