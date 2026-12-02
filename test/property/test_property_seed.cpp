#include <cstdint>
#include <limits>

#include "property/sueve_property_seed.hpp"
#include "sueve/sueve_core_test_case.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

using sueve::TestCase;
using sueve::detail::case_stream_seed;
using sueve::detail::repeat_seed;

constexpr TestCase CASE{
    .suite = "Suite", .name = "Name", .location = {}, .suite_hooks = {}};
constexpr std::uint64_t HASH_OF_FULL_NAME = 0xd3d0f0a20e7d9688U;
constexpr std::uint64_t LARGEST = std::numeric_limits<std::uint64_t>::max();

TEST(PropertySeedTest, HashesTheFullName) {
  EXPECT_EQ(case_stream_seed(CASE, 0), HASH_OF_FULL_NAME);
}

TEST(PropertySeedTest, HashesBytesWithoutASign) {
  constexpr TestCase other{.suite = "S\xc3\xbcite",
                           .name = "Name",
                           .location = {},
                           .suite_hooks = {}};
  EXPECT_EQ(case_stream_seed(other, 0), 0x2b6ed7c42c388b50U);
}

TEST(PropertySeedTest, CombinesTheHashWithTheSeedOfTheRepeat) {
  EXPECT_EQ(case_stream_seed(CASE, 0xff), HASH_OF_FULL_NAME ^ 0xffU);
  EXPECT_EQ(case_stream_seed(CASE, LARGEST), ~HASH_OF_FULL_NAME);
}

TEST(PropertySeedTest, AddsTheRepeatIndexToTheRunSeed) {
  EXPECT_EQ(repeat_seed(0xff, 0), 0xffU);
  EXPECT_EQ(repeat_seed(0xff, 1), 0x100U);
}

TEST(PropertySeedTest, WrapsAround) { EXPECT_EQ(repeat_seed(LARGEST, 3), 2U); }

TEST(PropertySeedTest, UsesOneForASumOfZero) {
  EXPECT_EQ(repeat_seed(0, 0), 1U);
  EXPECT_EQ(repeat_seed(LARGEST, 1), 1U);
  EXPECT_EQ(repeat_seed(LARGEST, 2), 1U);
}

}  // namespace
