#ifndef SUEVE_PROPERTY_SEED_HPP
#define SUEVE_PROPERTY_SEED_HPP

#include <cstdint>

#include "sueve/sueve_core_test_case.hpp"

namespace sueve::detail {

// The hash of the full name, exclusive-or the sum of the run seed and the
// repeat index. The sum can wrap around. Run seed s + i with repeat index 0
// gives the seed of run seed s with repeat index i.
std::uint64_t case_stream_seed(const TestCase& test_case,
                               std::uint64_t run_seed, int repeat_index);

}  // namespace sueve::detail

#endif  // SUEVE_PROPERTY_SEED_HPP
