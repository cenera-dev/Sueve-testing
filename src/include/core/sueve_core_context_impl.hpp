#ifndef SUEVE_CORE_CONTEXT_IMPL_HPP
#define SUEVE_CORE_CONTEXT_IMPL_HPP

#include <span>

#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_core_test_case.hpp"

namespace sueve::detail {

// The context keeps test_case and reporters until end_test_case(), so both
// must outlive the test case.
void begin_test_case(const TestCase& test_case,
                     std::span<Reporter* const> reporters);
bool is_skipped();
TestResult end_test_case();

std::span<const Failure> run_level_failures();
void clear_run_level_failures();

}  // namespace sueve::detail

#endif  // SUEVE_CORE_CONTEXT_IMPL_HPP
