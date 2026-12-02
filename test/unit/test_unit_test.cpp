#include <algorithm>
#include <cstdint>
#include <source_location>
#include <span>
#include <string_view>
#include <type_traits>

#include "sueve/sueve_core_registry.hpp"
#include "sueve/sueve_core_test_case.hpp"
#include "sueve/sueve_unit.hpp"
#include "unit/test_unit_expanded_text.hpp"

// windows.h has the macro ERROR too. The tests of this file use these names.
#define ERROR WrongName
#define SUITE WrongSuite
#define FIXTURE RealFixture
#define OTHERFIXTURE RealFixture
#define SUEVE_EXPANDING_TEST(suite, name) TEST(suite, name)

namespace {

using sueve::detail::fixture_id_of;
using sueve::detail::suite_hooks_of;

static_assert(SUEVE_EXPANDED_TEXT(TEST) == "TEST");
static_assert(SUEVE_EXPANDED_TEXT(TEST_F) == "TEST_F");

const sueve::TestCase& registered_test(std::string_view suite,
                                       std::string_view name) {
  static constexpr sueve::TestCase not_found{};
  const std::span<const sueve::TestCase> tests = sueve::registered_tests();
  const auto found =
      std::ranges::find_if(tests, [&](const sueve::TestCase& test_case) {
        return test_case.suite == suite && test_case.name == name;
      });
  return found == tests.end() ? not_found : *found;
}

class PlainFixture : public sueve::Test {};
class RealFixture : public sueve::Test {};

int body_runs = 0;

// Each body checks that its macro registered it on its line.
void run_body_of(std::string_view suite, std::string_view name,
                 std::uint_least32_t line) {
  ++body_runs;
  EXPECT_EQ(registered_test(suite, name).location.line(), line)
      << suite << '.' << name;
}

constexpr std::uint_least32_t TEST_LINE = __LINE__ + 1;
TEST(UnitTestPlain, Short) { run_body_of("UnitTestPlain", "Short", TEST_LINE); }
constexpr std::uint_least32_t SUEVE_TEST_LINE = __LINE__ + 1;
SUEVE_TEST(UnitTestPlain, Long) {
  run_body_of("UnitTestPlain", "Long", SUEVE_TEST_LINE);
}
constexpr std::uint_least32_t TEST_F_LINE = __LINE__ + 1;
TEST_F(PlainFixture, Short) {
  run_body_of("PlainFixture", "Short", TEST_F_LINE);
}
constexpr std::uint_least32_t SUEVE_TEST_F_LINE = __LINE__ + 1;
SUEVE_TEST_F(PlainFixture, Long) {
  run_body_of("PlainFixture", "Long", SUEVE_TEST_F_LINE);
}

struct Registration {
  std::string_view suite;
  std::string_view name;
  std::uint_least32_t line = 0;
  const void* fixture_id = nullptr;
};

void expect_registered(const Registration& expected) {
  const sueve::TestCase& test_case =
      registered_test(expected.suite, expected.name);
  EXPECT_EQ(test_case.name, expected.name);
  EXPECT_EQ(test_case.kind, sueve::Kind::UNIT) << expected.name;
  EXPECT_EQ(test_case.location.line(), expected.line) << expected.name;
  EXPECT_STREQ(test_case.location.file_name(),
               std::source_location::current().file_name());
  EXPECT_NE(test_case.run, nullptr) << expected.name;
  EXPECT_EQ(test_case.suite_hooks.set_up, nullptr) << expected.name;
  EXPECT_EQ(test_case.suite_hooks.tear_down, nullptr) << expected.name;
  EXPECT_EQ(test_case.fixture_id, expected.fixture_id) << expected.name;
}

TEST(UnitTest, EachMacroRegistersItsTest) {
  expect_registered({.suite = "UnitTestPlain",
                     .name = "Short",
                     .line = TEST_LINE,
                     .fixture_id = fixture_id_of<sueve::Test>()});
  expect_registered({.suite = "UnitTestPlain",
                     .name = "Long",
                     .line = SUEVE_TEST_LINE,
                     .fixture_id = fixture_id_of<sueve::Test>()});
  expect_registered({.suite = "PlainFixture",
                     .name = "Short",
                     .line = TEST_F_LINE,
                     .fixture_id = fixture_id_of<PlainFixture>()});
  expect_registered({.suite = "PlainFixture",
                     .name = "Long",
                     .line = SUEVE_TEST_F_LINE,
                     .fixture_id = fixture_id_of<PlainFixture>()});
}

void expect_run_calls_body(std::string_view suite, std::string_view name) {
  const sueve::RunFn run = registered_test(suite, name).run;
  ASSERT_NE(run, nullptr);
  body_runs = 0;
  run();
  EXPECT_EQ(body_runs, 1) << suite << '.' << name;
}

TEST(UnitTest, TheRunFunctionOfEachMacroCallsTheBody) {
  expect_run_calls_body("UnitTestPlain", "Short");
  expect_run_calls_body("UnitTestPlain", "Long");
  expect_run_calls_body("PlainFixture", "Short");
  expect_run_calls_body("PlainFixture", "Long");
}

TEST(UnitTest, EachBaseClassHasItsFixtureId) {
  EXPECT_NE(fixture_id_of<sueve::Test>(), nullptr);
  EXPECT_NE(fixture_id_of<sueve::Test>(), fixture_id_of<PlainFixture>());
  EXPECT_NE(fixture_id_of<PlainFixture>(), fixture_id_of<RealFixture>());
  EXPECT_NE(fixture_id_of<RealFixture>(), fixture_id_of<sueve::Test>());
}

void expect_fixture_of(std::string_view suite, std::string_view name,
                       const void* fixture_id) {
  EXPECT_EQ(registered_test(suite, name).fixture_id, fixture_id)
      << suite << '.' << name;
}

TEST(SUITE, ERROR) {
  expect_fixture_of("SUITE", "ERROR", fixture_id_of<sueve::Test>());
}
SUEVE_TEST(SUITE, SUITE) {
  expect_fixture_of("SUITE", "SUITE", fixture_id_of<sueve::Test>());
}
TEST_F(FIXTURE, ERROR) {
  expect_fixture_of("FIXTURE", "ERROR", fixture_id_of<RealFixture>());
}
SUEVE_TEST_F(OTHERFIXTURE, ERROR) {
  expect_fixture_of("OTHERFIXTURE", "ERROR", fixture_id_of<RealFixture>());
}

static_assert(std::is_base_of_v<sueve::Test, SUITE_ERROR_SueveTest>);
static_assert(std::is_base_of_v<sueve::Test, SUITE_SUITE_SueveTest>);
static_assert(std::is_base_of_v<RealFixture, FIXTURE_ERROR_SueveTest>);
static_assert(std::is_base_of_v<RealFixture, OTHERFIXTURE_ERROR_SueveTest>);

TEST(UnitTest, ANameThatIsAMacroStaysAsWritten) {
  EXPECT_EQ(registered_test("SUITE", "ERROR").fixture_id,
            fixture_id_of<sueve::Test>());
  EXPECT_EQ(registered_test("SUITE", "SUITE").fixture_id,
            fixture_id_of<sueve::Test>());
  EXPECT_EQ(registered_test("FIXTURE", "ERROR").fixture_id,
            fixture_id_of<RealFixture>());
  EXPECT_EQ(registered_test("OTHERFIXTURE", "ERROR").fixture_id,
            fixture_id_of<RealFixture>());
}

TEST(UnitTest, OnlyOneMoreMacroExpandsAName) {
  constexpr std::string_view written =
      SUEVE_EXPANDED_TEXT(TEST(UnitTest, SUITE));
  EXPECT_TRUE(written.find("UnitTest_SUITE_SueveTest") != written.npos);
  EXPECT_TRUE(written.find("WrongSuite") == written.npos);
  constexpr std::string_view expanded =
      SUEVE_EXPANDED_TEXT(SUEVE_EXPANDING_TEST(UnitTest, SUITE));
  EXPECT_TRUE(expanded.find("UnitTest_WrongSuite_SueveTest") != expanded.npos);
}

TEST(UnitTest, TheGeneratedMembersHaveTheirDocumentedNames) {
  constexpr std::string_view written = SUEVE_EXPANDED_TEXT(TEST(Suite, Name));
  EXPECT_NE(written.find(" sueve_detail_run_case()"), written.npos);
  EXPECT_NE(written.find(" sueve_detail_body()"), written.npos);
  EXPECT_NE(written.find(" _sueve_detail_registered "), written.npos);
}

using ConstAlias = const PlainFixture;
using VolatileAlias = volatile PlainFixture;

TEST_F(ConstAlias, Registers) {
  expect_fixture_of("ConstAlias", "Registers", fixture_id_of<PlainFixture>());
}
TEST_F(VolatileAlias, Registers) {
  expect_fixture_of("VolatileAlias", "Registers",
                    fixture_id_of<PlainFixture>());
}

TEST(UnitTest, AQualifiedAliasHasTheFixtureIdOfTheFixture) {
  const void* const expected = fixture_id_of<PlainFixture>();
  EXPECT_EQ(fixture_id_of<const volatile PlainFixture>(), expected);
  EXPECT_EQ(registered_test("ConstAlias", "Registers").fixture_id, expected);
  EXPECT_EQ(registered_test("VolatileAlias", "Registers").fixture_id, expected);
}

struct HookCalls {
  int set_up = 0;
  int tear_down = 0;
};

class PublicHooks : public sueve::Test {
 public:
  static void set_up_test_suite() { ++_calls.set_up; }
  static void tear_down_test_suite() { ++_calls.tear_down; }
  static HookCalls& calls() { return _calls; }

