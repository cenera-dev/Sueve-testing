#ifndef SUEVE_CORE_CLI_HPP
#define SUEVE_CORE_CLI_HPP

#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "sueve/sueve_core_entry.hpp"
#include "sueve/sueve_core_run_config.hpp"

namespace sueve::detail {

// An empty value means that the variable is not set.
struct Environment {
  std::string sueve_filter;
  std::string sueve_seed;
  std::string sueve_color;
  std::string no_color;
};

struct CliResult {
  InitStatus status = InitStatus::READY;
  std::string error;
  std::vector<int> recognized_indexes;
  RunConfig config;
};

CliResult parse_command_line(std::span<const char* const> argv,
                             const Environment& environment,
                             ExtraArgs extra = ExtraArgs::ALLOW);

std::string_view usage_text();

}  // namespace sueve::detail

#endif  // SUEVE_CORE_CLI_HPP
