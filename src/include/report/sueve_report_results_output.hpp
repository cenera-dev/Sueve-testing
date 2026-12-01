#ifndef SUEVE_REPORT_RESULTS_OUTPUT_HPP
#define SUEVE_REPORT_RESULTS_OUTPUT_HPP

#include <cstdint>
#include <optional>
#include <span>
#include <string>

#include "core/sueve_core_gate.hpp"
#include "report/sueve_report_collector.hpp"
#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_core_run_config.hpp"
#include "sueve/sueve_core_test_case.hpp"
#include "sueve/sueve_host.hpp"

namespace sueve::detail {

// False with a benchmark that is built without NDEBUG. Empty without a
// benchmark.
[[nodiscard]] std::optional<bool> ndebug_of(std::span<const TestCase> tests);

enum class RunPlace : std::uint8_t { OUTERMOST, NESTED };

// A list and a nested run write no file, but an empty path is an error for them
// too.
class ResultsOutput {
 public:
  // The host must outlive the output.
  ResultsOutput(const RunConfig& config, Host& host, RunPlace place);
  ResultsOutput(const ResultsOutput&) = delete;
  ResultsOutput& operator=(const ResultsOutput&) = delete;

  // Null when the run writes no file.
  Reporter* collector();

  // Each of them writes the file and gives the text of its error. finish()
  // writes nothing when start() did not write. Only a strict run has a gate.
  [[nodiscard]] std::optional<std::string> start();
  [[nodiscard]] std::optional<std::string> finish(
      int exit_code, const std::optional<GateResult>& gate);

  // Call it before the run: a test can unload the module that has the names.
  void set_tests(std::span<const TestCase> tests);

 private:
  std::optional<std::string> write_start();

  std::string _path;
  bool _path_is_missing;
  Host& _host;
  std::optional<ResultsCollector> _collector;
  std::optional<bool> _ndebug;
  FileSystem* _started_on = nullptr;
};

}  // namespace sueve::detail

#endif  // SUEVE_REPORT_RESULTS_OUTPUT_HPP
