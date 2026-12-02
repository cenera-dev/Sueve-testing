#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "core/sueve_core_context_impl.hpp"
#include "core/sueve_core_runner.hpp"
#include "core/test_core_fake_host.hpp"
#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_core_test_case.hpp"
#include "sueve/sueve_unit.hpp"

// The assertions come after the end of each tested run: in the run, a failed
// assertion would go to the tested context and not to the running test.

namespace {

using sueve::BenchResult;
using sueve::PropertyResult;
using sueve::TestCase;
using sueve::TestResult;
using sueve::detail::attach_bench_result;
using sueve::detail::attach_property_result;
using sueve::detail::begin_suite_scope;
using sueve::detail::begin_test_case;
using sueve::detail::EarlierFailures;
using sueve::detail::end_suite_scope;
using sueve::detail::end_test_case;
using sueve::detail::RunScope;

constexpr TestCase case_of(std::string_view suite, std::string_view name,
                           sueve::RunFn run = nullptr) {
  return {.suite = suite,
          .name = name,
          .location = {},
          .run = run,
          .suite_hooks = {}};
}

constexpr TestCase TEST_CASE = case_of("Outer", "Case");

bool attach_bench(std::uint64_t iterations) {
  return attach_bench_result(
      BenchResult{.iterations = iterations, .samples_ns = {1.5, 2.5}});
}

bool attach_property(std::size_t cases) {
  return attach_property_result(PropertyResult{
      .cases = cases, .counterexample = {{.name = "x", .text = "1"}}});
}

TEST(PayloadTest, ABenchResultGoesToTheTestResult) {
  bool attached = false;
  TestResult result;
  {
    const RunScope scope(EarlierFailures::KEEP);
    begin_test_case(TEST_CASE, {});
    attached = attach_bench(4);
    result = end_test_case();
  }
  EXPECT_TRUE(attached);
  ASSERT_TRUE(result.bench.has_value());
  const BenchResult bench = result.bench.value_or(BenchResult{});
  EXPECT_EQ(bench.iterations, 4U);
  EXPECT_EQ(bench.samples_ns, (std::vector{1.5, 2.5}));
  EXPECT_FALSE(result.property.has_value());
}

TEST(PayloadTest, APropertyResultGoesToTheTestResult) {
  bool attached = false;
  TestResult result;
  {
    const RunScope scope(EarlierFailures::KEEP);
    begin_test_case(TEST_CASE, {});
    attached = attach_property(5);
    result = end_test_case();
  }
  EXPECT_TRUE(attached);
  ASSERT_TRUE(result.property.has_value());
  const PropertyResult property = result.property.value_or(PropertyResult{});
  EXPECT_EQ(property.cases, 5U);
  ASSERT_EQ(property.counterexample.size(), 1U);
  EXPECT_EQ(property.counterexample[0].text, "1");
  EXPECT_FALSE(result.bench.has_value());
}

TEST(PayloadTest, ALaterResultReplacesTheEarlierOne) {
  TestResult result;
  {
    const RunScope scope(EarlierFailures::KEEP);
    begin_test_case(TEST_CASE, {});
    attach_bench(1);
    attach_property(1);
    attach_bench(2);
    attach_property(3);
    result = end_test_case();
  }
  EXPECT_EQ(result.bench.value_or(BenchResult{}).iterations, 2U);
  EXPECT_EQ(result.property.value_or(PropertyResult{}).cases, 3U);
}

TEST(PayloadTest, TheNextTestCaseHasNoResult) {
  TestResult next;
  {
    const RunScope scope(EarlierFailures::KEEP);
    begin_test_case(TEST_CASE, {});
    attach_bench(1);
    attach_property(1);
    end_test_case();
    begin_test_case(TEST_CASE, {});
    next = end_test_case();
  }
  EXPECT_FALSE(next.bench.has_value());
  EXPECT_FALSE(next.property.has_value());
}

struct Outside {
  std::array<bool, 4> attached{true, true, true, true};
  bool sent = true;
  std::size_t suite_failures = 99;
};

Outside attach_outside_a_test_case() {
  Outside seen;
  seen.attached[0] = attach_bench(1);
  seen.attached[1] = attach_property(1);
  begin_suite_scope({});
  seen.attached[2] = attach_bench(1);
  seen.attached[3] = attach_property(1);
  seen.suite_failures = end_suite_scope().size();
  seen.sent = sueve::detail::send_run_level_failures({});
  return seen;
}

TEST(PayloadTest, OutsideATestCaseNothingIsKept) {
  Outside seen;
  TestResult ended;
  {
    const RunScope scope(EarlierFailures::KEEP);
    seen = attach_outside_a_test_case();
    ended = end_test_case();
  }
  EXPECT_EQ(seen.attached, (std::array<bool, 4>{}));
  EXPECT_EQ(seen.suite_failures, 0U);
  EXPECT_FALSE(seen.sent);
  EXPECT_FALSE(ended.bench.has_value());
  EXPECT_FALSE(ended.property.has_value());
}

class ResultRecorder final : public sueve::Reporter {
 public:
  void on_test_end(const TestResult& result) override {
    _results.push_back(result);
  }
  const std::vector<TestResult>& results() const { return _results; }

 private:
  std::vector<TestResult> _results;
};

std::vector<TestResult> results_of(const std::vector<TestCase>& tests) {
  sueve_test::FakeHost host;
  ResultRecorder recorder;
  const std::array<sueve::Reporter*, 1> reporters{&recorder};
  sueve::detail::run_tests(tests, {}, host, reporters);
  return recorder.results();
}

void attach_around_nested_run() {
  attach_bench(1);
  results_of({case_of("I", "1", [] {
    attach_bench(2);
    attach_property(2);
  })});
}

TEST(PayloadTest, TheReportersGetTheResultOfTheirOwnRun) {
  const std::vector<TestResult> results = results_of(
      {case_of("A", "1", attach_around_nested_run), case_of("A", "2", [] {})});
  ASSERT_EQ(results.size(), 2U);
  EXPECT_EQ(results[0].bench.value_or(BenchResult{}).iterations, 1U);
  EXPECT_FALSE(results[0].property.has_value());
  EXPECT_FALSE(results[1].bench.has_value());
}

}  // namespace
