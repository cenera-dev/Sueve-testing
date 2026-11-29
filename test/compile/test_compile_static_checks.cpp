#include <atomic>
#include <cstdint>
#include <ostream>
#include <type_traits>

#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_core_matcher.hpp"
#include "sueve/sueve_core_printer.hpp"
#include "sueve/sueve_core_run_config.hpp"

namespace {

using sueve::detail::PrintRule;

// The normal build is the proof that each value is correct.
#ifdef WRONG_PRINT_RULE
constexpr PrintRule TEXT_RULE = PrintRule::POINTER;
#else
constexpr PrintRule TEXT_RULE = PrintRule::STRING;
#endif
// COMPILE_ERROR WRONG_PRINT_RULE: print rule of const char*
static_assert(sueve::detail::PRINT_RULE<const char*> == TEXT_RULE,
              "print rule of const char*");

#ifdef WRONG_STANDARD_TEXT
using TextObject = std::atomic<int>;
#else
using TextObject = std::atomic<const char*>;
#endif
// COMPILE_ERROR WRONG_STANDARD_TEXT: object that prints standard text
static_assert(sueve::detail::prints_standard_text<TextObject>,
              "object that prints standard text");

#ifdef WRONG_DEFAULT
constexpr int DEFAULT_REPEAT = 2;
#else
constexpr int DEFAULT_REPEAT = 1;
#endif
// COMPILE_ERROR WRONG_DEFAULT: default repeat count
static_assert(sueve::RunConfig{}.repeat == DEFAULT_REPEAT,
              "default repeat count");

#ifdef WRONG_STATUS_VALUE
constexpr int SKIPPED_VALUE = 1;
#else
constexpr int SKIPPED_VALUE = 2;
#endif
// COMPILE_ERROR WRONG_STATUS_VALUE: value of SKIPPED
static_assert(static_cast<int>(sueve::TestStatus::SKIPPED) == SKIPPED_VALUE,
              "value of SKIPPED");

#ifdef WRONG_ENUM_BASE
using EnumBase = int;
#else
using EnumBase = std::uint8_t;
#endif
// COMPILE_ERROR WRONG_ENUM_BASE: base of ColorMode
static_assert(
    std::is_same_v<std::underlying_type_t<sueve::ColorMode>, EnumBase>,
    "base of ColorMode");

class IntMatcher {
 public:
#ifdef WITHOUT_MATCHES
#else
#ifdef WITH_VOID_MATCHES
  void matches(int value) const;
#else
#ifdef WITH_MUTABLE_MATCHES
  bool matches(int value);
#else
  bool matches(int value) const;
#endif
#endif
#endif
#ifdef WITHOUT_DESCRIBE
#else
  void describe(std::ostream& os) const;
#endif
};
// COMPILE_ERROR WITH_VOID_MATCHES: complete matcher
// COMPILE_ERROR WITH_MUTABLE_MATCHES: complete matcher
// COMPILE_ERROR WITHOUT_MATCHES: complete matcher
// COMPILE_ERROR WITHOUT_DESCRIBE: complete matcher
static_assert(sueve::matcher<IntMatcher, int>, "complete matcher");

}  // namespace
