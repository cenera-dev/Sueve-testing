#ifndef SUEVE_CORE_RUNNER_HPP
#define SUEVE_CORE_RUNNER_HPP

#include <span>

#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_core_run_config.hpp"
#include "sueve/sueve_core_test_case.hpp"
#include "sueve/sueve_host.hpp"

namespace sueve::detail {

int run_tests(std::span<const TestCase> tests, const RunConfig& config,
              Host& host, std::span<Reporter* const> reporters);

}  // namespace sueve::detail

#endif  // SUEVE_CORE_RUNNER_HPP
