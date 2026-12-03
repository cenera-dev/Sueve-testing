#ifndef SUEVE_REPORT_RESULTS_READER_HPP
#define SUEVE_REPORT_RESULTS_READER_HPP

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "report/sueve_report_json_reader.hpp"
#include "report/sueve_report_results.hpp"
#include "sueve/sueve_core_events.hpp"

namespace sueve::detail {

// A number that was not finite when it was written has no value. The reader
// gives the file as it is: the comparison must skip a benchmark with such a
// number, as if the file did not have it.
struct RecordedBench {
  std::string suite;
  std::string name;
  std::optional<double> median_ns;
  std::optional<double> low_ns;
  std::optional<double> high_ns;
  std::optional<double> min_ns;
  std::optional<double> max_ns;
};

// Only the benchmarks of the last iteration that passed and have a payload, in
// the order of the file. The reader does not check the earlier iterations. Two
// entries can have one name: the writer replaces bytes that are not UTF-8. The
// times are in order and not negative, and a median is not zero.
struct RecordedResults {
  BuildEnvironment environment;
  std::vector<RecordedBench> benches;
};

enum class ResultsErrorKind : std::uint8_t {
  INVALID_JSON,
  OTHER_SCHEMA,
  INCOMPLETE,
  DAMAGED
};

// Only INVALID_JSON has the error of the JSON reader.
struct ResultsError {
  ResultsErrorKind kind = ResultsErrorKind::DAMAGED;
  std::optional<JsonError> json = std::nullopt;
};

using ResultsReading = std::variant<RecordedResults, ResultsError>;

[[nodiscard]] ResultsReading read_results(std::string_view text);

struct RecordedTest {
  std::string suite;
  std::string name;
  TestStatus status = TestStatus::PASSED;
  std::size_t checks = 0;
  std::size_t succeeds = 0;
};

// The test cases of the last iteration, in the order of the file. A succeeds
// count above the checks count is damaged.
struct RecordedInventory {
  std::string filter;
  std::vector<RecordedTest> tests;
};

using InventoryReading = std::variant<RecordedInventory, ResultsError>;

[[nodiscard]] InventoryReading read_inventory(std::string_view text);

}  // namespace sueve::detail

#endif  // SUEVE_REPORT_RESULTS_READER_HPP
