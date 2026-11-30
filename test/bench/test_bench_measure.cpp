#include <array>
#include <cstdint>
#include <limits>
#include <string>
#include <vector>

#include "bench/sueve_bench_measure.hpp"
#include "bench/sueve_bench_sample.hpp"
#include "bench/test_bench_fake_run.hpp"
#include "sueve/sueve_bench_benchmark.hpp"
#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_unit.hpp"

// The assertions come after the end of each tested run: in the run, a failed
// assertion would go to the tested context and not to the running test.

namespace {

using sueve::BenchResult;
using sueve::BenchState;
using sueve::TestStatus;
using sueve::detail::BenchBody;
using sueve::detail::BenchScale;
using sueve::detail::last_published_address;
using sueve::detail::MAX_BENCH_ITERATIONS;
using sueve::detail::next_bench_iterations;
using sueve_test::BenchMode;
using sueve_test::BenchOutcome;
using sueve_test::BenchRun;
using sueve_test::BenchSetup;
using sueve_test::messages_of;

using Counts = std::vector<std::uint64_t>;
using Lines = std::vector<std::string>;
using Numbers = std::vector<double>;

constexpr std::int64_t MS = 1'000'000;
constexpr std::int64_t US = 1'000;
constexpr std::int64_t SMALLEST_TIME = std::numeric_limits<std::int64_t>::min();
constexpr std::int64_t LARGEST_TIME = std::numeric_limits<std::int64_t>::max();
constexpr int LARGEST_INT = std::numeric_limits<int>::max();

const BenchSetup PASS{.mode = BenchMode::PASS};

// With an iteration of 10 ms, the second call is the first one of the warm-up,
// and the call 12 is the first sample.
constexpr int SCALING_CALL = 1;
constexpr int WARM_UP_CALL = 5;
constexpr int SAMPLE_CALL = 13;
constexpr std::array CALLS_OF_EACH_STAGE{SCALING_CALL, WARM_UP_CALL,
                                         SAMPLE_CALL};

int bad_call = 0;

bool is_bad_call() { return BenchRun::call() == bad_call; }

BenchOutcome run_with_bad_call(BenchBody body, int call) {
  bad_call = call;
  return BenchRun::run(body, {.max_iterations = 100});
}

BenchResult payload_of(const BenchOutcome& outcome) {
  return outcome.result.bench.value_or(BenchResult{});
}

void expect_no_payload(const BenchOutcome& outcome, TestStatus status) {
  EXPECT_FALSE(outcome.result.bench.has_value());
  EXPECT_EQ(static_cast<int>(outcome.result.status), static_cast<int>(status));
}

// A failure of the body has its own location, so only the others are checked.
void expect_location_of_benchmark(const sueve::Failure& failure) {
  if (failure.message.starts_with("The ")) {
    EXPECT_EQ(failure.file, BenchRun::location().file_name());
    EXPECT_EQ(failure.line, BenchRun::location().line());
  }
}

void expect_failed(const BenchOutcome& outcome, const std::string& message) {
  expect_no_payload(outcome, TestStatus::FAILED);
  EXPECT_EQ(messages_of(outcome), Lines{message});
  for (const sueve::Failure& failure : outcome.result.failures) {
    expect_location_of_benchmark(failure);
  }
}

void expect_stopped(const BenchOutcome& outcome, int call,
                    const std::string& message) {
  expect_failed(outcome, message);
  EXPECT_EQ(outcome.calls, call);
}

void one_ms(BenchState& bench) { BenchRun::loop(bench, MS); }
void ten_ms(BenchState& bench) { BenchRun::loop(bench, 10 * MS); }

TEST(BenchMeasureTest, ScalesWarmsUpAndTakesTheSamples) {
  const BenchOutcome outcome = BenchRun::run(one_ms);
  Counts expected(2 + 10 + 5, 10);
  expected.front() = 1;
  EXPECT_EQ(outcome.iterations, expected);
  const BenchResult payload = payload_of(outcome);
  EXPECT_EQ(payload.iterations, 10U);
  EXPECT_EQ(payload.samples_ns, Numbers(5, 1e6));
  EXPECT_EQ(static_cast<int>(outcome.result.status),
            static_cast<int>(TestStatus::PASSED));
  EXPECT_EQ(messages_of(outcome), Lines{});
}

TEST(BenchMeasureTest, TakesTheSamplesOfTheConfig) {
  const BenchOutcome outcome = BenchRun::run(one_ms, {.samples = 7});
  EXPECT_EQ(payload_of(outcome).samples_ns.size(), 7U);
  EXPECT_EQ(outcome.calls, 2 + 10 + 7);
}

void call_number_of_ms(BenchState& bench) {
  BenchRun::loop(bench, BenchRun::call() * MS);
}

// The calls 2 to 14 are the warm-up: 2 ms to 14 ms, together 104 ms.
TEST(BenchMeasureTest, TheSamplesComeAfterTheWarmUpInRunOrder) {
  const BenchOutcome outcome = BenchRun::run(call_number_of_ms, {.time_ms = 1});
  const BenchResult payload = payload_of(outcome);
  EXPECT_EQ(payload.iterations, 1U);
  EXPECT_EQ(payload.samples_ns, (Numbers{15e6, 16e6, 17e6, 18e6, 19e6}));
}

TEST(BenchMeasureTest, FillsTheStatistics) {
  const BenchResult payload =
      payload_of(BenchRun::run(call_number_of_ms, {.time_ms = 1}));
  EXPECT_EQ(payload.median_ns, 17e6);
  EXPECT_EQ(payload.low_ns, 15e6);
  EXPECT_EQ(payload.high_ns, 19e6);
  EXPECT_EQ(payload.min_ns, 15e6);
  EXPECT_EQ(payload.max_ns, 19e6);
}

void code_around_the_loop(BenchState& bench) {
  BenchRun::timer().advance_ns(3 * MS);
  BenchRun::loop(bench, 10 * MS);
  BenchRun::timer().advance_ns(7 * MS);
}

// The warm-up takes 5 calls: the code around the loop is part of its 100 ms.
TEST(BenchMeasureTest, TheCodeOutsideTheLoopRunsForEachSampleAndIsNotTimed) {
  const BenchOutcome outcome = BenchRun::run(code_around_the_loop);
  EXPECT_EQ(payload_of(outcome).samples_ns, Numbers(5, 10e6));
  EXPECT_EQ(outcome.calls, 1 + 5 + 5);
}

TEST(BenchMeasureTest, ReadsTheTimerTwoTimesForEachSample) {
  const BenchOutcome outcome = BenchRun::run(one_ms);
  EXPECT_EQ(outcome.calls, 17);
  EXPECT_EQ(outcome.timer_reads, 34);
}

TEST(BenchMeasureTest, ALongSampleIsWarmUpEnough) {
  const BenchOutcome outcome =
      BenchRun::run([](BenchState& bench) { BenchRun::loop(bench, 100 * MS); });
  EXPECT_EQ(outcome.calls, 1 + 1 + 5);
}

TEST(BenchMeasureTest, ASampleBelowTheWarmUpIsNotEnough) {
  const BenchOutcome outcome = BenchRun::run(
      [](BenchState& bench) { BenchRun::loop(bench, (100 * MS) - 1); });
  EXPECT_EQ(outcome.calls, 1 + 2 + 5);
}

TEST(BenchMeasureTest, ASampleOfExactlyTheTargetEndsTheScaling) {
  EXPECT_EQ(payload_of(BenchRun::run(ten_ms)).iterations, 1U);
}

TEST(BenchMeasureTest, ASampleBelowTheTargetDoesNotEndTheScaling) {
  const BenchOutcome outcome = BenchRun::run(
      [](BenchState& bench) { BenchRun::loop(bench, (10 * MS) - 1); });
  EXPECT_EQ(payload_of(outcome).iterations, 2U);
}

void hundred_us(BenchState& bench) { BenchRun::loop(bench, 100 * US); }

TEST(BenchMeasureTest, TheIterationsStopAtTheMaximum) {
  const BenchOutcome outcome =
      BenchRun::run(hundred_us, {.max_iterations = 50});
  EXPECT_EQ(payload_of(outcome).iterations, 50U);
  ASSERT_GE(outcome.iterations.size(), 3U);
  EXPECT_EQ(outcome.iterations[0], 1U);
  EXPECT_EQ(outcome.iterations[1], 10U);
  EXPECT_EQ(outcome.iterations[2], 50U);
  EXPECT_EQ(payload_of(outcome).samples_ns, Numbers(5, 1e5));
}

TEST(BenchMeasureTest, ATimeBelowTheMinimumIsTheMinimum) {
  for (const int time_ms : {0, -1, std::numeric_limits<int>::min()}) {
    const BenchOutcome outcome =
        BenchRun::run(hundred_us, {.time_ms = time_ms, .max_iterations = 1000});
    EXPECT_EQ(payload_of(outcome).iterations, 10U) << time_ms;
  }
}

TEST(BenchMeasureTest, TheLargestTimeDoesNotOverflow) {
  const BenchOutcome outcome = BenchRun::run(
      [](BenchState& bench) { BenchRun::loop(bench, 2'000'000'000 * MS); },
      {.time_ms = LARGEST_INT});
  EXPECT_EQ(payload_of(outcome).iterations, 2U);
}

TEST(BenchMeasureTest, WithoutSamplesItFails) {
  for (const int samples : {0, -1}) {
    expect_failed(BenchRun::run(ten_ms, {.samples = samples}),
                  "fatal The benchmark has no valid samples.");
  }
}

// The timer shows only complete ticks of 100 us.
class CoarseClock {
 public:
  static void start() { _exact_ns = 0; }
  static void loop(BenchState& bench, std::int64_t ns_per_iteration) {
    while (bench.keep_running()) {
      _exact_ns += ns_per_iteration;
      BenchRun::timer().set_ns(_exact_ns - (_exact_ns % (100 * US)));
    }
  }

 private:
  static inline std::int64_t _exact_ns = 0;
};

void slow_first_call(BenchState& bench) {
  CoarseClock::loop(bench, BenchRun::call() == 1 ? 20 * MS : US);
}

// The calls 2 and 3 take 0 ns, the calls 4 and 5 are too short.
TEST(BenchWarmUpTest, ASlowFirstIterationDoesNotSetTheIterations) {
  CoarseClock::start();
  const BenchOutcome outcome = BenchRun::run(slow_first_call);
  EXPECT_EQ(messages_of(outcome), Lines{});
  EXPECT_EQ(payload_of(outcome).iterations, 10'000U);
  EXPECT_EQ(payload_of(outcome).samples_ns, Numbers(5, 1e3));
}

BenchOutcome run_with_warm_up_sample(BenchBody body) {
  bad_call = WARM_UP_CALL;
  return BenchRun::run(body, {.max_iterations = 100});
}

TEST(BenchWarmUpTest, ASampleOfHalfOfTheTargetDoesNotGrow) {
  const BenchOutcome outcome = run_with_warm_up_sample([](BenchState& bench) {
    BenchRun::loop(bench, is_bad_call() ? 5 * MS : 10 * MS);
  });
  EXPECT_EQ(outcome.iterations, Counts(1 + 11 + 5, 1));
}

TEST(BenchWarmUpTest, ASampleBelowHalfOfTheTargetGrows) {
  const BenchOutcome outcome = run_with_warm_up_sample([](BenchState& bench) {
    BenchRun::loop(bench, is_bad_call() ? (5 * MS) - 1 : 10 * MS);
  });
  ASSERT_GE(outcome.iterations.size(), 6U);
  EXPECT_EQ(outcome.iterations[4], 1U);
  EXPECT_EQ(outcome.iterations[5], 3U);
  EXPECT_EQ(payload_of(outcome).iterations, 3U);
  EXPECT_EQ(payload_of(outcome).samples_ns, Numbers(5, 10e6));
}

void long_set_up_and_slow_first_call(BenchState& bench) {
  BenchRun::timer().advance_ns(200 * MS);
  BenchRun::loop(bench, BenchRun::call() == 1 ? 10 * MS : 100 * US);
}

// The first sample of the warm-up already takes 100 ms with its set-up.
TEST(BenchWarmUpTest, TheWarmUpDoesNotEndWithASampleThatIsTooShort) {
  const BenchOutcome outcome = BenchRun::run(long_set_up_and_slow_first_call);
  EXPECT_EQ(outcome.iterations,
            (Counts{1, 1, 10, 100, 100, 100, 100, 100, 100}));
  EXPECT_EQ(payload_of(outcome).samples_ns, Numbers(5, 1e5));
}

// The calls: one to scale, 1000 for the warm-up, then the samples.
TEST(BenchWarmUpTest, TheWarmUpEndsWhenTheTimerNearlyStands) {
  const BenchOutcome outcome =
      BenchRun::run([](BenchState& bench) { BenchRun::loop(bench, 1); },
                    {.max_iterations = 1});
  EXPECT_EQ(outcome.calls, 1 + 1000 + 5);
  EXPECT_EQ(payload_of(outcome).samples_ns, Numbers(5, 1));
}

// The warm-up of 100 ms has 200 samples of half of the shortest time.
TEST(BenchWarmUpTest, TheBoundDoesNotStopAUsualWarmUp) {
  const BenchOutcome outcome = BenchRun::run(
      [](BenchState& bench) {
        BenchRun::loop(bench, BenchRun::call() == 1 ? MS : 500 * US);
      },
      {.time_ms = 1});
  EXPECT_EQ(outcome.calls, 1 + 200 + 5);
}

TEST(BenchScalingTest, TheGrowthFollowsTheElapsedTime) {
  constexpr BenchScale scale{.target_ns = 100};
  EXPECT_EQ(next_bench_iterations(scale, 7, 99), 14U);
  EXPECT_EQ(next_bench_iterations(scale, 7, 51), 14U);
  EXPECT_EQ(next_bench_iterations(scale, 7, 50), 21U);
  EXPECT_EQ(next_bench_iterations(scale, 7, 12), 63U);
  EXPECT_EQ(next_bench_iterations(scale, 7, 11), 70U);
}

TEST(BenchScalingTest, TheGrowthIsAtMostTen) {
  constexpr BenchScale scale{.target_ns = 100};
  EXPECT_EQ(next_bench_iterations(scale, 7, 10), 70U);
  EXPECT_EQ(next_bench_iterations(scale, 7, 1), 70U);
  EXPECT_EQ(next_bench_iterations(scale, 7, 0), 70U);
}

TEST(BenchScalingTest, TheMaximumIsFixed) {
  constexpr BenchScale scale{.target_ns = 100};
  EXPECT_EQ(MAX_BENCH_ITERATIONS, 1'000'000'000U);
  EXPECT_EQ(next_bench_iterations(scale, 100'000'000, 0), 1'000'000'000U);
  EXPECT_EQ(next_bench_iterations(scale, 100'000'001, 0), 1'000'000'000U);
  EXPECT_EQ(next_bench_iterations(scale, 99'999'999, 0), 999'999'990U);
  EXPECT_EQ(next_bench_iterations(scale, 500'000'001, 99), 1'000'000'000U);
}

TEST(BenchScalingTest, ALargeMaximumDoesNotOverflow) {
  constexpr std::uint64_t largest = std::numeric_limits<std::uint64_t>::max();
  constexpr BenchScale scale{.target_ns = 100, .max_iterations = largest};
  EXPECT_EQ(next_bench_iterations(scale, (largest / 10) + 1, 0), largest);
}

TEST(BenchTimerTest, ATimerThatDoesNotMoveFailsAtTheMaximum) {
  const BenchOutcome outcome =
      BenchRun::run([](BenchState& bench) { BenchRun::loop(bench, 0); },
                    {.max_iterations = 1000});
  expect_failed(outcome, "fatal The timer did not move during the benchmark.");
  EXPECT_EQ(outcome.iterations, (Counts{1, 10, 100, 1000}));
}

TEST(BenchTimerTest, ATimerThatMovesOnlyOutsideTheLoopFails) {
  expect_failed(BenchRun::run(
                    [](BenchState& bench) {
                      BenchRun::timer().advance_ns(50 * MS);
                      BenchRun::loop(bench, 0);
                    },
                    {.max_iterations = 100}),
                "fatal The timer did not move during the benchmark.");
}

void stop_the_timer_in_bad_call(BenchState& bench) {
  BenchRun::timer().advance_ns(1);
  BenchRun::loop(bench, is_bad_call() ? 0 : 10 * MS);
}

TEST(BenchTimerTest, ATimerThatDoesNotMoveInASampleFails) {
  expect_stopped(run_with_bad_call(stop_the_timer_in_bad_call, SAMPLE_CALL),
                 SAMPLE_CALL,
                 "fatal The timer did not move during the benchmark.");
}

void stop_the_timer_from_bad_call(BenchState& bench) {
  BenchRun::loop(bench, BenchRun::call() >= bad_call ? 0 : 10 * MS);
}

TEST(BenchTimerTest, ATimerThatStopsInTheWarmUpFailsAtTheMaximum) {
  const BenchOutcome outcome =
      run_with_bad_call(stop_the_timer_from_bad_call, WARM_UP_CALL);
  expect_failed(outcome, "fatal The timer did not move during the benchmark.");
  EXPECT_EQ(outcome.iterations, (Counts{1, 1, 1, 1, 1, 10, 100}));
}

void turn_the_timer_back_in_bad_call(BenchState& bench) {
  BenchRun::loop(bench, is_bad_call() ? -1 : 10 * MS);
}

TEST(BenchTimerTest, ATimerThatGoesBackwardsInTheLoopStopsEachStage) {
  for (const int call : CALLS_OF_EACH_STAGE) {
    expect_stopped(run_with_bad_call(turn_the_timer_back_in_bad_call, call),
                   call,
                   "fatal The timer went backwards during the benchmark.");
  }
}

void turn_the_timer_back_before_bad_call(BenchState& bench) {
  BenchRun::timer().advance_ns(is_bad_call() ? -1 : 0);
  BenchRun::loop(bench, 10 * MS);
}

TEST(BenchTimerTest, ATimerThatGoesBackwardsBetweenTwoSamplesStopsEachStage) {
  for (const int call : {WARM_UP_CALL, SAMPLE_CALL}) {
    expect_stopped(run_with_bad_call(turn_the_timer_back_before_bad_call, call),
                   call,
                   "fatal The timer went backwards during the benchmark.");
  }
}

void restart_the_timer(BenchState& bench) {
  BenchRun::timer().set_ns(0);
  BenchRun::loop(bench, 10 * MS);
}

TEST(BenchTimerTest, ATimerThatStartsAgainForEachSampleDoesNotHang) {
  expect_stopped(BenchRun::run(restart_the_timer), 2,
                 "fatal The timer went backwards during the benchmark.");
}

TEST(BenchTimerTest, NegativeTimesAreUsual) {
  const BenchOutcome outcome = BenchRun::run([](BenchState& bench) {
    if (BenchRun::call() == 1) {
      BenchRun::timer().set_ns(SMALLEST_TIME);
    }
    BenchRun::loop(bench, 10 * MS);
  });
  EXPECT_EQ(payload_of(outcome).samples_ns, Numbers(5, 10e6));
}

void jump_over_all_times(BenchState& bench) {
  while (bench.keep_running()) {
    BenchRun::timer().set_ns(LARGEST_TIME);
  }
}

void use_all_times_in_bad_call(BenchState& bench) {
  if (is_bad_call()) {
    jump_over_all_times(bench);
    return;
  }
  if (BenchRun::call() == 1) {
    BenchRun::timer().set_ns(SMALLEST_TIME);
  }
  BenchRun::loop(bench, 100 * MS);
}

// The call 2 is the warm-up, so the call 3 is the only sample.
TEST(BenchTimerTest, TheLongestTimeOfASampleIsExact) {
  bad_call = 3;
  const BenchOutcome outcome =
      BenchRun::run(use_all_times_in_bad_call, {.samples = 1});
  EXPECT_EQ(payload_of(outcome).samples_ns,
            Numbers{18446744073709551615.0 - 2e8});
}

void use_all_times_in_two_calls(BenchState& bench) {
  if (BenchRun::call() == 1) {
    BenchRun::timer().set_ns(SMALLEST_TIME);
  }
  while (bench.keep_running()) {
    BenchRun::timer().set_ns(BenchRun::call() == 1 ? 0 : LARGEST_TIME);
  }
}

// The first sample is longer than the largest signed time.
TEST(BenchTimerTest, TheScalingTakesALongSample) {
  expect_stopped(BenchRun::run(use_all_times_in_two_calls), 3,
                 "fatal The timer did not move during the benchmark.");
}

void fail_in_bad_call(BenchState& bench) {
  EXPECT_FALSE(is_bad_call());
  ten_ms(bench);
}

void fail_after_the_loop_in_bad_call(BenchState& bench) {
  ten_ms(bench);
  ASSERT_FALSE(is_bad_call());
}

TEST(BenchFailureTest, AFailureThatIsNotFatalStopsEachStage) {
  for (const int call : CALLS_OF_EACH_STAGE) {
    const BenchOutcome outcome = run_with_bad_call(fail_in_bad_call, call);
    expect_no_payload(outcome, TestStatus::FAILED);
    EXPECT_EQ(outcome.calls, call);
    EXPECT_EQ(outcome.result.failures.size(), 1U);
  }
}

TEST(BenchFailureTest, AFatalFailureAfterTheLoopStopsEachStage) {
  for (const int call : CALLS_OF_EACH_STAGE) {
    const BenchOutcome outcome =
        run_with_bad_call(fail_after_the_loop_in_bad_call, call);
    expect_no_payload(outcome, TestStatus::FAILED);
    EXPECT_EQ(outcome.calls, call);
    EXPECT_EQ(outcome.result.failures.size(), 1U);
  }
}

// The failure of the body is the only one, also when the timer is wrong.
TEST(BenchFailureTest, AFailureHasNoTimerFailure) {
  const BenchOutcome outcome = BenchRun::run([](BenchState& bench) {
    ADD_FAILURE();
    BenchRun::loop(bench, -1);
  });
  expect_failed(outcome, "nonfatal Failed");
}

void fail_in_the_last_sample(BenchState& bench) {
  EXPECT_LT(BenchRun::call(), 16);
  ten_ms(bench);
}

TEST(BenchFailureTest, AFailureInTheLastSampleHasNoPayload) {
  const BenchOutcome outcome = BenchRun::run(fail_in_the_last_sample);
  expect_no_payload(outcome, TestStatus::FAILED);
  EXPECT_EQ(outcome.calls, 16);
}

void skip_in_bad_call(BenchState& bench) {
  ten_ms(bench);
  if (is_bad_call()) {
    SKIP("reason");
  }
}

TEST(BenchFailureTest, ASkipStopsEachStage) {
  for (const int call : CALLS_OF_EACH_STAGE) {
    const BenchOutcome outcome = run_with_bad_call(skip_in_bad_call, call);
    expect_no_payload(outcome, TestStatus::SKIPPED);
    EXPECT_EQ(outcome.calls, call);
  }
}

void never_loop(BenchState& /*bench*/) {}

void leave_the_loop(BenchState& bench) {
  while (bench.keep_running()) {
    break;
  }
}

void leave_the_loop_in_bad_call(BenchState& bench) {
  if (is_bad_call()) {
    leave_the_loop(bench);
  } else {
    ten_ms(bench);
  }
}

void never_loop_in_bad_call(BenchState& bench) {
  if (!is_bad_call()) {
    ten_ms(bench);
  }
}

constexpr const char* NOT_STARTED =
    "fatal The benchmark never called keep_running().";
constexpr const char* NOT_ENDED =
    "fatal The benchmark left the loop before keep_running() returned false.";

TEST(BenchBodyFormTest, ABodyWithoutALoopFails) {
  expect_stopped(BenchRun::run(never_loop), 1, NOT_STARTED);
  expect_stopped(BenchRun::run(never_loop, PASS), 1, NOT_STARTED);
}

TEST(BenchBodyFormTest, ABodyThatLeavesTheLoopFails) {
  expect_stopped(BenchRun::run(leave_the_loop), 1, NOT_ENDED);
  expect_stopped(BenchRun::run(leave_the_loop, PASS), 1, NOT_ENDED);
}

TEST(BenchBodyFormTest, EachStageChecksTheBody) {
  for (const int call : CALLS_OF_EACH_STAGE) {
    expect_stopped(run_with_bad_call(never_loop_in_bad_call, call), call,
                   NOT_STARTED);
    expect_stopped(run_with_bad_call(leave_the_loop_in_bad_call, call), call,
                   NOT_ENDED);
  }
}

void fail_fatally_in_the_loop(BenchState& bench) {
  while (bench.keep_running()) {
    FAIL();
  }
}

void skip_in_the_loop(BenchState& bench) {
  while (bench.keep_running()) {
    SKIP("reason");
  }
}

TEST(BenchBodyFormTest, AFatalFailureInTheLoopIsTheOnlyFailure) {
  expect_failed(BenchRun::run(fail_fatally_in_the_loop), "fatal Failed");
  expect_failed(BenchRun::run(fail_fatally_in_the_loop, PASS), "fatal Failed");
}

TEST(BenchBodyFormTest, ASkipInTheLoopAddsNoFailure) {
  for (const BenchSetup& setup : {BenchSetup{}, PASS}) {
    const BenchOutcome outcome = BenchRun::run(skip_in_the_loop, setup);
    expect_no_payload(outcome, TestStatus::SKIPPED);
    EXPECT_EQ(outcome.calls, 1);
  }
}

void fail_and_leave_the_loop(BenchState& bench) {
  ADD_FAILURE();
  leave_the_loop(bench);
}

TEST(BenchBodyFormTest, AFailureThatIsNotFatalDoesNotHideTheLeftLoop) {
  EXPECT_EQ(messages_of(BenchRun::run(fail_and_leave_the_loop)),
            (Lines{"nonfatal Failed", NOT_ENDED}));
}

void fail_fatally_before_the_loop(BenchState& bench) {
  if (BenchRun::call() > 0) {
    FAIL();
  }
  ten_ms(bench);
}

void skip_before_the_loop(BenchState& bench) {
  if (BenchRun::call() > 0) {
    SKIP("reason");
  }
  ten_ms(bench);
}

TEST(BenchBodyFormTest, AFatalFailureBeforeTheLoopIsTheOnlyFailure) {
  for (const BenchSetup& setup : {BenchSetup{}, PASS}) {
    expect_stopped(BenchRun::run(fail_fatally_before_the_loop, setup), 1,
                   "fatal Failed");
  }
}

TEST(BenchBodyFormTest, ASkipBeforeTheLoopAddsNoFailure) {
  for (const BenchSetup& setup : {BenchSetup{}, PASS}) {
    const BenchOutcome outcome = BenchRun::run(skip_before_the_loop, setup);
    expect_no_payload(outcome, TestStatus::SKIPPED);
    EXPECT_EQ(outcome.calls, 1);
  }
}

TEST(BenchBodyFormTest, AFailureThatIsNotFatalDoesNotHideTheMissingLoop) {
  EXPECT_EQ(
      messages_of(BenchRun::run([](BenchState& /*bench*/) { ADD_FAILURE(); })),
      (Lines{"nonfatal Failed", NOT_STARTED}));
}

TEST(BenchPassTest, RunsOneIterationWithoutAPayload) {
  const BenchOutcome outcome = BenchRun::run(one_ms, PASS);
  EXPECT_EQ(outcome.iterations, Counts{1});
  EXPECT_EQ(outcome.timer_reads, 2);
  expect_no_payload(outcome, TestStatus::PASSED);
  EXPECT_EQ(messages_of(outcome), Lines{});
}

TEST(BenchPassTest, TheTimerHasNoEffect) {
  for (const BenchBody body :
       {BenchBody{[](BenchState& bench) { BenchRun::loop(bench, 0); }},
        BenchBody{[](BenchState& bench) { BenchRun::loop(bench, -1); }}}) {
    expect_no_payload(BenchRun::run(body, PASS), TestStatus::PASSED);
  }
}

void loop_again(BenchState& bench) {
  ten_ms(bench);
  BenchRun::timer().advance_ns(MS);
  BenchRun::loop(bench, MS);
  BenchRun::loop(bench, MS);
}

TEST(BenchStateTest, ALoopAfterTheEndDoesNotRunAndIsNotTimed) {
  const BenchOutcome pass = BenchRun::run(loop_again, PASS);
  EXPECT_EQ(pass.iterations, (Counts{1, 0, 0}));
  EXPECT_EQ(pass.timer_reads, 2);
  const BenchOutcome measured = BenchRun::run(loop_again);
  EXPECT_EQ(payload_of(measured).samples_ns, Numbers(5, 10e6));
  EXPECT_EQ(measured.timer_reads, 2 * measured.calls);
}

const volatile void* address_after(const int& value) {
  sueve::do_not_optimize(value);
  return last_published_address();
}

TEST(DoNotOptimizeAddressTest, PublishesTheAddressOfTheValue) {
  int variable = 1;
  const int constant = 2;
  EXPECT_TRUE(address_after(variable) == &variable);
  EXPECT_TRUE(address_after(constant) == &constant);
}

}  // namespace
