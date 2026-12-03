#ifndef SUEVE_CORE_RUN_CONFIG_HPP
#define SUEVE_CORE_RUN_CONFIG_HPP

#include <cstdint>
#include <optional>
#include <string>

namespace sueve {

enum class ColorMode : std::uint8_t { AUTO, ALWAYS, NEVER };
enum class LocationStyle : std::uint8_t { AUTO, MSVC, GCC };
enum class ReporterKind : std::uint8_t { CONSOLE, AGENT };
enum class ListFormat : std::uint8_t { TEXT, MACHINE };

struct RunConfig {
  std::string filter = "*";
  int repeat = 1;
  bool shuffle = false;
  std::uint64_t seed = 0;
  ColorMode color = ColorMode::AUTO;
  LocationStyle location_style = LocationStyle::AUTO;
  bool fail_fast = false;
  bool list_tests = false;
  bool bench = false;
  int bench_samples = 30;
  int bench_time_ms = 10;
  double bench_threshold = 10.0;
  bool fail_on_regression = false;
  int property_cases = 100;
  std::optional<std::string> results_path = std::nullopt;
  std::optional<std::string> baseline_path = std::nullopt;
  bool strict = false;
  std::optional<std::string> allowed_skips_path = std::nullopt;
  ReporterKind reporter = ReporterKind::CONSOLE;
  int skip_exit_code = 0;
  ListFormat list_format = ListFormat::TEXT;
  bool break_on_failure = false;
};

}  // namespace sueve

#endif  // SUEVE_CORE_RUN_CONFIG_HPP
