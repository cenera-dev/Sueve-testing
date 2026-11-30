#ifndef SUEVE_BENCH_SAMPLE_HPP
#define SUEVE_BENCH_SAMPLE_HPP

#include <cstdint>

#include "sueve/sueve_bench_benchmark.hpp"
#include "sueve/sueve_host.hpp"

namespace sueve::detail {

using BenchBody = void (*)(BenchState&);

// The times are valid only for a sample that ended.
struct BenchSample {
  bool started = false;
  bool ended = false;
  std::int64_t start_ns = 0;
  std::int64_t end_ns = 0;
};

// At least one iteration. An exception of the body becomes a failure.
BenchSample take_bench_sample(BenchBody body, const Timer& timer,
                              std::uint64_t iterations);

// The address of the last do_not_optimize() call.
const volatile void* last_published_address();

}  // namespace sueve::detail

#endif  // SUEVE_BENCH_SAMPLE_HPP
