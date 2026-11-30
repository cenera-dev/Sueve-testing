#include "core/sueve_core_ndebug.hpp"

#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "sueve/sueve_core_test_case.hpp"

namespace sueve::detail {

namespace {

using FullName = std::pair<std::string_view, std::string_view>;
using OwnedFullName = std::pair<std::string, std::string>;

// The base makes it transparent, so a lookup copies no name.
struct FullNameLess : std::less<> {
  bool operator()(const FullName& left, const FullName& right) const {
    return left < right;
  }
};

using NdebugOfNames = std::map<OwnedFullName, bool, FullNameLess>;

// Created at the first call, so that static initializers can record. Never
// destroyed, because a static object that is older than the records can run
// the tests in its destructor.
NdebugOfNames& ndebug_of_names() {
  static auto& records = *new NdebugOfNames;
  return records;
}

FullName full_name(const TestCase& test_case) {
  return {test_case.suite, test_case.name};
}

}  // namespace

void record_ndebug(const TestCase& test_case, bool has_ndebug) {
  ndebug_of_names().insert_or_assign(OwnedFullName(full_name(test_case)),
                                     has_ndebug);
}

std::optional<bool> recorded_ndebug(const TestCase& test_case) {
  const NdebugOfNames& records = ndebug_of_names();
  const auto found = records.find(full_name(test_case));
  return found == records.end() ? std::nullopt : std::optional(found->second);
}

}  // namespace sueve::detail
