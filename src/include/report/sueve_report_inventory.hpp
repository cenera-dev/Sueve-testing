#ifndef SUEVE_REPORT_INVENTORY_HPP
#define SUEVE_REPORT_INVENTORY_HPP

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "report/sueve_report_results_reader.hpp"

namespace sueve::detail {

enum class InventoryChangeKind : std::uint8_t {
  REMOVED,
  NEW_SKIP,
  FEWER_CHECKS
};

// The checks do not include SUEVE_SUCCEED(): it checks nothing.
struct InventoryChange {
  InventoryChangeKind kind = InventoryChangeKind::REMOVED;
  std::string suite;
  std::string name;
  std::size_t base_checks = 0;
  std::size_t checks = 0;
};

// Two test cases with one name are matched in the order of the files. Only a
// test case that passed in both files can have fewer checks.
[[nodiscard]] std::vector<InventoryChange> compare_inventories(
    const RecordedInventory& base, const RecordedInventory& change);

[[nodiscard]] std::string inventory_change_text(const InventoryChange& change);

// A base that cannot be compared is not a fault of the change: it can come
// from an older format, or from a run with another filter.
enum class InventoryDiffErrorKind : std::uint8_t { UNUSABLE_BASE, BAD_CHANGE };

struct InventoryDiffError {
  InventoryDiffErrorKind kind = InventoryDiffErrorKind::BAD_CHANGE;
  std::string text;
};

using InventoryDiff =
    std::variant<std::vector<InventoryChange>, InventoryDiffError>;

// Both texts are results files. Runs with different filters cannot be compared.
[[nodiscard]] InventoryDiff diff_inventories(std::string_view base_text,
                                             std::string_view change_text);

}  // namespace sueve::detail

#endif  // SUEVE_REPORT_INVENTORY_HPP
