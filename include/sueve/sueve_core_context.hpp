#ifndef SUEVE_CORE_CONTEXT_HPP
#define SUEVE_CORE_CONTEXT_HPP

#include <cstddef>
#include <source_location>
#include <string>

#include "sueve/sueve_core_export.hpp"

namespace sueve {

SUEVE_API void report_failure(const std::source_location& location, bool fatal,
                              std::string message);
SUEVE_API void report_skip(const std::source_location& location,
                           std::string reason);
SUEVE_API bool has_fatal_failure();
SUEVE_API std::size_t fatal_failure_count();

namespace detail {

// Unlike fatal_failure_count(), it also counts the run-level failures and never
// goes down in one context.
SUEVE_API std::size_t recorded_fatal_failures();

}  // namespace detail

}  // namespace sueve

#endif  // SUEVE_CORE_CONTEXT_HPP
