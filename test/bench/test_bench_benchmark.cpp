#include <array>
#include <type_traits>

#include "sueve/sueve_bench_benchmark.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

using sueve::BenchState;
using sueve::do_not_optimize;

static_assert(std::is_final_v<BenchState>);
static_assert(!std::is_default_constructible_v<BenchState>);
static_assert(!std::is_copy_constructible_v<BenchState>);
static_assert(!std::is_move_constructible_v<BenchState>);
static_assert(!std::is_copy_assignable_v<BenchState>);
static_assert(!std::is_move_assignable_v<BenchState>);

class NotCopied {
 public:
  explicit NotCopied(int value) : _value(value) {}
  NotCopied(const NotCopied&) = delete;
  NotCopied& operator=(const NotCopied&) = delete;
  int value() const { return _value; }

 private:
  int _value;
};

TEST(DoNotOptimizeTest, TakesEachKindOfValue) {
  int variable = 1;
  const int constant = 2;
  volatile int hardware = 3;
  const std::array<int, 2> values{4, 5};
  const NotCopied not_copied(6);
  do_not_optimize(variable);
  do_not_optimize(constant);
  do_not_optimize(hardware);
  do_not_optimize(values);
  do_not_optimize(not_copied);
  do_not_optimize(variable + 1);
  do_not_optimize(NotCopied(7));
  do_not_optimize("text");
  do_not_optimize(nullptr);
  EXPECT_EQ(variable, 1);
  EXPECT_EQ(hardware, 3);
  EXPECT_EQ(values, (std::array{4, 5}));
  EXPECT_EQ(not_copied.value(), 6);
}

int loop_count(BenchState& bench) {
  int count = 0;
  while (bench.keep_running()) {
    ++count;
  }
  return count;
}

// No run gives a BenchState here: the call must only link with the library.
TEST(BenchStateTest, KeepRunningIsCallable) {
  int (*volatile body)(BenchState&) = &loop_count;
  EXPECT_TRUE(body != nullptr);
}

}  // namespace
