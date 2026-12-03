#include "sueve/sueve_unit.hpp"

namespace {

// COMPILE_ERROR PRIVATE_HOOK: set_up_test_suite() must be one static void
class HookFixture : public sueve::Test {
#ifdef PRIVATE_HOOK
 private:
#else
 protected:
#endif
  static void set_up_test_suite() {}
};

TEST_F(HookFixture, UsesTheHook) { SUCCEED(); }

// COMPILE_ERROR PRIVATE_TEAR_DOWN: tear_down_test_suite() must be one static
class TearDownFixture : public sueve::Test {
#ifdef PRIVATE_TEAR_DOWN
 private:
#else
 protected:
#endif
  static void tear_down_test_suite() {}
};

TEST_F(TearDownFixture, UsesTheHook) { SUCCEED(); }

// COMPILE_ERROR PRIVATE_IN_BASE: set_up_test_suite() must be one static void
class HookBase : public sueve::Test {
#ifdef PRIVATE_IN_BASE
 private:
#else
 protected:
#endif
  static void set_up_test_suite() {}
};

// COMPILE_ERROR PRIVATE_IN_BASE_DOWN: tear_down_test_suite() must be one static
class TearDownBase : public sueve::Test {
#ifdef PRIVATE_IN_BASE_DOWN
 private:
#else
 protected:
#endif
  static void tear_down_test_suite() {}
};

class TearDownDerivedFixture : public TearDownBase {};

TEST_F(TearDownDerivedFixture, UsesTheHookOfTheBase) { SUCCEED(); }

class DerivedFixture : public HookBase {};

TEST_F(DerivedFixture, UsesTheHookOfTheBase) { SUCCEED(); }

// COMPILE_ERROR OVERLOADED: set_up_test_suite() must be one static void
// COMPILE_ERROR NOT_STATIC: set_up_test_suite() must be one static void
// COMPILE_ERROR WITH_PARAMETER: set_up_test_suite() must be one static void
// COMPILE_ERROR WITH_RESULT: set_up_test_suite() must be one static void
// COMPILE_ERROR DATA_MEMBER: set_up_test_suite() must be one static void
class WrongSetUpFixture : public sueve::Test {
 protected:
#ifdef OVERLOADED
  static void set_up_test_suite() {}
  static void set_up_test_suite(int /*count*/) {}
#endif
#ifdef NOT_STATIC
  void set_up_test_suite() {}
#endif
#ifdef WITH_PARAMETER
  static void set_up_test_suite(int /*count*/) {}
#endif
#ifdef WITH_RESULT
  static int set_up_test_suite() { return 0; }
#endif
#ifdef DATA_MEMBER
  int set_up_test_suite = 0;
#endif
};

TEST_F(WrongSetUpFixture, HasNoHook) { SUCCEED(); }

// COMPILE_ERROR OVERLOADED_DOWN: tear_down_test_suite() must be one static
// COMPILE_ERROR NOT_STATIC_DOWN: tear_down_test_suite() must be one static
// COMPILE_ERROR WITH_PARAMETER_DOWN: tear_down_test_suite() must be one static
// COMPILE_ERROR WITH_RESULT_DOWN: tear_down_test_suite() must be one static
// COMPILE_ERROR DATA_MEMBER_DOWN: tear_down_test_suite() must be one static
class WrongTearDownFixture : public sueve::Test {
 protected:
#ifdef OVERLOADED_DOWN
  static void tear_down_test_suite() {}
  static void tear_down_test_suite(int /*count*/) {}
#endif
#ifdef NOT_STATIC_DOWN
  void tear_down_test_suite() {}
#endif
#ifdef WITH_PARAMETER_DOWN
  static void tear_down_test_suite(int /*count*/) {}
#endif
#ifdef WITH_RESULT_DOWN
  static int tear_down_test_suite() { return 0; }
#endif
#ifdef DATA_MEMBER_DOWN
  int tear_down_test_suite = 0;
#endif
};

TEST_F(WrongTearDownFixture, HasNoHook) { SUCCEED(); }

// COMPILE_ERROR NOT_DERIVED: C2672 || constraints not || 'suite_hooks_of'
#ifdef NOT_DERIVED
class PlainFixture {};
#else
class PlainFixture : public sueve::Test {};
#endif

TEST_F(PlainFixture, DerivesFromTest) { SUCCEED(); }

// COMPILE_ERROR PRIVATE_MEMBER: private member || is private within
class MemberFixture : public sueve::Test {
#ifdef PRIVATE_MEMBER
 private:
#else
 protected:
#endif
  static int run_case() { return 1; }
};

TEST_F(MemberFixture, UsesTheMember) { EXPECT_EQ(run_case(), 1); }

template <typename Key, typename Value>
class PairFixture : public sueve::Test {};

// COMPILE_ERROR COMMA: C4002 || arguments, but takes just || too many arguments
#ifdef COMMA
#define PAIR PairFixture<int, int>
#else
using IntPair = PairFixture<int, int>;
#define PAIR IntPair
#endif

TEST_F(PAIR, HasACommaInItsType) { SUCCEED(); }

// COMPILE_ERROR EMPTY_SUITE: empty suite name
#ifdef EMPTY_SUITE
TEST(, Name) { SUCCEED(); }
#endif

// COMPILE_ERROR EMPTY_NAME: empty test name
#ifdef EMPTY_NAME
TEST(Suite, ) { SUCCEED(); }
#endif

// COMPILE_ERROR EMPTY_SUITE_F: empty suite name
#ifdef EMPTY_SUITE_F
TEST_F(, Name) { SUCCEED(); }
#endif

// COMPILE_ERROR EMPTY_NAME_F: empty test name
#ifdef EMPTY_NAME_F
TEST_F(PlainFixture, ) { SUCCEED(); }
#endif

// COMPILE_ERROR SUEVE_EMPTY_SUITE: empty suite name
#ifdef SUEVE_EMPTY_SUITE
SUEVE_TEST(, Name) { SUCCEED(); }
#endif

// COMPILE_ERROR SUEVE_EMPTY_NAME: empty test name
#ifdef SUEVE_EMPTY_NAME
SUEVE_TEST(Suite, ) { SUCCEED(); }
#endif

// COMPILE_ERROR SUEVE_EMPTY_SUITE_F: empty suite name
#ifdef SUEVE_EMPTY_SUITE_F
SUEVE_TEST_F(, Name) { SUCCEED(); }
#endif

// COMPILE_ERROR SUEVE_EMPTY_NAME_F: empty test name
#ifdef SUEVE_EMPTY_NAME_F
SUEVE_TEST_F(PlainFixture, ) { SUCCEED(); }
#endif

}  // namespace
