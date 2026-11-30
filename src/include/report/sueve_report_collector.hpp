#ifndef SUEVE_REPORT_COLLECTOR_HPP
#define SUEVE_REPORT_COLLECTOR_HPP

#include <cstdint>
#include <string_view>

#include "report/sueve_report_results.hpp"
#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_core_run_config.hpp"
#include "sueve/sueve_host.hpp"

namespace sueve::detail {

// Collects the results of one run. A stop before on_run_start has the settings
// of the config.
class ResultsCollector final : public Reporter {
 public:
  // The host must outlive the collector.
  ResultsCollector(const RunConfig& config, Host& host);

  void on_run_start(const RunInfo& info) override;
  void on_iteration_start(int iteration, const RunInfo& info) override;
  void on_run_level_failure(const Failure& failure) override;
  void on_test_end(const TestResult& result) override;
  void on_iteration_end(int iteration, const RunSummary& summary) override;
  void on_warning(std::string_view text) override;
  void on_error(std::string_view text) override;

  // The exit code and the environment are not set: no event has them.
  RunResults take();

 private:
  std::int64_t now_ns() const { return _host.timer().now_ns(); }

  Host& _host;
  RunResults _results;
  std::int64_t _iteration_start_ns = 0;
};

}  // namespace sueve::detail

#endif  // SUEVE_REPORT_COLLECTOR_HPP
