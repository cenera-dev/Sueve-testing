#include <concepts>
#include <string>
#include <type_traits>
#include <utility>

#include "sueve/sueve_property.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

#ifdef SUEVE_TEST_IS_PERMISSIVE
struct Name {};

struct BaseWithName {
  struct Name {
    int first = 0;
    int second = 0;
  };
};

template <typename Base>
struct NameFinder : Base {
  static constexpr bool FINDS_THE_BASE = sizeof(Name) == 2 * sizeof(int);
};

static_assert(NameFinder<BaseWithName>::FINDS_THE_BASE,
              "/permissive is not active");
#endif

template <typename Fixture>
constexpr bool hooks_are_found() {
  constexpr sueve::SuiteHooks hooks = sueve::detail::suite_hooks_of<Fixture>();
  return hooks.set_up == &Fixture::set_up_test_suite &&
         hooks.tear_down == &Fixture::tear_down_test_suite;
}

class Fixture : public sueve::Test {};

class WithFixtureBase : public Fixture {
 public:
  static void set_up_test_suite() {}
  static void tear_down_test_suite() {}
};

TEST_F(WithFixtureBase, UsesTheHooks) { SUCCEED(); }
static_assert(hooks_are_found<WithFixtureBase>(), "a base named Fixture");

class WithFixtureMember : public sueve::Test {
 public:
  using Fixture = sueve::Test;
  static void set_up_test_suite() {}
  static void tear_down_test_suite() {}
};

TEST_F(WithFixtureMember, UsesTheHooks) { SUCCEED(); }
static_assert(hooks_are_found<WithFixtureMember>(), "a member named Fixture");

class WithProbeMembers : public sueve::Test {
 public:
  template <typename T>
  static constexpr bool names_set_up_hook() {
    return false;
  }
  template <typename T>
  static constexpr bool names_tear_down_hook() {
    return false;
  }
  static void set_up_test_suite() {}
  static void tear_down_test_suite() {}
};

TEST_F(WithProbeMembers, UsesTheHooks) { SUCCEED(); }
static_assert(hooks_are_found<WithProbeMembers>(), "members named names_*");

class WithSuiteHooksMember : public sueve::Test {
 public:
  struct SuiteHooks {};
  static void set_up_test_suite() {}
  static void tear_down_test_suite() {}
};

using FinderOfSuiteHooksMember =
    sueve::detail::SuiteHookFinder<WithSuiteHooksMember>;
static_assert(
    std::same_as<decltype(FinderOfSuiteHooksMember::sueve_detail_hooks()),
                 sueve::SuiteHooks>,
    "a member named SuiteHooks");
TEST_F(WithSuiteHooksMember, UsesTheHooks) { SUCCEED(); }
static_assert(hooks_are_found<WithSuiteHooksMember>(),
              "the hooks with a member named SuiteHooks");

constexpr auto OTHER_HOOK = [] {};

// Converts to another hook, so a wrong lookup compiles and gives that hook.
class WithHookFnMember : public sueve::Test {
 public:
  class HookFn : public std::remove_const_t<decltype(OTHER_HOOK)> {
   public:
    constexpr explicit(false) HookFn(sueve::HookFn /*hook*/) {}
  };
  static void set_up_test_suite() {}
  static void tear_down_test_suite() {}
};

TEST_F(WithHookFnMember, UsesTheHooks) { SUCCEED(); }
static_assert(hooks_are_found<WithHookFnMember>(), "a member named HookFn");

class WithUnrelatedHookFn : public sueve::Test {
 public:
  struct HookFn {};
  static void set_up_test_suite() {}
  static void tear_down_test_suite() {}
};

TEST_F(WithUnrelatedHookFn, UsesTheHooks) { SUCCEED(); }
static_assert(hooks_are_found<WithUnrelatedHookFn>(),
              "an unrelated member named HookFn");

template <typename T>
class TypedWithDetailNames : public sueve::Test {
 protected:
  struct PlainTestCase {};
  struct TypedFixture {};
  T value() const { return T{}; }
};

TYPED_TEST_SUITE(TypedWithDetailNames, sueve::Types<int, double>);

TYPED_TEST(TypedWithDetailNames, ReadsTheFixture) {
  EXPECT_EQ(this->value(), TypeParam{});
}

PROPERTY(Permissive, APropertyWithParameters, const std::pair<int, bool>& pair,
         const std::string& text) {
  ASSUME(pair.second);
  EXPECT_EQ(text.size() - text.size(), 0U);
}

}  // namespace
