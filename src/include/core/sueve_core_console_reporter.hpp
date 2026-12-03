#ifndef SUEVE_CORE_CONSOLE_REPORTER_HPP
#define SUEVE_CORE_CONSOLE_REPORTER_HPP

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "core/sueve_core_gate.hpp"
#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_core_run_config.hpp"
#include "sueve/sueve_host.hpp"

namespace sueve::detail {

constexpr bool use_color(ColorMode mode, bool sink_supports_color) {
  return mode == ColorMode::ALWAYS ||
         (mode == ColorMode::AUTO && sink_supports_color);
}

constexpr LocationStyle resolve_location_style(LocationStyle requested,
                                               LocationStyle host_default) {
  return requested == LocationStyle::AUTO ? host_default : requested;
}

// The style of the main reporter of a run. The agent reporter does not use the
// default of the host: it prints like GCC.
LocationStyle main_location_style(const RunConfig& config, const Host& host);

// `file:line` or `file(line)`, or "unknown file" without a file. AUTO prints
// like GCC.
std::string location_text(std::string_view file, std::uint_least32_t line,
                          LocationStyle style);

enum class SeedNote : std::uint8_t { ONLY_WITH_SHUFFLE, ALWAYS };

enum class ConsoleTag : std::uint8_t;
enum class ConsoleColor : std::uint8_t;

class ConsoleReporter final : public Reporter {
 public:
  // Pass a style from resolve_location_style(): AUTO prints like GCC.
  ConsoleReporter(OutputSink& sink, bool color, LocationStyle style,
                  SeedNote seed_note = SeedNote::ONLY_WITH_SHUFFLE);

  void on_run_start(const RunInfo& info) override;
  void on_iteration_start(int iteration, const RunInfo& info) override;
  void on_suite_start(const SuiteInfo& suite) override;
  void on_test_start(const TestCase& test_case) override;
  void on_assertion_failed(const TestCase& test_case,
                           const Failure& failure) override;
  void on_run_level_failure(const Failure& failure) override;
  void on_bench_result(const TestCase& test_case,
                       const BenchResult& result) override;
  void on_test_end(const TestResult& result) override;
  void on_suite_end(const SuiteResult& suite) override;
  void on_iteration_end(int iteration, const RunSummary& summary) override;
  void on_warning(std::string_view text) override;
  void on_error(std::string_view text) override;

  // No event has the gate. Call it after the run. A gate that passed gives no
  // text.
  void write_gate(const GateResult& gate);

 private:
  void write(std::string_view text);
  void write_line(std::string_view text);
  void write_colored(ConsoleColor color, std::string_view text);
  void write_colored_line(ConsoleColor color, std::string_view text);
  void write_tagged_line(ConsoleTag tag, std::string_view text);
  void write_seed_note(const RunInfo& info);
  void write_location(std::string_view file, std::uint_least32_t line);
  void write_failure(const Failure& failure);
  void write_skip(const TestResult& result);
  void write_test_list(ConsoleTag tag,
                       const std::vector<const TestCase*>& test_cases);
  void write_end_line(ConsoleColor color, std::string_view text);

  OutputSink* _sink;
  bool _color;
  LocationStyle _style;
  SeedNote _seed_note;
  std::size_t _regression_count = 0;
};

}  // namespace sueve::detail

#endif  // SUEVE_CORE_CONSOLE_REPORTER_HPP
