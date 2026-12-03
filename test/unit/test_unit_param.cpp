#include <algorithm>
#include <array>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

#include "sueve/sueve_core_registry.hpp"
#include "sueve/sueve_core_test_case.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

std::vector<const sueve::TestCase*> tests_of_suite(std::string_view suite) {
  std::vector<const sueve::TestCase*> tests;
  for (const sueve::TestCase& test_case : sueve::registered_tests()) {
    if (test_case.suite == suite) {
      tests.push_back(&test_case);
    }
  }
  return tests;
}

std::vector<std::string_view> names_of_suite(std::string_view suite) {
  std::vector<std::string_view> names;
  for (const sueve::TestCase* test_case : tests_of_suite(suite)) {
    names.push_back(test_case->name);
  }
  return names;
}

template <typename T>
std::vector<T> values_of_test(std::string_view suite, std::string_view name) {
  std::vector<T> values;
  for (const sueve::TestCase* test_case : tests_of_suite(suite)) {
    if (test_case->name.starts_with(name)) {
      values.push_back(*static_cast<const T*>(test_case->instance));
    }
  }
  return values;
}

class ParamSizes : public sueve::TestWithParam<int> {};

TEST_P(ParamSizes, ArePositive) { EXPECT_GT(get_param(), 0); }
TEST_P(ParamSizes, AreBelowAHundred) { EXPECT_LT(get_param(), 100); }

INSTANTIATE_TEST_SUITE_P(Listed, ParamSizes, sueve::values(1, 2, 3));
INSTANTIATE_TEST_SUITE_P(Ranged, ParamSizes, sueve::range(10, 40, 10));

TEST(ParamTest, NamesAreThePrefixTheSuiteTheNameAndTheIndex) {
  EXPECT_EQ(
      names_of_suite("Listed/ParamSizes"),
      (std::vector<std::string_view>{
          "ArePositive/0", "ArePositive/1", "ArePositive/2",
          "AreBelowAHundred/0", "AreBelowAHundred/1", "AreBelowAHundred/2"}));
  EXPECT_EQ(names_of_suite("Ranged/ParamSizes").size(), 6U);
  EXPECT_TRUE(names_of_suite("ParamSizes").empty());
}

TEST(ParamTest, ValuesGivesTheValuesInTheirOrder) {
  EXPECT_EQ(values_of_test<int>("Listed/ParamSizes", "ArePositive/"),
            (std::vector<int>{1, 2, 3}));
}

TEST(ParamTest, RangeStopsBeforeTheEnd) {
  EXPECT_EQ(values_of_test<int>("Ranged/ParamSizes", "ArePositive/"),
            (std::vector<int>{10, 20, 30}));
}

TEST(ParamTest, EachTestCaseKeepsTheLocationOfItsTestP) {
  const std::vector<const sueve::TestCase*> tests =
      tests_of_suite("Listed/ParamSizes");
  ASSERT_EQ(tests.size(), 6U);
  EXPECT_EQ(tests.front()->location.line(), tests[2]->location.line());
  EXPECT_LT(tests.front()->location.line(), tests.back()->location.line());
}

constexpr std::array<const char*, 2> COLOURS{"red", "green"};

class ParamWords : public sueve::TestWithParam<std::string> {};

INSTANTIATE_TEST_SUITE_P(Early, ParamWords, sueve::values_in(COLOURS));

TEST_P(ParamWords, AreNotEmpty) { EXPECT_FALSE(get_param().empty()); }

TEST(ParamTest, ValuesInConvertsTheElements) {
  EXPECT_EQ(values_of_test<std::string>("Early/ParamWords", "AreNotEmpty/"),
            (std::vector<std::string>{"red", "green"}));
}

constexpr std::array<double, 2> SCALES{0.5, 2.0};

class ParamScales : public sueve::TestWithParam<double> {};

TEST_P(ParamScales, ArePositive) { EXPECT_GT(get_param(), 0.0); }

INSTANTIATE_TEST_SUITE_P(Container, ParamScales, sueve::values_in(SCALES));
INSTANTIATE_TEST_SUITE_P(Iterators, ParamScales,
                         sueve::values_in(SCALES.rbegin(), SCALES.rend()));
INSTANTIATE_TEST_SUITE_P(Fractions, ParamScales, sueve::range(0.25, 1.0, 0.25));

TEST(ParamTest, ValuesInReadsAContainerAndTwoIterators) {
  EXPECT_EQ(values_of_test<double>("Container/ParamScales", "ArePositive/"),
            (std::vector<double>{0.5, 2.0}));
  EXPECT_EQ(values_of_test<double>("Iterators/ParamScales", "ArePositive/"),
            (std::vector<double>{2.0, 0.5}));
}

TEST(ParamTest, RangeTakesAStepOfAnotherType) {
  EXPECT_EQ(values_of_test<double>("Fractions/ParamScales", "ArePositive/"),
            (std::vector<double>{0.25, 0.5, 0.75}));
}

class ParamFlags : public sueve::TestWithParam<bool> {};

TEST_P(ParamFlags, AreDifferent) { EXPECT_NE(get_param(), !get_param()); }

INSTANTIATE_TEST_SUITE_P(Both, ParamFlags, sueve::booleans());

TEST(ParamTest, BooleansGivesFalseThenTrue) {
  EXPECT_EQ(values_of_test<bool>("Both/ParamFlags", "AreDifferent/"),
            (std::vector<bool>{false, true}));
}

class ParamPairs : public sueve::TestWithParam<std::tuple<int, bool>> {};

TEST_P(ParamPairs, HaveASmallNumber) { EXPECT_LT(std::get<0>(get_param()), 3); }

INSTANTIATE_TEST_SUITE_P(Combined, ParamPairs,
                         sueve::combine(sueve::values(1, 2),
                                        sueve::booleans()));

TEST(ParamTest, CombineChangesTheLastValueFirst) {
  using Pair = std::tuple<int, bool>;
  EXPECT_EQ(values_of_test<Pair>("Combined/ParamPairs", "HaveASmallNumber/"),
            (std::vector<Pair>{{1, false}, {1, true}, {2, false}, {2, true}}));
}

class ParamInConstructor : public sueve::TestWithParam<int> {
 protected:
  ParamInConstructor() : _doubled(get_param() * 2) {}
  int doubled() const { return _doubled; }

 private:
  int _doubled;
};

TEST_P(ParamInConstructor, SeesTheParameter) {
  EXPECT_EQ(doubled(), get_param() * 2);
}

INSTANTIATE_TEST_SUITE_P(Doubled, ParamInConstructor, sueve::values(4, 5));

}  // namespace
