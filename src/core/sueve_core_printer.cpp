#include "sueve/sueve_core_printer.hpp"

#include <cstddef>
#include <cstdint>
#include <format>
#include <ostream>
#include <span>
#include <string>
#include <string_view>

namespace sueve::detail {

namespace {

constexpr std::size_t ADDRESS_HEX_WIDTH = 2 * sizeof(std::uintptr_t);
constexpr std::size_t BYTE_HEX_WIDTH = 2;
constexpr char32_t FIRST_PRINTABLE = U' ';
constexpr char32_t LAST_PRINTABLE = U'~';

std::string to_hex(std::uintmax_t value, std::size_t min_width) {
  return std::format("{:0{}X}", value, min_width);
}

std::string_view named_escape(char32_t code) {
  switch (code) {
    case U'\a':
      return "\\a";
    case U'\b':
      return "\\b";
    case U'\f':
      return "\\f";
    case U'\n':
      return "\\n";
    case U'\r':
      return "\\r";
    case U'\t':
      return "\\t";
    case U'\v':
      return "\\v";
    case U'\\':
      return "\\\\";
    default:
      return {};
  }
}

bool is_printable(char32_t code) {
  return code >= FIRST_PRINTABLE && code <= LAST_PRINTABLE;
}

bool is_hex_digit(char32_t code) {
  return (code >= U'0' && code <= U'9') || (code >= U'a' && code <= U'f') ||
         (code >= U'A' && code <= U'F');
}

bool needs_hex_escape(char32_t code, char quote) {
  return named_escape(code).empty() && code != static_cast<char32_t>(quote) &&
         !is_printable(code);
}

void print_escaped(std::ostream& os, char32_t code, char quote) {
  const std::string_view escape = named_escape(code);
  if (!escape.empty()) {
    os << escape;
  } else if (code == static_cast<char32_t>(quote)) {
    os << '\\' << quote;
  } else if (is_printable(code)) {
    os << static_cast<char>(code);
  } else {
    os << "\\x" << to_hex(code, BYTE_HEX_WIDTH);
  }
}

}  // namespace

void call_printer(std::ostream& os, ErasedPrinter print, const void* address) {
  print(os, address);
}

void print_character_code(std::ostream& os, char32_t code, std::int64_t value) {
  os << '\'';
  print_escaped(os, code, '\'');
  os << "' (" << std::to_string(value) << ')';
}

void print_string(std::ostream& os, std::string_view text) {
  os << '"';
  bool after_hex_escape = false;
  for (const char c : text) {
    const char32_t code = static_cast<unsigned char>(c);
    // C reads every hex digit after \x as part of the escape.
    if (after_hex_escape && is_hex_digit(code)) {
      os << "\"\"";
    }
    print_escaped(os, code, '"');
    after_hex_escape = needs_hex_escape(code, '"');
  }
  os << '"';
}

void print_address(std::ostream& os, std::uintptr_t address) {
  if (address == 0) {
    os << "(nullptr)";
  } else {
    os << "0x" << to_hex(address, ADDRESS_HEX_WIDTH);
  }
}

void print_object_bytes(std::ostream& os, std::span<const std::byte> bytes) {
  os << '<' << bytes.size() << "-byte object";
  for (const std::byte b : bytes) {
    os << ' ' << to_hex(std::to_integer<unsigned>(b), BYTE_HEX_WIDTH);
  }
  os << '>';
}

}  // namespace sueve::detail
