#include "bench/sueve_bench_measure.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <source_location>
#include <string>
#include <string_view>
#include <utility>

#include "bench/sueve_bench_sample.hpp"
#include "bench/sueve_bench_statistics.hpp"
#include "core/sueve_core_context_impl.hpp"
#include "core/sueve_core_run_minimums.hpp"
#include "sueve/sueve_core_context.hpp"
#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_core_run_config.hpp"
#include "sueve/sueve_host.hpp"

namespace sueve::detail {

namespace {

constexpr std::uint64_t NS_PER_MS = 1'000'000;
constexpr std::uint64_t WARM_UP_NS = 100 * NS_PER_MS;
constexpr std::uint64_t MAX_GROWTH = 10;

// Below the maximum of the iterations, the warm-up has at most 200 samples of
// half of the shortest bench time and 19 that grow: each one grows at least 3
// times. So only a timer that nearly stands at the maximum reaches this bound.
constexpr int MAX_WARM_UP_SAMPLES = 1000;

constexpr std::string_view NOT_STARTED_MESSAGE =
    "The benchmark never called keep_running().";
constexpr std::string_view NOT_ENDED_MESSAGE =
    "The benchmark left the loop before keep_running() returned false.";
constexpr std::string_view STOPPED_TIMER_MESSAGE =
    "The timer did not move during the benchmark.";
constexpr std::string_view BACKWARD_TIMER_MESSAGE =
    "The timer went backwards during the benchmark.";
constexpr std::string_view NO_SAMPLES_MESSAGE =
    "The benchmark has no valid samples.";

void fail(const Benchmark& benchmark, std::string_view message) {
  report_failure(benchmark.location, true, std::string{message});
}

void fail_body_form(const Benchmark& benchmark, const BenchSample& sample) {
  fail(benchmark, sample.started ? NOT_ENDED_MESSAGE : NOT_STARTED_MESSAGE);
}

// Outside a test case, only the number of failures shows a failure or a skip.
BenchSample take_checked_sample(const Benchmark& benchmark, const Timer& timer,
                                std::uint64_t iterations) {
  const std::size_t fatal_before = recorded_fatal_failures();
  const BenchSample sample =
      take_bench_sample(benchmark.body, timer, iterations);
  if (!sample.ended && !has_fatal_failure() && !is_skipped() &&
      recorded_fatal_failures() == fatal_before) {
    fail_body_form(benchmark, sample);
  }
  return sample;
}

// The unsigned difference is exact also when the signed one overflows.
std::uint64_t duration_ns(std::int64_t start_ns, std::int64_t end_ns) {
  return static_cast<std::uint64_t>(end_ns) -
         static_cast<std::uint64_t>(start_ns);
}

std::uint64_t sample_target_ns(const RunConfig& config) {
  return static_cast<std::uint64_t>(
             std::max(config.bench_time_ms, MIN_BENCH_TIME_MS)) *
         NS_PER_MS;
}

class Measurement {
 public:
  Measurement(const Benchmark& benchmark, const CurrentRun& run,
              std::uint64_t max_iterations)
      : _benchmark(benchmark),
        _timer(run.host.timer()),
        _sample_count(run.config.bench_samples),
        _scale{.target_ns = sample_target_ns(run.config),
               .max_iterations = max_iterations} {}

  void run() {
    if (scale_iterations() && warm_up() && take_samples()) {
      attach_result();
    }
  }

 private:
  bool scale_iterations() {
    while (const std::optional<std::uint64_t> elapsed_ns = elapsed_of_next()) {
      if (*elapsed_ns >= _scale.target_ns || is_at_maximum()) {
        return check_timer_moved(*elapsed_ns);
      }
      grow_iterations(*elapsed_ns);
    }
    return false;
  }

  // A last sample that was too short needs one more: only that one shows that
  // the new iterations are enough.
  bool warm_up() {
    const std::int64_t start_ns = _last_ns;
    for (int taken = 0; taken < MAX_WARM_UP_SAMPLES; ++taken) {
      const std::uint64_t iterations = _result.iterations;
      if (!take_warm_up_sample()) {
        return false;
      }
      if (_result.iterations == iterations &&
          duration_ns(start_ns, _last_ns) >= WARM_UP_NS) {
        break;
      }
    }
    return true;
  }

