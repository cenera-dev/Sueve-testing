#include "core/sueve_core_config.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

#ifdef SUEVE_HAS_EXCEPTIONS
constexpr bool HAS_EXCEPTIONS = true;
#else
constexpr bool HAS_EXCEPTIONS = false;
#endif

TEST(ConfigTest, MacroFollowsTheExceptionsOption) {
  EXPECT_EQ(HAS_EXCEPTIONS, SUEVE_TEST_EXPECTS_EXCEPTIONS != 0);
}

}  // namespace
