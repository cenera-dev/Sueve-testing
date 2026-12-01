#include "property/sueve_property_seed.hpp"

#include <cstdint>
#include <string_view>

#include "sueve/sueve_core_test_case.hpp"

namespace sueve::detail {

namespace {

constexpr std::uint64_t FNV_OFFSET_BASIS = 0xcbf29ce484222325U;
constexpr std::uint64_t FNV_PRIME = 0x100000001b3U;

std::uint64_t add_to_hash(std::uint64_t hash, std::string_view text) {
  for (const char character : text) {
    hash ^= static_cast<unsigned char>(character);
    hash *= FNV_PRIME;
  }
  return hash;
}

std::uint64_t full_name_hash(const TestCase& test_case) {
  std::uint64_t hash = add_to_hash(FNV_OFFSET_BASIS, test_case.suite);
  hash = add_to_hash(hash, ".");
  return add_to_hash(hash, test_case.name);
}

}  // namespace

std::uint64_t repeat_seed(std::uint64_t run_seed, int repeat_index) {
  const std::uint64_t sum = run_seed + static_cast<std::uint64_t>(repeat_index);
  return sum == 0 ? 1 : sum;
}

std::uint64_t case_stream_seed(const TestCase& test_case,
                               std::uint64_t seed_of_repeat) {
  return full_name_hash(test_case) ^ seed_of_repeat;
}

}  // namespace sueve::detail
