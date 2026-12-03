#include <array>
#include <cstddef>
#include <source_location>
#include <string>
#include <string_view>
#include <vector>

#include "core/sueve_core_param_registry.hpp"
#include "core/test_core_empty_registry.hpp"
#include "core/test_core_event_recorder.hpp"
#include "core/test_core_fake_host.hpp"
#include "sueve/sueve_core_entry.hpp"
#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_core_registry.hpp"
#include "sueve/sueve_core_run_config.hpp"
#include "sueve/sueve_core_test_case.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

using sueve::TestCase;
using sueve::detail::ParamInstantiation;
using sueve::detail::register_param_instantiation;
using sueve::detail::register_param_test;
using sueve_test::EmptyRegistry;
using Lines = std::vector<std::string>;

void do_nothing() {}
void set_up_suite() {}

const int FIXTURE = 0;
const int OTHER_FIXTURE = 0;
const int FIRST_VALUE = 7;
const int SECOND_VALUE = 8;
constexpr std::array<const void*, 2> INSTANCES{&FIRST_VALUE, &SECOND_VALUE};

std::vector<const void*> two_instances() {
  // Not {INSTANCES.begin(), INSTANCES.end()}: where the iterators are pointers
  // (libstdc++), that is a list of the two iterators.
  return {INSTANCES.front(), INSTANCES.back()};
}

std::vector<const void*> no_instances() { return {}; }

std::vector<const void*> eleven_instances() {
  return std::vector<const void*>(11, &FIRST_VALUE);
}

TestCase param_test(std::string_view name, const void* fixture_id = &FIXTURE) {
  return {.suite = "Suite",
          .name = name,
          .location = std::source_location::current(),
          .run = do_nothing,
          .suite_hooks = {.set_up = set_up_suite, .tear_down = nullptr},
          .fixture_id = fixture_id};
}

ParamInstantiation instantiation(
    std::string_view prefix,
    sueve::detail::ParamInstancesFn instances = two_instances,
    const void* fixture_id = &FIXTURE) {
  return {.prefix = prefix,
          .suite = "Suite",
          .fixture_id = fixture_id,
          .instances = instances};
}

Lines full_names() {
  Lines names;
  for (const TestCase& test_case : sueve::registered_tests()) {
    names.push_back(std::string(test_case.suite) + "." +
                    std::string(test_case.name));
  }
  return names;
}

Lines param_errors() { return sueve::detail::param_registry().errors(); }

TEST(ParamRegistryTest, ATestThenAnInstantiationGiveOneTestCaseForEachValue) {
  const EmptyRegistry registry;
  EXPECT_TRUE(register_param_test(param_test("Name")));
  EXPECT_TRUE(sueve::registered_tests().empty());
  EXPECT_TRUE(register_param_instantiation(instantiation("P")));
  EXPECT_EQ(full_names(), (Lines{"P/Suite.Name/0", "P/Suite.Name/1"}));
}

TEST(ParamRegistryTest, AnInstantiationThenATestGiveTheSameTestCases) {
  const EmptyRegistry registry;
  register_param_instantiation(instantiation("P"));
  EXPECT_TRUE(sueve::registered_tests().empty());
  register_param_test(param_test("Name"));
  EXPECT_EQ(full_names(), (Lines{"P/Suite.Name/0", "P/Suite.Name/1"}));
}

TEST(ParamRegistryTest, EachTestCaseHasItsInstanceAndTheMembersOfItsTest) {
  const EmptyRegistry registry;
  const TestCase test_case = param_test("Name");
  register_param_test(test_case);
  register_param_instantiation(instantiation("P"));
  ASSERT_EQ(sueve::registered_tests().size(), 2U);
  for (std::size_t index = 0; index < 2; ++index) {
    const TestCase& stored = sueve::registered_tests()[index];
    EXPECT_EQ(stored.instance, INSTANCES.at(index));
    EXPECT_TRUE(stored.run == do_nothing);
    EXPECT_TRUE(stored.suite_hooks.set_up == set_up_suite);
    EXPECT_EQ(stored.fixture_id, &FIXTURE);
    EXPECT_EQ(stored.location.line(), test_case.location.line());
  }
}

std::string list_of_registry() {
  sueve_test::FakeHost host;
  sueve::run_all({.list_tests = true}, host);
  return host.text();
}

