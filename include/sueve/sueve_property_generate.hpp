#ifndef SUEVE_PROPERTY_GENERATE_HPP
#define SUEVE_PROPERTY_GENERATE_HPP

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <source_location>
#include <type_traits>

#include "sueve/sueve_core_export.hpp"
#include "sueve/sueve_core_printer.hpp"

namespace sueve {

namespace detail {

class ChoiceStream;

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
  std::int64_t signed_integer(std::int64_t low, std::int64_t high,
                              const std::source_location& location);
  std::uint64_t unsigned_integer(std::uint64_t low, std::uint64_t high,
                                 const std::source_location& location);
  double real_number(double low, double high,
                     const std::source_location& location);
  float real_number(float low, float high,
                    const std::source_location& location);

  detail::ChoiceStream& _choices;
};

}  // namespace sueve

#endif  // SUEVE_PROPERTY_GENERATE_HPP
