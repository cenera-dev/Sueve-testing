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

}  // namespace
