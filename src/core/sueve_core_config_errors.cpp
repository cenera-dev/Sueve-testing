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
  return errors;
}

}  // namespace sueve::detail
