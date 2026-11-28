#ifndef SUEVE_CORE_ENTRY_HPP
#define SUEVE_CORE_ENTRY_HPP

#include <cstdint>

#include "sueve/sueve_core_export.hpp"

namespace sueve {

enum class InitStatus : std::uint8_t { READY, HELP_SHOWN, USAGE_ERROR };
enum class ExtraArgs : std::uint8_t { ALLOW, REJECT };

SUEVE_API InitStatus init(int& argc, char** argv,
                          ExtraArgs extra = ExtraArgs::ALLOW);

}  // namespace sueve

#endif  // SUEVE_CORE_ENTRY_HPP
