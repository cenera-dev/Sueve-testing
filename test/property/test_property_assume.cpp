#include "property/sueve_property_case.hpp"
#include "property/test_property_case_run.hpp"
#include "sueve/sueve_property.hpp"
#include "sueve/sueve_unit_test.hpp"

namespace {

using sueve::detail::CaseStatus;
using sueve_test::CaseRun;
using sueve_test::Lines;
using sueve_test::run_case;
using sueve_test::TestedRun;

constexpr const char* OUTSIDE =
    "fatal_failure ASSUME() was called outside a property.";

int evaluations = 0;
bool after_assume = false;

class Condition {
 public:
  explicit Condition(bool value) : _value(value) {}
  explicit operator bool() const {
    ++evaluations;
    return _value;
  }

 private:
  bool _value;
};

void assume(bool value) {
  after_assume = false;
  ASSUME(Condition(value));
  after_assume = true;
}

TEST(PropertyAssumeTest, ATrueConditionContinuesTheCase) {
  evaluations = 0;
  const CaseRun run = run_case(+[](bool) { assume(true); });
  EXPECT_EQ(run.result.status, CaseStatus::PASSED);
  EXPECT_TRUE(after_assume);
  EXPECT_EQ(evaluations, 1);
}

TEST(PropertyAssumeTest, AFalseConditionReturnsAndDiscardsTheCase) {
  evaluations = 0;
  after_assume = true;
  const CaseRun run = run_case(+[](bool) { assume(false); });
  EXPECT_EQ(run.result.status, CaseStatus::DISCARDED);
  EXPECT_FALSE(after_assume);
  EXPECT_EQ(evaluations, 1);
}

TEST(PropertyAssumeTest, TheLongNameDoesTheSame) {
  const CaseRun run = run_case(+[](bool flag) { SUEVE_ASSUME(flag); });
  EXPECT_EQ(run.result.status, CaseStatus::DISCARDED);
}

void assume_in_a_branch(bool branch) {
  if (branch) {
    ASSUME(false);
  } else {
    ADD_FAILURE();
  }
}

TEST(PropertyAssumeTest, ItIsOneStatement) {
  const CaseRun run = run_case(+[](bool) { assume_in_a_branch(true); });
  EXPECT_EQ(run.result.status, CaseStatus::DISCARDED);
}

TEST(PropertyAssumeTest, OutsideAPropertyAFalseConditionIsAFatalFailure) {
  after_assume = true;
  const Lines events = TestedRun::events_of([] { assume(false); });
  EXPECT_EQ(events, (Lines{OUTSIDE, "test_end A.1 FAILED"}));
  EXPECT_FALSE(after_assume);
}

TEST(PropertyAssumeTest, OutsideAPropertyATrueConditionDoesNothing) {
  const Lines events = TestedRun::events_of([] { assume(true); });
  EXPECT_EQ(events, Lines{"test_end A.1 PASSED"});
  EXPECT_TRUE(after_assume);
}

Lines nested_events;

TEST(PropertyAssumeTest, ATestInAPropertyIsOutsideTheProperty) {
  const CaseRun run = run_case(+[](bool) {
    nested_events = TestedRun::events_of([] { assume(false); });
  });
  EXPECT_EQ(nested_events, (Lines{OUTSIDE, "test_end A.1 FAILED"}));
  EXPECT_EQ(run.result.status, CaseStatus::PASSED);
}

}  // namespace
