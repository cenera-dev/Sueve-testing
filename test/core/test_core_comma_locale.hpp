#ifndef TEST_CORE_COMMA_LOCALE_HPP
#define TEST_CORE_COMMA_LOCALE_HPP

#include <locale>

namespace sueve_test {

// The classic locale with a decimal comma and a dot between groups of three.
std::locale comma_numbers_locale();

}  // namespace sueve_test

#endif  // TEST_CORE_COMMA_LOCALE_HPP
