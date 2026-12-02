#include "property/sueve_property_shrink.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>

#include "property/sueve_property_case.hpp"
#include "property/sueve_property_choices.hpp"

namespace sueve::detail {

namespace {

constexpr std::size_t MAX_DELETED_CHOICES = 4;
constexpr std::array<std::uint64_t, 2> PAIR_DECREASES{1, 2};
constexpr int HIGHEST_PAIR_BIT = 63;
constexpr int PAIR_BIT_STEP = 4;

bool is_simpler(const Choices& choices, const Choices& than) {
  return choices.size() != than.size() ? choices.size() < than.size()
                                       : choices < than;
}

Choices without(const Choices& choices, std::size_t start, std::size_t length) {
  Choices shorter = choices;
  const auto first = shorter.begin() + static_cast<std::ptrdiff_t>(start);
  shorter.erase(first, first + static_cast<std::ptrdiff_t>(length));
  return shorter;
}

Choices with(const Choices& choices, std::size_t index, std::uint64_t value) {
  Choices changed = choices;
  changed[index] = value;
  return changed;
}

// A choice between the two in whole units, or none when they are neighbours.
std::optional<std::uint64_t> middle_choice(std::uint64_t passing,
                                           std::uint64_t failing,
                                           std::uint64_t unit) {
  const std::uint64_t steps =
      failing > passing ? (failing - passing) / unit : 0;
  if (steps < 2) {
    return std::nullopt;
  }
  return passing + ((steps / 2) * unit);
}

class Shrinker {
 public:
  Shrinker(CaseResult failed, std::size_t max_runs, CaseRunner& runner)
      : _max_runs(max_runs), _runner(runner) {
    _result.smallest = std::move(failed);
  }

  ShrinkResult run() {
    while (can_try() && (shrinks_by_simple_steps() || shrinks_by_a_pair())) {
    }
    return std::move(_result);
  }

 private:
  const Choices& current() const { return _result.smallest.choices; }

  bool can_try() const { return _result.runs < _max_runs && _runner.can_run(); }

  bool keeps(Choices candidate) {
    ++_result.runs;
    CaseResult result = _runner.run(std::move(candidate));
    if (result.status != CaseStatus::FAILED ||
        !is_simpler(result.choices, current())) {
      return false;
    }
    _result.smallest = std::move(result);
    ++_result.shrinks;
    return true;
  }

  bool shrinks_by_simple_steps() {
    const std::size_t shrinks = _result.shrinks;
    delete_choices();
    set_choices_to_zero();
    bisect_choices();
    return _result.shrinks != shrinks;
  }

  void delete_choices() {
    for (std::size_t length = MAX_DELETED_CHOICES; length > 0; --length) {
      std::size_t start = 0;
      while (start + length <= current().size() && can_try()) {
        if (!keeps(without(current(), start, length))) {
          ++start;
        }
      }
    }
  }

  void set_choices_to_zero() {
    for (std::size_t index = 0; index < current().size() && can_try();
         ++index) {
      if (current()[index] != 0) {
        keeps(with(current(), index, 0));
      }
    }
  }

  void bisect_choices() {
    for (std::size_t index = 0; index < current().size(); ++index) {
      bisect(index, 2);
      bisect(index, 1);
    }
  }

  bool can_change(std::size_t index) const {
    return index < current().size() && can_try();
  }

  // The steps keep the remainder of the unit: in units of 2, a signed number
  // keeps its sign.
  void bisect(std::size_t index, std::uint64_t unit) {
    if (!can_change(index)) {
      return;
    }
    std::uint64_t passing = current()[index] % unit;
    if (passing == current()[index] || keeps(with(current(), index, passing))) {
      return;
    }
    while (can_change(index)) {
      const std::optional<std::uint64_t> middle =
          middle_choice(passing, current()[index], unit);
      if (!middle) {
        return;
      }
      if (!keeps(with(current(), index, *middle))) {
        passing = *middle;
      }
    }
  }

  bool shrinks_by_a_pair() {
    for (std::size_t index = 0; index + 1 < current().size(); ++index) {
      for (const std::uint64_t decrease : PAIR_DECREASES) {
        if (current()[index] >= decrease &&
            shrinks_by_a_pair(index, decrease)) {
          return true;
        }
      }
    }
    return false;
  }

  bool shrinks_by_a_pair(std::size_t index, std::uint64_t decrease) {
    for (int bit = HIGHEST_PAIR_BIT; bit > 0; bit -= PAIR_BIT_STEP) {
      const std::uint64_t power = std::uint64_t{1} << bit;
      for (const std::uint64_t next : {power, power + 1}) {
        if (!can_try()) {
          return false;
        }
        Choices candidate = with(current(), index, current()[index] - decrease);
        candidate[index + 1] = next;
        if (keeps(std::move(candidate))) {
          return true;
        }
      }
    }
    return false;
  }

  std::size_t _max_runs;
  CaseRunner& _runner;
  ShrinkResult _result;
};

}  // namespace

ShrinkResult shrink_case(CaseResult failed, std::size_t max_runs,
                         CaseRunner& runner) {
  return Shrinker(std::move(failed), max_runs, runner).run();
}

}  // namespace sueve::detail
