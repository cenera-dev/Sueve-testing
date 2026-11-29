#include <string>
#include <string_view>

#include "core/sueve_core_filter.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

using sueve::detail::Filter;
using sueve::detail::is_valid_filter;

bool selects(std::string_view filter, std::string_view suite,
             std::string_view name) {
  return Filter(filter).selects(suite, name);
}

TEST(FilterTest, PositiveAndNegativePartsSelect) {
  const Filter filter("MathSuite.*-MathSuite.Normalize");
  EXPECT_TRUE(filter.selects("MathSuite", "Add"));
  EXPECT_FALSE(filter.selects("MathSuite", "Normalize"));
  EXPECT_FALSE(filter.selects("EcsSuite", "Add"));
}

TEST(FilterTest, NegativePartExcludesWithoutPositivePart) {
  const Filter filter("-*Slow*");
  EXPECT_FALSE(filter.selects("RenderSuite", "SlowPbr"));
  EXPECT_FALSE(filter.selects("SlowSuite", "Clear"));
  EXPECT_TRUE(filter.selects("RenderSuite", "Clear"));
}

TEST(FilterTest, EachPatternOfThePositiveListSelects) {
  const Filter filter("MathSuite.*:EcsSuite.Add*:RenderSuite.Clear");
  EXPECT_TRUE(filter.selects("MathSuite", "Add"));
  EXPECT_TRUE(filter.selects("EcsSuite", "AddEntity"));
  EXPECT_TRUE(filter.selects("RenderSuite", "Clear"));
  EXPECT_FALSE(filter.selects("EcsSuite", "Remove"));
}

TEST(FilterTest, EachPatternOfTheNegativeListExcludes) {
  const Filter filter("-MathSuite.*:EcsSuite.Add*:RenderSuite.Clear");
  EXPECT_FALSE(filter.selects("MathSuite", "Add"));
  EXPECT_FALSE(filter.selects("EcsSuite", "AddEntity"));
  EXPECT_FALSE(filter.selects("RenderSuite", "Clear"));
  EXPECT_TRUE(filter.selects("EcsSuite", "Remove"));
}

TEST(FilterTest, StarMatchesEachName) {
  EXPECT_TRUE(selects("*", "MathSuite", "Add"));
  EXPECT_TRUE(selects("*", "S", "T"));
}

TEST(FilterTest, StarMatchesZeroCharacters) {
  EXPECT_TRUE(selects("*MathSuite.Add", "MathSuite", "Add"));
  EXPECT_TRUE(selects("Math*Suite.Add", "MathSuite", "Add"));
  EXPECT_TRUE(selects("MathSuite.Add*", "MathSuite", "Add"));
  EXPECT_TRUE(selects("MathSuite.Add**", "MathSuite", "Add"));
}

TEST(FilterTest, StarMatchesMoreThanOneCharacter) {
  EXPECT_TRUE(selects("*Suite.Add", "MathSuite", "Add"));
  EXPECT_TRUE(selects("M*.Add", "MathSuite", "Add"));
  EXPECT_TRUE(selects("MathSuite.*", "MathSuite", "Add"));
  EXPECT_TRUE(selects("M*d", "MathSuite", "Add"));
}

TEST(FilterTest, StarTriesLaterPositions) {
  EXPECT_TRUE(selects("*ab", "Suite", "aab"));
  EXPECT_TRUE(selects("*a*b", "Suite", "a_ba_b"));
  EXPECT_TRUE(selects("*Suite*.*e*", "EcsSuite", "Remove"));
  EXPECT_FALSE(selects("*Suite*.*z*", "EcsSuite", "Remove"));
  EXPECT_FALSE(selects("*ab", "Suite", "aba"));
}

TEST(FilterTest, QuestionMarkMatchesOneCharacter) {
  EXPECT_TRUE(selects("Math?uite.Add", "MathSuite", "Add"));
  EXPECT_TRUE(selects("MathSuite?Add", "MathSuite", "Add"));
  EXPECT_TRUE(selects("?athSuite.Ad?", "MathSuite", "Add"));
  EXPECT_TRUE(selects("*.???", "MathSuite", "Add"));
}

TEST(FilterTest, QuestionMarkDoesNotMatchZeroOrTwoCharacters) {
  EXPECT_FALSE(selects("MathSuite.Add?", "MathSuite", "Add"));
  EXPECT_FALSE(selects("Math?Suite.Add", "MathSuite", "Add"));
  EXPECT_FALSE(selects("Mat?uite.Add", "MathSuite", "Add"));
  EXPECT_FALSE(selects("MathSuite.A?", "MathSuite", "Add"));
}

TEST(FilterTest, NegativePatternUsesStarAndQuestionMark) {
  const Filter filter("-Math?uite.A*");
  EXPECT_FALSE(filter.selects("MathSuite", "Add"));
  EXPECT_TRUE(filter.selects("MathSuite", "Clear"));
  EXPECT_TRUE(filter.selects("MathSSuite", "Add"));
}

