#include "core/sueve_core_config_errors.hpp"

#include <string>
#include <vector>

#include "core/sueve_core_finite.hpp"
#include "sueve/sueve_core_run_config.hpp"

namespace sueve::detail {

std::vector<std::string> config_errors(const RunConfig& config) {
  std::vector<std::string> errors;
  const auto add_if = [&errors](bool condition, const char* error) {
    if (condition) {
      errors.emplace_back(error);
    }
  };
  const bool has_baseline = config.baseline_path.has_value();
  add_if(has_baseline && config.baseline_path->empty(),
         "The path of the baseline file is empty.");
  add_if(has_baseline && !config.bench, "A baseline needs 'bench'.");
  add_if(config.fail_on_regression && !config.bench,
         "'fail_on_regression' needs 'bench'.");
  add_if(config.fail_on_regression && !has_baseline,
         "'fail_on_regression' needs a baseline.");
  add_if(!is_finite(config.bench_threshold),
         "The benchmark threshold is not a finite number.");
  add_if(replaces_required_baseline(config),
         "The results file and the baseline file are the same file.");
  const bool has_allowed_skips = config.allowed_skips_path.has_value();
  add_if(has_allowed_skips && config.allowed_skips_path->empty(),
         "The path of the file of allowed skips is empty.");
  add_if(has_allowed_skips && !config.strict,
         "A file of allowed skips needs 'strict'.");
  add_if(replaces_allowed_skips(config),
         "The results file and the file of allowed skips are the same file.");
  add_if(!is_valid_skip_exit_code(config.skip_exit_code),
         "The skip exit code is not 0 and not 4 to 255.");
  return errors;
}

bool replaces_allowed_skips(const RunConfig& config) {
  return config.allowed_skips_path.has_value() &&
         !config.allowed_skips_path->empty() &&
         config.results_path == config.allowed_skips_path;
}

bool replaces_required_baseline(const RunConfig& config) {
  return config.fail_on_regression && config.baseline_path.has_value() &&
         !config.baseline_path->empty() &&
         config.results_path == config.baseline_path;
}

}  // namespace sueve::detail
