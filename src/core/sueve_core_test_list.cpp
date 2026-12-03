#include "core/sueve_core_test_list.hpp"

#include <span>
#include <string>
#include <string_view>

#include "core/sueve_core_filter.hpp"
#include "core/sueve_core_text.hpp"
#include "sueve/sueve_core_run_config.hpp"
#include "sueve/sueve_core_test_case.hpp"
#include "sueve/sueve_host.hpp"

namespace sueve::detail {

namespace {

constexpr std::string_view MACHINE_HEADER = "sueve-list 1\n";
constexpr std::string_view KEPT_PUNCTUATION = "_.-/:?*";
constexpr std::string_view HEX_DIGITS = "0123456789ABCDEF";
constexpr unsigned HEX_DIGIT_BITS = 4;
constexpr unsigned LOW_DIGIT_MASK = 0xF;

bool is_kept(char character) {
  return ('a' <= character && character <= 'z') ||
         ('A' <= character && character <= 'Z') ||
         ('0' <= character && character <= '9') ||
         KEPT_PUNCTUATION.find(character) != std::string_view::npos;
}

// A field has no blank, line end or character that CMake reads as a list
// separator or an escape, so a reader can split each line at the blanks.
std::string escaped(std::string_view text) {
  std::string field;
  for (const char character : text) {
    if (is_kept(character)) {
      field += character;
      continue;
    }
    const auto byte = static_cast<unsigned char>(character);
    field += '%';
    field += HEX_DIGITS[byte >> HEX_DIGIT_BITS];
    field += HEX_DIGITS[byte & LOW_DIGIT_MASK];
  }
  return field;
}

std::string machine_line(const TestCase& test,
                         std::span<const TestCase> tests) {
  return escaped(test.suite) + ' ' + escaped(test.name) + ' ' +
         escaped(exact_filter(test, tests)) + ' ' +
         escaped(test.location.file_name()) + ' ' +
         std::to_string(test.location.line()) + '\n';
}

}  // namespace

void write_test_list(std::span<const TestCase* const> listed,
                     std::span<const TestCase> tests, ListFormat format,
                     OutputSink& output) {
  if (format == ListFormat::MACHINE) {
    output.write(MACHINE_HEADER);
  }
  for (const TestCase* test : listed) {
    output.write(format == ListFormat::MACHINE
                     ? machine_line(*test, tests)
                     : full_name(test->suite, test->name) + '\n');
  }
  output.flush();
}

}  // namespace sueve::detail