TEST(FilterTest, PatternMatchesTheCompleteFullName) {
  EXPECT_TRUE(selects("MathSuite.Add", "MathSuite", "Add"));
  EXPECT_FALSE(selects("MathSuite.Add", "MathSuite", "AddVector"));
  EXPECT_FALSE(selects("MathSuite.Add", "MyMathSuite", "Add"));
  EXPECT_FALSE(selects("MathSuite.AddVector", "MathSuite", "Add"));
  EXPECT_FALSE(selects("MathSuite.Add*x", "MathSuite", "Add"));
  EXPECT_TRUE(selects("-MathSuite.Add*x", "MathSuite", "Add"));
}

TEST(FilterTest, PatternNeedsSuiteAndName) {
  EXPECT_FALSE(selects("MathSuite", "MathSuite", "Add"));
  EXPECT_FALSE(selects("Add", "MathSuite", "Add"));
  EXPECT_FALSE(selects("MathSuiteAdd", "MathSuite", "Add"));
  EXPECT_FALSE(selects("MathSuite.*", "MathSuiteX", "Add"));
}

TEST(FilterTest, PatternIsCaseSensitive) {
  EXPECT_FALSE(selects("mathsuite.add", "MathSuite", "Add"));
}

TEST(FilterTest, EmptyPositivePatternHasNoEffect) {
  EXPECT_TRUE(selects("EcsSuite.*:", "EcsSuite", "Remove"));
  EXPECT_FALSE(selects("EcsSuite.*:", "MathSuite", "Add"));
  EXPECT_TRUE(selects(":EcsSuite.*", "EcsSuite", "Remove"));
  EXPECT_FALSE(selects(":EcsSuite.*", "MathSuite", "Add"));
  EXPECT_TRUE(selects("A.*::EcsSuite.*", "EcsSuite", "Remove"));
  EXPECT_FALSE(selects("A.*::EcsSuite.*", "MathSuite", "Add"));
}

TEST(FilterTest, EmptyNegativePatternHasNoEffect) {
  EXPECT_FALSE(selects("-EcsSuite.*:", "EcsSuite", "Remove"));
  EXPECT_TRUE(selects("-EcsSuite.*:", "MathSuite", "Add"));
  EXPECT_FALSE(selects("-:EcsSuite.*", "EcsSuite", "Remove"));
  EXPECT_TRUE(selects("-:EcsSuite.*", "MathSuite", "Add"));
  EXPECT_FALSE(selects("-A.*::EcsSuite.*", "EcsSuite", "Remove"));
  EXPECT_TRUE(selects("-A.*::EcsSuite.*", "MathSuite", "Add"));
}

TEST(FilterTest, PositivePartWithoutPatternSelectsAll) {
  EXPECT_TRUE(selects("", "EcsSuite", "Remove"));
  EXPECT_TRUE(selects(":", "EcsSuite", "Remove"));
  EXPECT_TRUE(selects("::", "EcsSuite", "Remove"));
  EXPECT_TRUE(selects(":-MathSuite.*", "EcsSuite", "Remove"));
  EXPECT_FALSE(selects(":-MathSuite.*", "MathSuite", "Add"));
}

TEST(FilterTest, NegativePartWithoutPatternExcludesNothing) {
  EXPECT_TRUE(selects("-", "EcsSuite", "Remove"));
  EXPECT_TRUE(selects("-:", "EcsSuite", "Remove"));
  EXPECT_TRUE(selects("EcsSuite.*-", "EcsSuite", "Remove"));
  EXPECT_FALSE(selects("EcsSuite.*-", "MathSuite", "Add"));
}

TEST(FilterTest, FilterKeepsItsOwnText) {
  std::string text = "MathSuite.*-MathSuite.Normalize";
  const Filter filter(text);
  text.assign(text.size(), 'x');
  EXPECT_TRUE(filter.selects("MathSuite", "Add"));
  EXPECT_FALSE(filter.selects("MathSuite", "Normalize"));
}

TEST(FilterTest, AtMostOneMinusIsValid) {
  EXPECT_TRUE(is_valid_filter(""));
  EXPECT_TRUE(is_valid_filter("*"));
  EXPECT_TRUE(is_valid_filter("-"));
  EXPECT_TRUE(is_valid_filter("-b"));
  EXPECT_TRUE(is_valid_filter("a-"));
  EXPECT_TRUE(is_valid_filter("a:c-b:d"));
}

TEST(FilterTest, MoreThanOneMinusIsInvalid) {
  EXPECT_FALSE(is_valid_filter("--"));
  EXPECT_FALSE(is_valid_filter("a-b-c"));
  EXPECT_FALSE(is_valid_filter("-a:-b"));
  EXPECT_FALSE(is_valid_filter("a-b-c-d"));
  EXPECT_FALSE(is_valid_filter("a-b-"));
  EXPECT_FALSE(is_valid_filter("-a-"));
}

}  // namespace
