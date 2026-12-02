#include <algorithm>
#include <cstdint>
#include <source_location>
#include <span>
#include <string_view>
#include <vector>

#include "sueve/sueve_bench.hpp"
#include "sueve/sueve_core_registry.hpp"
#include "sueve/sueve_core_test_case.hpp"
#include "sueve/sueve_unit_test.hpp"
#include "unit/test_unit_expanded_text.hpp"

#define BENCH_SUITE WrongSuite
#define BENCH_NAME WrongName

namespace {

static_assert(SUEVE_EXPANDED_TEXT(BENCHMARK) == "BENCHMARK");

// One entry for each call of a body: its iterations.
std::vector<int> calls;

void count_iterations(sueve::BenchState& bench) {
  int iterations = 0;
  while (bench.keep_running()) {
    ++iterations;
  }
  calls.push_back(iterations);
}

constexpr std::uint_least32_t SHORT_LINE = __LINE__ + 1;
BENCHMARK(BenchMacroPlain, Short) { count_iterations(bench); }
constexpr std::uint_least32_t LONG_LINE = __LINE__ + 1;
SUEVE_BENCHMARK(BenchMacroPlain, Long) { count_iterations(bench); }
constexpr std::uint_least32_t MACRO_NAME_LINE = __LINE__ + 1;
BENCHMARK(BENCH_SUITE, BENCH_NAME) { count_iterations(bench); }
constexpr std::uint_least32_t LONG_MACRO_NAME_LINE = __LINE__ + 1;
SUEVE_BENCHMARK(BENCH_SUITE, BENCH_SUITE) { count_iterations(bench); }

sueve::TestCase registered_test(std::string_view suite, std::string_view name) {
  const std::span<const sueve::TestCase> tests = sueve::registered_tests();
  const auto found =
      std::ranges::find_if(tests, [&](const sueve::TestCase& test_case) {
        return test_case.suite == suite && test_case.name == name;
      });
  return found == tests.end() ? sueve::TestCase{} : *found;
}

// A suite with two base classes is a registration error.
TEST(BenchMacroPlain, ATestCanBeInTheSuite) {
  const void* const fixture_id =
      registered_test("BenchMacroPlain", "ATestCanBeInTheSuite").fixture_id;
  EXPECT_NE(fixture_id, nullptr);
  EXPECT_EQ(fixture_id, registered_test("BenchMacroPlain", "Short").fixture_id);
}

void expect_registered(std::string_view suite, std::string_view name,
                       std::uint_least32_t line) {
  const sueve::TestCase test_case = registered_test(suite, name);
  EXPECT_EQ(test_case.name, name);
  EXPECT_EQ(test_case.kind, sueve::Kind::BENCH) << name;
  EXPECT_EQ(test_case.location.line(), line) << name;
  EXPECT_STREQ(test_case.location.file_name(),
               std::source_location::current().file_name());
  EXPECT_EQ(test_case.suite_hooks.set_up, nullptr) << name;
  EXPECT_EQ(test_case.suite_hooks.tear_down, nullptr) << name;
  EXPECT_EQ(test_case.fixture_id, sueve::detail::fixture_id_of<sueve::Test>())
      << name;
}

TEST(BenchMacroTest, EachMacroRegistersItsBenchmark) {
  expect_registered("BenchMacroPlain", "Short", SHORT_LINE);
  expect_registered("BenchMacroPlain", "Long", LONG_LINE);
}

TEST(BenchMacroTest, ANameThatIsAMacroStaysAsWritten) {
  expect_registered("BENCH_SUITE", "BENCH_NAME", MACRO_NAME_LINE);
  expect_registered("BENCH_SUITE", "BENCH_SUITE", LONG_MACRO_NAME_LINE);
}

void expect_one_pass(std::string_view suite, std::string_view name) {
  const sueve::RunFn run = registered_test(suite, name).run;
  ASSERT_NE(run, nullptr);
  calls.clear();
  run();
  EXPECT_EQ(calls, std::vector{1}) << suite << '.' << name;
}

TEST(BenchMacroTest, TheRunFunctionOfEachMacroCallsTheBody) {
  expect_one_pass("BenchMacroPlain", "Short");
  expect_one_pass("BenchMacroPlain", "Long");
  expect_one_pass("BENCH_SUITE", "BENCH_NAME");
  expect_one_pass("BENCH_SUITE", "BENCH_SUITE");
}

TEST(BenchMacroTest, TheClassNameHasTheFormOfATest) {
  constexpr std::string_view written =
      SUEVE_EXPANDED_TEXT(BENCHMARK(Suite, Name));
  EXPECT_NE(written.find("class Suite_Name_SueveTest "), written.npos);
}

}  // namespace
