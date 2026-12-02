#include <string>
#include <variant>

#include "bench/sueve_bench_baseline_file.hpp"
#include "bench/test_bench_baseline_host.hpp"
#include "report/sueve_report_json_reader.hpp"
#include "report/sueve_report_results.hpp"
#include "report/sueve_report_results_reader.hpp"
#include "report/sueve_report_results_text.hpp"
#include "report/test_report_json_fixed_text.hpp"
#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_core_test_case.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

using sueve::detail::BaselineReading;
using sueve::detail::read_baseline;
using sueve::detail::RecordedResults;
using sueve_test::MemoryHost;
using sueve_test::with_double_quotes;

constexpr const char* FILE_PATH = "old/base.json";

BaselineReading reading_of(const std::string& bytes) {
  MemoryHost host;
  host.files().set_file(FILE_PATH, bytes);
  return read_baseline(FILE_PATH, host);
}

std::string error_of(const BaselineReading& reading) {
  const auto* const error = std::get_if<std::string>(&reading);
  return error != nullptr ? *error : "no error";
}

std::string unusable(const std::string& reason) {
  return "Cannot use the baseline file 'old/base.json': " + reason +
         ". No test cases ran.";
}

std::string invalid_json(const std::string& reason) {
  return unusable("invalid JSON at offset " + reason);
}

TEST(BenchBaselineFileTest, GivesTheBenchmarksOfTheFile) {
  sueve::detail::RunResults results;
  results.environment.compiler = "X 1";
  sueve::detail::StoredResult benchmark;
  benchmark.kind = sueve::Kind::BENCH;
  benchmark.suite = "S";
  benchmark.name = "N";
  benchmark.bench = sueve::BenchResult{.samples_ns = {},
                                       .median_ns = 3,
                                       .low_ns = 2,
                                       .high_ns = 4,
                                       .min_ns = 1,
                                       .max_ns = 5};
  results.iterations.push_back({.results = {benchmark}});
  const BaselineReading reading =
      reading_of(sueve::detail::results_text(results));
  const auto* const recorded = std::get_if<RecordedResults>(&reading);
  ASSERT_NE(recorded, nullptr) << error_of(reading);
  EXPECT_EQ(recorded->environment.compiler, "X 1");
  ASSERT_EQ(recorded->benches.size(), 1U);
  EXPECT_EQ(recorded->benches[0].name, "N");
  EXPECT_EQ(recorded->benches[0].min_ns.value_or(0), 1.0);
}

TEST(BenchBaselineFileTest, AHostWithoutAFileSystemIsAnError) {
  MemoryHost host;
  host.remove_file_system();
  EXPECT_EQ(error_of(read_baseline(FILE_PATH, host)),
            "The host has no file system for the baseline file.");
}

TEST(BenchBaselineFileTest, AMissingFileIsAnError) {
  MemoryHost host;
  EXPECT_EQ(
      error_of(read_baseline(FILE_PATH, host)),
      "Cannot read the baseline file 'old/base.json'. No test cases ran.");
}

TEST(BenchBaselineFileTest, AnErrorOfTheJsonHasItsKindAndItsOffset) {
  EXPECT_EQ(error_of(reading_of("")), invalid_json("0 (unexpected end)"));
  EXPECT_EQ(error_of(reading_of("{\"a\":x}")),
            invalid_json("5 (unexpected character)"));
  EXPECT_EQ(error_of(reading_of("[\"\xFF\"]")),
            invalid_json("2 (invalid UTF-8)"));
  EXPECT_EQ(error_of(reading_of("[\"\\x\"]")),
            invalid_json("3 (invalid escape)"));
  EXPECT_EQ(error_of(reading_of("{\"a\":1,\"a\":2}")),
            invalid_json("13 (duplicate key)"));
  const std::string deep(sueve::detail::MAX_JSON_DEPTH + 1, '[');
  EXPECT_EQ(error_of(reading_of(deep)), invalid_json("64 (too deep)"));
}

TEST(BenchBaselineFileTest, AnErrorOfTheResultsHasItsReason) {
  EXPECT_EQ(
      error_of(reading_of(with_double_quotes("{'schema':'sueve-results/2'}"))),
      unusable("the schema is not sueve-results/1"));
  EXPECT_EQ(error_of(reading_of(sueve::detail::incomplete_results_text())),
            unusable("the file is incomplete"));
  const std::string damaged =
      with_double_quotes("{'schema':'sueve-results/1','state':'complete'}");
  EXPECT_EQ(error_of(reading_of(damaged)), unusable("the file is damaged"));
}

}  // namespace
