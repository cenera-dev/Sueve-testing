#include <cstdlib>

#include "sueve/sueve_unit.hpp"

// std::_Exit() ends the process in the test, as a crash does. A real crash has
// a different exit code on each platform, and abort() shows a dialog with the
// debug runtime library of MSVC.
TEST(ProcessTest, EndsTheProcess) {
  constexpr int exit_code = 99;
  std::_Exit(exit_code);
}
