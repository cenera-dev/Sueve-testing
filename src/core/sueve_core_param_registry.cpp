#include "core/sueve_core_param_registry.hpp"

#include <algorithm>
#include <cstddef>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "sueve/sueve_core_registry.hpp"
#include "sueve/sueve_core_test_case.hpp"

namespace sueve::detail {

namespace {

template <typename AnyInstantiation>
bool belong_together(const TestCase& test_case,
                     const AnyInstantiation& instantiation) {
  return test_case.suite == instantiation.suite &&
         test_case.fixture_id == instantiation.fixture_id;
}

std::string instantiation_name(std::string_view prefix,
                               std::string_view suite) {
  return std::string(prefix).append("/").append(suite);
}

std::string indexed_name(std::string_view name, std::size_t index) {
  return std::string(name).append("/").append(std::to_string(index));
}

template <typename AnyInstantiation>
void register_instances(const TestCase& test_case,
                        const AnyInstantiation& instantiation) {
  const std::string suite =
      instantiation_name(instantiation.prefix, instantiation.suite);
  for (std::size_t index = 0; index < instantiation.instances.size(); ++index) {
    const std::string name = indexed_name(test_case.name, index);
    TestCase instance = test_case;
    instance.suite = suite;
    instance.name = name;
    instance.instance = instantiation.instances[index];
    register_test_with_kept_names(instance);
  }
}

}  // namespace

void ParamRegistry::add_test(const TestCase& test_case) {
  _tests.push_back(test_case);
  for (const Instantiation& instantiation : _instantiations) {
    if (belong_together(test_case, instantiation)) {
      register_instances(test_case, instantiation);
    }
  }
}

void ParamRegistry::add_instantiation(const ParamInstantiation& instantiation) {
  const Instantiation& added = _instantiations.emplace_back(
      instantiation.prefix, instantiation.suite, instantiation.fixture_id,
      instantiation.instances());
  for (const TestCase& test_case : _tests) {
    if (belong_together(test_case, added)) {
      register_instances(test_case, added);
    }
  }
}

bool ParamRegistry::is_instantiated(const TestCase& test_case) const {
  return std::ranges::any_of(_instantiations,
                             [&test_case](const Instantiation& instantiation) {
                               return belong_together(test_case, instantiation);
                             });
}

bool ParamRegistry::has_test(const Instantiation& instantiation) const {
  return std::ranges::any_of(_tests, [&instantiation](const TestCase& test) {
    return belong_together(test, instantiation);
  });
}

std::vector<std::string> ParamRegistry::errors() const {
  std::vector<std::string> errors;
  std::set<std::pair<std::string_view, const void*>> reported;
  for (const TestCase& test_case : _tests) {
    if (!is_instantiated(test_case) &&
        reported.emplace(test_case.suite, test_case.fixture_id).second) {
      errors.push_back("The parameterized test suite '" +
                       std::string(test_case.suite) +
                       "' has no INSTANTIATE_TEST_SUITE_P.");
    }
  }
  for (const Instantiation& instantiation : _instantiations) {
    const std::string name =
        instantiation_name(instantiation.prefix, instantiation.suite);
    if (!has_test(instantiation)) {
      errors.push_back("The instantiation '" + name + "' has no TEST_P.");
    } else if (instantiation.instances.empty()) {
      errors.push_back("The instantiation '" + name + "' has no values.");
    }
  }
  return errors;
}

ParamRegistry& param_registry() {
  static auto& registry = *new ParamRegistry;
  return registry;
}

void register_typed_instances(std::span<const TestCase> test_cases) {
  for (std::size_t index = 0; index < test_cases.size(); ++index) {
    const std::string suite = indexed_name(test_cases[index].suite, index);
    TestCase instance = test_cases[index];
    instance.suite = suite;
    register_test_with_kept_names(instance);
  }
}

}  // namespace sueve::detail
