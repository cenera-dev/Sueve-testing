#include "sueve/sueve_property_generate.hpp"

#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <source_location>
#include <type_traits>

#include "property/sueve_property_choices.hpp"
#include "property/sueve_property_draw.hpp"
#include "sueve/sueve_core_context.hpp"

namespace sueve {

namespace {

// By its bits: with fast math, MSVC and GCC can remove a comparison with
// infinity or NaN. Clang can also remove this.
bool is_finite(double value) {
  constexpr std::uint64_t exponent = 0x7ff0000000000000U;
  return (std::bit_cast<std::uint64_t>(value) & exponent) != exponent;
}

// By its bits: the value can be -0.0, and fast math can ignore the sign.
template <typename T>
T without_sign_of_zero(T value) {
  using Bits = std::conditional_t<sizeof(T) == sizeof(std::uint32_t),
                                  std::uint32_t, std::uint64_t>;
  constexpr Bits sign = ~(std::numeric_limits<Bits>::max() >> 1U);
  return std::bit_cast<Bits>(value) == sign ? T{0} : value;
}

template <typename T>
bool is_ordered(T low, T high, const std::source_location& location) {
  if (low <= high) {
    return true;
  }
  report_failure(location, true,
                 "Source: the low bound is above the high bound.");
  return false;
}

bool are_finite(double low, double high, const std::source_location& location) {
  if (is_finite(low) && is_finite(high)) {
    return true;
  }
  report_failure(location, true, "Source: a bound is not finite.");
  return false;
}

template <typename T>
T real_in_range(detail::ChoiceStream& choices, T low, T high,
                const std::source_location& location) {
  if (!are_finite(low, high, location)) {
    return T{0};
  }
  if (!is_ordered(low, high, location)) {
    return low;
  }
  return without_sign_of_zero(
      static_cast<T>(detail::draw_real(choices, low, high)));
}

}  // namespace

Source::Source(detail::ChoiceStream& choices) : _choices(choices) {}

bool Source::boolean() { return detail::draw_boolean(_choices); }

std::size_t Source::size(std::size_t max) {
  return detail::draw_size(_choices, max);
}

std::int64_t Source::signed_integer(std::int64_t low, std::int64_t high,
                                    const std::source_location& location) {
  return is_ordered(low, high, location)
             ? detail::draw_signed(_choices, low, high)
             : low;
}

std::uint64_t Source::unsigned_integer(std::uint64_t low, std::uint64_t high,
                                       const std::source_location& location) {
  return is_ordered(low, high, location)
             ? detail::draw_unsigned(_choices, low, high)
             : low;
}

double Source::real_number(double low, double high,
                           const std::source_location& location) {
  return real_in_range(_choices, low, high, location);
}

float Source::real_number(float low, float high,
                          const std::source_location& location) {
  return real_in_range(_choices, low, high, location);
}

}  // namespace sueve
