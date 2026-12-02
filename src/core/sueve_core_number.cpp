#include "core/sueve_core_number.hpp"

#include <algorithm>
#include <bit>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace sueve::detail {

namespace {

using DoubleLimits = std::numeric_limits<double>;

static_assert(DoubleLimits::is_iec559 && DoubleLimits::digits == 53);

constexpr int FRACTION_BITS = DoubleLimits::digits - 1;
constexpr std::int64_t MIN_EXPONENT = DoubleLimits::min_exponent - 1;
constexpr std::int64_t MAX_EXPONENT = DoubleLimits::max_exponent - 1;
constexpr std::uint64_t INFINITY_BITS = 0x7FF0'0000'0000'0000;
constexpr std::uint64_t SIGN_BIT = 0x8000'0000'0000'0000;

// A value exactly between two doubles has 768 digits or fewer, so one digit in
// the place of all later digits gives the same rounding.
constexpr std::size_t MAX_DIGITS = 800;

// A value of 1e310 or more becomes infinity, and one below 1e-330 becomes zero.
constexpr std::int64_t MIN_MAGNITUDE = -330;
constexpr std::int64_t MAX_MAGNITUDE = 310;

class Natural {
 public:
  Natural() = default;
  explicit Natural(std::uint32_t value) { multiply_add(1, value); }

  void multiply_add(std::uint32_t factor, std::uint32_t addend) {
    std::uint64_t carry = addend;
    for (std::uint32_t& limb : _limbs) {
      carry += std::uint64_t{limb} * factor;
      limb = static_cast<std::uint32_t>(carry);
      carry >>= LIMB_BITS;
    }
    if (carry != 0) {
      _limbs.push_back(static_cast<std::uint32_t>(carry));
    }
  }

  void multiply(std::uint32_t factor) { multiply_add(factor, 0); }

  void subtract(const Natural& smaller) {
    std::uint64_t borrow = 0;
    for (std::size_t index = 0; index < _limbs.size(); ++index) {
      const std::uint64_t difference =
          std::uint64_t{_limbs[index]} - smaller.limb(index) - borrow;
      _limbs[index] = static_cast<std::uint32_t>(difference);
      borrow = difference >> ((2 * LIMB_BITS) - 1);
    }
    while (!_limbs.empty() && _limbs.back() == 0) {
      _limbs.pop_back();
    }
  }

  [[nodiscard]] std::int64_t bit_width_of_positive() const {
    return (std::int64_t{LIMB_BITS} * std::ssize(_limbs)) -
           std::countl_zero(_limbs.back());
  }

  friend std::strong_ordering operator<=>(const Natural& a, const Natural& b) {
    if (a._limbs.size() != b._limbs.size()) {
      return a._limbs.size() <=> b._limbs.size();
    }
    return std::lexicographical_compare_three_way(
        a._limbs.rbegin(), a._limbs.rend(), b._limbs.rbegin(), b._limbs.rend());
  }

 private:
  static constexpr int LIMB_BITS = 32;

  [[nodiscard]] std::uint32_t limb(std::size_t index) const {
    return index < _limbs.size() ? _limbs[index] : 0;
  }

