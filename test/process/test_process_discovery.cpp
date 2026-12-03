#include <array>
#include <cstdlib>
#include <source_location>
#include <span>
#include <string_view>

#include "sueve/sueve_core_entry.hpp"
#include "sueve/sueve_core_registry.hpp"
#include "sueve/sueve_unit.hpp"

TEST(Discovery, Passes) { EXPECT_EQ(1, 1); }

TEST(Discovery, Skips) { SKIP("no device"); }

namespace {

void passes() { EXPECT_EQ(2, 2); }

// Each name has a character with a meaning in a filter, in a CTest file or in
// a command line. "Star*" also selects "StarX" with a '?' in place of the '*'.
constexpr std::array<std::string_view, 11> SPECIAL_NAMES{
    "With space",  "With;semicolon", "With[bracket", "With#hash",
    "With\"quote", "With$dollar",    "With\\slash",  "With%percent",
    "Dash-colon:", "Star*",          "StarX",
};

void register_special_names() {
  for (const std::string_view name : SPECIAL_NAMES) {
    sueve::register_test({.suite = "Special",
                          .name = name,
                          .location = std::source_location::current(),
                          .run = passes,
                          .suite_hooks = {}});
  }
  sueve::register_test({.suite = "Dotted.Suite",
                        .name = "Case",
                        .location = std::source_location::current(),
                        .run = passes,
                        .suite_hooks = {}});
}

}  // namespace

// The argument ends the process in the list, as a crash does.
int main(int argc, char** argv) {
  for (const char* argument : std::span(argv, argc)) {
    if (std::string_view{argument} == "--end-in-list") {
      constexpr int exit_code = 99;
      std::_Exit(exit_code);
    }
  }
  register_special_names();
  sueve::init(argc, argv);
  return sueve::run_all();
}
