#ifndef SUEVE_BENCH_BASELINE_FILE_HPP
#define SUEVE_BENCH_BASELINE_FILE_HPP

#include <string>
#include <variant>

#include "report/sueve_report_results_reader.hpp"
#include "sueve/sueve_host.hpp"

namespace sueve::detail {

// The text is an error.
using BaselineReading = std::variant<RecordedResults, std::string>;

[[nodiscard]] BaselineReading read_baseline(const std::string& path,
                                            Host& host);

}  // namespace sueve::detail

#endif  // SUEVE_BENCH_BASELINE_FILE_HPP
