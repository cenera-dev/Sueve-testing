#ifndef SUEVE_REPORT_RESULTS_TEXT_HPP
#define SUEVE_REPORT_RESULTS_TEXT_HPP

#include <string>

#include "report/sueve_report_results.hpp"

namespace sueve::detail {

[[nodiscard]] std::string results_text(const RunResults& results);

[[nodiscard]] std::string incomplete_results_text();

}  // namespace sueve::detail

#endif  // SUEVE_REPORT_RESULTS_TEXT_HPP
