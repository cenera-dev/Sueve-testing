#ifndef SUEVE_PROPERTY_DRAW_HPP
#define SUEVE_PROPERTY_DRAW_HPP

#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <type_traits>

#include "property/sueve_property_choices.hpp"

// Each function makes one choice. The choice 0 gives false, an empty size or
// the number that is closest to 0. `low` must not be above `high`.
namespace sueve::detail {

bool draw_boolean(ChoiceStream& choices);

// Uniform. A smaller choice is never farther from 0. At an equal distance, the
// positive value has the smaller choice: 0, 1, -1, 2, -2.
std::int64_t draw_signed(ChoiceStream& choices, std::int64_t low,
                         std::int64_t high);
std::uint64_t draw_unsigned(ChoiceStream& choices, std::uint64_t low,
                            std::uint64_t high);

// The bounds must be finite, and the value is finite. The range has 2^53 steps
// with both bounds. A range around 0 divides them between its two sides by
// their length, rounded to at least one step for each side. The steps of one
// side are equal, but a very short side can have steps of a different length.
// On one side, a smaller choice is never farther from 0. Between the sides, it
// can be.
double draw_real(ChoiceStream& choices, double low, double high);

std::size_t draw_size(ChoiceStream& choices, std::size_t max);

// The functions below use only the bits. Fast math can ignore the sign of zero,
// and a mode of the processor can make a subnormal operand 0.

template <typename T>
using RealBits = std::conditional_t<sizeof(T) == sizeof(std::uint32_t),
                                    std::uint32_t, std::uint64_t>;

template <typename T>
constexpr RealBits<T> REAL_SIGN =
    ~(std::numeric_limits<RealBits<T>>::max() >> 1U);

template <typename T>
T without_sign_of_zero(T value) {
  return std::bit_cast<RealBits<T>>(value) == REAL_SIGN<T> ? T{0} : value;
}

// Has the order of the finite numbers. The two zeros have the same key.
template <typename T>
std::int64_t ordered_key(T value) {
  const auto bits = std::bit_cast<RealBits<T>>(value);
  const auto magnitude = static_cast<std::int64_t>(bits & ~REAL_SIGN<T>);
  return (bits & REAL_SIGN<T>) == 0 ? magnitude : -magnitude;
}

template <typename T>
T placed_in_range(T value, T low, T high) {
  const std::int64_t key = ordered_key(value);
  if (key < ordered_key(low)) {
    value = low;
  } else if (key > ordered_key(high)) {
    value = high;
  }
  return without_sign_of_zero(value);
}

}  // namespace sueve::detail

#endif  // SUEVE_PROPERTY_DRAW_HPP
