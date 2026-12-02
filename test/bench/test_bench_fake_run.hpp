#ifndef TEST_BENCH_FAKE_RUN_HPP
#define TEST_BENCH_FAKE_RUN_HPP

#include <array>
#include <cstdint>
#include <source_location>
#include <string>
#include <utility>
#include <vector>

#include "bench/sueve_bench_measure.hpp"
#include "bench/sueve_bench_sample.hpp"
#include "core/sueve_core_context_impl.hpp"
#include "core/sueve_core_runner.hpp"
#include "core/test_core_fake_host.hpp"
#include "sueve/sueve_bench_benchmark.hpp"
#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_core_run_config.hpp"
#include "sueve/sueve_core_test_case.hpp"
#include "sueve/sueve_host.hpp"
#include "sueve/sueve_unit.hpp"
#include "unit/test_unit_result_recorder.hpp"

namespace sueve_test {

class CountingTimer final : public sueve::Timer {
 public:
  std::int64_t now_ns() const override {
    ++_reads;
    return _now_ns;
  }
  void advance_ns(std::int64_t step) { _now_ns += step; }
  void set_ns(std::int64_t now) { _now_ns = now; }
  int reads() const { return _reads; }

 private:
  std::int64_t _now_ns = 0;
  mutable int _reads = 0;
};

class BenchHost final : public sueve::Host {
 public:
  sueve::OutputSink& output() override { return _sink; }
  CountingTimer& timer() override { return _timer; }

 private:
  FakeSink _sink;
  CountingTimer _timer;
};

enum class BenchMode : std::uint8_t { PASS, MEASURE };

struct BenchSetup {
  BenchMode mode = BenchMode::MEASURE;
  int samples = 5;
  int time_ms = 10;
  std::uint64_t max_iterations = sueve::detail::MAX_BENCH_ITERATIONS;
};

struct BenchOutcome {
  sueve::TestResult result;
  std::vector<std::uint64_t> iterations;  // of each call of the body
  int calls = 0;
  int timer_reads = 0;
};

// A benchmark body is a function without state, so it uses the functions of
// this class. Only one run at a time.
class BenchRun {
 public:
  static constexpr std::source_location location() { return LOCATION; }

  static BenchOutcome run(sueve::detail::BenchBody body,
                          const BenchSetup& setup = {}) {
    BenchHost host;
    ResultRecorder recorder;
    const std::array<sueve::Reporter*, 1> reporters{&recorder};
    const std::array tests{sueve::TestCase{.suite = "Bench",
                                           .name = "Case",
                                           .location = {},
                                           .run = &run_case,
                                           .suite_hooks = {}}};
    _host = &host;
    _body = body;
    _setup = setup;
    _outcome = {};
    sueve::detail::run_tests(
        tests, {.bench_samples = setup.samples, .bench_time_ms = setup.time_ms},
        host, reporters);
    _host = nullptr;
    _outcome.result = recorder.last_result();
    return std::exchange(_outcome, {});
  }

  static CountingTimer& timer() { return _host->timer(); }

  // The number of the current call of the body, from 1.
  static int call() { return _outcome.calls; }

  static void loop(sueve::BenchState& bench, std::int64_t ns_per_iteration) {
    std::uint64_t count = 0;
    while (bench.keep_running()) {
      ++count;
      timer().advance_ns(ns_per_iteration);
    }
    _outcome.iterations.push_back(count);
  }

 private:
  // A fault that measures without an end must fail a test and not hang it.
  static constexpr int MAX_CALLS = 10'000;

  static constexpr std::source_location LOCATION =
      std::source_location::current();

  static void call_body(sueve::BenchState& bench) {
    ++_outcome.calls;
    if (_outcome.calls > MAX_CALLS) {
      FAIL() << "more than " << MAX_CALLS << " calls of the body";
    }
    _body(bench);
  }

  static void run_case() {
    const sueve::detail::CurrentRun& current = *sueve::detail::current_run();
    const sueve::detail::Benchmark benchmark{.body = call_body,
                                             .location = LOCATION};
    const int reads_before = timer().reads();
    if (_setup.mode == BenchMode::PASS) {
      sueve::detail::run_bench_pass(benchmark, current);
    } else {
      sueve::detail::measure_bench(benchmark, current, _setup.max_iterations);
    }
    _outcome.timer_reads = timer().reads() - reads_before;
  }

  static inline BenchHost* _host = nullptr;
  static inline sueve::detail::BenchBody _body = nullptr;
  static inline BenchSetup _setup;
  static inline BenchOutcome _outcome;
};

inline std::vector<std::string> messages_of(const BenchOutcome& outcome) {
  std::vector<std::string> messages;
  messages.reserve(outcome.result.failures.size());
  for (const sueve::Failure& failure : outcome.result.failures) {
    messages.push_back((failure.fatal ? "fatal " : "nonfatal ") +
                       failure.message);
  }
  return messages;
}

}  // namespace sueve_test

#endif  // TEST_BENCH_FAKE_RUN_HPP
