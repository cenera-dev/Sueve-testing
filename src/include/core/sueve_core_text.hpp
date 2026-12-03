#ifndef SUEVE_CORE_TEXT_HPP
#define SUEVE_CORE_TEXT_HPP

#include <cstddef>
#include <string>
#include <string_view>

namespace sueve::detail {

inline std::string full_name(std::string_view suite, std::string_view name) {
  return std::string(suite).append(".").append(name);
}

// A letter or a digit of ASCII, or '_': the same in every filter and shell.
inline bool is_plain(char character) {
  return ('a' <= character && character <= 'z') ||
         ('A' <= character && character <= 'Z') ||
         ('0' <= character && character <= '9') || character == '_';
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