TEST(ParamRegistryTest, EachSuiteHasTheTestsInTheOrderOfTheirRegistration) {
  const EmptyRegistry registry;
  register_param_test(param_test("A"));
  register_param_instantiation(instantiation("P"));
  register_param_test(param_test("B"));
  register_param_instantiation(instantiation("Q"));
  EXPECT_EQ(list_of_registry(),
            "P/Suite.A/0\nP/Suite.A/1\nP/Suite.B/0\nP/Suite.B/1\n"
            "Q/Suite.A/0\nQ/Suite.A/1\nQ/Suite.B/0\nQ/Suite.B/1\n");
}

TEST(ParamRegistryTest, AnIndexHasDecimalDigits) {
  const EmptyRegistry registry;
  register_param_test(param_test("Name"));
  register_param_instantiation(instantiation("P", eleven_instances));
  ASSERT_EQ(sueve::registered_tests().size(), 11U);
  EXPECT_EQ(sueve::registered_tests().back().name, "Name/10");
}

TEST(ParamRegistryTest, AnotherFixtureWithTheSameSuiteNameGivesNoTestCase) {
  const EmptyRegistry registry;
  register_param_test(param_test("Name", &OTHER_FIXTURE));
  register_param_instantiation(instantiation("P"));
  EXPECT_TRUE(sueve::registered_tests().empty());
  EXPECT_EQ(param_errors(),
            (Lines{"The parameterized test suite 'Suite' has no "
                   "INSTANTIATE_TEST_SUITE_P.",
                   "The instantiation 'P/Suite' has no TEST_P."}));
}

TEST(ParamRegistryTest, AnotherFixtureAfterTheInstantiationGivesNoTestCase) {
  const EmptyRegistry registry;
  register_param_instantiation(instantiation("P"));
  register_param_test(param_test("Name", &OTHER_FIXTURE));
  EXPECT_TRUE(sueve::registered_tests().empty());
}

TEST(TypedRegistryTest, EachTestCaseGetsTheIndexInItsSuite) {
  const EmptyRegistry registry;
  std::vector<TestCase> test_cases(11, param_test("Name"));
  test_cases[1].fixture_id = &OTHER_FIXTURE;
  EXPECT_TRUE(sueve::detail::register_typed_test_cases(test_cases));
  ASSERT_EQ(sueve::registered_tests().size(), 11U);
  EXPECT_EQ(full_names().front(), "Suite/0.Name");
  EXPECT_EQ(full_names().back(), "Suite/10.Name");
  EXPECT_EQ(sueve::registered_tests()[1].fixture_id, &OTHER_FIXTURE);
  EXPECT_TRUE(sueve::registered_tests()[1].run == do_nothing);
  EXPECT_TRUE(param_errors().empty());
}

TEST(ParamRegistryErrorsTest, ACompleteSuiteHasNoError) {
  const EmptyRegistry registry;
  register_param_test(param_test("Name"));
  register_param_instantiation(instantiation("P"));
  EXPECT_TRUE(param_errors().empty());
}

TEST(ParamRegistryErrorsTest, ASuiteWithoutInstantiationIsOneError) {
  const EmptyRegistry registry;
  register_param_test(param_test("A"));
  register_param_test(param_test("B"));
  EXPECT_EQ(param_errors(), (Lines{"The parameterized test suite 'Suite' has "
                                   "no INSTANTIATE_TEST_SUITE_P."}));
}

TEST(ParamRegistryErrorsTest, AnInstantiationWithoutTestIsAnError) {
  const EmptyRegistry registry;
  register_param_instantiation(instantiation("P"));
  EXPECT_EQ(param_errors(),
            (Lines{"The instantiation 'P/Suite' has no TEST_P."}));
}

TEST(ParamRegistryErrorsTest, AnInstantiationWithoutValuesIsAnError) {
  const EmptyRegistry registry;
  register_param_test(param_test("Name"));
  register_param_instantiation(instantiation("P", no_instances));
  register_param_instantiation(instantiation("Q"));
  EXPECT_EQ(param_errors(),
            (Lines{"The instantiation 'P/Suite' has no values."}));
}

TEST(ParamRegistryErrorsTest, ARunStopsWithTheExitCodeOfARegistrationError) {
  const EmptyRegistry registry;
  sueve::register_test({.suite = "Plain",
                        .name = "Test",
                        .location = {},
                        .run = do_nothing,
                        .suite_hooks = {}});
  register_param_test(param_test("Name"));
  sueve_test::EventRecorder recorder;
  sueve_test::FakeHost host;
  const std::array<sueve::Reporter*, 1> reporters{&recorder};
  EXPECT_EQ(sueve::run_all({}, host, reporters), 2);
  EXPECT_EQ(recorder.events(),
            (Lines{"error The parameterized test suite 'Suite' has no "
                   "INSTANTIATE_TEST_SUITE_P."}));
}

}  // namespace
