#ifndef SUEVE_CORE_CONTEXT_HPP
#define SUEVE_CORE_CONTEXT_HPP

#include <source_location>
#include <string>

#include "sueve/sueve_core_export.hpp"

namespace sueve {

SUEVE_API void report_failure(const std::source_location& location, bool fatal,
                              std::string message);
SUEVE_API void report_skip(const std::source_location& location,
                           std::string reason);
SUEVE_API bool has_fatal_failure();

}  // namespace sueve

#endif  // SUEVE_CORE_CONTEXT_HPP
