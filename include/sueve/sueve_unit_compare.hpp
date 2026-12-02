#ifndef SUEVE_UNIT_COMPARE_HPP
#define SUEVE_UNIT_COMPARE_HPP

#include <bit>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <limits>
#include <memory>
#include <ostream>
#include <source_location>
#include <sstream>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

#include "sueve/sueve_core_context.hpp"
#include "sueve/sueve_core_export.hpp"
#include "sueve/sueve_core_matcher.hpp"
#include "sueve/sueve_core_printer.hpp"

namespace sueve::detail {

struct CheckResult {
  bool passed = false;
  std::string message;
  CheckKind kind = CheckKind::TESTED;
};

inline CheckResult passed_check() { return {.passed = true, .message = {}}; }
inline CheckResult failed_check() { return {.message = "Failed"}; }
inline CheckResult declared_check() {
  return {.passed = true, .message = {}, .kind = CheckKind::DECLARED};
}

inline bool count_and_test(const CheckResult& check) {
  record_check(check.kind);
  return check.passed;
}

enum class Comparison : std::uint8_t { EQ, NE, LT, LE, GT, GE };

template <typename A, typename B>
concept integer_pair = std::integral<A> && std::integral<B>;

// The std::cmp_* functions refuse bool and the character types.
template <std::integral T>
constexpr auto to_comparable_integer(T value) {
  if constexpr (std::same_as<T, bool>) {
    return value ? 1 : 0;
  } else if constexpr (character<T>) {
    return std::conditional_t<std::signed_integral<T>, std::intmax_t,
                              std::uintmax_t>{value};
  } else {
    return value;
  }
}

template <Comparison C, typename A, typename B>
bool integers_compare(A a, B b) {
  if constexpr (C == Comparison::EQ) {
    return std::cmp_equal(a, b);
  } else if constexpr (C == Comparison::NE) {
    return std::cmp_not_equal(a, b);
  } else if constexpr (C == Comparison::LT) {
    return std::cmp_less(a, b);
  } else if constexpr (C == Comparison::LE) {
    return std::cmp_less_equal(a, b);
  } else if constexpr (C == Comparison::GT) {
    return std::cmp_greater(a, b);
  } else {
    static_assert(C == Comparison::GE);
    return std::cmp_greater_equal(a, b);
  }
}

// C++20 deprecates the comparison of two arrays.
template <typename T, typename Other>
using Comparable =
    std::conditional_t<std::is_array_v<T> && std::is_array_v<Other>,
                       std::decay_t<const T&>, T>;

template <typename T>
concept non_char_array =
    std::is_array_v<T> &&
    !std::same_as<std::remove_cv_t<std::remove_extent_t<T>>, char>;

// Fast math lets the compiler remove std::isnan(), so only the bits tell NaN.
// A reference keeps the value in memory: a fast math parameter is never NaN.
template <std::unsigned_integral Bits, std::floating_point Float>
bool has_nan_bits(const Float& value) {
  constexpr int fraction_digits = std::numeric_limits<Float>::digits - 1;
  constexpr Bits magnitude_mask = static_cast<Bits>(~Bits{}) >> 1;
  constexpr Bits infinity = (magnitude_mask >> fraction_digits)
                            << fraction_digits;
  return (std::bit_cast<Bits>(value) & magnitude_mask) > infinity;
}

template <typename T>
bool is_nan(const T& value) {
  if constexpr (!std::floating_point<T>) {
    return false;
  } else if constexpr (sizeof(T) == sizeof(std::uint32_t)) {
    return detail::has_nan_bits<std::uint32_t>(value);
  } else if constexpr (sizeof(T) == sizeof(std::uint64_t)) {
    return detail::has_nan_bits<std::uint64_t>(value);
  } else {
    return detail::is_nan(static_cast<double>(value));
  }
}

// A result that converts to bool without a cast keeps that conversion: a cast
// can select a different one.
template <typename Result>
bool comparison_passed(Result&& result) {
  if constexpr (std::is_convertible_v<Result, bool>) {
    return std::forward<Result>(result);
  } else {
    const bool passed(std::forward<Result>(result));
    return passed;
  }
}

template <Comparison C, typename A, typename B>
bool operators_compare(const A& a, const B& b) {
  if constexpr (C == Comparison::EQ) {
    return detail::comparison_passed(a == b);
  } else if constexpr (C == Comparison::NE) {
    return detail::comparison_passed(a != b);
  } else if constexpr (C == Comparison::LT) {
    return detail::comparison_passed(a < b);
  } else if constexpr (C == Comparison::LE) {
    return detail::comparison_passed(a <= b);
  } else if constexpr (C == Comparison::GT) {
    return detail::comparison_passed(a > b);
  } else {
    static_assert(C == Comparison::GE);
    return detail::comparison_passed(a >= b);
  }
}

template <Comparison C, typename A, typename B>
bool values_compare(const A& a, const B& b) {
  if constexpr (integer_pair<A, B>) {
    return integers_compare<C>(to_comparable_integer(a),
                               to_comparable_integer(b));
  } else {
    if constexpr (std::is_arithmetic_v<A> && std::is_arithmetic_v<B>) {
      if (detail::is_nan(a) || detail::is_nan(b)) {
        return C == Comparison::NE;
      }
    }
    return detail::operators_compare<C, A, B>(a, b);
  }
}

SUEVE_API void use_classic_numbers(std::ostream& os);

using ErasedPrinter = void (*)(std::ostream& os, const void* address);

// Outside the header, the compiler cannot inline a printer that always throws
// and then find the text that follows it unreachable (MSVC C4702).
SUEVE_API std::string printed_text(ErasedPrinter print, const void* address);

// The address points to the address of the value: the address of a volatile
// value does not convert to const void*.
template <typename ValueAddress>
void print_erased(std::ostream& os, const void* address) {
  sueve::print_value(os, **static_cast<const ValueAddress*>(address));
}

template <typename T>
std::string printed_value(const T& value) {
  using ValueAddress = decltype(std::addressof(value));
  const ValueAddress value_address = std::addressof(value);
  return printed_text(&print_erased<ValueAddress>,
                      static_cast<const void*>(&value_address));
}

struct Operand {
  std::string_view expression;
  std::string value;
};

template <typename T>
Operand printed_operand(std::string_view expression, const T& value) {
  if constexpr (std::is_unbounded_array_v<T> && !adl::custom_printable<T>) {
    // Not as text: the array can have no terminator.
    const volatile void* const address = value;
    return {.expression = expression, .value = detail::printed_value(address)};
  } else {
    return {.expression = expression, .value = detail::printed_value(value)};
  }
}

SUEVE_API CheckResult boolean_failure(std::string_view expression,
                                      bool expected);
SUEVE_API CheckResult comparison_failure(Comparison comparison,
                                         const Operand& a, const Operand& b);
SUEVE_API CheckResult matcher_failure(const Operand& value,
                                      std::string_view description);
SUEVE_API CheckResult fatal_failure_added(std::string_view statement);

template <typename T>
concept boolean_convertible = std::is_constructible_v<bool, const T&>;

template <boolean_convertible T>
CheckResult check_boolean(std::string_view expression, const T& value,
                          bool expected) {
  if (static_cast<bool>(value) == expected) {
    return passed_check();
  }
  return boolean_failure(expression, expected);
}

template <boolean_convertible T>
CheckResult check_true(std::string_view expression, const T& value) {
  return detail::check_boolean(expression, value, true);
}

template <boolean_convertible T>
CheckResult check_false(std::string_view expression, const T& value) {
  return detail::check_boolean(expression, value, false);
}

template <Comparison C, typename A, typename B>
CheckResult check_comparison(std::string_view a_expression,
                             std::string_view b_expression, const A& a,
                             const B& b) {
  static_assert(!(non_char_array<A> && non_char_array<B>),
                "two arrays that are not char arrays compare as pointers: "
                "compare std::array or std::vector values, or pointers");
  if (detail::values_compare<C, Comparable<A, B>, Comparable<B, A>>(a, b)) {
    return passed_check();
  }
  return comparison_failure(C, detail::printed_operand(a_expression, a),
                            detail::printed_operand(b_expression, b));
}

template <typename A, typename B>
CheckResult check_eq(std::string_view a_expression,
                     std::string_view b_expression, const A& a, const B& b) {
  return detail::check_comparison<Comparison::EQ>(a_expression, b_expression, a,
                                                  b);
}

template <typename A, typename B>
CheckResult check_ne(std::string_view a_expression,
                     std::string_view b_expression, const A& a, const B& b) {
  return detail::check_comparison<Comparison::NE>(a_expression, b_expression, a,
                                                  b);
}

template <typename A, typename B>
CheckResult check_lt(std::string_view a_expression,
                     std::string_view b_expression, const A& a, const B& b) {
  return detail::check_comparison<Comparison::LT>(a_expression, b_expression, a,
                                                  b);
}

template <typename A, typename B>
CheckResult check_le(std::string_view a_expression,
                     std::string_view b_expression, const A& a, const B& b) {
  return detail::check_comparison<Comparison::LE>(a_expression, b_expression, a,
                                                  b);
}

template <typename A, typename B>
CheckResult check_gt(std::string_view a_expression,
                     std::string_view b_expression, const A& a, const B& b) {
  return detail::check_comparison<Comparison::GT>(a_expression, b_expression, a,
                                                  b);
}

template <typename A, typename B>
CheckResult check_ge(std::string_view a_expression,
                     std::string_view b_expression, const A& a, const B& b) {
  return detail::check_comparison<Comparison::GE>(a_expression, b_expression, a,
                                                  b);
}

SUEVE_API CheckResult check_streq(std::string_view a_expression,
                                  std::string_view b_expression, const char* a,
                                  const char* b);
SUEVE_API CheckResult check_strne(std::string_view a_expression,
                                  std::string_view b_expression, const char* a,
                                  const char* b);
SUEVE_API CheckResult check_float_eq(std::string_view a_expression,
                                     std::string_view b_expression, float a,
                                     float b);
SUEVE_API CheckResult check_double_eq(std::string_view a_expression,
                                      std::string_view b_expression, double a,
                                      double b);

struct NearExpressions {
  std::string_view a;
  std::string_view b;
  std::string_view abs_error;
};

SUEVE_API CheckResult check_near(const NearExpressions& expressions, double a,
                                 double b, double abs_error);

template <typename T, matcher<T> M>
CheckResult check_that(std::string_view value_expression, const T& value,
                       const M& value_matcher) {
  if (static_cast<bool>(value_matcher.matches(value))) {
    return passed_check();
  }
  std::ostringstream description;
  use_classic_numbers(description);
  value_matcher.describe(description);
  return matcher_failure(detail::printed_operand(value_expression, value),
                         std::move(description).str());
}

template <std::invocable Statement>
CheckResult check_no_fatal_failure(std::string_view statement_text,
                                   const Statement& statement) {
  const std::size_t count_before = recorded_fatal_failures();
  statement();
  if (recorded_fatal_failures() == count_before) {
    return passed_check();
  }
  return fatal_failure_added(statement_text);
}

namespace text_probe {

// Adds the global operators that were declared after the printer header, which
// Message finds too.
using ::operator<<;

template <typename T>
using MessageResult =
    decltype(std::declval<std::ostringstream&>() << std::declval<const T&>());

// Finds the probe operators by argument-dependent lookup.
class Stream : public std::ostringstream {};

}  // namespace text_probe

template <typename T>
concept narrow_character =
    one_of<std::remove_const_t<T>, char, signed char, unsigned char>;

template <typename T>
concept narrow_text_array =
    std::is_bounded_array_v<T> && narrow_character<std::remove_extent_t<T>>;

template <typename T>
concept message_prints_standard_text =
    (class_or_union<T> || narrow_text_array<T>) &&
    text_probe::standard_text_result<text_probe::MessageResult<T>>;

template <typename T>
concept narrow_text_pointer =
    std::is_pointer_v<T> && narrow_character<std::remove_pointer_t<T>>;

class Message {
 public:
  Message() { use_classic_numbers(_stream); }

