#include <array>
#include <iostream>
#include <sstream>
#include <streambuf>
#include <string>
#include <vector>

#include "core/test_core_event_recorder.hpp"
#include "core/test_core_fake_host.hpp"
#include "sueve/sueve_core_entry.hpp"
#include "sueve/sueve_core_run_config.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

bool in_nested_run = false;

TEST(EntryPublicTarget, FailsInANestedRun) {
  EXPECT_FALSE(in_nested_run) << "planted";
}

constexpr const char* PLANTED_FAILURE =
    "failure Value of: in_nested_run\n  Actual: true\nExpected: false\nplanted";

int run_target(sueve_test::FakeHost& host,
               sueve_test::EventRecorder& recorder) {
  if (in_nested_run) {
    return -1;
  }
  const std::array<sueve::Reporter*, 1> reporters{&recorder};
  in_nested_run = true;
  const int exit_code = sueve::run_all(
      sueve::RunConfig{.filter = "EntryPublicTarget.*"}, host, reporters);
  in_nested_run = false;
  return exit_code;
}

TEST(EntryPublicTest, NestedRunReportsToTheGivenHostAndReporter) {
  sueve_test::FakeHost host;
  sueve_test::EventRecorder recorder;
  EXPECT_EQ(run_target(host, recorder), 1);
  EXPECT_TRUE(host.text().ends_with(" 1 FAILED TEST\n"));
  EXPECT_EQ(host.output().flushed_text(), host.text());
  EXPECT_EQ(
      recorder.events(),
      (std::vector<std::string>{
          "run_start 1", "iteration_start 1", "suite_start EntryPublicTarget",
          "test_start EntryPublicTarget.FailsInANestedRun", PLANTED_FAILURE,
          "test_end EntryPublicTarget.FailsInANestedRun FAILED",
          "suite_end EntryPublicTarget", "iteration_end 1", "run_end 1"}));
}

struct CommandLineRun {
  sueve::InitStatus status = sueve::InitStatus::USAGE_ERROR;
  int argc = 0;
  int exit_code = 0;
};

bool ran_another_test = false;

// The text goes to std::cout. A run without the filter would reach this
// function again without end.
CommandLineRun run_target_from_command_line() {
  if (in_nested_run) {
    ran_another_test = true;
    return {};
  }
  std::string exe = "exe";
  std::string filter = "--filter=EntryPublicTarget.*";
  std::string extra = "extra";
  std::array<char*, 4> argv{exe.data(), filter.data(), extra.data(), nullptr};
  CommandLineRun run{.argc = 3};
  const std::ostringstream text;
  std::streambuf* const previous = std::cout.rdbuf(text.rdbuf());
  run.status = sueve::init(run.argc, argv.data());
  ran_another_test = false;
  in_nested_run = true;
  run.exit_code = sueve::run_all();
  in_nested_run = false;
  std::cout.rdbuf(previous);
  return run;
}

TEST(EntryPublicTest, InitSelectsTheTestsOfRunAll) {
  const CommandLineRun run = run_target_from_command_line();
  EXPECT_EQ(run.status, sueve::InitStatus::READY);
  EXPECT_EQ(run.argc, 2);
  EXPECT_EQ(run.exit_code, 1);
  EXPECT_FALSE(ran_another_test);
}

}  // namespace
