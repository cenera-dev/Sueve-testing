#include <array>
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
  if (in_nested_run) {
    ADD_FAILURE() << "planted";
  }
}

int run_target(sueve_test::FakeHost& host,
               sueve_test::EventRecorder& recorder) {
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
          "test_start EntryPublicTarget.FailsInANestedRun",
          "failure Failed\nplanted",
          "test_end EntryPublicTarget.FailsInANestedRun FAILED",
          "suite_end EntryPublicTarget", "iteration_end 1", "run_end 1"}));
}

}  // namespace
