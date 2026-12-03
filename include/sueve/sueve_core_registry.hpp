#ifndef SUEVE_CORE_REGISTRY_HPP
#define SUEVE_CORE_REGISTRY_HPP

#include <span>
#include <string_view>
#include <vector>

#include "sueve/sueve_core_export.hpp"
#include "sueve/sueve_core_test_case.hpp"

namespace sueve {

SUEVE_API bool register_test(const TestCase& test_case);
SUEVE_API std::span<const TestCase> registered_tests();

namespace detail {

// For names made at run time: the registry keeps a copy of the suite and the
// name until the process ends.
SUEVE_API bool register_test_with_kept_names(const TestCase& test_case);

// Gives the address of each value. The values must stay valid until the process
// ends.
using ParamInstancesFn = std::vector<const void*> (*)();

struct ParamInstantiation {
  std::string_view prefix;
  std::string_view suite;
  const void* fixture_id = nullptr;
  ParamInstancesFn instances = nullptr;
};

// A parameterized test and an instantiation with the same suite and fixture
// give one test case for each value, in either order of registration.
SUEVE_API bool register_param_test(const TestCase& test_case);
// Calls instances() at once. An exception there ends the process, as any
// exception in a static initialization does.
SUEVE_API bool register_param_instantiation(
    const ParamInstantiation& instantiation) noexcept;

// Registers test_cases[index] with the suite `Suite/index`. An exception here
// ends the process, as any exception in a static initialization does.
SUEVE_API bool register_typed_test_cases(
    std::span<const TestCase> test_cases) noexcept;

}  // namespace detail

}  // namespace sueve

#endif  // SUEVE_CORE_REGISTRY_HPP
