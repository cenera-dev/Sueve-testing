#include <cstdlib>
#include <optional>
#include <string>

#include "host/sueve_host_environment.hpp"
#include "sueve/sueve_core_run_config.hpp"
#include "sueve/sueve_host.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

TEST(StdEnvironmentTest, GivesTheValueOfTheVariable) {
  for (const char* const name : {"PATH", "HOME"}) {
    const char* const expected = std::getenv(name);
    const std::optional<std::string> value =
        sueve::detail::environment_value(name);
    EXPECT_EQ(value.has_value(), expected != nullptr) << name;
    if (value.has_value() && expected != nullptr) {
      EXPECT_EQ(*value, expected);
    }
  }
}

TEST(StdEnvironmentTest, GivesNoValueWhenTheVariableIsNotSet) {
  const char* const name = "SUEVE_TEST_VARIABLE_THAT_IS_NOT_SET";
  ASSERT_EQ(std::getenv(name), nullptr);
  EXPECT_FALSE(sueve::detail::environment_value(name).has_value());
}

TEST(StdDefaultHostTest, HasTheColorAndLocationStyleOfStdHost) {
  sueve::Host& host = sueve::default_host();
  EXPECT_FALSE(host.output().supports_color());
  EXPECT_EQ(host.default_location_style(), sueve::LocationStyle::GCC);
}

}  // namespace
