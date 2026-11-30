#ifndef SUEVE_BENCH_BENCHMARK_HPP
#define SUEVE_BENCH_BENCHMARK_HPP

#include <atomic>
#include <cstdint>
#include <memory>

#include "sueve/sueve_core_export.hpp"

namespace sueve {

class BenchState;
class Timer;

namespace detail {

struct BenchSample;

BenchSample take_bench_sample(void (*body)(BenchState&), const Timer& timer,
                              std::uint64_t iterations);

SUEVE_API void publish_address(const volatile void* address);

}  // namespace detail

class BenchState final {
 public:
  BenchState(const BenchState&) = delete;
  BenchState& operator=(const BenchState&) = delete;

  bool keep_running() {
    if (_remaining > 0) {
      --_remaining;
      return true;
    }
    return start_or_stop();
  }

 private:
  enum class Phase : std::uint8_t { BEFORE_LOOP, IN_LOOP, AFTER_LOOP };

  BenchState(const Timer& timer, std::uint64_t iterations)
      : _timer(timer), _iterations(iterations) {}

  SUEVE_API bool start_or_stop();

  friend detail::BenchSample detail::take_bench_sample(
      void (*body)(BenchState&), const Timer& timer, std::uint64_t iterations);

  const Timer& _timer;
  std::uint64_t _iterations;
  std::uint64_t _remaining = 0;
  std::int64_t _start_ns = 0;
  std::int64_t _end_ns = 0;
  Phase _phase = Phase::BEFORE_LOOP;
};

template <typename T>
void do_not_optimize(const T& value) {
  ::sueve::detail::publish_address(std::addressof(value));
  std::atomic_signal_fence(std::memory_order_seq_cst);
}

}  // namespace sueve

#endif  // SUEVE_BENCH_BENCHMARK_HPP