  // The lowest limb is first. The last limb is not zero.
  std::vector<std::uint32_t> _limbs;
};

template <std::uint32_t Base>
void multiply_by_power(Natural& value, std::int64_t exponent) {
  constexpr std::uint32_t largest_factor =
      std::numeric_limits<std::uint32_t>::max() / Base;
  while (exponent > 0) {
    std::uint32_t factor = 1;
    for (; exponent > 0 && factor <= largest_factor; --exponent) {
      factor *= Base;
    }
    value.multiply(factor);
  }
}

// The value is the digits, multiplied by ten to the power of the exponent.
struct Decimal {
  bool is_negative = false;
  std::string digits;
  std::int64_t exponent = 0;
};

bool skip(std::string_view& text, char character) {
  if (!text.starts_with(character)) {
    return false;
  }
  text.remove_prefix(1);
  return true;
}

std::string_view take_digits(std::string_view& text) {
  const std::string_view digits =
      text.substr(0, text.find_first_not_of("0123456789"));
  text.remove_prefix(digits.size());
  return digits;
}

std::optional<std::int64_t> take_exponent(std::string_view& text) {
  const bool is_negative = skip(text, '-');
  if (!is_negative) {
    skip(text, '+');
  }
  const std::string_view digits = take_digits(text);
  if (digits.empty()) {
    return std::nullopt;
  }
  // 64 bits also have space for this maximum and the size of each text.
  std::int32_t exponent = std::numeric_limits<std::int32_t>::max();
  parse_number(digits, exponent);
  return is_negative ? -std::int64_t{exponent} : std::int64_t{exponent};
}

std::optional<Decimal> read_decimal(std::string_view text) {
  Decimal decimal;
  decimal.is_negative = skip(text, '-');
  decimal.digits = take_digits(text);
  if (skip(text, '.')) {
    const std::string_view fraction = take_digits(text);
    decimal.digits += fraction;
    decimal.exponent = -std::ssize(fraction);
  }
  if (decimal.digits.empty()) {
    return std::nullopt;
  }
  if (skip(text, 'e') || skip(text, 'E')) {
    const std::optional<std::int64_t> exponent = take_exponent(text);
    if (!exponent.has_value()) {
      return std::nullopt;
    }
    decimal.exponent += *exponent;
  }
  return text.empty() ? std::optional{std::move(decimal)} : std::nullopt;
}

void resize_digits(Decimal& decimal, std::size_t size) {
  decimal.exponent += std::ssize(decimal.digits);
  decimal.digits.resize(size);
  decimal.exponent -= std::ssize(decimal.digits);
}

void simplify(Decimal& decimal) {
  decimal.digits.erase(0, decimal.digits.find_first_not_of('0'));
  resize_digits(decimal, decimal.digits.find_last_not_of('0') + 1);
  if (decimal.digits.size() > MAX_DIGITS) {
    resize_digits(decimal, MAX_DIGITS);
    decimal.digits.back() = '1';
  }
}

struct Ratio {
  Natural numerator;
  Natural denominator{1};
};

Ratio exact_ratio(const Decimal& decimal) {
  Ratio ratio;
  for (const char digit : decimal.digits) {
    ratio.numerator.multiply_add(10, static_cast<std::uint32_t>(digit - '0'));
  }
  multiply_by_power<10>(ratio.numerator, decimal.exponent);
  multiply_by_power<10>(ratio.denominator, -decimal.exponent);
  return ratio;
}

// Makes the ratio 1 or more and below 2, and returns the exponent of two that
// it removed.
std::int64_t remove_exponent(Ratio& ratio) {
  std::int64_t exponent = ratio.numerator.bit_width_of_positive() -
                          ratio.denominator.bit_width_of_positive();
  multiply_by_power<2>(ratio.denominator, exponent);
  multiply_by_power<2>(ratio.numerator, -exponent);
  if (ratio.numerator < ratio.denominator) {
    ratio.numerator.multiply(2);
    --exponent;
  }
  return exponent;
}

// Rounds to the nearest integer, and a value in the middle to the even one.
std::uint64_t rounded_bits(Ratio ratio, std::int64_t count) {
  std::uint64_t bits = 0;
  for (; count > 0; --count) {
    bits *= 2;
    if (ratio.numerator >= ratio.denominator) {
      ratio.numerator.subtract(ratio.denominator);
      ++bits;
    }
    ratio.numerator.multiply(2);
  }
  const bool is_odd = bits % 2 != 0;
  const bool rounds_up = is_odd ? ratio.numerator >= ratio.denominator
                                : ratio.numerator > ratio.denominator;
  return rounds_up ? bits + 1 : bits;
}

// A carry of the rounding goes into the exponent, also to infinity.
std::uint64_t nearest_double_bits(Ratio ratio) {
  const std::int64_t exponent = remove_exponent(ratio);
  if (exponent > MAX_EXPONENT) {
    return INFINITY_BITS;
  }
  if (exponent < MIN_EXPONENT - DoubleLimits::digits) {
    return 0;
  }
  const std::int64_t normal_exponent = std::max(exponent, MIN_EXPONENT);
  const std::int64_t lost_bits = normal_exponent - exponent;
  const auto exponent_field =
      static_cast<std::uint64_t>(normal_exponent - MIN_EXPONENT);
  return (exponent_field << FRACTION_BITS) +
         rounded_bits(std::move(ratio), DoubleLimits::digits - lost_bits);
}

std::uint64_t magnitude_bits(const Decimal& decimal) {
  const std::int64_t magnitude = decimal.exponent + std::ssize(decimal.digits);
  if (magnitude > MAX_MAGNITUDE) {
    return INFINITY_BITS;
  }
  return magnitude < MIN_MAGNITUDE ? 0
                                   : nearest_double_bits(exact_ratio(decimal));
}

}  // namespace

bool parse_number(std::string_view text, double& number) {
  std::optional<Decimal> decimal = read_decimal(text);
  if (!decimal.has_value()) {
    return false;
  }
  simplify(*decimal);
  const bool is_zero = decimal->digits.empty();
  const std::uint64_t bits = is_zero ? 0 : magnitude_bits(*decimal);
  if (bits >= INFINITY_BITS || (bits == 0 && !is_zero)) {
    return false;
  }
  number = std::bit_cast<double>(decimal->is_negative ? bits | SIGN_BIT : bits);
  return true;
}

}  // namespace sueve::detail
