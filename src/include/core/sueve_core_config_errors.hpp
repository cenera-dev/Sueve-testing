#ifndef SUEVE_CORE_CONFIG_ERRORS_HPP
#define SUEVE_CORE_CONFIG_ERRORS_HPP

#include <string>
#include <vector>

#include "sueve/sueve_core_run_config.hpp"

namespace sueve::detail {

// The usage errors of the members for the comparison of benchmarks.
[[nodiscard]] std::vector<std::string> config_errors(const RunConfig& config);

}  // namespace sueve::detail

#endif  // SUEVE_CORE_CONFIG_ERRORS_HPP
