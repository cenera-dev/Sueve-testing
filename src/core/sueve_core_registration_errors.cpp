#include "core/sueve_core_registration_errors.hpp"

#include <algorithm>
#include <iterator>
#include <map>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "core/sueve_core_param_registry.hpp"
#include "core/sueve_core_text.hpp"
#include "sueve/sueve_core_test_case.hpp"

namespace sueve::detail {

namespace {

void add_duplicate_name_errors(std::span<const TestCase> tests,
                               std::vector<std::string>& errors) {
  std::map<std::pair<std::string_view, std::string_view>, int> count_of_name;
  for (const TestCase& test_case : tests) {
    if (++count_of_name[{test_case.suite, test_case.name}] == 2) {
      errors.push_back("The test name '" +
                       full_name(test_case.suite, test_case.name) +
                       "' is registered more than once.");
    }
  }
}

void add_mixed_fixture_errors(std::span<const TestCase> tests,
                              std::vector<std::string>& errors) {
  std::map<std::string_view, const void*> fixture_of_suite;
  std::set<std::string_view> reported;
  for (const TestCase& test_case : tests) {
    const auto [entry, inserted] =
        fixture_of_suite.try_emplace(test_case.suite, test_case.fixture_id);
    if (!inserted && entry->second != test_case.fixture_id &&
        reported.insert(test_case.suite).second) {
      errors.push_back("The test suite '" + std::string(test_case.suite) +
                       "' uses more than one base class.");
    }
  }
}

void add_missing_run_errors(std::span<const TestCase> tests,
                            std::vector<std::string>& errors) {
  for (const TestCase& test_case : tests) {
    if (test_case.run == nullptr) {
      errors.push_back("The test '" +
                       full_name(test_case.suite, test_case.name) +
                       "' has no run function.");
    }
  }
}

}  // namespace

std::vector<std::string> registration_errors(std::span<const TestCase> tests) {
  std::vector<std::string> errors;
  add_duplicate_name_errors(tests, errors);
  add_mixed_fixture_errors(tests, errors);
  add_missing_run_errors(tests, errors);
  std::ranges::move(param_registry().errors(), std::back_inserter(errors));
  return errors;
}

}  // namespace sueve::detail