 private:
  static inline HookCalls _calls;
};

class ProtectedHooks : public sueve::Test {
 public:
  static HookCalls& calls() { return _calls; }

 protected:
  static void set_up_test_suite() { ++_calls.set_up; }
  static void tear_down_test_suite() { ++_calls.tear_down; }

 private:
  static inline HookCalls _calls;
};

class InheritedHooks : public ProtectedHooks {};

TEST_F(PublicHooks, SetUpRanBefore) {
  EXPECT_EQ(calls().set_up, calls().tear_down + 1);
}
TEST_F(ProtectedHooks, SetUpRanBefore) {
  EXPECT_EQ(calls().set_up, calls().tear_down + 1);
}

void expect_hooks_count(const sueve::SuiteHooks& hooks, HookCalls& calls) {
  ASSERT_NE(hooks.set_up, nullptr);
  ASSERT_NE(hooks.tear_down, nullptr);
  const HookCalls before = calls;
  hooks.set_up();
  EXPECT_EQ(calls.set_up, before.set_up + 1);
  EXPECT_EQ(calls.tear_down, before.tear_down);
  hooks.tear_down();
  EXPECT_EQ(calls.set_up, before.set_up + 1);
  EXPECT_EQ(calls.tear_down, before.tear_down + 1);
  calls = before;
}

TEST(UnitTest, TheHooksOfAFixtureAreFound) {
  expect_hooks_count(suite_hooks_of<PublicHooks>(), PublicHooks::calls());
  expect_hooks_count(suite_hooks_of<ProtectedHooks>(), ProtectedHooks::calls());
  expect_hooks_count(suite_hooks_of<InheritedHooks>(), ProtectedHooks::calls());
}

TEST(UnitTest, TheHooksOfAFixtureAreRegistered) {
  expect_hooks_count(
      registered_test("ProtectedHooks", "SetUpRanBefore").suite_hooks,
      ProtectedHooks::calls());
}

TEST(UnitTest, AQualifiedAliasHasTheHooksOfTheFixture) {
  expect_hooks_count(suite_hooks_of<const ProtectedHooks>(),
                     ProtectedHooks::calls());
  expect_hooks_count(suite_hooks_of<volatile ProtectedHooks>(),
                     ProtectedHooks::calls());
}

class OnlySetUpHook : public sueve::Test {
 public:
  static void set_up_test_suite() {}
};

class OnlyTearDownHook : public sueve::Test {
 public:
  static void tear_down_test_suite() {}
};

TEST(UnitTest, AMissingHookIsNull) {
  EXPECT_NE(suite_hooks_of<OnlySetUpHook>().set_up, nullptr);
  EXPECT_EQ(suite_hooks_of<OnlySetUpHook>().tear_down, nullptr);
  EXPECT_EQ(suite_hooks_of<OnlyTearDownHook>().set_up, nullptr);
  EXPECT_NE(suite_hooks_of<OnlyTearDownHook>().tear_down, nullptr);
  EXPECT_EQ(suite_hooks_of<sueve::Test>().set_up, nullptr);
  EXPECT_EQ(suite_hooks_of<sueve::Test>().tear_down, nullptr);
}

class VirtualNames : public sueve::Test {
 public:
  virtual sueve::SuiteHooks hooks() { return {}; }
  virtual sueve::HookFn set_up_hook() { return nullptr; }
  virtual sueve::HookFn tear_down_hook() { return nullptr; }
};

TEST_F(VirtualNames, AreNotHooks) {
  EXPECT_EQ(suite_hooks_of<VirtualNames>().set_up, nullptr);
  EXPECT_EQ(suite_hooks_of<VirtualNames>().tear_down, nullptr);
  EXPECT_EQ(set_up_hook(), nullptr);
}

constexpr int MEMBER = 3;
constexpr int OUTER = 2;

int body() { return OUTER; }
int run_case() { return OUTER; }
int outer_set_up_calls = 0;
void set_up() { ++outer_set_up_calls; }

TEST(UnitTest, ABodyUsesOuterNames) {
  EXPECT_EQ(body(), OUTER);
  EXPECT_EQ(run_case(), OUTER);
}

TEST(UnitTest, AQualifiedCallFindsTheOuterSetUp) {
  set_up();
  EXPECT_EQ(outer_set_up_calls, 0);
  ::set_up();
  EXPECT_EQ(outer_set_up_calls, 1);
  outer_set_up_calls = 0;
}

class MemberNames_AreUsed_SueveTest;

class MemberNames : public sueve::Test {
 protected:
  static int body() { return MEMBER; }
  static int run_case() { return MEMBER; }

 private:
  friend class MemberNames_AreUsed_SueveTest;

  static inline int _registered = MEMBER;
};

TEST_F(MemberNames, AreUsed) {
  EXPECT_EQ(body(), MEMBER);
  EXPECT_EQ(run_case(), MEMBER);
  EXPECT_EQ(_registered, MEMBER);
}

class FreshFixture : public sueve::Test {
 protected:
  int next() { return ++_count; }

 private:
  int _count = 0;
};

TEST_F(FreshFixture, HasItsOwnState) { EXPECT_EQ(next(), 1); }
TEST_F(FreshFixture, SharesNoState) { EXPECT_EQ(next(), 1); }

class StepsFixture : public sueve::Test {
 protected:
  void set_up() override { _ready = true; }
  bool ready() const { return _ready; }

 private:
  bool _ready = false;
};

TEST_F(StepsFixture, RunTestCallsSetUp) { EXPECT_TRUE(ready()); }

}  // namespace
