#include <optional>
#include <string_view>

#include "core/sueve_core_ndebug.hpp"
#include "sueve/sueve_bench.hpp"
#include "sueve/sueve_core_test_case.hpp"
#include "sueve/sueve_unit_test.hpp"

namespace {

// Each benchmark records the state of NDEBUG at its own line.
#undef NDEBUG
BENCHMARK(BenchNdebug, Undefined) {
  while (bench.keep_running()) {
  }
}

#define NDEBUG
BENCHMARK(BenchNdebug, Empty) {
  while (bench.keep_running()) {
  }
}

#undef NDEBUG
#define NDEBUG 1
SUEVE_BENCHMARK(BenchNdebug, One) {
  while (bench.keep_running()) {
  }
}

std::optional<bool> recorded(std::string_view suite, std::string_view name) {
  return sueve::detail::recorded_ndebug(
      {.suite = suite, .name = name, .location = {}, .suite_hooks = {}});
}

std::optional<bool> recorded(std::string_view name) {
  return recorded("BenchNdebug", name);
}

TEST(BenchNdebugTest, ABenchmarkRecordsNdebugWhereItIsWritten) {
  EXPECT_EQ(recorded("Undefined"), false);
  EXPECT_EQ(recorded("Empty"), true);
  EXPECT_EQ(recorded("One"), true);
}

TEST(BenchNdebugTest, AnotherNameHasNoRecord) {
  EXPECT_EQ(recorded("Other"), std::nullopt);
  EXPECT_EQ(recorded("Other", "Undefined"), std::nullopt);
}

}  // namespace
