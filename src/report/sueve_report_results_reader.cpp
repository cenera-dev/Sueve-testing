#include "report/sueve_report_results_reader.hpp"

#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "report/sueve_report_json_reader.hpp"
#include "report/sueve_report_json_text.hpp"
#include "report/sueve_report_json_value.hpp"
#include "report/sueve_report_results.hpp"

namespace sueve::detail {

namespace {

constexpr std::string_view SCHEMA = "sueve-results/1";
constexpr std::string_view PASSED = "passed";

template <typename Source, typename T>
bool store(const std::optional<Source>& source, T& target) {
  if (source.has_value()) {
    target = *source;
  }
  return source.has_value();
}

bool convert(const JsonValue& value, std::string& target) {
  return store(value.string(), target);
}

bool convert(const JsonValue& value, bool& target) {
  return store(value.boolean(), target);
}

template <json_number T>
bool convert(const JsonValue& value, T& target) {
  return store(value.number<T>(), target);
}

template <typename T>
bool convert(const JsonValue& value, std::optional<T>& target) {
  if (value.kind() == JsonKind::NULL_VALUE) {
    target.reset();
    return true;
  }
  return convert(value, target.emplace());
}

template <typename T>
bool read_field(const JsonValue& object, std::string_view key, T& target) {
  const std::optional<JsonValue> value = object.member(key);
  return value.has_value() && convert(*value, target);
}

bool has_text(const JsonValue& object, std::string_view key,
              std::string_view text) {
  const std::optional<JsonValue> value = object.member(key);
  return value.has_value() && value->string() == text;
}

bool read_environment(const JsonValue& root, BuildEnvironment& environment) {
  const std::optional<JsonValue> value = root.member("environment");
  return value.has_value() &&
         read_field(*value, "compiler", environment.compiler) &&
         read_field(*value, "pointer_bits", environment.pointer_bits) &&
         read_field(*value, "ndebug", environment.ndebug) &&
         read_field(*value, "exceptions", environment.exceptions);
}

bool read_payload(const JsonValue& payload, RecordedBench& bench) {
  return read_field(payload, "median_ns", bench.median_ns) &&
         read_field(payload, "low_ns", bench.low_ns) &&
         read_field(payload, "high_ns", bench.high_ns) &&
         read_field(payload, "min_ns", bench.min_ns) &&
         read_field(payload, "max_ns", bench.max_ns);
}

bool has_possible_times(const RecordedBench& bench) {
  double previous = 0;
  for (const std::optional<double>& time :
       {bench.min_ns, bench.low_ns, bench.median_ns, bench.high_ns,
        bench.max_ns}) {
    if (time.value_or(previous) < previous) {
      return false;
    }
    previous = time.value_or(previous);
  }
  return bench.median_ns != 0.0;
}

bool is_known_status(std::string_view status) {
  return status == PASSED || status == "failed" || status == "skipped";
}

bool read_bench(const JsonValue& result, std::vector<RecordedBench>& benches) {
  const std::optional<JsonValue> payload = result.member("payload");
  if (!payload.has_value()) {
    return false;
  }
  if (payload->kind() == JsonKind::NULL_VALUE) {
    return true;
  }
  RecordedBench bench;
  if (!read_field(result, "suite", bench.suite) ||
      !read_field(result, "name", bench.name) ||
      !read_payload(*payload, bench) || !has_possible_times(bench)) {
    return false;
  }
  benches.push_back(std::move(bench));
  return true;
}

bool read_result(const JsonValue& result, std::vector<RecordedBench>& benches) {
  std::string kind;
  std::string status;
  if (!read_field(result, "kind", kind) ||
      !read_field(result, "status", status) || !is_known_status(status)) {
    return false;
  }
  return kind != "bench" || status != PASSED || read_bench(result, benches);
}

bool read_iteration(const JsonValue& iteration,
                    std::vector<RecordedBench>& benches) {
  const std::optional<JsonValue> results = iteration.member("results");
  return results.has_value() &&
         results->all_elements([&benches](const JsonValue& result) {
           return read_result(result, benches);
         });
}

bool read_iterations(const JsonValue& root,
                     std::vector<RecordedBench>& benches) {
  const std::optional<JsonValue> iterations = root.member("iterations");
  std::optional<JsonValue> last;
  const bool is_list = iterations.has_value() &&
                       iterations->all_elements([&last](const JsonValue& each) {
                         last = each;
                         return true;
                       });
  return is_list && (!last.has_value() || read_iteration(*last, benches));
}

ResultsReading read_complete(const JsonValue& root) {
  RecordedResults results;
  if (!read_environment(root, results.environment) ||
      !read_iterations(root, results.benches)) {
    return ResultsError{.kind = ResultsErrorKind::DAMAGED};
  }
  return results;
}

ResultsReading read_root(const JsonValue& root) {
  if (!has_text(root, "schema", SCHEMA)) {
    return ResultsError{.kind = ResultsErrorKind::OTHER_SCHEMA};
  }
  if (has_text(root, "state", "incomplete")) {
    return ResultsError{.kind = ResultsErrorKind::INCOMPLETE};
  }
  if (!has_text(root, "state", "complete")) {
    return ResultsError{.kind = ResultsErrorKind::DAMAGED};
  }
  return read_complete(root);
}

}  // namespace

ResultsReading read_results(std::string_view text) {
  const JsonResult json = read_json(text);
  const auto* const document = std::get_if<JsonDocument>(&json);
  if (document == nullptr) {
    return ResultsError{.kind = ResultsErrorKind::INVALID_JSON,
                        .json = *std::get_if<JsonError>(&json)};
  }
  return read_root(document->root());
}

}  // namespace sueve::detail
