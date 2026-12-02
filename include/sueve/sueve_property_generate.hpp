#ifndef SUEVE_PROPERTY_GENERATE_HPP
#define SUEVE_PROPERTY_GENERATE_HPP

#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <source_location>
#include <string>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

#include "sueve/sueve_core_export.hpp"
#include "sueve/sueve_core_printer.hpp"

namespace sueve {

namespace detail {

class ChoiceStream;
class NestingScope;

template <typename T>
concept source_integer =
    std::integral<T> && std::same_as<T, std::remove_cv_t<T>> &&
    sizeof(T) <= sizeof(std::uint64_t) && !std::same_as<T, bool> &&
    !character<T>;

template <typename T>
concept source_real = one_of<T, float, double>;

}  // namespace detail

// Bounds in the wrong order fail the test case fatally, and the call returns
// its first bound. Shrinking prefers false, small sizes and numbers close to 0.
class SUEVE_API Source {
 public:
  explicit Source(detail::ChoiceStream& choices);
  Source(const Source&) = delete;
  Source& operator=(const Source&) = delete;

  bool boolean();

  template <detail::source_integer T>
  T integer(
      T low, T high,
      const std::source_location& location = std::source_location::current()) {
    if constexpr (std::is_signed_v<T>) {
      return static_cast<T>(signed_integer(low, high, location));
    } else {
      return static_cast<T>(unsigned_integer(low, high, location));
    }
  }

  // The value is finite, and a generated zero is always +0.0. A bound that is
  // NaN or infinite is a fatal failure and gives 0.
  template <detail::source_real T>
  T real(
      T low, T high,
      const std::source_location& location = std::source_location::current()) {
    return real_number(low, high, location);
  }

  // The result can be `max`.
  std::size_t size(std::size_t max);

 private:
  friend class detail::NestingScope;

  std::int64_t signed_integer(std::int64_t low, std::int64_t high,
                              const std::source_location& location);
  std::uint64_t unsigned_integer(std::uint64_t low, std::uint64_t high,
                                 const std::source_location& location);
  double real_number(double low, double high,
                     const std::source_location& location);
  float real_number(float low, float high,
                    const std::source_location& location);

