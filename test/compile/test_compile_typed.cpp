#include "sueve/sueve_unit.hpp"

namespace {

template <typename T>
class Sizes : public sueve::Test {};

TYPED_TEST_SUITE(Sizes, sueve::Types<int, double>);

TYPED_TEST(Sizes, ArePositive) { EXPECT_GT(sizeof(TypeParam), 0U); }

template <typename T>
class Unlisted : public sueve::Test {};

template <typename T>
class NotATest {};

class Plain : public sueve::Test {};

// COMPILE_ERROR TYPED_TEST_WITHOUT_SUITE: Unlisted_SueveTypes
#ifdef TYPED_TEST_WITHOUT_SUITE
TYPED_TEST(Unlisted, HasNoTypes) {}
#endif

// COMPILE_ERROR EMPTY_TYPE_LIST: TYPED_TEST_SUITE needs at least one type
#ifdef EMPTY_TYPE_LIST
TYPED_TEST_SUITE(Unlisted, sueve::Types<>);
#endif

// COMPILE_ERROR NOT_A_TYPE_LIST: TYPED_TEST_SUITE needs a list of types
#ifdef NOT_A_TYPE_LIST
TYPED_TEST_SUITE(Unlisted, int);
#endif

// COMPILE_ERROR FIXTURE_NOT_A_TEST: TYPED_TEST needs a fixture template that
#ifdef FIXTURE_NOT_A_TEST
TYPED_TEST_SUITE(NotATest, sueve::Types<int>);
TYPED_TEST(NotATest, IsNotATest) {}
#endif

// COMPILE_ERROR EMPTY_TYPED_TEST_NAME: empty test name
#ifdef EMPTY_TYPED_TEST_NAME
TYPED_TEST(Sizes, ) {}
#endif

// COMPILE_ERROR EQUAL_TYPED_TEST_NAME: redefinition
#ifdef EQUAL_TYPED_TEST_NAME
TYPED_TEST(Sizes, ArePositive) {}
#endif

// COMPILE_ERROR TYPED_TEST_SUITE_TWICE: Sizes_SueveTypes || alias redefinition
#ifdef TYPED_TEST_SUITE_TWICE
TYPED_TEST_SUITE(Sizes, sueve::Types<char>);
#endif

// COMPILE_ERROR TYPED_TEST_WITH_PLAIN_FIXTURE: a class template
#ifdef TYPED_TEST_WITH_PLAIN_FIXTURE
TYPED_TEST_SUITE(Plain, sueve::Types<int>);
TYPED_TEST(Plain, IsNotATemplate) {}
#endif

}  // namespace
