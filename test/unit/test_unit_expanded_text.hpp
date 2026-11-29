#ifndef TEST_UNIT_EXPANDED_TEXT_HPP
#define TEST_UNIT_EXPANDED_TEXT_HPP

#include <string_view>

#define SUEVE_TEXT_OF(...) #__VA_ARGS__
#define SUEVE_EXPANDED_TEXT(...) std::string_view(SUEVE_TEXT_OF(__VA_ARGS__))

#endif  // TEST_UNIT_EXPANDED_TEXT_HPP
