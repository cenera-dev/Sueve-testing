#include "core/sueve_core_ndebug.hpp"

#include <map>
#include <optional>
#include <string_view>
#include <utility>

#include "sueve/sueve_core_test_case.hpp"

namespace sueve::detail {

namespace {

using FullName = std::pair<std::string_view, std::string_view>;

// Created at the first call, so that static initializers can record.
std::map<FullName, bool>& ndebug_of_names() {
  static std::map<FullName, bool> records;
  return records;
}

FullName full_name(const TestCase& test_case) {
  return {test_case.suite, test_case.name};
}

}  // namespace

void record_ndebug(const TestCase& test_case, bool has_ndebug) {
  ndebug_of_names().insert_or_assign(full_name(test_case), has_ndebug);
}

std::optional<bool> recorded_ndebug(const TestCase& test_case) {
  const std::map<FullName, bool>& records = ndebug_of_names();
  const auto found = records.find(full_name(test_case));
  return found == records.end() ? std::nullopt : std::optional(found->second);
}

}  // namespace sueve::detail
