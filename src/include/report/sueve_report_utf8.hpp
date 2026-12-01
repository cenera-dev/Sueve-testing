#ifndef SUEVE_REPORT_UTF8_HPP
#define SUEVE_REPORT_UTF8_HPP

#include <cstddef>
#include <string>
#include <string_view>

namespace sueve::detail {

struct Utf8Sequence {
  std::size_t size = 0;
  bool valid = false;
};

// An invalid sequence has the bytes that could start a character, and one byte
// as a minimum. The text must not be empty.
[[nodiscard]] Utf8Sequence first_utf8_sequence(std::string_view text);

// Each invalid sequence becomes U+FFFD.
[[nodiscard]] std::string valid_utf8(std::string_view text);

}  // namespace sueve::detail

#endif  // SUEVE_REPORT_UTF8_HPP
