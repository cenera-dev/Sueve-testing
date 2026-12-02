#include <array>
#include <cstddef>
#include <span>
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
using sueve::detail::Filter;

constexpr TestCase case_of(std::string_view suite, std::string_view name) {
  return {.suite = suite, .name = name, .location = {}, .suite_hooks = {}};
}

constexpr TestCase CASE = case_of("Suite_1", "Name_2");

TEST(PropertyMessageTest, HasALineForEachArgument) {
  const PropertyResult result{
      .cases = 12,
      .shrinks = 34,
      .seed = 7,
      .counterexample = {{.name = "v", .text = "{ 1, 2 }"},
                         {.name = "argument 2", .text = "\"text\""}}};
  EXPECT_EQ(falsified_message(CASE, {}, result, 100),
            "Property falsified after 12 cases and 34 shrinks:\n"
            "  v = { 1, 2 }\n"
            "  argument 2 = \"text\"\n"
            "Reproduce: --filter=Suite_1.Name_2 --seed=7");
}

TEST(PropertyMessageTest, OneCaseAndOneShrinkAreNotPlural) {
  const PropertyResult result{
      .cases = 1, .shrinks = 1, .seed = 7, .counterexample = {}};
  EXPECT_EQ(falsified_message(CASE, {}, result, 100),
            "Property falsified after 1 case and 1 shrink:\n"
            "Reproduce: --filter=Suite_1.Name_2 --seed=7");
}

TEST(PropertyMessageTest, TheLinesOfAValueAfterTheFirstAreIndented) {
  const PropertyResult result{
      .cases = 1,
      .seed = 7,
      .counterexample = {{.name = "grid", .text = "row 0\nrow 1\r\nrow 2"},
                         {.name = "last", .text = "end\n"}}};
  EXPECT_EQ(falsified_message(CASE, {}, result, 100),
            "Property falsified after 1 case and 0 shrinks:\n"
            "  grid = row 0\n"
            "    row 1\r\n"
            "    row 2\n"
            "  last = end\n"
            "\n"
            "Reproduce: --filter=Suite_1.Name_2 --seed=7");
}

TEST(PropertyMessageTest, HasTheNumberOfCasesWhenItIsNotTheDefault) {
  const PropertyResult result{
      .cases = 2, .seed = 18446744073709551615U, .counterexample = {}};
  EXPECT_EQ(falsified_message(CASE, {}, result, 101),
            "Property falsified after 2 cases and 0 shrinks:\n"
            "Reproduce: --filter=Suite_1.Name_2 --seed=18446744073709551615 "
            "--property-cases=101");
}

std::string reproduce_line(const TestCase& property,
                           std::span<const TestCase> tests = {}) {
  const std::string text = falsified_message(property, tests, {}, 100);
  return text.substr(text.find("Reproduce: "));
}

std::string filter_of(const TestCase& property,
                      std::span<const TestCase> tests = {}) {
  const std::string line = reproduce_line(property, tests);
  const std::string start = "--filter=";
  const std::size_t position = line.find(start) + start.size();
  return line.substr(position, line.find_first_of("\" ", position) - position);
}

TEST(PropertyMessageTest, TheFilterHasNoCharacterWithAnotherMeaning) {
  EXPECT_EQ(filter_of(case_of("azAZ09_", "-*:?. $")), "azAZ09_.???????");
  EXPECT_EQ(filter_of(case_of("\xc3\xb6", "a")), "??.a");
}

TEST(PropertyMessageTest, DoubleQuotesKeepTheQuestionMarksFromTheShell) {
  EXPECT_EQ(reproduce_line(case_of("Caf\xc3\xa9", "Moves")),
            "Reproduce: \"--filter=Caf??.Moves\" --seed=0");
}

constexpr TestCase CAFE = case_of("Caf\xc3\xa9", "Moves");

TEST(PropertyMessageTest, TheFilterExcludesTheOtherTestCasesThatItSelects) {
  const std::array<TestCase, 4> tests{CAFE, case_of("CafXY", "Moves"),
                                      case_of("Caf", "Moves"),
                                      case_of("CafAB", "Moves$")};
  const std::string text = filter_of(CAFE, tests);
  EXPECT_EQ(text, "Caf??.Moves-CafXY.Moves");
  EXPECT_TRUE(Filter(text).selects(CAFE.suite, CAFE.name));
  EXPECT_FALSE(Filter(text).selects("CafXY", "Moves"));
}

TEST(PropertyMessageTest, ThePatternOfSeveralOtherTestCasesComesOnce) {
  const std::array<TestCase, 4> tests{CAFE, case_of("Caf-Y", "Moves"),
                                      case_of("Caf Y", "Moves"),
                                      case_of("CafXY", "Moves")};
  EXPECT_EQ(filter_of(CAFE, tests), "Caf??.Moves-Caf?Y.Moves:CafXY.Moves");
}

TEST(PropertyMessageTest, AnotherNameWithTheSamePatternCannotBeExcluded) {
  const std::array<TestCase, 2> tests{CAFE, case_of("Caf\xc3\xa8", "Moves")};
  EXPECT_EQ(filter_of(CAFE, tests), "Caf??.Moves");
}

TEST(PropertyMessageTest, TheFilterSelectsTheProperty) {
  for (const std::string_view name :
       {"Plain", "With-Dash", "With*Star:Colon", "\xc3\xb6$", "a.b"}) {
    const std::array<TestCase, 3> tests{
        case_of(name, name), case_of("XX", "XX"), case_of("Plai", "n")};
    const std::string text = filter_of(tests.front(), tests);
    EXPECT_TRUE(sueve::detail::is_valid_filter(text)) << text;
    EXPECT_TRUE(Filter(text).selects(name, name)) << text;
  }
}

}  // namespace
