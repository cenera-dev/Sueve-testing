#include "sueve/sueve_core_entry.hpp"

#include <algorithm>
#include <cstddef>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "core/sueve_core_cli.hpp"
#include "core/sueve_core_entry_impl.hpp"
#include "host/sueve_host_environment.hpp"
#include "sueve/sueve_core_run_config.hpp"
#include "sueve/sueve_host.hpp"

namespace sueve {

namespace {

struct EntryState {
  RunConfig config;
  InitStatus status = InitStatus::READY;
};

EntryState& entry_state() {
  static EntryState state;
  return state;
}

std::string environment_text(const char* name) {
  return detail::environment_value(name).value_or(std::string());
}

detail::Environment read_environment() {
  return {.sueve_filter = environment_text("SUEVE_FILTER"),
          .sueve_seed = environment_text("SUEVE_SEED"),
          .sueve_color = environment_text("SUEVE_COLOR"),
          .no_color = environment_text("NO_COLOR")};
}

std::span<const char* const> arguments(int argc, const char* const* argv) {
  if (argc <= 0 || argv == nullptr) {
    return {};
  }
  return {argv, static_cast<std::size_t>(argc)};
}

void remove_arguments(int& argc, char** argv,
                      const std::vector<int>& removed_indexes) {
  if (argv == nullptr) {
    return;
  }
  int kept = std::min(argc, 1);
  for (int index = kept; index < argc; ++index) {
    if (!std::ranges::binary_search(removed_indexes, index)) {
      argv[kept++] = argv[index];
    }
  }
  if (kept < argc) {
    argv[kept] = nullptr;
  }
  argc = kept;
}

void print_result(const detail::CliResult& result) {
  if (result.status == InitStatus::READY) {
    return;
  }
  OutputSink& output = default_host().output();
  if (result.status == InitStatus::USAGE_ERROR) {
    output.write("sueve: error: " + result.error + "\n\n");
  }
  output.write(detail::usage_text());
  output.flush();
}

}  // namespace

InitStatus init(int& argc, char** argv, ExtraArgs extra) {
  detail::CliResult result = detail::parse_command_line(
      arguments(argc, argv), read_environment(), extra);
  remove_arguments(argc, argv, result.recognized_indexes);
  print_result(result);
  entry_state() = {.config = std::move(result.config), .status = result.status};
  return result.status;
}

namespace detail {

const RunConfig& stored_run_config() { return entry_state().config; }

InitStatus stored_init_status() { return entry_state().status; }

}  // namespace detail

}  // namespace sueve
