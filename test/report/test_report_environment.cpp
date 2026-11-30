#include <cstddef>
#include <cstdint>
#include <optional>

#include "report/sueve_report_environment.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

using sueve::detail::build_environment;

TEST(BuildEnvironmentTest, TheCompilerIsTheOneOfTheBuild) {
  EXPECT_EQ(build_environment(std::nullopt).compiler,
            SUEVE_TEST_EXPECTED_COMPILER);
}

TEST(BuildEnvironmentTest, ThePointerBitsAreTheOnesOfTheBuild) {
  constexpr std::size_t expected = sizeof(std::uintptr_t) == 8 ? 64 : 32;
  EXPECT_EQ(build_environment(std::nullopt).pointer_bits, expected);
}

TEST(BuildEnvironmentTest, TheExceptionsFollowTheOption) {
  EXPECT_EQ(build_environment(std::nullopt).exceptions,
            SUEVE_TEST_EXPECTS_EXCEPTIONS != 0);
}

TEST(BuildEnvironmentTest, TheCallerGivesNdebug) {
  EXPECT_EQ(build_environment(std::nullopt).ndebug, std::nullopt);
  EXPECT_EQ(build_environment(true).ndebug, std::optional<bool>{true});
  EXPECT_EQ(build_environment(false).ndebug, std::optional<bool>{false});
}

}  // namespace
