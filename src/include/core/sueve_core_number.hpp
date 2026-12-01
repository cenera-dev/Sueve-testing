#ifndef SUEVE_CORE_NUMBER_HPP
#define SUEVE_CORE_NUMBER_HPP

#include <charconv>
#include <concepts>
#include <string_view>
#include <system_error>

namespace sueve::detail {

// Each function accepts only a complete text, and changes `number` only when
// it accepts the text.
template <std::integral Number>
bool parse_number(std::string_view text, Number& number) {
  const char* const first = text.data();
  const char* const last = first + text.size();
  Number value{};
  const auto [end, error] = std::from_chars(first, last, value);
  if (text.empty() || error != std::errc{} || end != last) {
    return false;
  }
  number = value;
  return true;
}

// Uses only integers: some standard libraries have no std::from_chars() for
// double, and std::strtod() depends on the locale, the rounding mode and the
// treatment of subnormal numbers. Refuses infinity, NaN and a number that
// becomes infinity, and also a number that is not zero and becomes zero.
bool parse_number(std::string_view text, double& number);

}  // namespace sueve::detail

#endif  // SUEVE_CORE_NUMBER_HPP
