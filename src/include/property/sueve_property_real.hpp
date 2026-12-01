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

template <typename T>
bool is_nearer_to_zero(T value, T limit) {
  const std::int64_t key = ordered_key(value);
  return -ordered_key(limit) < key && key < ordered_key(limit);
}

// A subnormal float is a multiple of the smallest one, and as a double it is
// not subnormal.
inline double widened(float value) {
  return is_nearer_to_zero(value, std::numeric_limits<float>::min())
             ? static_cast<double>(ordered_key(value)) * 0x1p-149
             : static_cast<double>(value);
}

// The addition rounds to an integer. A compiler can remove it with fast math,
// and volatile stops that. The sign keeps the direction of another rounding
// mode.
inline float subnormal_float(double value) {
  const double integers_only = ordered_key(value) < 0 ? -0x1.8p52 : 0x1.8p52;
  const volatile double sum = (value * 0x1p149) + integers_only;
  const auto multiple = static_cast<std::int32_t>(sum - integers_only);
  const auto magnitude =
      static_cast<std::uint32_t>(multiple < 0 ? -multiple : multiple);
  return std::bit_cast<float>(multiple < 0 ? magnitude | REAL_SIGN<float>
                                           : magnitude);
}

// The inverse of widened(). It rounds as the conversion of the language does,
// but gives no negative zero.
inline float narrowed(double value) {
  return is_nearer_to_zero(value, 0x1p-126) ? subnormal_float(value)
                                            : static_cast<float>(value);
}

}  // namespace sueve::detail

#endif  // SUEVE_PROPERTY_REAL_HPP
