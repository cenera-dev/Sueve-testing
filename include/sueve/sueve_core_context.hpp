#ifndef SUEVE_CORE_CONTEXT_HPP
#define SUEVE_CORE_CONTEXT_HPP

#include <cstddef>
#include <cstdint>
#include <source_location>
#include <string>
#include <string_view>

#include "sueve/sueve_core_export.hpp"
#include "sueve/sueve_core_test_case.hpp"

namespace sueve {

SUEVE_API void report_failure(const std::source_location& location, bool fatal,
                              std::string message);
SUEVE_API void report_skip(const std::source_location& location,
                           std::string reason);
SUEVE_API bool has_fatal_failure();
SUEVE_API std::size_t fatal_failure_count();

namespace detail {

// DECLARED is a SUCCEED(), which tests nothing.
enum class CheckKind : std::uint8_t { TESTED, DECLARED };

// Counts a check for the active test case. A check in a trial, in a failure
// event or in a thread without a run does not count.
SUEVE_API void record_check(CheckKind kind);

// Unlike fatal_failure_count(), it also counts the run-level failures and never
// goes down in one context.
SUEVE_API std::size_t recorded_fatal_failures();

// The instance of the active test case, or null when no test case is active or
// its fixture or run function is another one. A Release link can fold two run
// functions with the same code into one (MSVC /OPT:ICF), but not two writable
// fixture IDs: the fixture check holds also where the run check cannot.
SUEVE_API const void* active_instance(const void* fixture_id, RunFn run);

// Until the matching pop, each failure of the current context gets a trace line
// with this location and message. The innermost line comes first. In a thread
// that runs no test cases, both do nothing.
SUEVE_API void push_trace(std::string_view file, std::uint_least32_t line,
                          std::string message);
SUEVE_API void pop_trace();

}  // namespace detail

}  // namespace sueve

#endif  // SUEVE_CORE_CONTEXT_HPP
