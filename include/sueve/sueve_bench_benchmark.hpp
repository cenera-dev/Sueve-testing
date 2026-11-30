#ifndef SUEVE_BENCH_BENCHMARK_HPP
#define SUEVE_BENCH_BENCHMARK_HPP

#include <atomic>
#include <cstdint>
#include <memory>
#include <source_location>
#include <string_view>

#include "sueve/sueve_core_export.hpp"
#include "sueve/sueve_core_test_case.hpp"
#include "sueve/sueve_unit_test.hpp"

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

namespace detail {

SUEVE_API void run_benchmark(void (*body)(BenchState&),
                             const std::source_location& location);
SUEVE_API bool register_benchmark(const TestCase& benchmark, bool has_ndebug);

// The text of a name that is no macro is the name.
constexpr bool is_ndebug_defined(std::string_view expanded_text) {
  return expanded_text != "NDEBUG";
}

}  // namespace detail

}  // namespace sueve

// The traditional preprocessor of MSVC gives no text for an empty argument.
#define SUEVE_DETAIL_TEXT(...) "" #__VA_ARGS__
#define SUEVE_DETAIL_EXPANDED_TEXT(...) SUEVE_DETAIL_TEXT(__VA_ARGS__)

#define SUEVE_BENCHMARK(suite_name, benchmark_name)                 \
  SUEVE_DETAIL_BENCHMARK(suite_name##_##benchmark_name##_SueveTest, \
                         #suite_name, #benchmark_name)

// The members have other names than those of TEST. With equal ones, a test and
// a benchmark with one name in two sources would share their registration.
#define SUEVE_DETAIL_BENCHMARK(test_class, suite_text, benchmark_text)     \
  class test_class final {                                                 \
   public:                                                                 \
    static void sueve_detail_run_benchmark() {                             \
      ::sueve::detail::run_benchmark(&sueve_detail_benchmark_body,         \
                                     ::std::source_location::current());   \
    }                                                                      \
                                                                           \
   private:                                                                \
    static_assert(sizeof(suite_text) > 1, "empty suite name");             \
    static_assert(sizeof(benchmark_text) > 1, "empty benchmark name");     \
    static void sueve_detail_benchmark_body(::sueve::BenchState& bench);   \
    static bool sueve_detail_register_benchmark() noexcept {               \
      return ::sueve::detail::register_benchmark(                          \
          {.kind = ::sueve::Kind::BENCH,                                   \
           .suite = (suite_text),                                          \
           .name = (benchmark_text),                                       \
           .location = ::std::source_location::current(),                  \
           .run = &sueve_detail_run_benchmark,                             \
           .suite_hooks = {},                                              \
           .fixture_id = ::sueve::detail::fixture_id_of<::sueve::Test>()}, \
          ::sueve::detail::is_ndebug_defined(                              \
              SUEVE_DETAIL_EXPANDED_TEXT(NDEBUG)));                        \
    }                                                                      \
    static inline const bool _sueve_detail_benchmark_registered =          \
        sueve_detail_register_benchmark();                                 \
  };                                                                       \
  void test_class::sueve_detail_benchmark_body(                            \
      [[maybe_unused]] ::sueve::BenchState& bench)

#ifndef SUEVE_NO_SHORT_MACROS
#define BENCHMARK(suite_name, benchmark_name)                       \
  SUEVE_DETAIL_BENCHMARK(suite_name##_##benchmark_name##_SueveTest, \
                         #suite_name, #benchmark_name)
#endif

#endif  // SUEVE_BENCH_BENCHMARK_HPP
