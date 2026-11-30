#include <array>
#include <string>
#include <string_view>
#include <vector>

#include "core/sueve_core_runner.hpp"
#include "core/test_core_event_recorder.hpp"
#include "core/test_core_fake_host.hpp"
#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_core_run_config.hpp"
#include "sueve/sueve_core_test_case.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

using sueve::Kind;
using sueve::RunConfig;
using sueve::TestCase;
using Lines = std::vector<std::string>;

struct Run {
  int exit_code = -1;
  Lines events;
  std::string output;
};

Run run(const std::vector<TestCase>& tests, const RunConfig& config) {
  sueve_test::FakeHost host;
  sueve_test::EventRecorder recorder;
  const std::array<sueve::Reporter*, 1> reporters{&recorder};
  const int exit_code =
      sueve::detail::run_tests(tests, config, host, reporters);
  return {.exit_code = exit_code,
          .events = recorder.events(),
          .output = host.text()};
}

TestCase make_test(Kind kind, std::string_view suite, std::string_view name,
                   sueve::RunFn body) {
  return {.kind = kind, .suite = suite, .name = name, .run = body};
}

void pass() {}

std::vector<TestCase> one_test_of_each_kind() {
  return {make_test(Kind::UNIT, "Unit", "1", pass),
          make_test(Kind::BENCH, "Mixed", "1", pass),
          make_test(Kind::UNIT, "Mixed", "2", pass),
          make_test(Kind::PROPERTY, "Other", "1", pass),
          make_test(Kind::CHAOS, "Other", "2", pass),
          make_test(Kind::FUZZ, "Other", "3", pass),
          make_test(Kind::IMAGE, "Other", "4", pass),
          make_test(Kind::BENCH, "Bench", "1", pass)};
}

TEST(RunnerBenchTest, BenchRunsOnlyTheBenchmarks) {
  const Run result = run(one_test_of_each_kind(), {.bench = true});
  EXPECT_EQ(result.exit_code, 0);
  EXPECT_EQ(result.events,
            (Lines{"run_start 2", "iteration_start 1", "suite_start Mixed",
                   "test_start Mixed.1", "test_end Mixed.1 PASSED",
                   "suite_end Mixed", "suite_start Bench", "test_start Bench.1",
                   "test_end Bench.1 PASSED", "suite_end Bench",
                   "iteration_end 1", "run_end 0"}));
}

TEST(RunnerBenchTest, BenchAndTheFilterSelectTogether) {
  const RunConfig config{
      .filter = "*.1-Bench.*", .list_tests = true, .bench = true};
  EXPECT_EQ(run(one_test_of_each_kind(), config).output, "Mixed.1\n");
}

TEST(RunnerBenchTest, AListHasTheTestsThatTheSameFlagsRun) {
  EXPECT_EQ(
      run(one_test_of_each_kind(), {.list_tests = true, .bench = true}).output,
      "Mixed.1\nBench.1\n");
  EXPECT_EQ(run(one_test_of_each_kind(), {.list_tests = true}).output,
            "Unit.1\nMixed.1\nMixed.2\nOther.1\nOther.2\nOther.3\nOther.4\n"
            "Bench.1\n");
}

}  // namespace
