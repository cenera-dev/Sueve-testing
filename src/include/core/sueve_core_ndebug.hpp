#ifndef SUEVE_CORE_NDEBUG_HPP
#define SUEVE_CORE_NDEBUG_HPP

#include <optional>

#include "sueve/sueve_core_test_case.hpp"

namespace sueve::detail {

// Keeps a copy of the names: the module that has them can be unloaded.
void record_ndebug(const TestCase& test_case, bool has_ndebug);

// Finds the test case by its names. Empty without a record.
std::optional<bool> recorded_ndebug(const TestCase& test_case);

}  // namespace sueve::detail

#endif  // SUEVE_CORE_NDEBUG_HPP
