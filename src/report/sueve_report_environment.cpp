#include "report/sueve_report_environment.hpp"

#include <climits>
#include <optional>

#include "core/sueve_core_config.hpp"
#include "report/sueve_report_results.hpp"

namespace sueve::detail {

namespace {

#ifdef SUEVE_HAS_EXCEPTIONS
constexpr bool HAS_EXCEPTIONS = true;
#else
constexpr bool HAS_EXCEPTIONS = false;
#endif

}  // namespace

BuildEnvironment build_environment(std::optional<bool> ndebug) {
  return {.compiler = SUEVE_COMPILER_TEXT,
          .pointer_bits = sizeof(void*) * CHAR_BIT,
          .ndebug = ndebug,
          .exceptions = HAS_EXCEPTIONS};
}

}  // namespace sueve::detail
