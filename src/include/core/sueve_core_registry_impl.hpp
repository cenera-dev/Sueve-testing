#ifndef SUEVE_CORE_REGISTRY_IMPL_HPP
#define SUEVE_CORE_REGISTRY_IMPL_HPP

#include <list>
#include <vector>

#include "sueve/sueve_core_test_case.hpp"

namespace sueve::detail {

// Keep the definition out of line in sueve_core_registry.cpp: the library
// must own the only copy of the storage. The storage is created at the first
// call, so static initializers in any translation unit can register safely.
//
// The last block holds all test cases. A full block stays as it is, because
// results and earlier spans point into it, and a larger copy becomes the last
// block.
std::list<std::vector<TestCase>>& test_registry();

// True after the end of the storage, for example in an exit function that is
// older than it.
bool test_registry_destroyed();

}  // namespace sueve::detail

#endif  // SUEVE_CORE_REGISTRY_IMPL_HPP
