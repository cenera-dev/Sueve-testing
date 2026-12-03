#include "report/sueve_report_results_reader.hpp"

#include <concepts>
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
#include "sueve/sueve_core_events.hpp"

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

std::optional<TestStatus> status_named(std::string_view name) {
  if (name == PASSED) {
    return TestStatus::PASSED;
  }
  if (name == "failed") {
    return TestStatus::FAILED;
  }
  if (name == "skipped") {
    return TestStatus::SKIPPED;
  }
  return std::nullopt;
}

bool is_known_status(std::string_view status) {
  return status_named(status).has_value();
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

// Only the results of the last iteration are read. A file without iterations
// has nothing to read.
template <std::predicate<const JsonValue&> ReadResult>
bool read_last_iteration(const JsonValue& root, ReadResult read_result) {
  const std::optional<JsonValue> iterations = root.member("iterations");
  std::optional<JsonValue> last;
  const bool is_list = iterations.has_value() &&
                       iterations->all_elements([&last](const JsonValue& each) {
                         last = each;
                         return true;
                       });
  if (!is_list || !last.has_value()) {
    return is_list;
  }
  const std::optional<JsonValue> results = last->member("results");
  return results.has_value() && results->all_elements(read_result);
}

ResultsReading read_complete_results(const JsonValue& root) {
  RecordedResults results;
  if (!read_environment(root, results.environment) ||
      !read_last_iteration(root, [&results](const JsonValue& result) {
        return read_result(result, results.benches);
      })) {
    return ResultsError{.kind = ResultsErrorKind::DAMAGED};
  }
  return results;
}

bool read_test(const JsonValue& result, std::vector<RecordedTest>& tests) {
  RecordedTest test;
  std::string status;
  if (!read_field(result, "suite", test.suite) ||
      !read_field(result, "name", test.name) ||
      !read_field(result, "status", status) ||
      !read_field(result, "checks", test.checks) ||
      !read_field(result, "succeeds", test.succeeds)) {
    return false;
  }
  const std::optional<TestStatus> known_status = status_named(status);
  if (!known_status.has_value() || test.succeeds > test.checks) {
    return false;
  }
  test.status = *known_status;
  tests.push_back(std::move(test));
  return true;
}

InventoryReading read_complete_inventory(const JsonValue& root) {
  RecordedInventory inventory;
  const std::optional<JsonValue> run = root.member("run");
  if (!run.has_value() || !read_field(*run, "filter", inventory.filter) ||
      !read_last_iteration(root, [&inventory](const JsonValue& result) {
        return read_test(result, inventory.tests);
      })) {
    return ResultsError{.kind = ResultsErrorKind::DAMAGED};
  }
  return inventory;
}

std::optional<ResultsError> header_error(const JsonValue& root) {
  if (!has_text(root, "schema", SCHEMA)) {
    return ResultsError{.kind = ResultsErrorKind::OTHER_SCHEMA};
  }
  if (has_text(root, "state", "incomplete")) {
    return ResultsError{.kind = ResultsErrorKind::INCOMPLETE};
  }
  if (!has_text(root, "state", "complete")) {
    return ResultsError{.kind = ResultsErrorKind::DAMAGED};
  }
  return std::nullopt;
}

template <typename Reading>
Reading read_checked(std::string_view text,
                     Reading (*read_complete)(const JsonValue&)) {
  const JsonResult json = read_json(text);
  const auto* const document = std::get_if<JsonDocument>(&json);
  if (document == nullptr) {
    return ResultsError{.kind = ResultsErrorKind::INVALID_JSON,
                        .json = *std::get_if<JsonError>(&json)};
  }
  const JsonValue root = document->root();
  if (const std::optional<ResultsError> error = header_error(root)) {
    return *error;
  }
  return read_complete(root);
}

}  // namespace

ResultsReading read_results(std::string_view text) {
  return read_checked(text, read_complete_results);
}

InventoryReading read_inventory(std::string_view text) {
  return read_checked(text, read_complete_inventory);
}

}  // namespace sueve::detail
