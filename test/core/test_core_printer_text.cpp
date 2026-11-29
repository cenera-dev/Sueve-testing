#include <array>
#include <cstddef>
#include <cstdint>
#include <ios>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>

#include "sueve/sueve_core_printer.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

using sueve::detail::printed_value;

std::string string_text(std::string_view text) {
  std::ostringstream os;
  sueve::detail::print_string(os, text);
  return std::move(os).str();
}

std::string address_text(std::uintptr_t address) {
  std::ostringstream os;
  sueve::detail::print_address(os, address);
  return std::move(os).str();
}

std::string bytes_text(std::span<const std::byte> bytes) {
  std::ostringstream os;
  sueve::detail::print_object_bytes(os, bytes);
  return std::move(os).str();
}

TEST(PrinterTextTest, PrintableCharactersPrintAsWritten) {
  EXPECT_EQ(printed_value('a'), "'a' (97)");
  EXPECT_EQ(printed_value(' '), "' ' (32)");
  EXPECT_EQ(printed_value('~'), "'~' (126)");
  EXPECT_EQ(printed_value('"'), "'\"' (34)");
}

TEST(PrinterTextTest, CharactersUseCEscapes) {
  EXPECT_EQ(printed_value('\a'), "'\\a' (7)");
  EXPECT_EQ(printed_value('\b'), "'\\b' (8)");
  EXPECT_EQ(printed_value('\t'), "'\\t' (9)");
  EXPECT_EQ(printed_value('\n'), "'\\n' (10)");
  EXPECT_EQ(printed_value('\v'), "'\\v' (11)");
  EXPECT_EQ(printed_value('\f'), "'\\f' (12)");
  EXPECT_EQ(printed_value('\r'), "'\\r' (13)");
  EXPECT_EQ(printed_value('\\'), "'\\\\' (92)");
  EXPECT_EQ(printed_value('\''), "'\\'' (39)");
}

TEST(PrinterTextTest, OtherCharactersPrintInHexadecimal) {
  EXPECT_EQ(printed_value('\0'), "'\\x00' (0)");
  EXPECT_EQ(printed_value('\x1F'), "'\\x1F' (31)");
  EXPECT_EQ(printed_value('\x7F'), "'\\x7F' (127)");
  EXPECT_EQ(printed_value(u'\x20AC'), "'\\x20AC' (8364)");
  EXPECT_EQ(printed_value(L'\x20AC'), "'\\x20AC' (8364)");
  EXPECT_EQ(printed_value(u'\xFFFF'), "'\\xFFFF' (65535)");
  EXPECT_EQ(printed_value(U'\x1F600'), "'\\x1F600' (128512)");
}

TEST(PrinterTextTest, NegativeCharacterPrintsItsValue) {
  constexpr auto narrow = static_cast<char>(-1);
  constexpr auto wide = static_cast<wchar_t>(-1);
  const std::string narrow_value = std::to_string(std::int64_t{narrow});
  const std::string wide_value = std::to_string(std::int64_t{wide});
  EXPECT_EQ(printed_value(narrow), "'\\xFF' (" + narrow_value + ")");
  EXPECT_TRUE(printed_value(wide).ends_with("' (" + wide_value + ")"));
  EXPECT_EQ(printed_value(U'\xFF'), "'\\xFF' (255)");
}

TEST(PrinterTextTest, NumberOfACharacterIsDecimalInAHexStream) {
  std::ostringstream os;
  os << std::hex;
  sueve::print_value(os, 'a');
  EXPECT_EQ(os.str(), "'a' (97)");
}

TEST(PrinterTextTest, StringPrintsInDoubleQuotes) {
  EXPECT_EQ(string_text(""), "\"\"");
  EXPECT_EQ(string_text(" a~"), "\" a~\"");
  EXPECT_EQ(string_text("'"), "\"'\"");
  EXPECT_EQ(string_text("\""), "\"\\\"\"");
}

TEST(PrinterTextTest, StringUsesCEscapes) {
  EXPECT_EQ(string_text("\a\b\f\n\r\t\v\\"), "\"\\a\\b\\f\\n\\r\\t\\v\\\\\"");
  EXPECT_EQ(string_text("\x1F"), "\"\\x1F\"");
  EXPECT_EQ(string_text("\x7F"), "\"\\x7F\"");
  EXPECT_EQ(string_text("\x80\xFF"), "\"\\x80\\xFF\"");
  EXPECT_EQ(string_text(std::string_view("z\0z", 3)), "\"z\\x00z\"");
}

TEST(PrinterTextTest, HexDigitAfterHexEscapeStartsANewLiteral) {
  EXPECT_EQ(string_text("\1\x30"), "\"\\x01\"\"0\"");
  EXPECT_EQ(string_text("\1\x39"), "\"\\x01\"\"9\"");
  EXPECT_EQ(string_text("\1\x61"), "\"\\x01\"\"a\"");
  EXPECT_EQ(string_text("\1\x66"), "\"\\x01\"\"f\"");
  EXPECT_EQ(string_text("\1\x41"), "\"\\x01\"\"A\"");
  EXPECT_EQ(string_text("\1\x46"), "\"\\x01\"\"F\"");
  EXPECT_EQ(string_text("\1\x41\x42"), "\"\\x01\"\"AB\"");
}

TEST(PrinterTextTest, OtherCharacterAfterHexEscapeStaysInTheLiteral) {
  EXPECT_EQ(string_text("\1/"), "\"\\x01/\"");
  EXPECT_EQ(string_text("\1:"), "\"\\x01:\"");
  EXPECT_EQ(string_text("\1@"), "\"\\x01@\"");
  EXPECT_EQ(string_text("\1G"), "\"\\x01G\"");
  EXPECT_EQ(string_text("\1`"), "\"\\x01`\"");
  EXPECT_EQ(string_text("\1g"), "\"\\x01g\"");
  EXPECT_EQ(string_text("\1\2"), "\"\\x01\\x02\"");
}

TEST(PrinterTextTest, HexDigitAfterAnotherEscapeStaysInTheLiteral) {
  EXPECT_EQ(string_text("\nA"), "\"\\nA\"");
  EXPECT_EQ(string_text("\"A"), "\"\\\"A\"");
  EXPECT_EQ(string_text("\\A"), "\"\\\\A\"");
}

TEST(PrinterTextTest, AddressHasAllDigitsOfThePointer) {
  constexpr std::size_t digits = 2 * sizeof(std::uintptr_t);
  EXPECT_EQ(address_text(0), "(nullptr)");
  EXPECT_EQ(address_text(1), "0x" + std::string(digits - 1, '0') + "1");
  EXPECT_EQ(address_text(0xA1B2C3),
            "0x" + std::string(digits - 6, '0') + "A1B2C3");
  EXPECT_EQ(address_text(~std::uintptr_t{0}), "0x" + std::string(digits, 'F'));
}

TEST(PrinterTextTest, ObjectPrintsItsSizeAndBytes) {
  const std::array<std::byte, 3> bytes{std::byte{0x00}, std::byte{0x0A},
                                       std::byte{0xFF}};
  EXPECT_EQ(bytes_text(bytes), "<3-byte object 00 0A FF>");
  EXPECT_EQ(bytes_text({}), "<0-byte object>");
}

}  // namespace
