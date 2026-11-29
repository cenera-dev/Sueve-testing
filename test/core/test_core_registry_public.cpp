#include <algorithm>

#include "sueve/sueve_core_registry.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

TEST(RegistryPublicTest, HoldsTheTestsOfThisExecutable) {
  EXPECT_TRUE(std::ranges::any_of(
      sueve::registered_tests(), [](const sueve::TestCase& test_case) {
        return test_case.suite == "RegistryPublicTest" &&
               test_case.name == "HoldsTheTestsOfThisExecutable";
      }));
}

}  // namespace
