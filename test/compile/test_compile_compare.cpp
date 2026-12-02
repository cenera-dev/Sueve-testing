#include <cstddef>
#include <cstdint>
#include <ostream>

#include "sueve/sueve_unit.hpp"

// C linkage, because clang-tidy permits arrays only there.
extern "C" {
extern const int FIRST_NUMBERS[2];
extern const int SECOND_NUMBERS[2];
}

namespace {

// COMPILE_ERROR NULL_POINTER: C2446 || between pointer and integer
TEST(CompileCompare, NullPointer) {
  const int* const pointer = nullptr;
#ifdef NULL_POINTER
  EXPECT_EQ(pointer, NULL);
#else
  EXPECT_EQ(pointer, nullptr);
#endif
}

struct IsNumber {
  int number;

  bool matches(int value) const { return value == number; }
  void describe(std::ostream& os) const { os << "is " << number; }
};

// COMPILE_ERROR WRONG_MATCHER: C2672 || not satisfied || no matching function
TEST(CompileCompare, WrongMatcher) {
#ifdef WRONG_MATCHER
  EXPECT_THAT(nullptr, IsNumber{1});
#else
  EXPECT_THAT(1, IsNumber{1});
#endif
}

// COMPILE_ERROR TWO_ARRAYS: two arrays that are not char arrays
TEST(CompileCompare, TwoArrays) {
#ifdef TWO_ARRAYS
  EXPECT_EQ(FIRST_NUMBERS, SECOND_NUMBERS);
#else
  EXPECT_EQ(FIRST_NUMBERS, &SECOND_NUMBERS[0]);
#endif
}

// COMPILE_ERROR NO_CONVERSION: C2440 || cannot convert || cannot initialize
struct NoConversion {
  enum class Result : std::uint8_t { EQUAL, DIFFERENT };

#ifdef NO_CONVERSION
  Result operator==(const NoConversion& /*other*/) const {
    return Result::EQUAL;
  }
#else
  bool operator==(const NoConversion& /*other*/) const { return true; }
#endif
};

TEST(CompileCompare, NoConversion) {
  EXPECT_EQ(NoConversion{}, NoConversion{});
}

}  // namespace
