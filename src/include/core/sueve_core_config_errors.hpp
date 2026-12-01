#ifndef SUEVE_CORE_CONFIG_ERRORS_HPP
#define SUEVE_CORE_CONFIG_ERRORS_HPP

#include <string>
#include <vector>

#include "sueve/sueve_core_run_config.hpp"

namespace sueve::detail {

// The usage errors of the members for the comparison of benchmarks.
[[nodiscard]] std::vector<std::string> config_errors(const RunConfig& config);

// The results would replace a baseline that decides about the exit code, so the
// next run would not find the same regression. Compares only the texts of the
// paths, and two empty paths are not the same file.
[[nodiscard]] bool replaces_required_baseline(const RunConfig& config);

}  // namespace sueve::detail

#endif  // SUEVE_CORE_CONFIG_ERRORS_HPP
