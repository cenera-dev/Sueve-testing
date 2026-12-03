#include "sueve/sueve_unit.hpp"

namespace {

class Numbers : public sueve::TestWithParam<int> {};

TEST_P(Numbers, ArePositive) { EXPECT_GT(get_param(), 0); }

INSTANTIATE_TEST_SUITE_P(Small, Numbers, sueve::values(1, 2));

class Plain : public sueve::Test {};

TEST_F(Plain, Passes) { SUCCEED(); }

// COMPILE_ERROR WRONG_PARAM_TYPE: the value list gives no values of
#ifdef WRONG_PARAM_TYPE
INSTANTIATE_TEST_SUITE_P(Texts, Numbers, sueve::values("one"));
#endif

// COMPILE_ERROR COMBINE_FOR_ONE_VALUE: the value list gives no values of
#ifdef COMBINE_FOR_ONE_VALUE
INSTANTIATE_TEST_SUITE_P(Pairs, Numbers,
                         sueve::combine(sueve::values(1), sueve::values(2)));
#endif

// COMPILE_ERROR NOT_PARAM_SUITE: INSTANTIATE_TEST_SUITE_P needs a fixture
#ifdef NOT_PARAM_SUITE
INSTANTIATE_TEST_SUITE_P(Wrong, Plain, sueve::values(1));
#endif

// COMPILE_ERROR TEST_P_WITHOUT_PARAM: TEST_P needs a fixture that derives from
#ifdef TEST_P_WITHOUT_PARAM
TEST_P(Plain, HasNoParameter) {}
#endif

// COMPILE_ERROR TEST_F_WITH_PARAM: a fixture with a parameter needs TEST_P
#ifdef TEST_F_WITH_PARAM
TEST_F(Numbers, HasAParameter) {}
#endif

// COMPILE_ERROR EMPTY_PREFIX: empty instantiation prefix
#ifdef EMPTY_PREFIX
INSTANTIATE_TEST_SUITE_P(, Numbers, sueve::values(1));
#endif

// COMPILE_ERROR EQUAL_PREFIX: redefinition
#ifdef EQUAL_PREFIX
INSTANTIATE_TEST_SUITE_P(Small, Numbers, sueve::values(3));
#endif

// COMPILE_ERROR CONST_PARAM: the parameter type must be an object type
#ifdef CONST_PARAM
class ConstNumbers : public sueve::TestWithParam<const int> {};
#endif

}  // namespace
