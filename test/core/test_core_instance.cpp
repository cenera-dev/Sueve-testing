#include <array>
#include <string>
#include <string_view>

#include "core/sueve_core_runner.hpp"
#include "core/test_core_empty_registry.hpp"
#include "core/test_core_fake_host.hpp"
#include "sueve/sueve_core_context.hpp"
#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_core_registry.hpp"
#include "sueve/sueve_core_run_config.hpp"
#include "sueve/sueve_core_test_case.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

using sueve::TestCase;
using sueve_test::EmptyRegistry;

void do_nothing() {}

const int NOT_READ = 0;
const void* read_instance = &NOT_READ;

void read_own_instance() {
  read_instance = sueve::detail::active_instance(&read_own_instance);
}

void read_instance_of_another_run() {
  read_instance = sueve::detail::active_instance(&read_own_instance);
}

const void* instance_read_in_a_run(const TestCase& test_case) {
  read_instance = &NOT_READ;
  sueve_test::FakeHost host;
  sueve::detail::run_tests({&test_case, 1}, sueve::RunConfig{}, host, {});
  return read_instance;
}

TEST(KeptNamesTest, RegistersACopyOfTheSuiteAndTheName) {
  const EmptyRegistry registry;
  std::string suite = "Prefix/Suite";
  std::string name = "Name/0";
  ASSERT_TRUE(sueve::detail::register_test_with_kept_names(
      {.suite = suite, .name = name, .location = {}, .suite_hooks = {}}));
  suite.assign(suite.size(), 'x');
  name.assign(name.size(), 'x');
  ASSERT_EQ(sueve::registered_tests().size(), 1U);
  EXPECT_EQ(sueve::registered_tests().front().suite, "Prefix/Suite");
  EXPECT_EQ(sueve::registered_tests().front().name, "Name/0");
}

TEST(KeptNamesTest, KeepsTheOtherMembers) {
  const EmptyRegistry registry;
  const int fixture = 0;
  const int instance = 0;
  ASSERT_TRUE(sueve::detail::register_test_with_kept_names(
      {.kind = sueve::Kind::PROPERTY,
       .suite = "Suite",
       .name = "Name",
       .location = {},
       .run = do_nothing,
       .suite_hooks = {.set_up = do_nothing, .tear_down = nullptr},
       .fixture_id = &fixture,
       .instance = &instance}));
  ASSERT_EQ(sueve::registered_tests().size(), 1U);
  const TestCase& stored = sueve::registered_tests().front();
  EXPECT_EQ(stored.kind, sueve::Kind::PROPERTY);
  EXPECT_TRUE(stored.run == do_nothing);
  EXPECT_TRUE(stored.suite_hooks.set_up == do_nothing);
  EXPECT_EQ(stored.fixture_id, &fixture);
  EXPECT_EQ(stored.instance, &instance);
}

TEST(KeptNamesTest, AStoredNameStaysWhenTheRegistryGrows) {
  const EmptyRegistry registry;
  std::array<char, 4> name{'K', 'e', 'p', 't'};
  sueve::detail::register_test_with_kept_names(
      {.suite = "Suite",
       .name = std::string_view(name.data(), name.size()),
       .location = {},
       .suite_hooks = {}});
  const std::string_view first = sueve::registered_tests().front().name;
  name.fill('x');
  for (int number = 0; number < 100; ++number) {
    sueve::detail::register_test_with_kept_names(
        {.suite = "Suite",
         .name = std::string_view(name.data(), name.size()),
         .location = {},
         .suite_hooks = {}});
  }
  EXPECT_EQ(first, "Kept");
  EXPECT_EQ(sueve::registered_tests().front().name.data(), first.data());
}

TEST(ActiveInstanceTest, IsTheInstanceOfTheTestCaseThatRuns) {
  const int instance = 0;
  EXPECT_EQ(instance_read_in_a_run({.suite = "Instance",
                                    .name = "Own",
                                    .location = {},
                                    .run = read_own_instance,
                                    .suite_hooks = {},
                                    .instance = &instance}),
            &instance);
}

TEST(ActiveInstanceTest, IsNullWhenTheRunFunctionIsAnotherOne) {
  const int instance = 0;
  EXPECT_EQ(instance_read_in_a_run({.suite = "Instance",
                                    .name = "Other",
                                    .location = {},
                                    .run = read_instance_of_another_run,
                                    .suite_hooks = {},
                                    .instance = &instance}),
            nullptr);
}

TEST(ActiveInstanceTest, IsNullWithoutAnActiveTestCase) {
  const int instance = 0;
  EXPECT_EQ(instance_read_in_a_run({.suite = "Instance",
                                    .name = "Hook",
                                    .location = {},
                                    .run = do_nothing,
                                    .suite_hooks = {.set_up = read_own_instance,
                                                    .tear_down = nullptr},
                                    .instance = &instance}),
            nullptr);
}

TEST(ActiveInstanceTest, IsNullForATestCaseWithoutAnInstance) {
  EXPECT_EQ(instance_read_in_a_run({.suite = "Instance",
                                    .name = "None",
                                    .location = {},
                                    .run = read_own_instance,
                                    .suite_hooks = {}}),
            nullptr);
}

}  // namespace
