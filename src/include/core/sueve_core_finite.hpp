#ifndef SUEVE_CORE_FINITE_HPP
#define SUEVE_CORE_FINITE_HPP

#include <bit>
#include <cstdint>

namespace sueve::detail {

// Fast math lets the compiler remove std::isfinite(), so only the bits tell.
inline bool is_finite(const double& value) {
  constexpr std::uint64_t exponent_mask = 0x7FF0'0000'0000'0000;
  return (std::bit_cast<std::uint64_t>(value) & exponent_mask) != exponent_mask;
}

}  // namespace sueve::detail

#endif  // SUEVE_CORE_FINITE_HPP
