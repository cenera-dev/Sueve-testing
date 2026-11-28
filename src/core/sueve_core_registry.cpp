#include "sueve/sueve_core_registry.hpp"

#include <cstdint>
#include <span>
#include <type_traits>
#include <vector>

#include "core/sueve_core_registry_impl.hpp"
#include "sueve/sueve_core_test_case.hpp"

namespace sueve {

namespace {

static_assert(std::is_same_v<std::underlying_type_t<Kind>, std::uint8_t>);
static_assert(static_cast<int>(Kind::UNIT) == 0);
static_assert(static_cast<int>(Kind::PROPERTY) == 1);
static_assert(static_cast<int>(Kind::BENCH) == 2);
static_assert(static_cast<int>(Kind::CHAOS) == 3);
static_assert(static_cast<int>(Kind::FUZZ) == 4);
static_assert(static_cast<int>(Kind::IMAGE) == 5);

constexpr TestCase DEFAULT_TEST_CASE{};
static_assert(DEFAULT_TEST_CASE.kind == Kind::UNIT);
static_assert(DEFAULT_TEST_CASE.suite.empty());
static_assert(DEFAULT_TEST_CASE.name.empty());
static_assert(DEFAULT_TEST_CASE.run == nullptr);
static_assert(DEFAULT_TEST_CASE.suite_hooks.set_up == nullptr);
static_assert(DEFAULT_TEST_CASE.suite_hooks.tear_down == nullptr);
static_assert(DEFAULT_TEST_CASE.fixture_id == nullptr);

}  // namespace

namespace detail {

std::vector<TestCase>& test_registry() {
  static std::vector<TestCase> registry;
  return registry;
}

}  // namespace detail

bool register_test(const TestCase& test_case) {
  detail::test_registry().push_back(test_case);
  return true;
}

std::span<const TestCase> registered_tests() { return detail::test_registry(); }

}  // namespace sueve
