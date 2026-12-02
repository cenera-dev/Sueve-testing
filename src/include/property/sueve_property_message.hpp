#ifndef SUEVE_PROPERTY_MESSAGE_HPP
#define SUEVE_PROPERTY_MESSAGE_HPP

#include <span>
#include <string>

#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_core_test_case.hpp"

namespace sueve::detail {

// The counterexample, and the flags that give it again. The filter selects
// the property and no other test case of `tests`, where that is possible.
std::string falsified_message(const TestCase& property,
                              std::span<const TestCase> tests,
                              const PropertyResult& result, int property_cases);

}  // namespace sueve::detail

#endif  // SUEVE_PROPERTY_MESSAGE_HPP
