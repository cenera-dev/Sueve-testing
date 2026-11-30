#include "property/sueve_property_draw.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>

#include "property/sueve_property_choices.hpp"
#include "property/sueve_property_real.hpp"

namespace sueve::detail {

namespace {

constexpr std::int64_t REAL_STEPS = std::int64_t{1} << 53;

// Wrap-around of the unsigned type gives the correct distance of any two
// bounds, also from INT64_MIN to INT64_MAX.
std::uint64_t distance(std::int64_t low, std::int64_t high) {
  return static_cast<std::uint64_t>(high) - static_cast<std::uint64_t>(low);
}

std::int64_t increased(std::int64_t value, std::uint64_t steps) {
  return static_cast<std::int64_t>(static_cast<std::uint64_t>(value) + steps);
}

std::int64_t decreased(std::int64_t value, std::uint64_t steps) {
  return static_cast<std::int64_t>(static_cast<std::uint64_t>(value) - steps);
}

// 0, 1, -1, 2, -2, until the shorter side of the range ends. Then only the
// longer side continues.
std::int64_t value_around_zero(std::uint64_t choice, std::int64_t low,
                               std::int64_t high) {
  const std::uint64_t below_zero = distance(low, 0);
  const std::uint64_t above_zero = distance(0, high);
  const std::uint64_t shorter = std::min(below_zero, above_zero);
  if (choice > 2 * shorter) {
    const std::uint64_t steps = choice - shorter;
    return above_zero > below_zero ? increased(0, steps) : decreased(0, steps);
  }
  return choice % 2 == 1 ? increased(0, (choice / 2) + 1)
                         : decreased(0, choice / 2);
}

struct RealSteps {
  std::int64_t below = 0;
  std::int64_t above = 0;
};

// The larger bound is the divisor: the length of the range and the inverse of
// the ratio could overflow. Both bounds are 0 when they are subnormal and the
// processor makes them 0.
double share_below_zero(double low, double high) {
  const double length_below = -low;
  if (length_below == 0.0 && high == 0.0) {
    return 0.5;
  }
  if (length_below <= high) {
    const double ratio = length_below / high;
    return ratio / (1.0 + ratio);
  }
  return 1.0 / (1.0 + (high / length_below));
}

RealSteps steps_around_zero(double low, double high) {
  const double share = share_below_zero(low, high);
  const auto rounded =
      static_cast<std::int64_t>(share * static_cast<double>(REAL_STEPS));
  const std::int64_t below =
      std::clamp(rounded, std::int64_t{1}, REAL_STEPS - 1);
  return {.below = below, .above = REAL_STEPS - below};
}

RealSteps steps_of_range(double low, double high) {
  if (ordered_key(low) == ordered_key(high)) {
    return {};
  }
  if (ordered_key(low) >= 0) {
    return {.above = REAL_STEPS};
  }
  if (ordered_key(high) <= 0) {
    return {.below = REAL_STEPS};
  }
  return steps_around_zero(low, high);
}

// The same seed must give the same value in each build that calculates with
// double. A compiler can join a multiplication and an addition when the
// processor can, also across statements, and volatile stops that. fma() is not
// exact in all libraries.
double value_at_step(double simplest, double end, std::int64_t step,
                     std::int64_t steps) {
  if (step == steps) {
    return end;
  }
  const double fraction =
      static_cast<double>(step) / static_cast<double>(steps);
  const double length = end - simplest;
  const volatile double offset = length * fraction;
  return simplest + offset;
}

}  // namespace

bool draw_boolean(ChoiceStream& choices) { return choices.choose(1) == 1; }

std::int64_t draw_signed(ChoiceStream& choices, std::int64_t low,
                         std::int64_t high) {
  const std::uint64_t choice = choices.choose(distance(low, high));
  if (low >= 0) {
    return increased(low, choice);
  }
  if (high <= 0) {
    return decreased(high, choice);
  }
  return value_around_zero(choice, low, high);
}

std::uint64_t draw_unsigned(ChoiceStream& choices, std::uint64_t low,
                            std::uint64_t high) {
  return low + choices.choose(high - low);
}

double draw_real(ChoiceStream& choices, double low, double high) {
  const double simplest = placed_in_range(0.0, low, high);
  const RealSteps steps = steps_of_range(low, high);
  const std::int64_t step = draw_signed(choices, -steps.below, steps.above);
  if (step == 0) {
    return simplest;
  }
  const double value = step > 0
                           ? value_at_step(simplest, high, step, steps.above)
                           : value_at_step(simplest, low, -step, steps.below);
  // Another rounding mode can give a value after the bound of its side.
  return placed_in_range(value, low, high);
}

float draw_real(ChoiceStream& choices, float low, float high) {
  const double value = draw_real(choices, widened(low), widened(high));
  return placed_in_range(static_cast<float>(value), low, high);
}

std::size_t draw_size(ChoiceStream& choices, std::size_t max) {
  return static_cast<std::size_t>(choices.choose(max));
}

}  // namespace sueve::detail
