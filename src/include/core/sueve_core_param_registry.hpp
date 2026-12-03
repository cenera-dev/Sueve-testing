#ifndef SUEVE_CORE_PARAM_REGISTRY_HPP
#define SUEVE_CORE_PARAM_REGISTRY_HPP

#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "sueve/sueve_core_registry.hpp"
#include "sueve/sueve_core_test_case.hpp"

namespace sueve::detail {

// Each add registers the new test cases at once, with
// register_test_with_kept_names(): the suite `Prefix/Suite`, the name
// `Name/index`.
class ParamRegistry {
 public:
  void add_test(const TestCase& test_case);
  void add_instantiation(const ParamInstantiation& instantiation);

  // A suite without an instantiation, an instantiation without a test, and an
  // instantiation without values.
  [[nodiscard]] std::vector<std::string> errors() const;

 private:
  struct Instantiation {
    std::string_view prefix;
    std::string_view suite;
    const void* fixture_id = nullptr;
    std::vector<const void*> instances;
  };

  [[nodiscard]] bool is_instantiated(const TestCase& test_case) const;
  [[nodiscard]] bool has_test(const Instantiation& instantiation) const;

  std::vector<TestCase> _tests;
  std::vector<Instantiation> _instantiations;
};

// Never destroyed, because a run from an exit function can read it.
ParamRegistry& param_registry();

// Registers test_cases[index] with the suite `Suite/index`, for the types of a
// typed test.
void register_typed_instances(std::span<const TestCase> test_cases);

}  // namespace sueve::detail

#endif  // SUEVE_CORE_PARAM_REGISTRY_HPP
