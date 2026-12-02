#include <cstddef>
#include <string>
#include <string_view>

#include "core/sueve_core_filter.hpp"
#include "property/sueve_property_message.hpp"
#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_core_test_case.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

using sueve::PropertyResult;
using sueve::TestCase;
using sueve::detail::falsified_message;

constexpr TestCase CASE{.suite = "Suite_1", .name = "Name_2"};

TEST(PropertyMessageTest, HasALineForEachArgument) {
  const PropertyResult result{
      .cases = 12,
      .shrinks = 34,
      .seed = 7,
      .counterexample = {{.name = "v", .text = "{ 1, 2 }"},
                         {.name = "argument 2", .text = "\"text\""}}};
  EXPECT_EQ(falsified_message(CASE, result, 100),
            "Property falsified after 12 cases and 34 shrinks:\n"
            "  v = { 1, 2 }\n"
            "  argument 2 = \"text\"\n"
            "Reproduce: --filter=Suite_1.Name_2 --seed=7");
}

TEST(PropertyMessageTest, OneCaseAndOneShrinkAreNotPlural) {
  const PropertyResult result{.cases = 1, .shrinks = 1, .seed = 7};
  EXPECT_EQ(falsified_message(CASE, result, 100),
            "Property falsified after 1 case and 1 shrink:\n"
            "Reproduce: --filter=Suite_1.Name_2 --seed=7");
}

TEST(PropertyMessageTest, TheLinesOfAValueAfterTheFirstAreIndented) {
  const PropertyResult result{
      .cases = 1,
      .seed = 7,
      .counterexample = {{.name = "grid", .text = "row 0\nrow 1\r\nrow 2"},
                         {.name = "last", .text = "end\n"}}};
  EXPECT_EQ(falsified_message(CASE, result, 100),
            "Property falsified after 1 case and 0 shrinks:\n"
            "  grid = row 0\n"
            "    row 1\r\n"
            "    row 2\n"
            "  last = end\n"
            "\n"
            "Reproduce: --filter=Suite_1.Name_2 --seed=7");
}

TEST(PropertyMessageTest, HasTheNumberOfCasesWhenItIsNotTheDefault) {
  const PropertyResult result{.cases = 2, .seed = 18446744073709551615U};
  EXPECT_EQ(falsified_message(CASE, result, 101),
            "Property falsified after 2 cases and 0 shrinks:\n"
            "Reproduce: --filter=Suite_1.Name_2 --seed=18446744073709551615 "
            "--property-cases=101");
}

std::string filter_of(const TestCase& property) {
  const std::string text = falsified_message(property, {}, 100);
  const std::string start = "Reproduce: --filter=";
  const std::size_t position = text.find(start) + start.size();
  return text.substr(position, text.find(" --seed") - position);
}

TEST(PropertyMessageTest, TheFilterHasNoCharacterWithAnotherMeaning) {
  EXPECT_EQ(filter_of({.suite = "azAZ09_", .name = "-*:?. $"}),
            "azAZ09_.???????");
  EXPECT_EQ(filter_of({.suite = "\xc3\xb6", .name = "a"}), "??.a");
}

TEST(PropertyMessageTest, TheFilterSelectsTheProperty) {
  for (const std::string_view name :
       {"Plain", "With-Dash", "With*Star:Colon", "\xc3\xb6$", "a.b"}) {
    const TestCase property{.suite = name, .name = name};
    const std::string text = filter_of(property);
    EXPECT_TRUE(sueve::detail::is_valid_filter(text)) << text;
    EXPECT_TRUE(sueve::detail::Filter(text).selects(name, name)) << text;
  }
}

}  // namespace