  bool take_warm_up_sample() {
    const std::optional<std::uint64_t> elapsed_ns = elapsed_of_next();
    if (!elapsed_ns) {
      return false;
    }
    if (*elapsed_ns >= _scale.target_ns / 2 || is_at_maximum()) {
      return check_timer_moved(*elapsed_ns);
    }
    grow_iterations(*elapsed_ns);
    return true;
  }

  bool is_at_maximum() const {
    return _result.iterations >= _scale.max_iterations;
  }

  void grow_iterations(std::uint64_t elapsed_ns) {
    _result.iterations =
        next_bench_iterations(_scale, _result.iterations, elapsed_ns);
  }

  bool take_samples() {
    const auto iterations = static_cast<double>(_result.iterations);
    for (int taken = 0; taken < _sample_count; ++taken) {
      const std::optional<std::uint64_t> elapsed_ns = moved_elapsed_of_next();
      if (!elapsed_ns) {
        return false;
      }
      _result.samples_ns.push_back(static_cast<double>(*elapsed_ns) /
                                   iterations);
    }
    return true;
  }

  void attach_result() {
    if (fill_statistics(_result)) {
      attach_bench_result(std::move(_result));
    } else {
      fail(_benchmark, NO_SAMPLES_MESSAGE);
    }
  }

  std::optional<std::uint64_t> moved_elapsed_of_next() {
    const std::optional<std::uint64_t> elapsed_ns = elapsed_of_next();
    if (elapsed_ns && !check_timer_moved(*elapsed_ns)) {
      return std::nullopt;
    }
    return elapsed_ns;
  }

  // Empty when the measurement must stop.
  std::optional<std::uint64_t> elapsed_of_next() {
    const std::size_t waiting_before = waiting_run_level_failures();
    const BenchSample sample =
        take_checked_sample(_benchmark, _timer, _result.iterations);
    if (has_failure() || is_skipped() ||
        waiting_run_level_failures() != waiting_before) {
      return std::nullopt;
    }
    if (sample.start_ns < _last_ns || sample.end_ns < sample.start_ns) {
      fail(_benchmark, BACKWARD_TIMER_MESSAGE);
      return std::nullopt;
    }
    _last_ns = sample.end_ns;
    return duration_ns(sample.start_ns, sample.end_ns);
  }

  bool check_timer_moved(std::uint64_t elapsed_ns) const {
    if (elapsed_ns == 0) {
      fail(_benchmark, STOPPED_TIMER_MESSAGE);
    }
    return elapsed_ns != 0;
  }

  const Benchmark& _benchmark;
  const Timer& _timer;
  int _sample_count;
  BenchScale _scale;
  BenchResult _result{.iterations = 1, .samples_ns = {}};
  std::int64_t _last_ns = std::numeric_limits<std::int64_t>::min();
};

std::uint64_t growth_after(std::uint64_t elapsed_ns, std::uint64_t target_ns) {
  if (elapsed_ns == 0) {
    return MAX_GROWTH;
  }
  return std::min((target_ns / elapsed_ns) + 1, MAX_GROWTH);
}

}  // namespace

std::uint64_t next_bench_iterations(const BenchScale& scale,
                                    std::uint64_t iterations,
                                    std::uint64_t elapsed_ns) {
  const std::uint64_t growth = growth_after(elapsed_ns, scale.target_ns);
  if (iterations > scale.max_iterations / growth) {
    return scale.max_iterations;
  }
  return iterations * growth;
}

void run_bench_pass(const Benchmark& benchmark, const CurrentRun& run) {
  take_checked_sample(benchmark, run.host.timer(), 1);
}

void measure_bench(const Benchmark& benchmark, const CurrentRun& run,
                   std::uint64_t max_iterations) {
  Measurement(benchmark, run, max_iterations).run();
}

}  // namespace sueve::detail
