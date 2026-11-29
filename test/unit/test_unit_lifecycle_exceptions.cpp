#include <exception>
#include <stdexcept>
#include <string_view>

#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_unit.hpp"
#include "unit/test_unit_nested_test.hpp"

namespace {

using sueve_test::Actions;
using sueve_test::ALL_STEPS;
using sueve_test::NestedRun;
using sueve_test::NestedTest;
using sueve_test::STEPS_WITHOUT_BODY;

class NoDescription : public std::exception {
 public:
  const char* what() const noexcept override { return nullptr; }
};

void throw_error() { throw std::runtime_error("broken"); }
void throw_number() { throw 1; }
void throw_without_description() { throw NoDescription(); }

void expect_exception(const Actions& actions, std::string_view message,
                      std::string_view steps) {
  const NestedRun run = NestedTest::run(actions);
  EXPECT_EQ(run.steps.text(), steps);
  ASSERT_EQ(run.result.failures.size(), 1);
  const sueve::Failure& failure = run.result.failures[0];
  EXPECT_EQ(failure.message, message);
  EXPECT_TRUE(failure.fatal);
  EXPECT_EQ(failure.file, "");
  EXPECT_EQ(failure.line, 0);
}

TEST(LifecycleExceptionsTest, SetUp) {
  expect_exception(
      {.set_up = &throw_error},
      "C++ exception with description \"broken\" thrown in set_up().",
      STEPS_WITHOUT_BODY);
  expect_exception({.set_up = &throw_number},
                   "Unknown C++ exception thrown in set_up().",
                   STEPS_WITHOUT_BODY);
}

TEST(LifecycleExceptionsTest, Body) {
  expect_exception(
      {.body = &throw_error},
      "C++ exception with description \"broken\" thrown in body().", ALL_STEPS);
  expect_exception({.body = &throw_number},
                   "Unknown C++ exception thrown in body().", ALL_STEPS);
}

TEST(LifecycleExceptionsTest, TearDown) {
  expect_exception(
      {.tear_down = &throw_error},
      "C++ exception with description \"broken\" thrown in tear_down().",
      ALL_STEPS);
  expect_exception({.tear_down = &throw_number},
                   "Unknown C++ exception thrown in tear_down().", ALL_STEPS);
}

TEST(LifecycleExceptionsTest, BodyAndTearDown) {
  const NestedRun run =
      NestedTest::run({.body = &throw_error, .tear_down = &throw_number});
  EXPECT_EQ(run.steps.text(), ALL_STEPS);
  EXPECT_EQ(run.result.failures.size(), 2);
}

TEST(LifecycleExceptionsTest, ANullDescriptionIsEmpty) {
  expect_exception({.body = &throw_without_description},
                   "C++ exception with description \"\" thrown in body().",
                   ALL_STEPS);
}

}  // namespace
