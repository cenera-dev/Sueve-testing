#ifndef SUEVE_PROPERTY_MESSAGE_HPP
#define SUEVE_PROPERTY_MESSAGE_HPP

#include <string>

#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_core_test_case.hpp"

namespace sueve::detail {

// The counterexample, and the flags that give it again.
std::string falsified_message(const TestCase& property,
                              const PropertyResult& result, int property_cases);

}  // namespace sueve::detail

#endif  // SUEVE_PROPERTY_MESSAGE_HPP
