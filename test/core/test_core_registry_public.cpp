#include <algorithm>
#include <cstddef>
#include <span>
#include <string_view>

#include "sueve/sueve_core_registry.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

std::size_t index_of(std::string_view name) noexcept {
  const std::span<const sueve::TestCase> tests = sueve::registered_tests();
  const auto found =
      std::ranges::find_if(tests, [&](const sueve::TestCase& test_case) {
        return test_case.suite == "RegistryPublicTest" &&
               test_case.name == name;
      });
  return static_cast<std::size_t>(found - tests.begin());
}

bool is_registered(std::string_view name) noexcept {
  return index_of(name) < sueve::registered_tests().size();
}

TEST(RegistryPublicTest, HoldsTheTestsOfThisExecutable) {
  EXPECT_TRUE(is_registered("HoldsTheTestsOfThisExecutable"));
  EXPECT_FALSE(is_registered("DoesNotExist"));
}

// C++ initializes the registration of the test above before this variable.
const bool REGISTERED_IN_STATIC_INITIALIZATION =
    is_registered("HoldsTheTestsOfThisExecutable");

TEST(RegistryPublicTest, WorksDuringStaticInitialization) {
  EXPECT_TRUE(REGISTERED_IN_STATIC_INITIALIZATION);
}

TEST(RegistryPublicTest, KeepsTheOrderOfTheFile) {
  EXPECT_LT(index_of("HoldsTheTestsOfThisExecutable"),
            index_of("WorksDuringStaticInitialization"));
  EXPECT_LT(index_of("WorksDuringStaticInitialization"),
            index_of("KeepsTheOrderOfTheFile"));
  EXPECT_TRUE(is_registered("KeepsTheOrderOfTheFile"));
}

}  // namespace
