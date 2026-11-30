#include "sueve/sueve_bench_benchmark.hpp"

#include <cstdint>

#include "bench/sueve_bench_sample.hpp"
#include "core/sueve_core_exceptions.hpp"
#include "sueve/sueve_host.hpp"

namespace sueve {

// The timer is the last action before the first iteration and the first action
// after the last one.
bool BenchState::start_or_stop() {
  switch (_phase) {
    case Phase::BEFORE_LOOP:
      _phase = Phase::IN_LOOP;
      _remaining = _iterations - 1;
      _start_ns = _timer.now_ns();
      return true;
    case Phase::IN_LOOP:
      _end_ns = _timer.now_ns();
      _phase = Phase::AFTER_LOOP;
      return false;
    case Phase::AFTER_LOOP:
      return false;
  }
  return false;
}

namespace detail {

namespace {

// The optimizer cannot remove a volatile write, so it must assume that other
// code can reach the object.
const volatile void* volatile published_address = nullptr;

}  // namespace

void publish_address(const volatile void* address) {
  published_address = address;
}

const volatile void* last_published_address() { return published_address; }

BenchSample take_bench_sample(BenchBody body, const Timer& timer,
                              std::uint64_t iterations) {
  BenchState state(timer, iterations);
  run_guarded([&] { body(state); }, "body()");
  return BenchSample{.started = state._phase != BenchState::Phase::BEFORE_LOOP,
                     .ended = state._phase == BenchState::Phase::AFTER_LOOP,
                     .start_ns = state._start_ns,
                     .end_ns = state._end_ns};
}

}  // namespace detail

}  // namespace sueve