  detail::ChoiceStream& _choices;
  std::size_t _depth = 0;
  std::size_t _elements = 0;
};

namespace detail::adl {

// Stops ordinary lookup here, so only argument-dependent lookup finds generate.
void generate() = delete;

template <typename T>
concept has_generate =
    requires(Source& source) { generate(std::type_identity<T>{}, source); };

template <typename T>
concept has_generator = requires(Source& source) {
  { generate(std::type_identity<T>{}, source) } -> std::same_as<T>;
};

template <typename T>
T call_generator(Source& source) {
  return generate(std::type_identity<T>{}, source);
}

}  // namespace detail::adl

namespace detail {

// Each specialization is a built-in generator.
template <typename T>
class BuiltIn {};

template <typename T>
concept built_in = requires(Source& source) {
  { BuiltIn<T>::generate(source) } -> std::same_as<T>;
};

// A variable, because Clang 22 can give a wrong result for the concept when
// the elements of a container need the concept too.
template <typename T>
inline constexpr bool IS_GENERATED =
    adl::has_generator<T> || (adl::has_generate<T> && built_in<T>);

}  // namespace detail

// A type of your own needs this function in its namespace:
//   T generate(std::type_identity<T>, sueve::Source& source);
// With this form, it also wins over a built-in generator, for example for a
// std::optional<T>. A function that does not return a T is ignored, but one
// that is ambiguous or deleted stops the built-in generator. A template named
// generate with a deduced return type can stop the compilation, and a type that
// the standard library forbids does so, for example std::vector<const int>.
template <typename T>
concept arbitrary =
    std::same_as<T, std::remove_cvref_t<T>> && detail::IS_GENERATED<T>;

namespace detail {

// The first error is about the innermost type that has no generator.
template <typename T>
struct MissingGenerator {
  static_assert(std::same_as<T, std::remove_cvref_t<T>>,
                "a generated type must have no const, volatile or reference");
  static_assert(!std::same_as<T, std::remove_cvref_t<T>> || arbitrary<T>,
                "the type has no generator: declare "
                "T generate(std::type_identity<T>, sueve::Source&) in the "
                "namespace of T");
  static constexpr bool EXPLAINED = true;
};

// A class, not a function: after an error in the instantiation of a function,
// Clang does not see its result as a constant and stops before the next error.
template <typename T, bool = arbitrary<T>>
struct ExplainedGenerator {
  static constexpr bool VALUE = MissingGenerator<T>::EXPLAINED;
};

template <typename T>
struct ExplainedGenerator<T, true> {
  static constexpr bool VALUE = true;
};

template <typename... Elements>
struct MissingInContainer {
  static_assert((ExplainedGenerator<Elements>::VALUE && ...));
  static_assert((arbitrary<Elements> && ...),
                "an element of a standard container has no generator");
  static_assert(!(arbitrary<Elements> && ...),
                "a standard container cannot be generated: each element has a "
                "generator, but an element cannot move, or a generate() of "
                "your own for the container is ambiguous or deleted, or the "
                "default constructor of the type of an empty array is "
                "explicit");
  static constexpr bool EXPLAINED = true;
};

template <typename T, std::size_t Size>
struct MissingGenerator<std::array<T, Size>> : MissingInContainer<T> {};

template <typename First, typename Second>
struct MissingGenerator<std::pair<First, Second>>
    : MissingInContainer<First, Second> {};

template <typename... Ts>
struct MissingGenerator<std::tuple<Ts...>> : MissingInContainer<Ts...> {};

template <typename T>
struct MissingGenerator<std::optional<T>> : MissingInContainer<T> {};

template <typename T>
struct MissingGenerator<std::vector<T>> : MissingInContainer<T> {};

inline constexpr std::size_t MAX_GENERATED_LENGTH = 32;

template <typename T>
T generated(Source& source) {
  if constexpr (!arbitrary<T>) {
    static_assert(MissingGenerator<T>::EXPLAINED);
  } else if constexpr (adl::has_generator<T>) {
    return adl::call_generator<T>(source);
  } else {
    return BuiltIn<T>::generate(source);
  }
}

// A function, because MSVC can refuse a comma expression that gives an
// aggregate that cannot move. One for each index could fill an object file.
template <typename T>
T generated_element(Source& source, std::size_t /*index*/) {
  return generated<T>(source);
}

template <typename T, std::size_t... Indices>
std::array<T, sizeof...(Indices)> generated_array(
    [[maybe_unused]] Source& source,
    std::index_sequence<Indices...> /*indices*/) {
  return {{generated_element<T>(source, Indices)...}};
}

template <typename T>
concept movable_arbitrary = arbitrary<T> && std::move_constructible<T>;

// Each length up to `max` has the same probability.
inline bool has_next_element(Source& source, std::size_t length,
                             std::size_t max) {
  return source.size(max - length) != 0;
}

inline constexpr std::size_t MAX_DEPTH = 6;
inline constexpr std::size_t MAX_ELEMENTS = 10'000;

// Vectors and optionals in others get shorter, and a Source gives a limited
// number of elements, or a type that contains itself could never end. The
// elements are those of vectors and the values of nested optionals.
class NestingScope {
 public:
  explicit NestingScope(Source& source)
      : _source(source), _depth(source._depth) {
    ++_source._depth;
  }
  ~NestingScope() { --_source._depth; }
  NestingScope(const NestingScope&) = delete;
  NestingScope& operator=(const NestingScope&) = delete;

  bool has_next_element(std::size_t length) const {
    const std::size_t max = is_full() ? length : max_length();
    return counted(detail::has_next_element(_source, length, max));
  }

  bool has_value() const {
    if (_depth == 0) {
      return _source.boolean();
    }
    const std::size_t max = _depth < MAX_DEPTH && !is_full() ? 1 : 0;
    return counted(_source.size(max) != 0);
  }

 private:
  bool is_full() const { return _source._elements == MAX_ELEMENTS; }

  bool counted(bool exists) const {
    if (exists) {
      ++_source._elements;
    }
    return exists;
  }

  std::size_t max_length() const {
    return _depth < MAX_DEPTH ? MAX_GENERATED_LENGTH >> _depth : 0;
  }

