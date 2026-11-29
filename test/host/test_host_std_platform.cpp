#include <algorithm>
#include <cstdlib>
#include <string>
#include <string_view>
#include <vector>

#include "host/sueve_host_environment.hpp"
#include "sueve/sueve_core_run_config.hpp"
#include "sueve/sueve_host.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

struct Variable {
  const char* name = "";
  std::string_view value;
};

std::vector<Variable> set_variables() {
  std::vector<Variable> variables;
  for (const char* const name : {"PATH", "HOME", "PWD", "USER", "LANG"}) {
    const char* const value = std::getenv(name);
    if (value != nullptr) {
      variables.push_back({.name = name, .value = value});
    }
  }
  return variables;
}

bool has_text(const Variable& variable) { return !variable.value.empty(); }

std::string assignments(const std::vector<Variable>& variables) {
  std::string text;
  for (const Variable& variable : variables) {
    text += std::string(variable.name) + "=" + std::string(variable.value);
    text += '\n';
  }
  return text;
}

TEST(StdEnvironmentTest, GivesTheValueOfTheVariable) {
  const std::vector<Variable> variables = set_variables();
  ASSERT_TRUE(std::ranges::any_of(variables, has_text))
      << "set PATH, HOME, PWD, USER or LANG to a text that is not empty:\n"
      << assignments(variables);
  for (const Variable& variable : variables) {
    EXPECT_EQ(sueve::detail::environment_value(variable.name), variable.value)
        << variable.name;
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
