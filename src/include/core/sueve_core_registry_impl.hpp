#ifndef SUEVE_CORE_REGISTRY_IMPL_HPP
#define SUEVE_CORE_REGISTRY_IMPL_HPP

#include <vector>

#include "sueve/sueve_core_test_case.hpp"

namespace sueve::detail {

// Keep the definition out of line in sueve_core_registry.cpp: the library
// must own the only copy of the storage. The storage is created at the first
// call, so static initializers in any translation unit can register safely.
std::vector<TestCase>& test_registry();

}  // namespace sueve::detail

#endif  // SUEVE_CORE_REGISTRY_IMPL_HPP
