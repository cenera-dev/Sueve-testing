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

// By its bits, because fast math can ignore the sign.
template <typename T>
T without_sign_of_zero(T value) {
  using Bits = std::conditional_t<sizeof(T) == sizeof(std::uint32_t),
                                  std::uint32_t, std::uint64_t>;
  constexpr Bits sign = ~(std::numeric_limits<Bits>::max() >> 1U);
  return std::bit_cast<Bits>(value) == sign ? T{0} : value;
}

}  // namespace sueve::detail

#endif  // SUEVE_PROPERTY_DRAW_HPP
