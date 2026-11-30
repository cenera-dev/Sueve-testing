#ifndef SUEVE_REPORT_JSON_TEXT_HPP
#define SUEVE_REPORT_JSON_TEXT_HPP

#include <array>
#include <charconv>
#include <concepts>
#include <cstddef>
#include <string>
#include <string_view>
#include <utility>

namespace sueve::detail {

template <typename T>
concept json_number =
    std::same_as<T, double> || (std::integral<T> && !std::same_as<T, bool>);

template <json_number T>
[[nodiscard]] std::string number_text(T value) {
  constexpr std::size_t buffer_size = 32;
  std::array<char, buffer_size> buffer{};
  const std::to_chars_result result =
      std::to_chars(buffer.data(), buffer.data() + buffer.size(), value);
  return {buffer.data(), result.ptr};
}

// Writes the separators, but does not check the structure: the caller closes
// what it opens, and gives a key to each member of an object.
class JsonText {
 public:
  void begin_object() { open('{'); }
  void end_object() { close('}'); }
  void begin_array() { open('['); }
  void end_array() { close(']'); }

  JsonText& key(std::string_view name);

  void string(std::string_view text);
  void number(double value);
  void boolean(bool value) { literal(value ? "true" : "false"); }
  void null() { literal("null"); }

  template <std::integral T>
    requires json_number<T>
  void integer(T value) {
    literal(number_text(value));
  }

  [[nodiscard]] std::string take() && { return std::move(_text); }

 private:
  void open(char bracket);
  void close(char bracket);
  void literal(std::string_view text);
  void separate();
  void append_quoted(std::string_view text);
  void append_character(std::string_view sequence);
  void append_escape(char character);

  std::string _text;
  bool _needs_comma = false;
};

}  // namespace sueve::detail

#endif  // SUEVE_REPORT_JSON_TEXT_HPP
