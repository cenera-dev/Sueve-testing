#ifndef SUEVE_PROPERTY_SEED_HPP
#define SUEVE_PROPERTY_SEED_HPP

#include <cstdint>

#include "sueve/sueve_core_test_case.hpp"

namespace sueve::detail {

// The run seed whose first repeat is the same as the repeat with this index.
// The sum can wrap around. A sum of 0 gives 1, because --seed=0 selects a
// random seed.
std::uint64_t repeat_seed(std::uint64_t run_seed, int repeat_index);

// The hash of the full name, exclusive-or the seed of the repeat.
std::uint64_t case_stream_seed(const TestCase& test_case,
                               std::uint64_t seed_of_repeat);

}  // namespace sueve::detail

#endif  // SUEVE_PROPERTY_SEED_HPP
