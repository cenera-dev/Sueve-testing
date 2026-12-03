#ifndef SUEVE_CORE_REGISTRY_HPP
#define SUEVE_CORE_REGISTRY_HPP

#include <span>

#include "sueve/sueve_core_export.hpp"
#include "sueve/sueve_core_test_case.hpp"

namespace sueve {

SUEVE_API bool register_test(const TestCase& test_case);
SUEVE_API std::span<const TestCase> registered_tests();

namespace detail {

// For names made at run time: the registry keeps a copy of the suite and the
// name until the process ends.
SUEVE_API bool register_test_with_kept_names(const TestCase& test_case);

}  // namespace detail

}  // namespace sueve

#endif  // SUEVE_CORE_REGISTRY_HPP
