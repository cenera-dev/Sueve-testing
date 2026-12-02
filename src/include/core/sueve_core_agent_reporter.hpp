#ifndef SUEVE_CORE_AGENT_REPORTER_HPP
#define SUEVE_CORE_AGENT_REPORTER_HPP

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "core/sueve_core_gate.hpp"
#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_core_run_config.hpp"
#include "sueve/sueve_host.hpp"

namespace sueve::detail {

// Short text for a program that reads it: no colour, nothing for a test case
// that passed, a limited number of short failure blocks, and one summary line.
class AgentReporter final : public Reporter {
 public:
  // Pass a style from resolve_location_style(): AUTO prints like GCC.
  AgentReporter(OutputSink& sink, LocationStyle style);

  void on_run_start(const RunInfo& info) override;
  void on_run_level_failure(const Failure& failure) override;
  void on_test_end(const TestResult& result) override;
  void on_warning(std::string_view text) override;
  void on_error(std::string_view text) override;

  // No event has the last exit code. Call it after all other output: the
  // summary is the last line. Only a strict run has a gate.
  void write_summary(int exit_code, const std::optional<GateResult>& gate,
                     bool results_file_written);

 private:
  void write_block(const std::vector<std::string>& lines);
  void write_text(std::string_view text);
  void write_line(std::string_view text);

  OutputSink* _sink;
  LocationStyle _style;
  std::uint64_t _seed = 0;
  std::size_t _passed = 0;
  std::size_t _failed = 0;
  std::size_t _skipped = 0;
  std::size_t _blocks = 0;
  bool _summary_written = false;
};

}  // namespace sueve::detail

#endif  // SUEVE_CORE_AGENT_REPORTER_HPP