  template <typename T>
  Message& operator<<(const T& value) {
    if constexpr (narrow_text_array<T> && streams_standard_text<T>()) {
      if (std::memchr(value, '\0', sizeof(value)) == nullptr) {
        std::operator<<(_stream,
                        std::string(std::begin(value), std::end(value)));
      } else {
        _stream << value;
      }
    } else if constexpr (streams_standard_text<T>()) {
      detail::print_standard_text<
          typename text_probe::MessageResult<T>::Pointer>(_stream, value);
    } else if constexpr (narrow_text_pointer<T>) {
      if (value == nullptr) {
        _stream << "NULL";
      } else {
        _stream << value;
      }
    } else {
      _stream << value;
    }
    return *this;
  }

  Message& operator<<(std::ostream& (*manipulator)(std::ostream&)) {
    _stream << manipulator;
    return *this;
  }

  std::string_view text() const { return _stream.view(); }

 private:
  // MSVC also finds a global operator that is declared after this header, but
  // only in a class that has its own operator<<. User operators must see the
  // probe stream only here, where no earlier operator is selected.
  template <typename T>
  static constexpr bool streams_standard_text() {
    if constexpr (message_prints_standard_text<T>) {
      return text_probe::standard_text_result<
          decltype(std::declval<text_probe::Stream&>()
                   << std::declval<const T&>())>;
    } else {
      return false;
    }
  }

  std::ostringstream _stream;
};

SUEVE_API std::string with_streamed_text(std::string_view text,
                                         const Message& message);

class FailureBuilder {
 public:
  FailureBuilder(const CheckResult& check, const std::source_location& location,
                 bool fatal)
      : _check(&check), _location(location), _fatal(fatal) {}

  // Returns void, so `return builder = message;` ends a void function.
  void operator=(const Message& message) const {
    report_failure(_location, _fatal,
                   with_streamed_text(_check->message, message));
  }

 private:
  const CheckResult* _check;
  std::source_location _location;
  bool _fatal;
};

class SkipBuilder {
 public:
  SkipBuilder(const std::source_location& location, std::string_view reason)
      : _location(location), _reason(reason) {}

  void operator=(const Message& message) const {
    report_skip(_location, with_streamed_text(_reason, message));
  }

 private:
  std::source_location _location;
  std::string_view _reason;
};

}  // namespace sueve::detail

#endif  // SUEVE_UNIT_COMPARE_HPP
