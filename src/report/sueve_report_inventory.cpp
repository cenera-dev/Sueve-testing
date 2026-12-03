#include "report/sueve_report_inventory.hpp"

#include <algorithm>
#include <cstddef>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "report/sueve_report_results_reader.hpp"
#include "sueve/sueve_core_events.hpp"

namespace sueve::detail {

namespace {

using TestKey = std::pair<std::string_view, std::string_view>;
using TestsByName = std::multimap<TestKey, const RecordedTest*>;

TestKey key_of(const RecordedTest& test) { return {test.suite, test.name}; }

// A multimap keeps equal keys in the order of insertion.
TestsByName tests_by_name(const RecordedInventory& inventory) {
  TestsByName tests;
  for (const RecordedTest& test : inventory.tests) {
    tests.emplace(key_of(test), &test);
  }
  return tests;
}

const RecordedTest* take_match(TestsByName& tests, const RecordedTest& base) {
  const auto found = tests.lower_bound(key_of(base));
  if (found == tests.end() || found->first != key_of(base)) {
    return nullptr;
  }
  const RecordedTest* const match = found->second;
  tests.erase(found);
  return match;
}

std::size_t real_checks(const RecordedTest& test) {
  return test.checks - std::min(test.succeeds, test.checks);
}

bool has_fewer_checks(const RecordedTest& base, const RecordedTest& now) {
  return base.status == TestStatus::PASSED &&
         now.status == TestStatus::PASSED &&
         real_checks(now) < real_checks(base);
}

std::optional<InventoryChangeKind> change_kind(const RecordedTest& base,
                                               const RecordedTest* now) {
  if (now == nullptr) {
    return InventoryChangeKind::REMOVED;
  }
  if (now->status == TestStatus::SKIPPED &&
      base.status != TestStatus::SKIPPED) {
    return InventoryChangeKind::NEW_SKIP;
  }
  if (has_fewer_checks(base, *now)) {
    return InventoryChangeKind::FEWER_CHECKS;
  }
  return std::nullopt;
}

std::string error_text(std::string_view file, const ResultsError& error) {
  const std::string start = "the " + std::string{file} + " results file ";
  switch (error.kind) {
    case ResultsErrorKind::INVALID_JSON:
      return start + "is not valid JSON at byte " +
             std::to_string(error.json.has_value() ? error.json->offset : 0);
    case ResultsErrorKind::OTHER_SCHEMA:
      return start + "does not have the schema sueve-results/1";
    case ResultsErrorKind::INCOMPLETE:
      return start + "is incomplete: its run did not end";
    case ResultsErrorKind::DAMAGED:
      break;
  }
  return start + "is damaged";
}

}  // namespace

std::vector<InventoryChange> compare_inventories(
    const RecordedInventory& base, const RecordedInventory& change) {
  TestsByName remaining = tests_by_name(change);
  std::vector<InventoryChange> changes;
  for (const RecordedTest& test : base.tests) {
    const RecordedTest* const now = take_match(remaining, test);
    const std::optional<InventoryChangeKind> kind = change_kind(test, now);
    if (kind.has_value()) {
      changes.push_back(
          InventoryChange{.kind = *kind,
                          .suite = test.suite,
                          .name = test.name,
                          .base_checks = real_checks(test),
                          .checks = now == nullptr ? 0 : real_checks(*now)});
    }
  }
  return changes;
}

std::string inventory_change_text(const InventoryChange& change) {
  const std::string name = change.suite + "." + change.name;
  switch (change.kind) {
    case InventoryChangeKind::REMOVED:
      return "removed: " + name;
    case InventoryChangeKind::NEW_SKIP:
      return "new skip: " + name;
    case InventoryChangeKind::FEWER_CHECKS:
      break;
  }
  return "fewer checks: " + name + ": " + std::to_string(change.base_checks) +
         " before, " + std::to_string(change.checks) + " now";
}

InventoryDiff diff_inventories(std::string_view base_text,
                               std::string_view change_text) {
  const InventoryReading change = read_inventory(change_text);
  const auto* const change_inventory = std::get_if<RecordedInventory>(&change);
  if (change_inventory == nullptr) {
    return InventoryDiffError{
        .kind = InventoryDiffErrorKind::BAD_CHANGE,
        .text = error_text("changed", *std::get_if<ResultsError>(&change))};
  }
  const InventoryReading base = read_inventory(base_text);
  const auto* const base_inventory = std::get_if<RecordedInventory>(&base);
  if (base_inventory == nullptr) {
    return InventoryDiffError{
        .kind = InventoryDiffErrorKind::UNUSABLE_BASE,
        .text = error_text("base", *std::get_if<ResultsError>(&base))};
  }
  if (base_inventory->filter != change_inventory->filter) {
    return InventoryDiffError{.kind = InventoryDiffErrorKind::UNUSABLE_BASE,
                              .text = "the runs have different filters: '" +
                                      base_inventory->filter + "' and '" +
                                      change_inventory->filter + "'"};
  }
  return compare_inventories(*base_inventory, *change_inventory);
}

}  // namespace sueve::detail