  Source& _source;
  std::size_t _depth;
};

// min() and max() can be macros of windows.h.
template <source_integer T>
inline constexpr T SMALLEST = std::numeric_limits<T>::lowest();

template <source_integer T>
inline constexpr T LARGEST = static_cast<T>(~SMALLEST<T>);

template <source_integer T>
T edge_integer(Source& source) {
  const bool farther = source.boolean();
  return farther == std::is_signed_v<T> ? SMALLEST<T> : LARGEST<T>;
}

template <source_integer T>
T integer_of_a_bit_length(Source& source) {
  constexpr std::size_t digits = std::numeric_limits<T>::digits;
  const std::size_t unused = digits - source.size(digits);
  const T high = unused == digits ? T{0} : static_cast<T>(LARGEST<T> >> unused);
  const T low = std::is_signed_v<T> ? static_cast<T>(T{0} - high) : T{0};
  return source.integer(low, high);
}

// The complete range finds an overflow, and a bit length finds small numbers.
template <source_integer T>
class BuiltIn<T> {
 public:
  static T generate(Source& source) {
    const std::size_t choice = source.size(15);
    if (choice == 15) {
      return edge_integer<T>(source);
    }
    return choice % 2 == 0 ? integer_of_a_bit_length<T>(source)
                           : source.integer(SMALLEST<T>, LARGEST<T>);
  }
};

template <source_real T>
class BuiltIn<T> {
 public:
  static T generate(Source& source) {
    const auto scale = static_cast<T>(std::uint32_t{1} << source.size(20));
    return source.real(-scale, scale);
  }
};

template <>
class BuiltIn<bool> {
 public:
  static bool generate(Source& source) { return source.boolean(); }
};

// The simplest character is 'a'.
inline char generated_character(Source& source) {
  constexpr std::size_t first = 0x20;
  constexpr std::size_t count = 95;
  const std::size_t offset = source.size(count - 1) + ('a' - first);
  return static_cast<char>(first + (offset % count));
}

template <>
class BuiltIn<std::string> {
 public:
  static std::string generate(Source& source) {
    std::string text;
    while (has_next_element(source, text.size(), MAX_GENERATED_LENGTH)) {
      text += generated_character(source);
    }
    return text;
  }
};

template <movable_arbitrary T>
class BuiltIn<std::vector<T>> {
 public:
  static std::vector<T> generate(Source& source) {
    const NestingScope scope(source);
    std::vector<T> values;
    while (scope.has_next_element(values.size())) {
      values.emplace_back(generated<T>(source));
    }
    return values;
  }
};

// The empty std::array of MSVC contains a T when T has a default constructor,
// and cannot be made when that constructor is explicit.
template <typename T>
concept empty_array_element = !std::is_default_constructible_v<T> ||
                              requires(void (*take)(const T&)) { take({}); };

template <arbitrary T, std::size_t Size>
  requires(Size != 0 || empty_array_element<T>)
class BuiltIn<std::array<T, Size>> {
 public:
  static std::array<T, Size> generate(Source& source) {
    return generated_array<T>(source, std::make_index_sequence<Size>{});
  }
};

template <movable_arbitrary First, movable_arbitrary Second>
class BuiltIn<std::pair<First, Second>> {
 public:
  static std::pair<First, Second> generate(Source& source) {
    return std::pair<First, Second>{generated<First>(source),
                                    generated<Second>(source)};
  }
};

template <movable_arbitrary... Ts>
class BuiltIn<std::tuple<Ts...>> {
 public:
  static std::tuple<Ts...> generate([[maybe_unused]] Source& source) {
    return std::tuple<Ts...>{generated<Ts>(source)...};
  }
};

template <movable_arbitrary T>
class BuiltIn<std::optional<T>> {
 public:
  static std::optional<T> generate(Source& source) {
    const NestingScope scope(source);
    if (!scope.has_value()) {
      return std::nullopt;
    }
    return std::optional<T>{std::in_place, generated<T>(source)};
  }
};

// The conversion from Source makes each built-in generator a worse match than a
// generator of the user with the same types, so the call is not ambiguous.
class BuiltInSource {
 public:
  explicit(false) BuiltInSource(Source& source) : _source(source) {}

  Source& get() const { return _source; }

 private:
  Source& _source;
};

}  // namespace detail

template <detail::built_in T>
T generate(std::type_identity<T> /*type*/, detail::BuiltInSource source) {
  return detail::BuiltIn<T>::generate(source.get());
}

}  // namespace sueve

#endif  // SUEVE_PROPERTY_GENERATE_HPP
