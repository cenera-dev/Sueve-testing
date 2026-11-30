#include <cstdint>
#include <limits>

#include "property/sueve_property_seed.hpp"
#include "sueve/sueve_core_test_case.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

using sueve::TestCase;
using sueve::detail::case_stream_seed;

constexpr TestCase CASE{.suite = "Suite", .name = "Name"};
constexpr std::uint64_t HASH_OF_FULL_NAME = 0xd3d0f0a20e7d9688U;
constexpr std::uint64_t LARGEST = std::numeric_limits<std::uint64_t>::max();

TEST(PropertySeedTest, HashesTheFullName) {
  EXPECT_EQ(case_stream_seed(CASE, 0, 0), HASH_OF_FULL_NAME);
}

TEST(PropertySeedTest, HashesBytesWithoutASign) {
  constexpr TestCase other{.suite = "S\xc3\xbcite", .name = "Name"};
  EXPECT_EQ(case_stream_seed(other, 0, 0), 0x2b6ed7c42c388b50U);
}

TEST(PropertySeedTest, CombinesTheHashWithTheRunSeed) {
  EXPECT_EQ(case_stream_seed(CASE, 0xff, 0), HASH_OF_FULL_NAME ^ 0xffU);
  EXPECT_EQ(case_stream_seed(CASE, LARGEST, 0), ~HASH_OF_FULL_NAME);
}

TEST(PropertySeedTest, AddsTheRepeatIndexToTheRunSeed) {
  EXPECT_EQ(case_stream_seed(CASE, 0xff, 1), HASH_OF_FULL_NAME ^ 0x100U);
}

TEST(PropertySeedTest, WrapsAround) {
  EXPECT_EQ(case_stream_seed(CASE, LARGEST, 3), HASH_OF_FULL_NAME ^ 2U);
}

}  // namespace
