#include <cstddef>
#include <cstdint>
#include <string_view>
#include <type_traits>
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
class TypedVector : public sueve::Test {
 public:
  static constexpr std::size_t size_of_type() { return sizeof(T); }

 protected:
  void set_up() override { _values = {T{1}, T{2}}; }
  const std::vector<T>& values() const { return _values; }

 private:
  std::vector<T> _values;
};

using VectorTypes = sueve::Types<std::int8_t, double, std::int64_t>;
TYPED_TEST_SUITE(TypedVector, VectorTypes);

TYPED_TEST(TypedVector, StartsWithOne) {
  EXPECT_EQ(this->values().front(), TypeParam{1});
}

TYPED_TEST(TypedVector, HasTwoValues) {
  EXPECT_EQ(this->values().size(), 2U);
  EXPECT_EQ(TestFixture::size_of_type(), sizeof(TypeParam));
}

TEST(TypedTest, NamesAreTheFixtureTheIndexAndTheName) {
  const std::vector<std::string_view> names{"StartsWithOne", "HasTwoValues"};
  EXPECT_EQ(names_of_suite("TypedVector/0"), names);
  EXPECT_EQ(names_of_suite("TypedVector/1"), names);
  EXPECT_EQ(names_of_suite("TypedVector/2"), names);
  EXPECT_TRUE(names_of_suite("TypedVector/3").empty());
  EXPECT_TRUE(names_of_suite("TypedVector").empty());
}

TEST(TypedTest, EachTypeHasItsOwnFixture) {
  const std::vector<const sueve::TestCase*> first =
      tests_of_suite("TypedVector/0");
  const std::vector<const sueve::TestCase*> second =
      tests_of_suite("TypedVector/1");
  ASSERT_EQ(first.size(), 2U);
  ASSERT_EQ(second.size(), 2U);
  EXPECT_EQ(first.front()->fixture_id, first.back()->fixture_id);
  EXPECT_NE(first.front()->fixture_id, second.front()->fixture_id);
  EXPECT_NE(first.front()->run, second.front()->run);
}

TEST(TypedTest, EachTestCaseKeepsTheLocationOfItsTypedTest) {
  const std::vector<const sueve::TestCase*> first =
      tests_of_suite("TypedVector/0");
  const std::vector<const sueve::TestCase*> last =
      tests_of_suite("TypedVector/2");
  ASSERT_EQ(first.size(), 2U);
  ASSERT_EQ(last.size(), 2U);
  EXPECT_EQ(first.front()->location.line(), last.front()->location.line());
  EXPECT_LT(first.front()->location.line(), first.back()->location.line());
  EXPECT_EQ(first.front()->kind, sueve::Kind::UNIT);
}

template <typename T>
class TypedInline : public sueve::Test {};

TYPED_TEST_SUITE(TypedInline, sueve::Types<float, char>);

TYPED_TEST(TypedInline, IsSmall) { EXPECT_LE(sizeof(TypeParam), 4U); }

TEST(TypedTest, ATypeListWithACommaNeedsNoAlias) {
  const std::vector<std::string_view> names{"IsSmall"};
  EXPECT_EQ(names_of_suite("TypedInline/0"), names);
  EXPECT_EQ(names_of_suite("TypedInline/1"), names);
  EXPECT_TRUE(names_of_suite("TypedInline/2").empty());
}

template <typename T>
class TypedSingle : public sueve::Test {};

TYPED_TEST_SUITE(TypedSingle, sueve::Types<float>);

TYPED_TEST(TypedSingle, HasTheType) {
  EXPECT_TRUE((std::is_same_v<TypeParam, float>));
}

}  // namespace
