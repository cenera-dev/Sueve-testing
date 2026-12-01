#include "report/sueve_report_results_text.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "core/sueve_core_gate.hpp"
#include "report/sueve_report_json_text.hpp"
#include "report/sueve_report_results.hpp"
#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_core_test_case.hpp"

namespace sueve::detail {

namespace {

constexpr std::string_view SCHEMA = "sueve-results/1";

constexpr auto KIND_NAMES = std::to_array<std::string_view>(
    {"unit", "property", "bench", "chaos", "fuzz", "image"});
static_assert(KIND_NAMES.size() == static_cast<std::size_t>(Kind::IMAGE) + 1);

constexpr auto STATUS_NAMES =
    std::to_array<std::string_view>({"passed", "failed", "skipped"});
static_assert(STATUS_NAMES.size() ==
              static_cast<std::size_t>(TestStatus::SKIPPED) + 1);

constexpr auto VERDICT_NAMES = std::to_array<std::string_view>(
    {"none", "new", "same", "faster", "regression"});
static_assert(VERDICT_NAMES.size() ==
              static_cast<std::size_t>(BenchVerdict::REGRESSION) + 1);

constexpr auto LEVEL_NAMES =
    std::to_array<std::string_view>({"warning", "error"});
static_assert(LEVEL_NAMES.size() ==
              static_cast<std::size_t>(MessageLevel::FAILURE) + 1);

template <typename Names, typename Enum>
std::string_view name_in(const Names& names, Enum value) {
  return names[static_cast<std::size_t>(value)];
}

template <typename T, typename Write>
void write_list(JsonText& json, const std::vector<T>& items, Write write) {
  json.begin_array();
  for (const T& item : items) {
    write(json, item);
  }
  json.end_array();
}

// A number of 64 bits is not exact in all JSON readers, so a seed is a text.
void write_seed(JsonText& json, std::uint64_t seed) {
  json.key("seed").string(number_text(seed));
}

void write_optional(JsonText& json, std::optional<bool> value) {
  if (value.has_value()) {
    json.boolean(*value);
  } else {
    json.null();
  }
}

void write_failure(JsonText& json, const StoredFailure& failure) {
  json.begin_object();
  json.key("file").string(failure.file);
  json.key("line").integer(failure.line);
  json.key("fatal").boolean(failure.fatal);
  json.key("message").string(failure.message);
  json.end_object();
}

void write_skip(JsonText& json, const std::optional<StoredSkip>& skip) {
  if (!skip.has_value()) {
    json.null();
    return;
  }
  json.begin_object();
  json.key("reason").string(skip->reason);
  json.key("file").string(skip->file);
  json.key("line").integer(skip->line);
  json.end_object();
}

void write_artifact(JsonText& json, const Artifact& artifact) {
  json.begin_object();
  json.key("path").string(artifact.path);
  json.key("label").string(artifact.label);
  json.end_object();
}

void write_baseline_number(JsonText& json, BenchVerdict verdict,
                           double number) {
  if (verdict == BenchVerdict::NEW) {
    json.null();
  } else {
    json.number(number);
  }
}

void write_baseline(JsonText& json, const BenchResult& bench) {
  if (bench.verdict == BenchVerdict::NONE) {
    json.null();
    return;
  }
  json.begin_object();
  write_baseline_number(json.key("median_ns"), bench.verdict,
                        bench.baseline_median_ns);
  write_baseline_number(json.key("change"), bench.verdict, bench.change);
  json.key("verdict").string(name_in(VERDICT_NAMES, bench.verdict));
  json.end_object();
}

void write_bench(JsonText& json, const BenchResult& bench) {
  json.begin_object();
  json.key("iterations").integer(bench.iterations);
  json.key("median_ns").number(bench.median_ns);
  json.key("low_ns").number(bench.low_ns);
  json.key("high_ns").number(bench.high_ns);
  json.key("min_ns").number(bench.min_ns);
  json.key("max_ns").number(bench.max_ns);
  write_list(json.key("samples_ns"), bench.samples_ns,
             [](JsonText& list, double sample) { list.number(sample); });
  write_baseline(json.key("baseline"), bench);
  json.end_object();
}

void write_argument(JsonText& json, const PropertyArgument& argument) {
  json.begin_object();
  json.key("name").string(argument.name);
  json.key("text").string(argument.text);
  json.end_object();
}

void write_property(JsonText& json, const PropertyResult& property) {
  json.begin_object();
  json.key("cases").integer(property.cases);
  json.key("discarded").integer(property.discarded);
  json.key("shrinks").integer(property.shrinks);
  write_seed(json, property.seed);
  write_list(json.key("counterexample"), property.counterexample,
             write_argument);
  json.end_object();
}

void write_payload(JsonText& json, const StoredResult& result) {
  if (result.kind == Kind::BENCH && result.bench.has_value()) {
    write_bench(json, *result.bench);
  } else if (result.kind == Kind::PROPERTY && result.property.has_value()) {
    write_property(json, *result.property);
  } else {
    json.null();
  }
}

void write_result(JsonText& json, const StoredResult& result) {
  json.begin_object();
  json.key("kind").string(name_in(KIND_NAMES, result.kind));
  json.key("suite").string(result.suite);
  json.key("name").string(result.name);
  json.key("status").string(name_in(STATUS_NAMES, result.status));
  json.key("file").string(result.file);
  json.key("line").integer(result.line);
  json.key("duration_ns").integer(result.duration_ns);
  write_list(json.key("failures"), result.failures, write_failure);
  write_skip(json.key("skip"), result.skip);
  write_list(json.key("artifacts"), result.artifacts, write_artifact);
  json.key("checks").integer(result.checks);
  json.key("succeeds").integer(result.succeeds);
  write_payload(json.key("payload"), result);
  json.end_object();
}

void write_iteration(JsonText& json, const IterationResults& iteration) {
  json.begin_object();
  json.key("number").integer(iteration.number);
  json.key("duration_ns").integer(iteration.duration_ns);
  write_list(json.key("results"), iteration.results, write_result);
  json.end_object();
}

void write_environment(JsonText& json, const BuildEnvironment& environment) {
  json.begin_object();
  json.key("compiler").string(environment.compiler);
  json.key("pointer_bits").integer(environment.pointer_bits);
  write_optional(json.key("ndebug"), environment.ndebug);
  json.key("exceptions").boolean(environment.exceptions);
  json.end_object();
}

void write_run(JsonText& json, const RunSettings& run) {
  json.begin_object();
  json.key("filter").string(run.filter);
  json.key("repeat").integer(run.repeat);
  json.key("shuffle").boolean(run.shuffle);
  write_seed(json, run.seed);
  json.key("bench").boolean(run.bench);
  json.end_object();
}

void write_message(JsonText& json, const RunMessage& message) {
  json.begin_object();
  json.key("level").string(name_in(LEVEL_NAMES, message.level));
  json.key("text").string(message.text);
  json.end_object();
}

void write_reason(JsonText& json, const GateReason& reason) {
  json.begin_object();
  json.key("reason").string(gate_reason_name(reason.kind));
  json.key("suite").string(reason.suite);
  json.key("name").string(reason.name);
  json.end_object();
}

void write_gate(JsonText& json, const std::optional<GateResult>& gate) {
  if (!gate.has_value()) {
    json.null();
    return;
  }
  json.begin_object();
  json.key("strict").boolean(true);
  json.key("passed").boolean(gate->passed);
  write_list(json.key("reasons"), gate->reasons, write_reason);
  json.end_object();
}

void write_header(JsonText& json, std::string_view state) {
  json.key("schema").string(SCHEMA);
  json.key("state").string(state);
}

}  // namespace

std::string results_text(const RunResults& results) {
  JsonText json;
  json.begin_object();
  write_header(json, "complete");
  json.key("exit_code").integer(results.exit_code);
  write_environment(json.key("environment"), results.environment);
  write_run(json.key("run"), results.run);
  write_list(json.key("messages"), results.messages, write_message);
  write_list(json.key("run_level_failures"), results.run_level_failures,
             write_failure);
  write_gate(json.key("gate"), results.gate);
  write_list(json.key("iterations"), results.iterations, write_iteration);
  json.end_object();
  return std::move(json).take();
}

std::string incomplete_results_text() {
  JsonText json;
  json.begin_object();
  write_header(json, "incomplete");
  json.end_object();
  return std::move(json).take();
}

}  // namespace sueve::detail
