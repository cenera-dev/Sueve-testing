#include "sueve/sueve_unit.hpp"

namespace {

class ProcessParam : public sueve::TestWithParam<int> {};

TEST_P(ProcessParam, ReadsTheValue) { EXPECT_EQ(get_param(), 1); }

INSTANTIATE_TEST_SUITE_P(One, ProcessParam, sueve::values(1));

}  // namespace

// Only the run of a TEST_P gives a value to the fixture.
TEST(ProcessTest, MakesAParameterizedFixtureWithoutAValue) {
  const ProcessParam_ReadsTheValue_SueveTest fixture;
  EXPECT_EQ(fixture.get_param(), 1);
}
