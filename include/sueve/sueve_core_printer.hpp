#ifndef SUEVE_CORE_PRINTER_HPP
#define SUEVE_CORE_PRINTER_HPP

#include <array>
#include <bit>
#include <charconv>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <ostream>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>

#include "sueve/sueve_core_export.hpp"

namespace sueve::detail::text_probe {

struct Never {};

}  // namespace sueve::detail::text_probe

// `using ::operator<<` needs at least one operator in the global namespace.
void operator<<(sueve::detail::text_probe::Never,
                sueve::detail::text_probe::Never) = delete;

namespace sueve {

template <typename T>
void print_value(std::ostream& os, const T& value);

namespace detail {

enum class PrintRule : std::uint8_t {
  CUSTOM,
  BOOL,
  CHARACTER,
  BYTE,
  STRING,
  POINTER,
  FLOATING,
  ENUMERATION,
  STREAM,
  OPTIONAL_VALUE,
  TUPLE,
  RANGE,
  FALLBACK,
};

inline constexpr std::size_t MAX_PRINTED_ELEMENTS = 32;

SUEVE_API void print_character_code(std::ostream& os, char32_t code,
                                    std::int64_t value);
SUEVE_API void print_string(std::ostream& os, std::string_view text);
SUEVE_API void print_address(std::ostream& os, std::uintptr_t address);
SUEVE_API void print_object_bytes(std::ostream& os,
                                  std::span<const std::byte> bytes);

using ErasedPrinter = void (*)(std::ostream& os, const void* address);

// A printer of the user runs from the library. Without link-time code
// generation, the compiler cannot inline one that always throws and then find
// the code after it unreachable (MSVC C4702).
SUEVE_API void call_printer(std::ostream& os, ErasedPrinter print,
                            const void* address);

// The address points to the address of the value: the address of a volatile
// value does not convert to const void*.
template <auto Print, typename ValueAddress>
void print_erased(std::ostream& os, const void* address) {
  Print(os, **static_cast<const ValueAddress*>(address));
}

template <auto Print, typename T>
void print_out_of_line(std::ostream& os, const T& value) {
  using ValueAddress = decltype(std::addressof(value));
  const ValueAddress value_address = std::addressof(value);
  detail::call_printer(os, &print_erased<Print, ValueAddress>,
                       static_cast<const void*>(&value_address));
}

namespace adl {

// Stops ordinary lookup here, so only argument-dependent lookup finds print_to.
void print_to() = delete;

template <typename T>
concept custom_printable =
    requires(const T& value, std::ostream& os) { print_to(value, os); };

template <typename T>
void call_print_to(std::ostream& os, const T& value) {
  print_to(value, os);
}

template <typename T>
void print_custom(std::ostream& os, const T& value) {
  detail::print_out_of_line<&call_print_to<T>>(os, value);
}

}  // namespace adl

template <typename T, template <typename...> class Template>
struct IsSpecializationOf : std::false_type {};

template <template <typename...> class Template, typename... Args>
struct IsSpecializationOf<Template<Args...>, Template> : std::true_type {};

template <typename T, template <typename...> class Template>
concept specialization_of = IsSpecializationOf<T, Template>::value;

template <typename T, typename... Types>
concept one_of = (std::same_as<T, Types> || ...);

template <typename T>
concept character = one_of<T, char, char8_t, char16_t, char32_t, wchar_t>;

template <typename T>
concept byte_like = one_of<T, signed char, unsigned char, std::byte>;

template <typename T>
concept c_string =
    (std::is_pointer_v<T> &&
     std::same_as<std::remove_const_t<std::remove_pointer_t<T>>, char>) ||
    (std::is_bounded_array_v<T> &&
     std::same_as<std::remove_const_t<std::remove_extent_t<T>>, char>);

template <typename T>
concept char_string =
    std::same_as<T, std::string_view> ||
    (specialization_of<T, std::basic_string> &&
     std::same_as<typename T::traits_type, std::char_traits<char>>);

template <typename T>
concept string_like = c_string<T> || char_string<T>;

template <typename T>
concept pointer_like =
    std::is_pointer_v<T> || std::is_null_pointer_v<T> || std::is_function_v<T>;

template <typename T>
concept streamable =
    !std::is_array_v<T> && !std::is_member_pointer_v<T> &&
    requires(std::ostream& os, const T& value) { os << value; };

template <typename T>
concept tuple_like =
    specialization_of<T, std::pair> || specialization_of<T, std::tuple>;

namespace text_probe {

// The operators below would hide those of the global namespace, which
// print_value() finds too.
using ::operator<<;

template <typename Char>
struct StandardText {
  using Pointer = const Char*;
};

template <typename Traits>
concept default_char_traits = std::same_as<Traits, std::char_traits<char>>;

// Only for unevaluated use. Each operator has the signature of the standard
// one and a constraint, so overload resolution selects it where it would
// select the standard one, also for a value that converts to the pointer.
template <default_char_traits Traits>
StandardText<char> operator<<(std::basic_ostream<char, Traits>& os,
                              const char* text);
template <default_char_traits Traits>
StandardText<signed char> operator<<(std::basic_ostream<char, Traits>& os,
                                     const signed char* text);
template <default_char_traits Traits>
StandardText<unsigned char> operator<<(std::basic_ostream<char, Traits>& os,
                                       const unsigned char* text);

template <typename R>
concept standard_text_result = specialization_of<R, StandardText>;

template <typename T>
using PrintResult =
    decltype(std::declval<std::ostream&>() << std::declval<const T&>());

}  // namespace text_probe

template <typename T>
concept class_or_union = std::is_class_v<T> || std::is_union_v<T>;

template <typename T>
concept prints_standard_text =
    class_or_union<T> &&
    text_probe::standard_text_result<text_probe::PrintResult<T>>;

template <typename T>
constexpr PrintRule print_rule_by_interface() {
  if constexpr (streamable<T>) {
    return PrintRule::STREAM;
  } else if constexpr (specialization_of<T, std::optional> ||
                       std::same_as<T, std::nullopt_t>) {
    return PrintRule::OPTIONAL_VALUE;
  } else if constexpr (tuple_like<T>) {
    return PrintRule::TUPLE;
  } else if constexpr (std::ranges::range<const T>) {
    return PrintRule::RANGE;
  } else {
    return PrintRule::FALLBACK;
  }
}

template <typename T>
constexpr PrintRule print_rule_by_type() {
  if constexpr (std::same_as<T, bool>) {
    return PrintRule::BOOL;
  } else if constexpr (character<T>) {
    return PrintRule::CHARACTER;
  } else if constexpr (byte_like<T>) {
    return PrintRule::BYTE;
  } else if constexpr (string_like<T>) {
    return PrintRule::STRING;
  } else if constexpr (pointer_like<T>) {
    return PrintRule::POINTER;
  } else if constexpr (std::floating_point<T>) {
    return PrintRule::FLOATING;
  } else if constexpr (std::is_enum_v<T>) {
    return PrintRule::ENUMERATION;
  } else {
    return detail::print_rule_by_interface<T>();
  }
}

template <typename T>
concept volatile_class_or_union = std::is_volatile_v<T> && class_or_union<T>;

template <typename T>
using PrintRuleType =
    std::conditional_t<std::is_array_v<T> || volatile_class_or_union<T>, T,
                       std::remove_cv_t<T>>;

template <typename T>
constexpr PrintRule print_rule() {
  if constexpr (adl::custom_printable<T>) {
    return PrintRule::CUSTOM;
  } else {
    return detail::print_rule_by_type<PrintRuleType<T>>();
  }
}

template <typename T>
inline constexpr PrintRule PRINT_RULE = print_rule<T>();

inline void print_bool(std::ostream& os, bool value) {
  os << (value ? "true" : "false");
}

template <character T>
void print_character(std::ostream& os, T value) {
  print_character_code(
      os, static_cast<char32_t>(static_cast<std::make_unsigned_t<T>>(value)),
      static_cast<std::int64_t>(value));
}

template <byte_like T>
void print_byte(std::ostream& os, T value) {
  if constexpr (std::same_as<T, std::byte>) {
    os << std::to_integer<int>(value);
  } else {
    os << int{value};
  }
}

template <string_like T>
void print_string_like(std::ostream& os, const T& value) {
  if constexpr (std::is_pointer_v<T>) {
    if (value == nullptr) {
      os << "NULL";
    } else {
      print_string(os, value);
    }
  } else if constexpr (std::is_array_v<T>) {
    const std::string_view text(value, std::extent_v<T>);
    print_string(os, text.substr(0, text.find('\0')));
  } else {
    print_string(os, value);
  }
}

template <pointer_like T>
void print_pointer(std::ostream& os, T value) {
  if constexpr (std::is_null_pointer_v<T>) {
    print_address(os, 0);
  } else if constexpr (std::is_function_v<std::remove_pointer_t<T>>) {
    print_address(os, std::bit_cast<std::uintptr_t>(value));
  } else {
    // The cast widens a __ptr32 pointer, which std::bit_cast refuses.
    print_address(os, std::bit_cast<std::uintptr_t>(
                          static_cast<const volatile void*>(value)));
  }
}

template <std::floating_point T>
void print_floating(std::ostream& os, T value) {
  constexpr std::size_t buffer_size = 128;
  std::array<char, buffer_size> buffer;
  const std::to_chars_result result =
      std::to_chars(buffer.data(), buffer.data() + buffer.size(), value);
  os << std::string_view(buffer.data(), result.ptr);
}

template <typename T>
void print_enumeration(std::ostream& os, T value) {
  os << +static_cast<std::underlying_type_t<T>>(value);
}

// Names the standard operator: a user operator for the pointer is not the one
// that a converted object would use.
template <typename Pointer>
void print_standard_text(std::ostream& os, Pointer text) {
  if (text == nullptr) {
    os << "NULL";
  } else {
    std::operator<<(os, text);
  }
}

template <typename T>
void stream_value(std::ostream& os, const T& value) {
  os << value;
}

template <typename T>
void print_streamed(std::ostream& os, const T& value) {
  if constexpr (prints_standard_text<T>) {
    detail::print_standard_text<typename text_probe::PrintResult<T>::Pointer>(
        os, value);
  } else {
    detail::print_out_of_line<&stream_value<T>>(os, value);
  }
}

inline void print_optional(std::ostream& os, std::nullopt_t /*value*/) {
  os << "(nullopt)";
}

template <typename T>
void print_optional(std::ostream& os, const T& value) {
  if (value.has_value()) {
    sueve::print_value(os, *value);
  } else {
    detail::print_optional(os, std::nullopt);
  }
}

template <tuple_like T>
void print_tuple(std::ostream& os, const T& value) {
  os << '(';
  std::apply(
      [&os](const auto&... elements) {
        [[maybe_unused]] const char* separator = "";
        ((os << separator, sueve::print_value(os, elements), separator = ", "),
         ...);
      },
      value);
  os << ')';
}

// The bit reference of std::vector<bool> in libc++ streams as 1 or 0. Only an
// arithmetic value type is safe: a conversion to a class type can skip the
// print_to() of the proxy or construct from a null pointer.
template <typename Range>
concept arithmetic_proxy_range =
    !std::is_reference_v<std::ranges::range_reference_t<const Range>> &&
    std::is_arithmetic_v<std::ranges::range_value_t<const Range>> &&
    !std::same_as<std::remove_cv_t<std::ranges::range_reference_t<const Range>>,
                  std::ranges::range_value_t<const Range>> &&
    std::convertible_to<const std::ranges::range_reference_t<const Range>&,
                        std::ranges::range_value_t<const Range>>;

template <typename Range, typename Element>
void print_element(std::ostream& os, const Element& element) {
  if constexpr (arithmetic_proxy_range<Range>) {
    sueve::print_value(
        os, static_cast<std::ranges::range_value_t<const Range>>(element));
  } else {
    sueve::print_value(os, element);
  }
}

template <typename T>
void print_range(std::ostream& os, const T& range) {
  std::size_t count = 0;
  os << '{';
  for (const auto& element : range) {
    if (count == MAX_PRINTED_ELEMENTS) {
      os << ", ...";
      break;
    }
    os << (count == 0 ? " " : ", ");
    detail::print_element<T>(os, element);
    ++count;
  }
  os << (count == 0 ? "}" : " }");
}

template <typename T>
void print_fallback(std::ostream& os, const T& value) {
  if constexpr (std::is_trivially_copyable_v<T> && !std::is_volatile_v<T>) {
    print_object_bytes(os, std::as_bytes(std::span(std::addressof(value), 1)));
  } else {
    os << "<unprintable object>";
  }
}

template <PrintRule Rule, typename T>
void print_by_interface(std::ostream& os, const T& value) {
  if constexpr (Rule == PrintRule::STREAM) {
    detail::print_streamed(os, value);
  } else if constexpr (Rule == PrintRule::OPTIONAL_VALUE) {
    detail::print_optional(os, value);
  } else if constexpr (Rule == PrintRule::TUPLE) {
    detail::print_tuple(os, value);
  } else if constexpr (Rule == PrintRule::RANGE) {
    detail::print_range(os, value);
  } else {
    static_assert(Rule == PrintRule::FALLBACK);
    detail::print_fallback(os, value);
  }
}

}  // namespace detail

template <typename T>
void print_value(std::ostream& os, const T& value) {
  using detail::PrintRule;
  constexpr PrintRule rule = detail::PRINT_RULE<T>;
  if constexpr (rule == PrintRule::CUSTOM) {
    detail::adl::print_custom(os, value);
  } else if constexpr (rule == PrintRule::BOOL) {
    detail::print_bool(os, value);
  } else if constexpr (rule == PrintRule::CHARACTER) {
    detail::print_character(os, value);
  } else if constexpr (rule == PrintRule::BYTE) {
    detail::print_byte(os, value);
  } else if constexpr (rule == PrintRule::STRING) {
    detail::print_string_like(os, value);
  } else if constexpr (rule == PrintRule::POINTER) {
    detail::print_pointer(os, value);
  } else if constexpr (rule == PrintRule::FLOATING) {
    detail::print_floating(os, value);
  } else if constexpr (rule == PrintRule::ENUMERATION) {
    detail::print_enumeration(os, value);
  } else {
    detail::print_by_interface<rule>(os, value);
  }
}

}  // namespace sueve

#endif  // SUEVE_CORE_PRINTER_HPP
