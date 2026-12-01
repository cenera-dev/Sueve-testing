#include "report/sueve_report_utf8.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <string>
#include <string_view>

namespace sueve::detail {

namespace {

constexpr std::string_view REPLACEMENT_CHARACTER = "\xEF\xBF\xBD";

struct ByteRange {
  unsigned char low = 0;
  unsigned char high = 0;
};

struct Utf8Form {
  ByteRange first;
  ByteRange second;
  std::size_t size = 0;
};

constexpr ByteRange bytes(unsigned char low, unsigned char high) {
  return {.low = low, .high = high};
}

constexpr ByteRange CONTINUATION = bytes(0x80, 0xBF);

// The second byte excludes the overlong forms, the surrogates and the values
// above U+10FFFF.
constexpr std::array<Utf8Form, 9> UTF8_FORMS = {{
    {.first = bytes(0x00, 0x7F), .second = CONTINUATION, .size = 1},
    {.first = bytes(0xC2, 0xDF), .second = CONTINUATION, .size = 2},
    {.first = bytes(0xE0, 0xE0), .second = bytes(0xA0, 0xBF), .size = 3},
    {.first = bytes(0xE1, 0xEC), .second = CONTINUATION, .size = 3},
    {.first = bytes(0xED, 0xED), .second = bytes(0x80, 0x9F), .size = 3},
    {.first = bytes(0xEE, 0xEF), .second = CONTINUATION, .size = 3},
    {.first = bytes(0xF0, 0xF0), .second = bytes(0x90, 0xBF), .size = 4},
    {.first = bytes(0xF1, 0xF3), .second = CONTINUATION, .size = 4},
    {.first = bytes(0xF4, 0xF4), .second = bytes(0x80, 0x8F), .size = 4},
}};

constexpr Utf8Form NO_FORM = {.first = {}, .second = CONTINUATION, .size = 0};

bool contains(const ByteRange& range, char character) {
  const auto byte = static_cast<unsigned char>(character);
  return range.low <= byte && byte <= range.high;
}

Utf8Form form_of(char first) {
  for (const Utf8Form& form : UTF8_FORMS) {
    if (contains(form.first, first)) {
      return form;
    }
  }
  return NO_FORM;
}

// Counts the first byte too.
std::size_t matching_bytes(std::string_view text, const Utf8Form& form) {
  std::size_t count = 1;
  ByteRange expected = form.second;
  while (count < std::min(form.size, text.size()) &&
         contains(expected, text[count])) {
    expected = CONTINUATION;
    ++count;
  }
  return count;
}

}  // namespace

Utf8Sequence first_utf8_sequence(std::string_view text) {
  const Utf8Form form = form_of(text.front());
  const std::size_t size = matching_bytes(text, form);
  return {.size = size, .valid = size == form.size};
}

std::string valid_utf8(std::string_view text) {
  std::string valid;
  while (!text.empty()) {
    const Utf8Sequence sequence = first_utf8_sequence(text);
    valid +=
        sequence.valid ? text.substr(0, sequence.size) : REPLACEMENT_CHARACTER;
    text.remove_prefix(sequence.size);
  }
  return valid;
}

}  // namespace sueve::detail
