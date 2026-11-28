#ifndef SUEVE_CORE_CONTEXT_IMPL_HPP
#define SUEVE_CORE_CONTEXT_IMPL_HPP

#include <source_location>
#include <span>

#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_core_test_case.hpp"

namespace sueve::detail {

struct TestOutcome {
  TestResult result;
  std::source_location skip_location;
};

// The context keeps test_case and reporters until end_test_case(), so both
// must outlive the test case.
void begin_test_case(const TestCase& test_case,
                     std::span<Reporter* const> reporters);
bool is_skipped();
TestOutcome end_test_case();

std::span<const Failure> run_level_failures();
void clear_run_level_failures();

}  // namespace sueve::detail

#endif  // SUEVE_CORE_CONTEXT_IMPL_HPP
