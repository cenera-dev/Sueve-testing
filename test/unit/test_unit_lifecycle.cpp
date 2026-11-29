#include <string_view>

#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_unit.hpp"
#include "unit/test_unit_nested_test.hpp"

namespace {

using sueve::TestStatus;
using sueve_test::Actions;
using sueve_test::ALL_STEPS;
using sueve_test::NestedRun;
using sueve_test::NestedTest;
using sueve_test::STEPS_WITHOUT_BODY;
using sueve_test::STEPS_WITHOUT_SET_UP;

void add_failure() { ADD_FAILURE(); }
void fail() { FAIL(); }
void skip() { SKIP("reason"); }

void fail_and_skip() {
  fail();
  SKIP("reason");
}

void expect_run(const Actions& actions, TestStatus status,
                std::string_view steps) {
  const NestedRun run = NestedTest::run(actions);
  EXPECT_EQ(run.result.status, status);
  EXPECT_EQ(run.steps.text(), steps);
}

TEST(LifecycleTest, ATestRunsItsStepsInOrder) {
  expect_run({}, TestStatus::PASSED, ALL_STEPS);
}

TEST(LifecycleTest, EachRunConstructsANewObject) {
  EXPECT_EQ(NestedTest::run({}, 2).steps.text(), "CSBTDCSBTD");
}

TEST(LifecycleTest, AFatalFailureInTheConstructorSkipsSetUpAndBody) {
  expect_run({.constructor = &fail}, TestStatus::FAILED, STEPS_WITHOUT_SET_UP);
}

TEST(LifecycleTest, ASkipInTheConstructorSkipsSetUpAndBody) {
  expect_run({.constructor = &skip}, TestStatus::SKIPPED, STEPS_WITHOUT_SET_UP);
}

TEST(LifecycleTest, AFailureInTheConstructorSkipsNoStep) {
  expect_run({.constructor = &add_failure}, TestStatus::FAILED, ALL_STEPS);
}

TEST(LifecycleTest, AFatalFailureInSetUpSkipsTheBody) {
  expect_run({.set_up = &fail}, TestStatus::FAILED, STEPS_WITHOUT_BODY);
}

TEST(LifecycleTest, ASkipInSetUpSkipsTheBody) {
  expect_run({.set_up = &skip}, TestStatus::SKIPPED, STEPS_WITHOUT_BODY);
}

TEST(LifecycleTest, AFailureInSetUpSkipsNoStep) {
  expect_run({.set_up = &add_failure}, TestStatus::FAILED, ALL_STEPS);
}

TEST(LifecycleTest, TearDownRunsAfterAFatalFailureInTheBody) {
  expect_run({.body = &fail}, TestStatus::FAILED, ALL_STEPS);
}

TEST(LifecycleTest, TearDownRunsAfterASkipInTheBody) {
  expect_run({.body = &skip}, TestStatus::SKIPPED, ALL_STEPS);
}

TEST(LifecycleTest, TearDownRunsAfterAFatalFailureAndASkip) {
  expect_run({.set_up = &fail_and_skip}, TestStatus::FAILED,
             STEPS_WITHOUT_BODY);
  expect_run({.body = &fail_and_skip}, TestStatus::FAILED, ALL_STEPS);
}

TEST(LifecycleTest, AFailureInTearDownFailsTheTest) {
  expect_run({.tear_down = &add_failure}, TestStatus::FAILED, ALL_STEPS);
}

}  // namespace
