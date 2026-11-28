#ifndef SUEVE_CORE_ENTRY_HPP
#define SUEVE_CORE_ENTRY_HPP

#include <cstdint>
#include <span>

#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_core_export.hpp"
#include "sueve/sueve_core_run_config.hpp"
#include "sueve/sueve_host.hpp"

namespace sueve {

enum class InitStatus : std::uint8_t { READY, HELP_SHOWN, USAGE_ERROR };
enum class ExtraArgs : std::uint8_t { ALLOW, REJECT };

SUEVE_API InitStatus init(int& argc, char** argv,
                          ExtraArgs extra = ExtraArgs::ALLOW);
SUEVE_API int run_all();
SUEVE_API int run_all(const RunConfig& config, Host& host,
                      std::span<Reporter* const> extra_reporters = {});

}  // namespace sueve

#endif  // SUEVE_CORE_ENTRY_HPP
