#include <source_location>
#include <string>
#include <vector>

#include "core/test_core_early_failures.hpp"
#include "sueve/sueve_core_context.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

using Lines = std::vector<std::string>;

int throw_int() { throw 1; }

// The last step takes the planted failure, so that it does not fail the run.
Lines given_back_after_exception() {
  sueve::report_failure(std::source_location{}, false, "planted");
  try {
    sueve_test::keep_early_failures(throw_int);
  } catch (int) {
    return sueve_test::take_early_messages();
  }
  return {};
}

const Lines GIVEN_BACK =
    sueve_test::value_before_main(given_back_after_exception);

TEST(KeepEarlyFailuresTest, GivesTheEarlyFailuresBackAfterAnException) {
  EXPECT_EQ(GIVEN_BACK, Lines{"planted"});
}

}  // namespace
