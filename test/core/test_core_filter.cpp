#include "core/sueve_core_filter.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

using sueve::detail::Filter;
using sueve::detail::is_valid_filter;

TEST(FilterTest, PositiveAndNegativePartsSelect) {
  const Filter filter("MathSuite.*-MathSuite.Normalize");
  EXPECT_TRUE(filter.selects("MathSuite", "Add"));
  EXPECT_FALSE(filter.selects("MathSuite", "Normalize"));
  EXPECT_FALSE(filter.selects("EcsSuite", "Add"));
}

TEST(FilterTest, MoreThanOneMinusIsInvalid) {
  EXPECT_TRUE(is_valid_filter("a-b"));
  EXPECT_FALSE(is_valid_filter("a-b-c"));
}

}  // namespace
