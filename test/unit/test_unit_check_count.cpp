#include <array>
#include <cstddef>
#include <ostream>
#include <source_location>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include "core/sueve_core_context_impl.hpp"
#include "core/sueve_core_runner.hpp"
#include "core/test_core_fake_host.hpp"
#include "sueve/sueve_core_context.hpp"
#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_core_test_case.hpp"
#include "sueve/sueve_unit.hpp"

// The assertions come after the end of each tested run: in the run, an
// assertion counts for the tested test case.

namespace {

using sueve::TestCase;
using sueve::TestResult;

struct Count {
  std::size_t checks = 0;
  std::size_t succeeds = 0;

  bool operator==(const Count&) const = default;
};

std::ostream& operator<<(std::ostream& os, const Count& count) {
  return os << count.checks << " checks, " << count.succeeds << " succeeds";
}

class CountRecorder final : public sueve::Reporter {
 public:
  void on_test_end(const TestResult& result) override {
    _counts.push_back({.checks = result.checks, .succeeds = result.succeeds});
  }
  const std::vector<Count>& counts() const { return _counts; }

 private:
  std::vector<Count> _counts;
};

TestCase case_of(std::string_view suite, std::string_view name,
                 sueve::RunFn run, sueve::SuiteHooks hooks = {}) {
  return {.suite = suite,
          .name = name,
          .location = {},
          .run = run,
          .suite_hooks = hooks};
}

std::vector<Count> counts_of_tests(const std::vector<TestCase>& tests,
                                   sueve::Reporter* extra = nullptr) {
  sueve_test::FakeHost host;
  CountRecorder recorder;
  sueve::Reporter no_action;
  const std::array<sueve::Reporter*, 2> reporters{
      &recorder, extra == nullptr ? &no_action : extra};
  sueve::detail::run_tests(tests, {}, host, reporters);
  return recorder.counts();
}

Count count_of(sueve::RunFn body, sueve::Reporter* extra = nullptr) {
  const std::vector<Count> counts =
      counts_of_tests({case_of("A", "1", body)}, extra);
  return counts.size() == 1 ? counts.front() : Count{.checks = 999};
}

struct AnyMatcher {
  bool result = true;

  bool matches(int /*value*/) const { return result; }
  void describe(std::ostream& os) const { os << "result " << result; }
};

constexpr AnyMatcher ACCEPTS{.result = true};
constexpr AnyMatcher REFUSES{.result = false};

void do_nothing() {}

struct NamedCheck {
  const char* name;
  sueve::RunFn run;
};

constexpr std::array CHECKS_THAT_PASS{
    NamedCheck{.name = "TRUE", .run = [] { EXPECT_TRUE(true); }},
    NamedCheck{.name = "FALSE", .run = [] { EXPECT_FALSE(false); }},
    NamedCheck{.name = "EQ", .run = [] { EXPECT_EQ(1, 1); }},
    NamedCheck{.name = "NE", .run = [] { EXPECT_NE(1, 2); }},
    NamedCheck{.name = "LT", .run = [] { EXPECT_LT(1, 2); }},
    NamedCheck{.name = "LE", .run = [] { EXPECT_LE(1, 2); }},
    NamedCheck{.name = "GT", .run = [] { EXPECT_GT(2, 1); }},
    NamedCheck{.name = "GE", .run = [] { EXPECT_GE(2, 1); }},
    NamedCheck{.name = "STREQ", .run = [] { EXPECT_STREQ("a", "a"); }},
    NamedCheck{.name = "STRNE", .run = [] { EXPECT_STRNE("a", "b"); }},
    NamedCheck{.name = "FLOAT_EQ", .run = [] { EXPECT_FLOAT_EQ(1.0F, 1.0F); }},
    NamedCheck{.name = "DOUBLE_EQ", .run = [] { EXPECT_DOUBLE_EQ(1.0, 1.0); }},
    NamedCheck{.name = "NEAR", .run = [] { EXPECT_NEAR(1.0, 1.0, 0.5); }},
    NamedCheck{.name = "THAT", .run = [] { EXPECT_THAT(1, ACCEPTS); }},
    NamedCheck{.name = "NO_FATAL_FAILURE",
               .run = [] { EXPECT_NO_FATAL_FAILURE(do_nothing()); }},
    NamedCheck{.name = "ASSERT_TRUE", .run = [] { ASSERT_TRUE(true); }},
    NamedCheck{.name = "ASSERT_EQ", .run = [] { ASSERT_EQ(1, 1); }},
    NamedCheck{.name = "ASSERT_STREQ", .run = [] { ASSERT_STREQ("a", "a"); }},
    NamedCheck{.name = "ASSERT_THAT", .run = [] { ASSERT_THAT(1, ACCEPTS); }},
    NamedCheck{.name = "ASSERT_NO_FATAL_FAILURE",
               .run = [] { ASSERT_NO_FATAL_FAILURE(do_nothing()); }}};

constexpr std::array CHECKS_THAT_FAIL{
    NamedCheck{.name = "TRUE", .run = [] { EXPECT_TRUE(false); }},
    NamedCheck{.name = "EQ", .run = [] { EXPECT_EQ(1, 2); }},
    NamedCheck{.name = "STREQ", .run = [] { EXPECT_STREQ("a", "b"); }},
    NamedCheck{.name = "NEAR", .run = [] { EXPECT_NEAR(1.0, 2.0, 0.5); }},
    NamedCheck{.name = "THAT", .run = [] { EXPECT_THAT(1, REFUSES); }},
    NamedCheck{.name = "ASSERT_TRUE", .run = [] { ASSERT_TRUE(false); }},
    NamedCheck{.name = "ADD_FAILURE", .run = [] { ADD_FAILURE(); }},
    NamedCheck{.name = "FAIL", .run = [] { FAIL(); }}};

TEST(CheckCountTest, EachCheckThatPassesCountsOnce) {
  for (const NamedCheck& check : CHECKS_THAT_PASS) {
    EXPECT_EQ(count_of(check.run), Count{.checks = 1}) << check.name;
  }
}

TEST(CheckCountTest, EachCheckThatFailsCountsOnce) {
  for (const NamedCheck& check : CHECKS_THAT_FAIL) {
    EXPECT_EQ(count_of(check.run), Count{.checks = 1}) << check.name;
  }
}

TEST(CheckCountTest, SucceedCountsInBothNumbers) {
  EXPECT_EQ(count_of([] {
              SUCCEED();
              EXPECT_EQ(1, 1);
              SUCCEED();
            }),
            (Count{.checks = 3, .succeeds = 2}));
}

TEST(CheckCountTest, ATestWithoutAMacroHasNoCheck) {
  EXPECT_EQ(count_of(do_nothing), Count{});
}

TEST(CheckCountTest, AReportedFailureAndASkipAreNoChecks) {
  EXPECT_EQ(count_of([] {
              sueve::report_failure(std::source_location::current(), false,
                                    "reported");
              sueve::report_skip(std::source_location::current(), "reported");
            }),
            Count{});
}

TEST(CheckCountTest, ACheckThatDoesNotRunDoesNotCount) {
  EXPECT_EQ(count_of([] {
              ASSERT_EQ(1, 2);
              EXPECT_EQ(1, 1);
            }),
            Count{.checks = 1});
}

void check_one() { EXPECT_EQ(1, 1); }

TEST(CheckCountTest, AStatementOfNoFatalFailureCountsItsChecksToo) {
  EXPECT_EQ(count_of([] { EXPECT_NO_FATAL_FAILURE(check_one()); }),
            Count{.checks = 2});
}

// The destructor counts directly: a macro can throw while it makes a message.
class CheckedFixture : public sueve::Test {
 public:
  CheckedFixture() { check_one(); }
  ~CheckedFixture() override {
    sueve::detail::record_check(sueve::detail::CheckKind::TESTED);
  }
  CheckedFixture(const CheckedFixture&) = delete;
  CheckedFixture& operator=(const CheckedFixture&) = delete;

