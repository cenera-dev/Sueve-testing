#include "report/sueve_report_json_text.hpp"

#include <string>
#include <string_view>

#include "report/sueve_report_utf8.hpp"

namespace sueve::detail {

namespace {

constexpr std::string_view HEX_DIGITS = "0123456789abcdef";
constexpr unsigned HEX_BASE = 16;
constexpr unsigned char FIRST_PRINTABLE = 0x20;

bool is_control(char character) {
  return static_cast<unsigned char>(character) < FIRST_PRINTABLE;
}

// Only the texts of infinity and NaN do not end with a digit.
bool is_json_number(std::string_view text) {
  return '0' <= text.back() && text.back() <= '9';
}

}  // namespace

JsonText& JsonText::key(std::string_view name) {
  separate();
  append_quoted(name);
  _text += ':';
  _needs_comma = false;
  return *this;
}

void JsonText::string(std::string_view text) {
  separate();
  append_quoted(text);
}

void JsonText::number(double value) {
  const std::string text = number_text(value);
  if (is_json_number(text)) {
    literal(text);
  } else {
    null();
  }
}

void JsonText::open(char bracket) {
  separate();
  _text += bracket;
  _needs_comma = false;
}

void JsonText::close(char bracket) {
  _text += bracket;
  _needs_comma = true;
}

void JsonText::literal(std::string_view text) {
  separate();
  _text += text;
}

void JsonText::separate() {
  if (_needs_comma) {
    _text += ',';
  }
  _needs_comma = true;
}

void JsonText::append_quoted(std::string_view text) {
  _text += '"';
  for (const char character : valid_utf8(text)) {
    append_character(character);
  }
  _text += '"';
}

void JsonText::append_character(char character) {
  if (is_control(character)) {
    append_escape(character);
    return;
  }
  if (character == '"' || character == '\\') {
    _text += '\\';
  }
  _text += character;
}

void JsonText::append_escape(char character) {
  const auto code = static_cast<unsigned char>(character);
  _text += "\\u00";
  _text += HEX_DIGITS[code / HEX_BASE];
  _text += HEX_DIGITS[code % HEX_BASE];
}

}  // namespace sueve::detail
