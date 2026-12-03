#ifndef SUEVE_CORE_TEST_CASE_HPP
#define SUEVE_CORE_TEST_CASE_HPP

#include <cstdint>
#include <source_location>
#include <string_view>

namespace sueve {

enum class Kind : std::uint8_t { UNIT, PROPERTY, BENCH, CHAOS, FUZZ, IMAGE };

using RunFn = void (*)();
using HookFn = void (*)();

struct SuiteHooks {
  HookFn set_up = nullptr;
  HookFn tear_down = nullptr;
};

struct TestCase {
  Kind kind = Kind::UNIT;
  std::string_view suite;
  std::string_view name;
  std::source_location location;
  RunFn run = nullptr;
  SuiteHooks suite_hooks;
  const void* fixture_id = nullptr;
  // Data of this instance for the run function, for example the value of a
  // parameterized test. The registry does not own it.
  const void* instance = nullptr;
};

}  // namespace sueve

#endif  // SUEVE_CORE_TEST_CASE_HPP
