#ifndef TEST_CORE_EVENT_RECORDER_HPP
#define TEST_CORE_EVENT_RECORDER_HPP

#include <string>
#include <string_view>
#include <vector>

#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_core_test_case.hpp"

namespace sueve_test {

// Keeps one line for each event, for example "test_end Suite.Name FAILED".
class EventRecorder final : public sueve::Reporter {
 public:
  void on_run_start(const sueve::RunInfo& info) override {
    record("run_start", std::to_string(info.test_count));
  }
  void on_iteration_start(int iteration,
                          const sueve::RunInfo& /*info*/) override {
    record("iteration_start", std::to_string(iteration));
  }
  void on_suite_start(const sueve::SuiteInfo& suite) override {
    record("suite_start", suite.name);
  }
  void on_test_start(const sueve::TestCase& test_case) override {
    record("test_start", full_name(test_case));
  }
  void on_assertion_failed(const sueve::TestCase& /*test_case*/,
                           const sueve::Failure& failure) override {
    record(failure.fatal ? "fatal_failure" : "failure", failure.message);
  }
  void on_run_level_failure(const sueve::Failure& failure) override {
    record(failure.fatal ? "fatal_run_level_failure" : "run_level_failure",
           failure.message);
  }
  void on_bench_result(const sueve::TestCase& test_case,
                       const sueve::BenchResult& result) override {
    record("bench_result",
           full_name(test_case) + " " + std::to_string(result.iterations));
  }
  void on_test_end(const sueve::TestResult& result) override {
    record("test_end", full_name(*result.test_case) + " " +
                           std::string(status_name(result.status)));
  }
  void on_suite_end(const sueve::SuiteResult& suite) override {
    record("suite_end", suite.name);
  }
  void on_iteration_end(int iteration,
                        const sueve::RunSummary& /*summary*/) override {
    record("iteration_end", std::to_string(iteration));
  }
  void on_run_end(const sueve::RunSummary& summary) override {
    record("run_end", std::to_string(summary.exit_code));
  }
  void on_warning(std::string_view text) override { record("warning", text); }
  void on_error(std::string_view text) override { record("error", text); }

  const std::vector<std::string>& events() const { return _events; }

 private:
  static std::string full_name(const sueve::TestCase& test_case) {
    return std::string(test_case.suite) + "." + std::string(test_case.name);
  }

  static std::string_view status_name(sueve::TestStatus status) {
    switch (status) {
      case sueve::TestStatus::PASSED:
        return "PASSED";
      case sueve::TestStatus::FAILED:
        return "FAILED";
      case sueve::TestStatus::SKIPPED:
        return "SKIPPED";
    }
    return "UNKNOWN";
  }

  void record(std::string_view event, std::string_view text) {
    _events.push_back(std::string(event) + " " + std::string(text));
  }

  std::vector<std::string> _events;
};

}  // namespace sueve_test

#endif  // TEST_CORE_EVENT_RECORDER_HPP
