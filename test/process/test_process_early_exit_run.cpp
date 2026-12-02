#include <cstdlib>

#include "sueve/sueve_core_entry.hpp"
#include "sueve/sueve_core_registry.hpp"
#include "sueve/sueve_host_std.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

// The exit code of the process shows the result of the run.
void run_at_exit() {
  sueve::StdHost host;
  std::_Exit(sueve::run_all({}, host));
}

int register_exit_run() noexcept { return std::atexit(run_at_exit); }

// Registered before the first test case, so sueve destroys its list of test
// cases before the exit function runs.
[[maybe_unused]] const int EARLY_EXIT_RUN = register_exit_run();

}  // namespace

TEST(ProcessTest, RunsBeforeTheEarlyExitFunction) {
  EXPECT_EQ(sueve::registered_tests().size(), 1U);
}
