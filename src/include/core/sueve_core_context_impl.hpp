#ifndef SUEVE_CORE_CONTEXT_IMPL_HPP
#define SUEVE_CORE_CONTEXT_IMPL_HPP

#include <span>
#include <vector>

#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_core_test_case.hpp"

namespace sueve::detail {

// The context keeps test_case and reporters until end_test_case(), so both
// must outlive the test case.
void begin_test_case(const TestCase& test_case,
                     std::span<Reporter* const> reporters);
bool is_skipped();
TestResult end_test_case();

// Between these calls, a failure outside a test case belongs to the suite
// scope, not to the run-level list, and goes to on_run_level_failure at once.
void begin_suite_scope(std::span<Reporter* const> reporters);
std::vector<Failure> end_suite_scope();

// Removes the run-level failures, also those that a reporter causes during the
// call: the failure that the reporter handles already fails the run.
bool send_run_level_failures(std::span<Reporter* const> reporters);

}  // namespace sueve::detail

#endif  // SUEVE_CORE_CONTEXT_IMPL_HPP
