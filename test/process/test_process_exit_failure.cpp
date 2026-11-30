#include <array>
#include <cstdio>
#include <source_location>
#include <string>
#include <string_view>

#include "sueve/sueve_core_context.hpp"
#include "sueve/sueve_core_entry.hpp"
#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_core_run_config.hpp"
#include "sueve/sueve_host.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

std::string_view skip_file;

class SkipFileReporter : public sueve::Reporter {
 public:
  void on_test_end(const sueve::TestResult& result) override {
    skip_file = result.skip_file;
  }
};

// The context and the kept file names are younger than this object. A report
// into destroyed objects can end without an error, so the destructor also
// compares the text of a kept name.
class ReportingAtExit {
 public:
  ReportingAtExit() = default;
  ~ReportingAtExit() {
    const auto location = std::source_location::current();
    std::puts(skip_file == location.file_name() ? "kept file name"
                                                : "lost file name");
    sueve::report_failure(location, false, std::string());
    std::puts("reported at exit");
  }
  ReportingAtExit(const ReportingAtExit&) = delete;
  ReportingAtExit& operator=(const ReportingAtExit&) = delete;
};

const ReportingAtExit REPORTING_AT_EXIT;

}  // namespace

TEST(ProcessTest, Skips) { SKIP("no reason"); }

TEST(ProcessTest, ReadsTheFileNameOfASkip) {
  SkipFileReporter reporter;
  const std::array<sueve::Reporter*, 1> reporters{&reporter};
  EXPECT_EQ(sueve::run_all({.filter = "ProcessTest.Skips"},
                           sueve::default_host(), reporters),
            0);
}
