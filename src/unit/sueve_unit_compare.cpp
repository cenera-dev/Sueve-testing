#include "sueve/sueve_unit_compare.hpp"

#include <atomic>
#include <bit>
#include <cmath>
#include <concepts>
#include <cstdint>
#include <cstring>
#include <limits>
#include <locale>
#include <ostream>
#include <string>
#include <string_view>
#include <utility>

namespace sueve::detail {

// Outside the unnamed namespace: Clang reports an internal hidden friend that
// is only declared as not needed.
namespace unit_compare_probe {

struct TextWithOperator : std::atomic<const char*> {
  friend std::ostream& operator<<(std::ostream& os,
                                  const TextWithOperator& text);
};

}  // namespace unit_compare_probe

namespace {

using unit_compare_probe::TextWithOperator;

constexpr std::uint32_t MAX_ULPS = 4;

static_assert(message_prints_standard_text<std::atomic<char*>>);
static_assert(message_prints_standard_text<std::atomic<const char*>>);
static_assert(message_prints_standard_text<std::atomic<const signed char*>>);
static_assert(message_prints_standard_text<std::atomic<unsigned char*>>);
static_assert(!message_prints_standard_text<TextWithOperator>);
static_assert(!message_prints_standard_text<std::atomic<volatile char*>>);
static_assert(!message_prints_standard_text<std::atomic<int>>);
static_assert(!message_prints_standard_text<std::string>);
static_assert(!message_prints_standard_text<const char*>);

std::string_view operator_text(Comparison comparison) {
  switch (comparison) {
    case Comparison::EQ:
      return "==";
    case Comparison::NE:
      return "!=";
    case Comparison::LT:
      return "<";
    case Comparison::LE:
      return "<=";
    case Comparison::GT:
      return ">";
    case Comparison::GE:
      return ">=";
  }
  return "?";
}

void append_operand(std::string& message, const Operand& operand) {
  message += "\n  ";
  message += operand.expression;
  if (operand.value != operand.expression) {
    message += "\n    Which is: ";
    message += operand.value;
  }
}

template <std::unsigned_integral Bits>
Bits biased(Bits bits) {
  constexpr Bits sign_bit = Bits{1} << (std::numeric_limits<Bits>::digits - 1);
  if ((bits & sign_bit) != 0) {
    return ~bits + 1;
  }
  return bits | sign_bit;
}

template <std::unsigned_integral Bits, std::floating_point Float>
bool within_max_ulps(Float a, Float b) {
  if (is_nan(a) || is_nan(b)) {
    return false;
  }
  const Bits biased_a = biased(std::bit_cast<Bits>(a));
  const Bits biased_b = biased(std::bit_cast<Bits>(b));
  const Bits distance =
      biased_a >= biased_b ? biased_a - biased_b : biased_b - biased_a;
  return distance <= MAX_ULPS;
}

bool within_abs_error(double a, double b, double abs_error) {
  if (is_nan(a) || is_nan(b) || is_nan(abs_error)) {
    return false;
  }
  return a == b || std::abs(a - b) <= abs_error;
}

CheckResult equality_failure(const Operand& a, const Operand& b) {
  std::string message = "Expected equality of these values:";
  append_operand(message, a);
  append_operand(message, b);
  return {.message = std::move(message)};
}

// MSVC compares locales by name, and gives the name of the classic locale to a
// locale that has only some of its facets.
template <typename Facet>
bool shares_facet(const std::locale& a, const std::locale& b) {
  return &std::use_facet<Facet>(a) == &std::use_facet<Facet>(b);
}

bool c_strings_equal(const char* a, const char* b) {
  if (a == nullptr || b == nullptr) {
    return a == b;
  }
  return std::strcmp(a, b) == 0;
}

}  // namespace

void use_classic_numbers(std::ostream& os) {
  using Digits = std::numpunct<char>;
  using Writer = std::num_put<char>;
  const std::locale& classic = std::locale::classic();
  const std::locale current = os.getloc();
  if (!shares_facet<Digits>(current, classic) ||
      !shares_facet<Writer>(current, classic)) {
    os.imbue(current.combine<Digits>(classic).combine<Writer>(classic));
  }
}

CheckResult boolean_failure(std::string_view expression, bool expected) {
  std::string message = "Value of: ";
  message += expression;
  message += expected ? "\n  Actual: false\nExpected: true"
                      : "\n  Actual: true\nExpected: false";
  return {.message = std::move(message)};
}

CheckResult comparison_failure(Comparison comparison, const Operand& a,
                               const Operand& b) {
  if (comparison == Comparison::EQ) {
    return equality_failure(a, b);
  }
  std::string message = "Expected: (";
  message += a.expression;
  message += ") ";
  message += operator_text(comparison);
  message += " (";
  message += b.expression;
  message += "), actual: ";
  message += a.value;
  message += " vs ";
  message += b.value;
  return {.message = std::move(message)};
}

CheckResult matcher_failure(const Operand& value,
                            std::string_view description) {
  std::string message = "Value of: ";
  message += value.expression;
  message += "\nExpected: ";
  message += description;
  message += "\n  Actual: ";
  message += value.value;
  return {.message = std::move(message)};
}

CheckResult fatal_failure_added(std::string_view statement) {
  std::string message = "Expected: ";
  message += statement;
  message +=
      " doesn't generate new fatal failures in the current thread.\n"
      "  Actual: it does.";
  return {.message = std::move(message)};
}

CheckResult check_streq(std::string_view a_expression,
                        std::string_view b_expression, const char* a,
                        const char* b) {
  if (c_strings_equal(a, b)) {
    return passed_check();
  }
  return comparison_failure(Comparison::EQ, printed_operand(a_expression, a),
                            printed_operand(b_expression, b));
}

CheckResult check_strne(std::string_view a_expression,
                        std::string_view b_expression, const char* a,
                        const char* b) {
  if (!c_strings_equal(a, b)) {
    return passed_check();
  }
  return comparison_failure(Comparison::NE, printed_operand(a_expression, a),
                            printed_operand(b_expression, b));
}

CheckResult check_float_eq(std::string_view a_expression,
                           std::string_view b_expression, float a, float b) {
  if (within_max_ulps<std::uint32_t>(a, b)) {
    return passed_check();
  }
  return comparison_failure(Comparison::EQ, printed_operand(a_expression, a),
                            printed_operand(b_expression, b));
}

CheckResult check_double_eq(std::string_view a_expression,
                            std::string_view b_expression, double a, double b) {
  if (within_max_ulps<std::uint64_t>(a, b)) {
    return passed_check();
  }
  return comparison_failure(Comparison::EQ, printed_operand(a_expression, a),
                            printed_operand(b_expression, b));
}

CheckResult check_near(const NearExpressions& expressions, double a, double b,
                       double abs_error) {
  if (within_abs_error(a, b, abs_error)) {
    return passed_check();
  }
  std::string message = "The difference between ";
  message += expressions.a;
  message += " and ";
  message += expressions.b;
  message += " is ";
  message += printed_value(std::abs(a - b));
  message += ", which exceeds ";
  message += expressions.abs_error;
  message += ", where\n";
  message += expressions.a;
  message += " evaluates to ";
  message += printed_value(a);
  message += ",\n";
  message += expressions.b;
  message += " evaluates to ";
  message += printed_value(b);
  message += ", and\n";
  message += expressions.abs_error;
  message += " evaluates to ";
  message += printed_value(abs_error);
  message += '.';
  return {.message = std::move(message)};
}

std::string with_streamed_text(std::string_view text, const Message& message) {
  const std::string_view streamed_text = message.text();
  std::string result(text);
  if (!text.empty() && !streamed_text.empty()) {
    result += '\n';
  }
  result += streamed_text;
  return result;
}

}  // namespace sueve::detail