 protected:
  void set_up() override { check_one(); }
  void tear_down() override { check_one(); }

 private:
  void sueve_detail_body() override { check_one(); }
};

TEST(CheckCountTest, EachStepOfTheTestCaseCounts) {
  EXPECT_EQ(count_of(&sueve::detail::run_test_object<CheckedFixture>),
            Count{.checks = 5});
}

TEST(CheckCountTest, SuiteHooksDoNotCount) {
  const std::vector<Count> counts = counts_of_tests({case_of(
      "A", "1", check_one, {.set_up = check_one, .tear_down = check_one})});
  EXPECT_EQ(counts, std::vector<Count>{{.checks = 1}});
}

TEST(CheckCountTest, EachTestCaseHasItsOwnCount) {
  const std::vector<Count> counts = counts_of_tests(
      {case_of("A", "1", check_one), case_of("A", "2", do_nothing),
       case_of("A", "3", [] { SUCCEED(); })});
  EXPECT_EQ(counts, (std::vector<Count>{
                        {.checks = 1}, {}, {.checks = 1, .succeeds = 1}}));
}

std::vector<Count> nested_counts;

TEST(CheckCountTest, ANestedRunDoesNotCountForTheOuterTestCase) {
  const Count outer = count_of([] {
    check_one();
    nested_counts = counts_of_tests({case_of("B", "1", check_one)});
  });
  EXPECT_EQ(outer, Count{.checks = 1});
  EXPECT_EQ(nested_counts, std::vector<Count>{{.checks = 1}});
}

class CheckingReporter final : public sueve::Reporter {
 public:
  void on_test_start(const TestCase& /*test_case*/) override { check_one(); }
  void on_assertion_failed(const TestCase& /*test_case*/,
                           const sueve::Failure& /*failure*/) override {
    check_one();
  }
};

TEST(CheckCountTest, TheChecksOfAReporterDoNotCount) {
  CheckingReporter reporter;
  EXPECT_EQ(count_of(
                [] {
                  ADD_FAILURE();
                  check_one();
                },
                &reporter),
            Count{.checks = 2});
}

TEST(CheckCountTest, ACheckInATrialDoesNotCount) {
  EXPECT_EQ(count_of([] {
              check_one();
              {
                const sueve::detail::TrialScope trial;
                check_one();
                SUCCEED();
              }
              check_one();
            }),
            Count{.checks = 2});
}

void check_in_another_thread() {
  std::thread([] {
    check_one();
    SUCCEED();
  }).join();
}

TEST(CheckCountTest, TheChecksOfAnotherThreadDoNotCount) {
  EXPECT_EQ(count_of(check_in_another_thread), Count{});
  EXPECT_EQ(count_of([] {
              check_one();
              check_in_another_thread();
              SUCCEED();
            }),
            (Count{.checks = 2, .succeeds = 1}));
}

TEST(CheckCountTest, TheThreadOfTheRunCountsAgainAfterANestedRun) {
  EXPECT_EQ(count_of([] {
              counts_of_tests({case_of("B", "1", check_one)});
              check_one();
              check_in_another_thread();
            }),
            Count{.checks = 1});
}

TEST(CheckCountTest, ARunInAnotherThreadCountsItsChecks) {
  static Count count;
  std::thread([] { count = count_of(check_one); }).join();
  EXPECT_EQ(count, Count{.checks = 1});
}

}  // namespace
