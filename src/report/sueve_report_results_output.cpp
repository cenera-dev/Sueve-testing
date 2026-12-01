#include "report/sueve_report_results_output.hpp"

#include <optional>
#include <span>
#include <string>

#include "core/sueve_core_gate.hpp"
#include "core/sueve_core_ndebug.hpp"
#include "report/sueve_report_environment.hpp"
#include "report/sueve_report_results.hpp"
#include "report/sueve_report_results_text.hpp"
#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_core_run_config.hpp"
#include "sueve/sueve_core_test_case.hpp"
#include "sueve/sueve_host.hpp"

namespace sueve::detail {

namespace {

constexpr const char* EMPTY_PATH_ERROR =
    "The path of the results file is empty.";
constexpr const char* NO_FILE_SYSTEM_ERROR =
    "The host has no file system for the results file.";

std::string start_error(const std::string& path) {
  return "Cannot write the results file '" + path + "'. No test cases ran.";
}

std::string finish_error(const std::string& path) {
  return "Cannot write the results file '" + path +
         "' after the run. Do not use the file.";
}

}  // namespace

std::optional<bool> ndebug_of(std::span<const TestCase> tests) {
  std::optional<bool> all;
  for (const TestCase& test_case : tests) {
    if (const std::optional<bool> one = recorded_ndebug(test_case)) {
      all = all.value_or(true) && *one;
    }
  }
  return all;
}

ResultsOutput::ResultsOutput(const RunConfig& config, Host& host,
                             RunPlace place)
    : _path(config.results_path.value_or(std::string{})),
      _path_is_missing(config.results_path.has_value() && _path.empty()),
      _host(host) {
  if (config.results_path.has_value() && !config.list_tests &&
      place == RunPlace::OUTERMOST) {
    _collector.emplace(config);
  }
}

Reporter* ResultsOutput::collector() {
  return _collector.has_value() ? &*_collector : nullptr;
}

std::optional<std::string> ResultsOutput::start() {
  if (_path_is_missing) {
    return EMPTY_PATH_ERROR;
  }
  return _collector.has_value() ? write_start() : std::nullopt;
}

std::optional<std::string> ResultsOutput::write_start() {
  FileSystem* const file_system = _host.file_system();
  if (file_system == nullptr) {
    return NO_FILE_SYSTEM_ERROR;
  }
  if (!file_system->write(_path, incomplete_results_text())) {
    return start_error(_path);
  }
  _started_on = file_system;
  return std::nullopt;
}

void ResultsOutput::set_tests(std::span<const TestCase> tests) {
  if (_collector.has_value()) {
    _ndebug = ndebug_of(tests);
  }
}

std::optional<std::string> ResultsOutput::finish(
    int exit_code, const std::optional<GateResult>& gate) {
  if (!_collector.has_value() || _started_on == nullptr) {
    return std::nullopt;
  }
  RunResults results = _collector->take();
  results.exit_code = exit_code;
  results.gate = gate;
  results.environment = build_environment(_ndebug);
  if (_started_on->write(_path, results_text(results))) {
    return std::nullopt;
  }
  return finish_error(_path);
}

}  // namespace sueve::detail
