#include <algorithm>
#include <cstdint>
#include <source_location>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

#include "sueve/sueve_core_registry.hpp"
#include "sueve/sueve_core_test_case.hpp"
#include "sueve/sueve_property.hpp"
#include "sueve/sueve_unit_test.hpp"
#include "unit/test_unit_expanded_text.hpp"

#define PROPERTY_SUITE WrongSuite
#define PROPERTY_NAME WrongName

namespace {

static_assert(SUEVE_EXPANDED_TEXT(PROPERTY) == "PROPERTY");
static_assert(SUEVE_EXPANDED_TEXT(ASSUME) == "ASSUME");

int body_calls = 0;

constexpr std::uint_least32_t SHORT_LINE = __LINE__ + 1;
PROPERTY(PropertyMacroPlain, Short, bool) { ++body_calls; }
constexpr std::uint_least32_t LONG_LINE = __LINE__ + 1;
SUEVE_PROPERTY(PropertyMacroPlain, Long, bool) { ++body_calls; }
constexpr std::uint_least32_t MACRO_NAME_LINE = __LINE__ + 1;
PROPERTY(PROPERTY_SUITE, PROPERTY_NAME, bool) { ++body_calls; }
constexpr std::uint_least32_t LONG_MACRO_NAME_LINE = __LINE__ + 1;
SUEVE_PROPERTY(PROPERTY_SUITE, PROPERTY_SUITE, bool) { ++body_calls; }

// The result does not depend on the seed.
PROPERTY(PropertyMacroFixed, AStringHasTheLengthOfItsParts,
         const std::string& first, const std::pair<std::string, int>& second,
         [[maybe_unused]] std::uint8_t unused) {
  ASSUME(first.size() != second.first.size());
  EXPECT_EQ((first + second.first).size(), first.size() + second.first.size());
  EXPECT_NE(first, second.first);
}

namespace game {

struct Player {};

Player generate(std::type_identity<Player> /*type*/,
                sueve::Source& /*source*/) {
  return {};
}

// Argument-dependent lookup would find it for a property with a Player.
template <typename... Ts>
[[maybe_unused]] void run_property_cases(const Ts&... /*values*/) {}

}  // namespace game

PROPERTY(PropertyMacroPlain, WithAFunctionOfTheUser, game::Player) {
  ++body_calls;
}

sueve::TestCase registered_test(std::string_view suite, std::string_view name) {
  const std::span<const sueve::TestCase> tests = sueve::registered_tests();
  const auto found =
      std::ranges::find_if(tests, [&](const sueve::TestCase& test_case) {
        return test_case.suite == suite && test_case.name == name;
      });
  return found == tests.end() ? sueve::TestCase{} : *found;
}

// A suite with two base classes is a registration error.
TEST(PropertyMacroPlain, ATestCanBeInTheSuite) {
  const void* const fixture_id =
      registered_test("PropertyMacroPlain", "ATestCanBeInTheSuite").fixture_id;
  EXPECT_NE(fixture_id, nullptr);
  EXPECT_EQ(fixture_id,
            registered_test("PropertyMacroPlain", "Short").fixture_id);
}

void expect_registered(std::string_view suite, std::string_view name,
                       std::uint_least32_t line) {
  const sueve::TestCase test_case = registered_test(suite, name);
  EXPECT_EQ(test_case.name, name);
  EXPECT_EQ(test_case.kind, sueve::Kind::PROPERTY) << name;
  EXPECT_EQ(test_case.location.line(), line) << name;
  EXPECT_STREQ(test_case.location.file_name(),
               std::source_location::current().file_name());
  EXPECT_EQ(test_case.suite_hooks.set_up, nullptr) << name;
  EXPECT_EQ(test_case.suite_hooks.tear_down, nullptr) << name;
  EXPECT_EQ(test_case.fixture_id, sueve::detail::fixture_id_of<sueve::Test>())
      << name;
}

TEST(PropertyMacroTest, EachMacroRegistersItsProperty) {
  expect_registered("PropertyMacroPlain", "Short", SHORT_LINE);
  expect_registered("PropertyMacroPlain", "Long", LONG_LINE);
}

TEST(PropertyMacroTest, ANameThatIsAMacroStaysAsWritten) {
  expect_registered("PROPERTY_SUITE", "PROPERTY_NAME", MACRO_NAME_LINE);
  expect_registered("PROPERTY_SUITE", "PROPERTY_SUITE", LONG_MACRO_NAME_LINE);
}

void expect_cases(std::string_view suite, std::string_view name) {
  const sueve::RunFn run = registered_test(suite, name).run;
  ASSERT_NE(run, nullptr);
  body_calls = 0;
  run();
  EXPECT_GT(body_calls, 0) << suite << '.' << name;
}

TEST(PropertyMacroTest, TheRunFunctionOfEachMacroCallsTheBody) {
  expect_cases("PropertyMacroPlain", "Short");
  expect_cases("PropertyMacroPlain", "Long");
  expect_cases("PROPERTY_SUITE", "PROPERTY_NAME");
  expect_cases("PROPERTY_SUITE", "PROPERTY_SUITE");
}

TEST(PropertyMacroTest, AFunctionOfTheUserDoesNotReplaceOneOfSueve) {
  expect_cases("PropertyMacroPlain", "WithAFunctionOfTheUser");
}

TEST(PropertyMacroTest, TheClassNameHasTheFormOfATest) {
  constexpr std::string_view written =
      SUEVE_EXPANDED_TEXT(PROPERTY(Suite, Name, bool flag));
  EXPECT_NE(written.find("class Suite_Name_SueveTest "), written.npos);
}

TEST(PropertyMacroTest, TheTextOfTheParametersStaysAsWritten) {
  constexpr std::string_view written =
      SUEVE_EXPANDED_TEXT(PROPERTY(S, N, P<A, B> PROPERTY_NAME));
  EXPECT_NE(written.find("\"P<A, B> PROPERTY_NAME\""), written.npos) << written;
}

}  // namespace
