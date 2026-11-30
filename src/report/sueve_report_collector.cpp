#include "report/sueve_report_collector.hpp"

#include <algorithm>
#include <string>
#include <string_view>
#include <utility>

#include "core/sueve_core_run_minimums.hpp"
#include "report/sueve_report_results.hpp"
#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_core_run_config.hpp"
#include "sueve/sueve_host.hpp"

namespace sueve::detail {

namespace {

RunSettings settings_of(const RunConfig& config) {
  return {.filter = config.filter,
          .repeat = std::max(config.repeat, MIN_REPEAT),
          .shuffle = config.shuffle,
          .seed = config.seed,
          .bench = config.bench};
}

}  // namespace

ResultsCollector::ResultsCollector(const RunConfig& config, Host& host)
    : _host(host) {
  _results.run = settings_of(config);
}

void ResultsCollector::on_run_start(const RunInfo& info) {
  _results.run.seed = info.seed;
}

void ResultsCollector::on_iteration_start(int iteration,
                                          const RunInfo& /*info*/) {
  _results.iterations.push_back({.number = iteration});
  _iteration_start_ns = now_ns();
}

void ResultsCollector::on_run_level_failure(const Failure& failure) {
  _results.run_level_failures.push_back(stored_failure(failure));
}

void ResultsCollector::on_test_end(const TestResult& result) {
  _results.iterations.back().results.push_back(stored_result(result));
}

void ResultsCollector::on_iteration_end(int /*iteration*/,
                                        const RunSummary& /*summary*/) {
  _results.iterations.back().duration_ns = now_ns() - _iteration_start_ns;
}

void ResultsCollector::on_warning(std::string_view text) {
  _results.messages.push_back(
      {.level = MessageLevel::WARNING, .text = std::string{text}});
}

void ResultsCollector::on_error(std::string_view text) {
  _results.messages.push_back(
      {.level = MessageLevel::FAILURE, .text = std::string{text}});
}

RunResults ResultsCollector::take() { return std::exchange(_results, {}); }

}  // namespace sueve::detail
