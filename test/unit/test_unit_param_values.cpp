#include <cstdint>
#include <list>
#include <string>
#include <tuple>
#include <vector>

#include "sueve/sueve_unit.hpp"

namespace {

using sueve::detail::value_list_of;

using IntAndBool =
    decltype(sueve::combine(sueve::values(1), sueve::booleans()));

static_assert(value_list_of<decltype(sueve::values(1, 2)), double>);
static_assert(!value_list_of<decltype(sueve::values("text")), int>);
static_assert(value_list_of<decltype(sueve::values("text")), std::string>);
static_assert(value_list_of<decltype(sueve::booleans()), int>);
static_assert(!value_list_of<decltype(sueve::range(1, 3)), std::string>);
static_assert(value_list_of<IntAndBool, std::tuple<std::int64_t, bool>>);
static_assert(!value_list_of<IntAndBool, std::tuple<std::int64_t>>);
static_assert(!value_list_of<IntAndBool, int>);
static_assert(!value_list_of<decltype(sueve::combine(sueve::values("text"),
                                                     sueve::booleans())),
                             std::tuple<int, bool>>);

TEST(ParamValueListTest, ValuesConvertsEachValueToTheParameterType) {
  EXPECT_EQ(sueve::values(1, 2.5F, 'a').values_as<double>(),
            (std::vector<double>{1.0, 2.5, 97.0}));
  EXPECT_EQ(sueve::values("a", std::string("b")).values_as<std::string>(),
            (std::vector<std::string>{"a", "b"}));
}

TEST(ParamValueListTest, ValuesInReadsEachKindOfRange) {
  EXPECT_EQ(sueve::values_in(std::vector<int>{3, 4}).values_as<int>(),
            (std::vector<int>{3, 4}));
  const std::list<int> list{5, 6};
  EXPECT_EQ(sueve::values_in(list).values_as<std::int64_t>(),
            (std::vector<std::int64_t>{5, 6}));
  EXPECT_EQ(sueve::values_in(list.begin(), list.end()).values_as<int>(),
            (std::vector<int>{5, 6}));
  EXPECT_TRUE(sueve::values_in(std::vector<int>{}).values_as<int>().empty());
}

TEST(ParamValueListTest, RangeWithoutAStepCountsByOne) {
  EXPECT_EQ(sueve::range(3, 6).values_as<int>(), (std::vector<int>{3, 4, 5}));
}

TEST(ParamValueListTest, RangeWithoutValuesBelowTheEndIsEmpty) {
  EXPECT_TRUE(sueve::range(5, 5).values_as<int>().empty());
  EXPECT_TRUE(sueve::range(6, 3).values_as<int>().empty());
}

TEST(ParamValueListTest, RangeWithAStepThatDoesNotGrowTheValueIsEmpty) {
  EXPECT_TRUE(sueve::range(0, 10, 0).values_as<int>().empty());
  EXPECT_TRUE(sueve::range(0, 10, -1).values_as<int>().empty());
  constexpr double first_without_a_next = 9007199254740992.0;
  EXPECT_TRUE(
      sueve::range(first_without_a_next, first_without_a_next + 4.0, 1.0)
          .values_as<double>()
          .empty());
}

TEST(ParamValueListTest, BooleansGivesFalseThenTrue) {
  EXPECT_EQ(sueve::booleans().values_as<bool>(),
            (std::vector<bool>{false, true}));
}

TEST(ParamValueListTest, CombineGivesEachCombinationLikeNestedLoops) {
  using Triple = std::tuple<int, bool, char>;
  EXPECT_EQ(
      sueve::combine(sueve::values(1, 2), sueve::booleans(), sueve::values('x'))
          .values_as<Triple>(),
      (std::vector<Triple>{
          {1, false, 'x'}, {1, true, 'x'}, {2, false, 'x'}, {2, true, 'x'}}));
}

TEST(ParamValueListTest, CombineWithAnEmptyValueListIsEmpty) {
  using Pair = std::tuple<int, int>;
  EXPECT_TRUE(sueve::combine(sueve::values(1), sueve::range(0, 0))
                  .values_as<Pair>()
                  .empty());
}

}  // namespace
