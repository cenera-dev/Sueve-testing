#include "sueve/sueve_core_registry.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <list>
#include <span>
#include <type_traits>
#include <utility>
#include <vector>

#include "core/sueve_core_registry_impl.hpp"
#include "sueve/sueve_core_test_case.hpp"

namespace sueve {

namespace {

static_assert(std::is_same_v<std::underlying_type_t<Kind>, std::uint8_t>);
static_assert(Kind::UNIT == Kind{0});
static_assert(Kind::PROPERTY == Kind{1});
static_assert(Kind::BENCH == Kind{2});
static_assert(Kind::CHAOS == Kind{3});
static_assert(Kind::FUZZ == Kind{4});
static_assert(Kind::IMAGE == Kind{5});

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

namespace {

using Blocks = std::list<std::vector<TestCase>>;

// Constant initialized and trivially destroyed, so that an exit function can
// read it after the end of the registry.
constinit bool registry_destroyed = false;

class Registry {
 public:
  Registry() = default;
  Registry(const Registry&) = delete;
  Registry& operator=(const Registry&) = delete;
  Registry(Registry&&) = delete;
  Registry& operator=(Registry&&) = delete;
  ~Registry() { registry_destroyed = true; }

  Blocks& blocks() { return _blocks; }

 private:
  Blocks _blocks = Blocks(1);
};

}  // namespace

Blocks& test_registry() {
  static Registry registry;
  return registry.blocks();
}

bool test_registry_destroyed() { return registry_destroyed; }

}  // namespace detail

namespace {

constexpr std::size_t FIRST_BLOCK_CAPACITY = 64;

void add_larger_block(std::list<std::vector<TestCase>>& blocks) {
  const std::vector<TestCase>& full = blocks.back();
  std::vector<TestCase> larger;
  larger.reserve(std::max(FIRST_BLOCK_CAPACITY, full.size() * 2));
  larger.assign(full.begin(), full.end());
  blocks.push_back(std::move(larger));
}

}  // namespace

bool register_test(const TestCase& test_case) {
  std::list<std::vector<TestCase>>& blocks = detail::test_registry();
  if (blocks.back().size() == blocks.back().capacity()) {
    add_larger_block(blocks);
  }
  blocks.back().push_back(test_case);
  return true;
}

std::span<const TestCase> registered_tests() {
  return detail::test_registry().back();
}

}  // namespace sueve
