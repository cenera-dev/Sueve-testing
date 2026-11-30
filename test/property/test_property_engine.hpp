#ifndef TEST_PROPERTY_ENGINE_HPP
#define TEST_PROPERTY_ENGINE_HPP

#include <cstdint>
#include <random>

namespace sueve_test {

inline std::mt19937_64 engine_with(std::uint64_t seed) {
  return std::mt19937_64{seed};
}

}  // namespace sueve_test

#endif  // TEST_PROPERTY_ENGINE_HPP
