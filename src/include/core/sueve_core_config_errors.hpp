#ifndef SUEVE_CORE_CONFIG_ERRORS_HPP
#define SUEVE_CORE_CONFIG_ERRORS_HPP

#include <string>
#include <vector>

#include "sueve/sueve_core_run_config.hpp"

namespace sueve::detail {

inline constexpr int SKIP_EXIT_CODE_OFF = 0;
inline constexpr int MIN_SKIP_EXIT_CODE = 4;
inline constexpr int MAX_SKIP_EXIT_CODE = 255;

// The usage errors of the members for the comparison of benchmarks, for the
// strict mode and for the skip exit code.
[[nodiscard]] std::vector<std::string> config_errors(const RunConfig& config);

// The codes below the range are the other exit codes of sueve, and a process
// cannot return a code above it on every platform.
[[nodiscard]] constexpr bool is_valid_skip_exit_code(int code) {
  return code == SKIP_EXIT_CODE_OFF ||
         (code >= MIN_SKIP_EXIT_CODE && code <= MAX_SKIP_EXIT_CODE);
}

// The results would replace the list that the next strict run needs. Compares
// the paths as replaces_required_baseline() does.
[[nodiscard]] bool replaces_allowed_skips(const RunConfig& config);

// The results would replace a baseline that decides about the exit code, so the
// next run would not find the same regression. Compares only the texts of the
// paths, and two empty paths are not the same file.
[[nodiscard]] bool replaces_required_baseline(const RunConfig& config);

}  // namespace sueve::detail

#endif  // SUEVE_CORE_CONFIG_ERRORS_HPP
