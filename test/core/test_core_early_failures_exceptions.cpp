#include <cstddef>
#include <source_location>
#include <string>
#include <vector>

#include "core/test_core_early_failures.hpp"
#include "sueve/sueve_core_context.hpp"
#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

using sueve_test::EarlyFailureGuard;

using Lines = std::vector<std::string>;

Lines take_early_messages() {
  Lines messages;
  for (const sueve::Failure& failure : sueve_test::take_early_failures()) {
    messages.push_back(failure.message);
  }
  return messages;
}

struct GuardedException {
  std::size_t left_by_guard = 99;
  Lines given_back;
};

void throw_in_guard(GuardedException& seen) {
  const EarlyFailureGuard guard;
  seen.left_by_guard = take_early_messages().size();
  throw 1;
}

// The last step takes the planted failure, so that it does not fail the run.
GuardedException see_guarded_exception() {
  const EarlyFailureGuard failures_of_other_files;
  GuardedException seen;
  sueve::report_failure(std::source_location{}, false, "planted");
  try {
    throw_in_guard(seen);
  } catch (int) {
    seen.given_back = take_early_messages();
  }
  return seen;
}

// The values of a default object fail the tests.
GuardedException see_guarded_exception_at_start() noexcept {
  try {
    return see_guarded_exception();
  } catch (...) {
    return {};
  }
}

// Only code before main() is in no run and gets the early failures.
const GuardedException GUARDED_EXCEPTION = see_guarded_exception_at_start();

TEST(EarlyFailureGuardTest, TakesTheEarlyFailures) {
  EXPECT_EQ(GUARDED_EXCEPTION.left_by_guard, 0U);
}

TEST(EarlyFailureGuardTest, GivesTheEarlyFailuresBackAfterAnException) {
  EXPECT_EQ(GUARDED_EXCEPTION.given_back, Lines{"planted"});
}

}  // namespace
