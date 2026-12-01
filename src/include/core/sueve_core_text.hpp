#ifndef SUEVE_CORE_TEXT_HPP
#define SUEVE_CORE_TEXT_HPP

#include <cstddef>
#include <string>
#include <string_view>

namespace sueve::detail {

inline std::string full_name(std::string_view suite, std::string_view name) {
  return std::string(suite).append(".").append(name);
}

inline std::string_view trim_blanks(std::string_view text) {
  constexpr std::string_view blank_characters = " \t\r\n";
  const std::size_t first = text.find_first_not_of(blank_characters);
  if (first == std::string_view::npos) {
    return {};
  }
  const std::size_t last = text.find_last_not_of(blank_characters);
  return text.substr(first, last - first + 1);
}

}  // namespace sueve::detail

#endif  // SUEVE_CORE_TEXT_HPP
