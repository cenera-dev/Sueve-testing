#ifndef SUEVE_PROPERTY_REAL_HPP
#define SUEVE_PROPERTY_REAL_HPP

#include <bit>
#include <cstdint>
#include <limits>
#include <type_traits>

// These functions use only the bits. Fast math can ignore the sign of zero, and
// a mode of the processor can make a subnormal operand 0.
namespace sueve::detail {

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

// A subnormal float is a multiple of the smallest one, and as a double it is
// not subnormal.
inline double widened(float value) {
  constexpr std::int64_t smallest_normal = 0x00800000;
  constexpr double smallest_float = 0x1p-149;
  const std::int64_t key = ordered_key(value);
  return -smallest_normal < key && key < smallest_normal
             ? static_cast<double>(key) * smallest_float
             : static_cast<double>(value);
}

}  // namespace sueve::detail

#endif  // SUEVE_PROPERTY_REAL_HPP
