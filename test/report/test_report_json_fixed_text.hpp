#ifndef TEST_REPORT_JSON_FIXED_TEXT_HPP
#define TEST_REPORT_JSON_FIXED_TEXT_HPP

#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

namespace sueve_test {

// The texts of the tests are written with single quotes.
inline std::string with_double_quotes(std::string text) {
  std::ranges::replace(text, '\'', '"');
  return text;
}

// A copy without a byte after the text, so a tool can find a read past the end.
class ExactText {
 public:
  explicit ExactText(std::string_view text) : _bytes(text.begin(), text.end()) {
    _bytes.shrink_to_fit();
  }

  [[nodiscard]] std::string_view view() const {
    return {_bytes.data(), _bytes.size()};
  }

 private:
  std::vector<char> _bytes;
};

}  // namespace sueve_test

#endif  // TEST_REPORT_JSON_FIXED_TEXT_HPP
