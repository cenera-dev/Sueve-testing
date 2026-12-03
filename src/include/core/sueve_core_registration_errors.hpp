#ifndef SUEVE_CORE_REGISTRATION_ERRORS_HPP
#define SUEVE_CORE_REGISTRATION_ERRORS_HPP

#include <span>
#include <string>
#include <vector>

#include "sueve/sueve_core_test_case.hpp"

namespace sueve::detail {

// The errors of the tests, then the errors of param_registry().
[[nodiscard]] std::vector<std::string> registration_errors(
    std::span<const TestCase> tests);

}  // namespace sueve::detail

#endif  // SUEVE_CORE_REGISTRATION_ERRORS_HPP
