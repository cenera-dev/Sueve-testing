#include <cstdlib>
#include <string>

#include "core/sueve_core_entry_impl.hpp"
#include "core/test_core_fake_host.hpp"
#include "host/sueve_host_environment.hpp"
#include "sueve/sueve_core_entry.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

using sueve::detail::environment_value;
using sueve::detail::stored_run_config;

constexpr const char* VARIABLE = "SUEVE_TEST_HOST_ENVIRONMENT";
constexpr const char* UNSET = "";

class ScopedVariable {
 public:
  ScopedVariable(const char* name, const char* value)
      : _name(name), _previous(environment_value(name).value_or(UNSET)) {
    _putenv_s(name, value);
  }
  ~ScopedVariable() { _putenv_s(_name, _previous.c_str()); }
  ScopedVariable(const ScopedVariable&) = delete;
  ScopedVariable& operator=(const ScopedVariable&) = delete;

 private:
  const char* _name;
  std::string _previous;
};

sueve::InitStatus init_without_arguments() {
  int argc = 0;
  return sueve::init(argc, nullptr);
}

TEST(EnvironmentTest, GivesTheValueOfTheVariable) {
  const ScopedVariable variable(VARIABLE, "a value = 1");
  EXPECT_EQ(environment_value(VARIABLE), "a value = 1");
}

TEST(EnvironmentTest, GivesNoValueWhenTheVariableIsNotSet) {
  const ScopedVariable variable(VARIABLE, UNSET);
  EXPECT_FALSE(environment_value(VARIABLE).has_value());
}

class InitEnvironmentTest : public sueve::Test {
 private:
  ScopedVariable _filter{"SUEVE_FILTER", UNSET};
  ScopedVariable _seed{"SUEVE_SEED", UNSET};
  ScopedVariable _color{"SUEVE_COLOR", UNSET};
  ScopedVariable _no_color{"NO_COLOR", UNSET};
};

TEST_F(InitEnvironmentTest, UsesTheDefaultsWithoutVariables) {
  EXPECT_EQ(init_without_arguments(), sueve::InitStatus::READY);
  EXPECT_EQ(stored_run_config().filter, "*");
  EXPECT_EQ(stored_run_config().seed, 0U);
  EXPECT_EQ(stored_run_config().color, sueve::ColorMode::AUTO);
}

TEST_F(InitEnvironmentTest, ReadsSueveFilter) {
  const ScopedVariable variable("SUEVE_FILTER", "A.*");
  EXPECT_EQ(init_without_arguments(), sueve::InitStatus::READY);
  EXPECT_EQ(stored_run_config().filter, "A.*");
}

TEST_F(InitEnvironmentTest, ReadsSueveSeed) {
  const ScopedVariable variable("SUEVE_SEED", "7");
  EXPECT_EQ(init_without_arguments(), sueve::InitStatus::READY);
  EXPECT_EQ(stored_run_config().seed, 7U);
}

TEST_F(InitEnvironmentTest, ReadsSueveColor) {
  const ScopedVariable variable("SUEVE_COLOR", "always");
  EXPECT_EQ(init_without_arguments(), sueve::InitStatus::READY);
  EXPECT_EQ(stored_run_config().color, sueve::ColorMode::ALWAYS);
}

TEST_F(InitEnvironmentTest, ReadsNoColor) {
  const ScopedVariable variable("NO_COLOR", "1");
  EXPECT_EQ(init_without_arguments(), sueve::InitStatus::READY);
  EXPECT_EQ(stored_run_config().color, sueve::ColorMode::NEVER);
}

bool in_nested_run = false;

TEST(EnvironmentTarget, Passes) {}

TEST_F(InitEnvironmentTest, RunAllWithAHostReadsNoVariable) {
  ASSERT_FALSE(in_nested_run);
  const ScopedVariable filter("SUEVE_FILTER", "None.*");
  const ScopedVariable no_color("NO_COLOR", "1");
  sueve_test::FakeHost host;
  host.output().set_supports_color(true);
  in_nested_run = true;
  const int exit_code = sueve::run_all({.filter = "EnvironmentTarget.*"}, host);
  in_nested_run = false;
  EXPECT_EQ(exit_code, 0);
  EXPECT_TRUE(host.text().ends_with("\x1b[32m[  PASSED  ]\x1b[0m 1 test.\n"))
      << host.text();
}

}  // namespace
