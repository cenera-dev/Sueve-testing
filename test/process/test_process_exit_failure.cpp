#include <cstdio>
#include <source_location>
#include <string>

#include "sueve/sueve_core_context.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

// The constructor creates the context, so the context outlives this object. The
// context keeps its first file name later, for the skip.
class ReportingAtExit {
 public:
  ReportingAtExit() noexcept { sueve::has_fatal_failure(); }
  ~ReportingAtExit() {
    sueve::report_failure(std::source_location::current(), false,
                          std::string());
    std::puts("reported at exit");
  }
  ReportingAtExit(const ReportingAtExit&) = delete;
  ReportingAtExit& operator=(const ReportingAtExit&) = delete;
};

const ReportingAtExit REPORTING_AT_EXIT;

}  // namespace

TEST(ProcessTest, Skips) { SKIP("no reason"); }
