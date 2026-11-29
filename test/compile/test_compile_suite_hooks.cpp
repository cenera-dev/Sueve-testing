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

// COMPILE_ERROR NOT_DERIVED: C2672 || constraints not satisfied
#ifdef NOT_DERIVED
class PlainFixture {};
#else
class PlainFixture : public sueve::Test {};
#endif

TEST_F(PlainFixture, DerivesFromTest) { SUCCEED(); }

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
