#include <algorithm>
#include <array>
#include <cstddef>
#include <source_location>
#include <span>
#include <string_view>

#include "sueve/sueve_core_context.hpp"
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

constexpr int KEPT_INSTANCE = 7;
constexpr std::string_view KEPT_SUITE = "RegistryPublic/Kept";

void check_kept_instance() {
  EXPECT_EQ(
      sueve::detail::active_instance(
          sueve::detail::fixture_id_of<sueve::Test>(), &check_kept_instance),
      &KEPT_INSTANCE);
}

// The suite has a '/', as the names of a parameterized test have.
bool register_with_a_suite_that_changes() noexcept {
  std::array<char, KEPT_SUITE.size()> suite{};
  std::ranges::copy(KEPT_SUITE, suite.begin());
  const bool registered = sueve::detail::register_test_with_kept_names(
      {.suite = std::string_view(suite.data(), suite.size()),
       .name = "Instance",
       .location = std::source_location::current(),
       .run = &check_kept_instance,
       .suite_hooks = {},
       .fixture_id = sueve::detail::fixture_id_of<sueve::Test>(),
       .instance = &KEPT_INSTANCE});
  suite.fill('x');
  return registered;
}

const bool REGISTERED_WITH_KEPT_NAMES = register_with_a_suite_that_changes();

TEST(RegistryPublicTest, KeepsANameThatChangesAfterTheRegistration) {
  EXPECT_TRUE(REGISTERED_WITH_KEPT_NAMES);
  EXPECT_TRUE(std::ranges::any_of(
      sueve::registered_tests(), [](const sueve::TestCase& test_case) {
        return test_case.suite == KEPT_SUITE && test_case.name == "Instance";
      }));
}

}  // namespace
