#ifndef SUEVE_REPORT_ENVIRONMENT_HPP
#define SUEVE_REPORT_ENVIRONMENT_HPP

#include <optional>

#include "report/sueve_report_results.hpp"

namespace sueve::detail {

[[nodiscard]] BuildEnvironment build_environment(std::optional<bool> ndebug);

}  // namespace sueve::detail

#endif  // SUEVE_REPORT_ENVIRONMENT_HPP
