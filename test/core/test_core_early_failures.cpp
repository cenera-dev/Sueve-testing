#include "core/test_core_early_failures.hpp"

#include <cstddef>
#include <source_location>
#include <string>
#include <vector>

#include "sueve/sueve_core_context.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

using sueve_test::keep_early_failures;
using sueve_test::take_early_messages;
using sueve_test::value_before_main;

using Lines = std::vector<std::string>;

struct KeptFailures {
  std::size_t left_by_take = 99;
  Lines given_back;
};

std::size_t count_early_failures() { return take_early_messages().size(); }

// The last step takes the planted failure, so that it does not fail the run.
// An exception in the inner step must reach the outer value_before_main(), so
// that left_by_take keeps its default.
KeptFailures see_kept_failures() {
  KeptFailures seen;
  sueve::report_failure(std::source_location{}, false, "planted");
  seen.left_by_take = keep_early_failures(count_early_failures);
  seen.given_back = take_early_messages();
  return seen;
}

const KeptFailures KEPT_FAILURES = value_before_main(see_kept_failures);

TEST(ValueBeforeMainTest, TakesTheEarlyFailures) {
  EXPECT_EQ(KEPT_FAILURES.left_by_take, 0U);
}

TEST(ValueBeforeMainTest, GivesTheEarlyFailuresBack) {
  EXPECT_EQ(KEPT_FAILURES.given_back, Lines{"planted"});
}

}  // namespace
