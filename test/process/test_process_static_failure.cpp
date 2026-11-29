#include <source_location>
#include <string>

#include "sueve/sueve_core_context.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

int report_before_main() noexcept {
  sueve::report_failure(std::source_location::current(), false, std::string());
  return 1;
}

const int REPORTED_BEFORE_MAIN = report_before_main();

}  // namespace

TEST(ProcessTest, Passes) { EXPECT_EQ(REPORTED_BEFORE_MAIN, 1); }
