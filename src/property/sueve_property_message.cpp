#include "property/sueve_property_message.hpp"

#include <cstddef>
#include <span>
#include <string>
#include <string_view>

#include "core/sueve_core_filter.hpp"
#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_core_run_config.hpp"
#include "sueve/sueve_core_test_case.hpp"

namespace sueve::detail {

namespace {

std::string counted(std::size_t count, std::string_view noun) {
  std::string text = std::to_string(count);
  text.append(" ").append(noun);
  return count == 1 ? text : text + 's';
}

// Double quotes keep a '?' from bash, zsh, PowerShell and cmd. They are not
// necessary for the other characters of a filter.
std::string filter_flag(const TestCase& property,
                        std::span<const TestCase> tests) {
  const std::string flag = "--filter=" + exact_filter(property, tests);
  return flag.find('?') == std::string::npos ? flag : '"' + flag + '"';
}

std::string reproduce_flags(const TestCase& property,
                            std::span<const TestCase> tests,
                            const PropertyResult& result, int property_cases) {
  std::string flags =
      filter_flag(property, tests) + " --seed=" + std::to_string(result.seed);
  if (property_cases != RunConfig{}.property_cases) {
    flags += " --property-cases=" + std::to_string(property_cases);
  }
  return flags;
}

constexpr std::string_view LATER_LINE_INDENT = "    ";

// The lines of a value after its first one are further in than the names.
std::string indented(std::string_view value) {
  std::string text;
  for (std::size_t index = 0; index < value.size(); ++index) {
    text += value[index];
    if (value[index] == '\n' && index + 1 < value.size()) {
      text.append(LATER_LINE_INDENT);
    }
  }
  return text;
}

}  // namespace

std::string falsified_message(const TestCase& property,
                              std::span<const TestCase> tests,
                              const PropertyResult& result,
                              int property_cases) {
  std::string text = "Property falsified after " +
                     counted(result.cases, "case") + " and " +
                     counted(result.shrinks, "shrink") + ":\n";
  for (const PropertyArgument& argument : result.counterexample) {
    text.append("  ").append(argument.name).append(" = ");
    text.append(indented(argument.text)).append("\n");
  }
  return text + "Reproduce: " +
         reproduce_flags(property, tests, result, property_cases);
}

}  // namespace sueve::detail
