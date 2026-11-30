#include "sueve/sueve_property_generate.hpp"

#include <bit>
#include <cstddef>
#include <cstdint>
#include <source_location>

#include "property/sueve_property_choices.hpp"
#include "property/sueve_property_draw.hpp"
#include "sueve/sueve_core_context.hpp"

namespace sueve {

namespace {

// By its bits: with fast math, a compiler can remove a comparison with
// infinity or NaN.
bool is_finite(double value) {
  constexpr std::uint64_t exponent = 0x7ff0000000000000U;
  return (std::bit_cast<std::uint64_t>(value) & exponent) != exponent;
}

// By its bits: the value can be -0.0, and fast math can ignore the sign.
float without_sign_of_zero(float value) {
  constexpr std::uint32_t sign = 0x80000000U;
  return std::bit_cast<std::uint32_t>(value) == sign ? 0.0F : value;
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
  if (!are_finite(low, high, location)) {
    return 0.0;
  }
  return is_ordered(low, high, location)
             ? detail::draw_real(_choices, low, high)
             : low;
}

float Source::real_number(float low, float high,
                          const std::source_location& location) {
  const double value = real_number(static_cast<double>(low),
                                   static_cast<double>(high), location);
  return without_sign_of_zero(static_cast<float>(value));
}

}  // namespace sueve
