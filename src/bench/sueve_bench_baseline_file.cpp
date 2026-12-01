#include "bench/sueve_bench_baseline_file.hpp"

#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>

#include "report/sueve_report_json_reader.hpp"
#include "report/sueve_report_results_reader.hpp"
#include "sueve/sueve_host.hpp"

namespace sueve::detail {

namespace {

constexpr const char* NO_FILE_SYSTEM_ERROR =
    "The host has no file system for the baseline file.";
constexpr const char* NOTHING_RAN = " No test cases ran.";

constexpr auto JSON_ERROR_TEXTS = std::to_array<std::string_view>(
    {"too large", "too deep", "unexpected end", "unexpected character",
     "invalid UTF-8", "invalid escape", "duplicate key"});
static_assert(JSON_ERROR_TEXTS.size() ==
              static_cast<std::size_t>(JsonErrorKind::DUPLICATE_KEY) + 1);

std::string json_error_text(const JsonError& error) {
  return "invalid JSON at offset " + std::to_string(error.offset) + " (" +
         std::string(JSON_ERROR_TEXTS[static_cast<std::size_t>(error.kind)]) +
         ")";
}

std::string reason_of(const ResultsError& error) {
  switch (error.kind) {
    case ResultsErrorKind::INVALID_JSON:
      return json_error_text(error.json.value_or(JsonError{}));
    case ResultsErrorKind::OTHER_SCHEMA:
      return "the schema is not sueve-results/1";
    case ResultsErrorKind::INCOMPLETE:
      return "the file is incomplete";
    case ResultsErrorKind::DAMAGED:
      break;
  }
  return "the file is damaged";
}

BaselineReading read_text(const std::string& path, std::string_view text) {
  ResultsReading reading = read_results(text);
  if (const auto* const error = std::get_if<ResultsError>(&reading)) {
    return "Cannot use the baseline file '" + path + "': " + reason_of(*error) +
           "." + NOTHING_RAN;
  }
  return std::move(*std::get_if<RecordedResults>(&reading));
}

}  // namespace

BaselineReading read_baseline(const std::string& path, Host& host) {
  FileSystem* const file_system = host.file_system();
  if (file_system == nullptr) {
    return NO_FILE_SYSTEM_ERROR;
  }
  const std::optional<std::string> text = file_system->read(path);
  if (!text.has_value()) {
    return "Cannot read the baseline file '" + path + "'." + NOTHING_RAN;
  }
  return read_text(path, *text);
}

}  // namespace sueve::detail
