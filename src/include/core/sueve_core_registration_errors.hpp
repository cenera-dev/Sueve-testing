#ifndef SUEVE_CORE_REGISTRATION_ERRORS_HPP
#define SUEVE_CORE_REGISTRATION_ERRORS_HPP

#include <span>
#include <string>
#include <vector>

#include "sueve/sueve_core_test_case.hpp"

namespace sueve::detail {

[[nodiscard]] std::vector<std::string> registration_errors(
    std::span<const TestCase> tests);

}  // namespace sueve::detail

#endif  // SUEVE_CORE_REGISTRATION_ERRORS_HPP
