#include <cstddef>
#include <source_location>
#include <string>
#include <vector>

#include "core/test_core_early_failures.hpp"
#include "sueve/sueve_core_context.hpp"
#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

using sueve_test::keep_early_failures;

using Lines = std::vector<std::string>;

Lines take_early_messages() {
  Lines messages;
  for (const sueve::Failure& failure : sueve_test::take_early_failures()) {
    messages.push_back(failure.message);
  }
  return messages;
}

struct KeptException {
  std::size_t left_by_take = 99;
  Lines given_back;
};

void throw_in_step(KeptException& seen) {
  keep_early_failures([&seen]() -> int {
    seen.left_by_take = take_early_messages().size();
    throw 1;
  });
}

// The last step takes the planted failure, so that it does not fail the run.
KeptException see_exception() {
  KeptException seen;
  sueve::report_failure(std::source_location{}, false, "planted");
  try {
    throw_in_step(seen);
  } catch (int) {
    seen.given_back = take_early_messages();
  }
  return seen;
}

// The values of a default object fail the tests.
KeptException see_exception_at_start() noexcept {
  try {
    return keep_early_failures(see_exception);
  } catch (...) {
    return {};
  }
}

// Only code before main() is in no run and gets the early failures.
const KeptException KEPT_EXCEPTION = see_exception_at_start();

TEST(KeepEarlyFailuresTest, TakesTheEarlyFailures) {
  EXPECT_EQ(KEPT_EXCEPTION.left_by_take, 0U);
}

TEST(KeepEarlyFailuresTest, GivesTheEarlyFailuresBackAfterAnException) {
  EXPECT_EQ(KEPT_EXCEPTION.given_back, Lines{"planted"});
}

}  // namespace
