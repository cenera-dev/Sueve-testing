#ifndef SUEVE_CORE_REGISTRY_HPP
#define SUEVE_CORE_REGISTRY_HPP

#include <span>

#include "sueve/sueve_core_export.hpp"
#include "sueve/sueve_core_test_case.hpp"

namespace sueve {

SUEVE_API bool register_test(const TestCase& test_case);
SUEVE_API std::span<const TestCase> registered_tests();

}  // namespace sueve

#endif  // SUEVE_CORE_REGISTRY_HPP
