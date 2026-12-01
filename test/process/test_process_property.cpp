#include <cstdint>
#include <string>

#include "sueve/sueve_property.hpp"

namespace outer {

namespace {

PROPERTY(ProcessFails, StaysSmall, int value, const std::string&) {
  EXPECT_LT(value, 1000);
}

// The name has bytes that are not ASCII.
PROPERTY(ProcessFails, Größe, std::uint64_t value) { EXPECT_LT(value, 1000U); }

}  // namespace

}  // namespace outer

PROPERTY(ProcessPasses, SomeCasesAreDiscarded, std::uint8_t value) {
  ASSUME(value % 2 == 0);
  EXPECT_LT(value, 255);
}

PROPERTY(ProcessGivesUp, AllCasesAreDiscarded, bool) { ASSUME(false); }
