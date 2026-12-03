#include <cstddef>
#include <cstdio>
#include <fstream>
#include <ios>
#include <iterator>
#include <optional>
#include <span>
#include <string>
#include <variant>
#include <vector>

#include "core/sueve_core_config.hpp"
#include "report/sueve_report_inventory.hpp"

#ifdef SUEVE_HAS_EXCEPTIONS
#include <exception>
#endif

namespace {

using sueve::detail::diff_inventories;
using sueve::detail::InventoryChange;
using sueve::detail::InventoryDiff;
using sueve::detail::InventoryDiffError;
using sueve::detail::InventoryDiffErrorKind;

constexpr int EXIT_NO_CHANGE = 0;
constexpr int EXIT_CHANGES = 1;
constexpr int EXIT_ERROR = 2;
constexpr int EXIT_UNUSABLE_BASE = 3;
constexpr std::size_t ARGUMENT_COUNT = 3;

std::optional<std::string> read_file(const char* path) {
  std::ifstream file{path, std::ios::binary};
  if (!file) {
    return std::nullopt;
  }
  std::string text{std::istreambuf_iterator<char>{file},
                   std::istreambuf_iterator<char>{}};
  if (file.bad()) {
    return std::nullopt;
  }
  return text;
}

void print_error(const char* text) {
  std::fprintf(stderr, "sueve_inventory_diff: %s\n", text);
}

int fail(const std::string& text) {
  print_error(text.c_str());
  return EXIT_ERROR;
}

int report(const std::vector<InventoryChange>& changes) {
  for (const InventoryChange& change : changes) {
    std::printf("%s\n", sueve::detail::inventory_change_text(change).c_str());
  }
  return changes.empty() ? EXIT_NO_CHANGE : EXIT_CHANGES;
}

int run(std::span<char*> arguments) {
  if (arguments.size() != ARGUMENT_COUNT) {
    return fail("usage: sueve_inventory_diff <base results> <changed results>");
  }
  const std::optional<std::string> change = read_file(arguments[2]);
  if (!change.has_value()) {
    return fail(std::string{"cannot read "} + arguments[2]);
  }
  const std::optional<std::string> base = read_file(arguments[1]);
  if (!base.has_value()) {
    print_error((std::string{"cannot read "} + arguments[1]).c_str());
    return EXIT_UNUSABLE_BASE;
  }
  const InventoryDiff diff = diff_inventories(*base, *change);
  if (const auto* const error = std::get_if<InventoryDiffError>(&diff)) {
    print_error(error->text.c_str());
    return error->kind == InventoryDiffErrorKind::UNUSABLE_BASE
               ? EXIT_UNUSABLE_BASE
               : EXIT_ERROR;
  }
  return report(*std::get_if<std::vector<InventoryChange>>(&diff));
}

}  // namespace

int main(int argc, char** argv) {
  const std::span<char*> arguments{argv, static_cast<std::size_t>(argc)};
#ifdef SUEVE_HAS_EXCEPTIONS
  try {
    return run(arguments);
  } catch (const std::exception& error) {
    print_error(error.what());
  } catch (...) {
    print_error("unknown exception");
  }
  return EXIT_ERROR;
#else
  return run(arguments);
#endif
}
