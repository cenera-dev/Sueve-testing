#include "property/sueve_property_choices.hpp"

#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <random>
#include <utility>

namespace sueve::detail {

namespace {

constexpr std::uint64_t ALL_BITS = std::numeric_limits<std::uint64_t>::max();

// Numbers above the range are drawn again, because a remainder would give some
// choices a higher probability. The mask accepts half of the numbers or more.
std::uint64_t random_choice(std::mt19937_64& engine, std::uint64_t largest) {
  if (largest == 0) {
    return 0;
  }
  const std::uint64_t mask = ALL_BITS >> std::countl_zero(largest);
  std::uint64_t choice = engine() & mask;
  while (choice > largest) {
    choice = engine() & mask;
  }
  return choice;
}

}  // namespace

ChoiceStream::ChoiceStream(std::mt19937_64& engine) : _engine(&engine) {}

ChoiceStream::ChoiceStream(Choices replayed) : _replayed(std::move(replayed)) {}

std::uint64_t ChoiceStream::choose(std::uint64_t largest) {
  return _recorded.emplace_back(next_choice(largest));
}

const Choices& ChoiceStream::recorded() const { return _recorded; }

std::uint64_t ChoiceStream::next_choice(std::uint64_t largest) {
  if (_engine == nullptr && has_given_all_zeros()) {
    _engine = &_fixed_engine.emplace(std::mt19937_64::default_seed);
  }
  return _engine != nullptr ? random_choice(*_engine, largest)
                            : replayed_choice(largest);
}

bool ChoiceStream::has_given_all_zeros() const {
  return _recorded.size() == _replayed.size() + MAX_ZEROS_AFTER_REPLAY;
}

std::uint64_t ChoiceStream::replayed_choice(std::uint64_t largest) const {
  const std::size_t position = _recorded.size();
  return position < _replayed.size() ? std::min(_replayed[position], largest)
                                     : 0;
}

}  // namespace sueve::detail
