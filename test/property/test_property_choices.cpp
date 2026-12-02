#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <random>
#include <type_traits>

#include "property/sueve_property_choices.hpp"
#include "property/test_property_engine.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

using sueve::detail::Choices;
using sueve::detail::ChoiceStream;
using sueve_test::engine_with;

constexpr std::uint64_t LARGEST = std::numeric_limits<std::uint64_t>::max();

static_assert(!std::is_copy_constructible_v<ChoiceStream>);
static_assert(!std::is_copy_assignable_v<ChoiceStream>);

// Calculated with another implementation of the engine and of the mapping.
TEST(PropertyChoicesTest, EngineGivesFixedChoices) {
  constexpr std::array<std::uint64_t, 9> largest{
      1, 5, 0, 9, 16, 1000, 0x100000000U, 0x8000000000000000U, LARGEST};
  std::mt19937_64 engine = engine_with(42);
  ChoiceStream choices(engine);
  for (const std::uint64_t value : largest) {
    choices.choose(value);
  }
  EXPECT_EQ(choices.recorded(),
            (Choices{0, 0, 0, 5, 0, 0x100, 0x2eb9fcb6, 0x63e8cae041677d61U,
                     0x32b846d0bbd3f4b}));
  EXPECT_EQ(engine(), 0x861191c96090b446U);
}

TEST(PropertyChoicesTest, EachChoiceHasTheSameProbability) {
  std::mt19937_64 engine = engine_with(1);
  ChoiceStream choices(engine);
  std::array<int, 3> counts{};
  for (int draw = 0; draw < 30'000; ++draw) {
    const std::uint64_t choice = choices.choose(2);
    ASSERT_LE(choice, 2U);
    ++counts.at(static_cast<std::size_t>(choice));
  }
  for (const int count : counts) {
    EXPECT_NEAR(count, 10'000, 300);
  }
}

TEST(PropertyChoicesTest, StreamsOfOneEngineContinueIt) {
  std::mt19937_64 engine = engine_with(42);
  std::mt19937_64 expected = engine_with(42);
  ChoiceStream first(engine);
  EXPECT_EQ(first.choose(LARGEST), expected());
  ChoiceStream second(engine);
  EXPECT_EQ(second.choose(LARGEST), expected());
  EXPECT_EQ(second.recorded().size(), 1U);
}

TEST(PropertyChoicesTest, OnlyPossibleChoiceTakesNoNumberOfTheEngine) {
  std::mt19937_64 engine = engine_with(42);
  std::mt19937_64 expected = engine_with(42);
  ChoiceStream choices(engine);
  EXPECT_EQ(choices.choose(0), 0U);
  EXPECT_EQ(choices.choose(LARGEST), expected());
}

TEST(PropertyChoicesTest, ChoiceIsTheRecordedOne) {
  std::mt19937_64 engine = engine_with(42);
  ChoiceStream choices(engine);
  const std::uint64_t first = choices.choose(1000);
  const std::uint64_t second = choices.choose(1000);
  EXPECT_EQ(choices.recorded(), (Choices{first, second}));
}

TEST(PropertyChoicesTest, ReplayGivesTheChoicesInOrder) {
  ChoiceStream choices(Choices{3, 1, 2});
  EXPECT_EQ(choices.choose(9), 3U);
  EXPECT_EQ(choices.choose(9), 1U);
  EXPECT_EQ(choices.choose(9), 2U);
  EXPECT_EQ(choices.recorded(), (Choices{3, 1, 2}));
}

TEST(PropertyChoicesTest, ReplayOfARecordGivesTheSameRecord) {
  std::mt19937_64 engine = engine_with(42);
  ChoiceStream first(engine);
  for (std::uint64_t largest = 0; largest < 50; ++largest) {
    first.choose(largest);
  }
  ChoiceStream second(first.recorded());
  for (std::uint64_t largest = 0; largest < 50; ++largest) {
    second.choose(largest);
  }
  EXPECT_EQ(second.recorded(), first.recorded());
}

TEST(PropertyChoicesTest, ReplayLimitsAChoiceToItsDraw) {
  ChoiceStream choices(Choices{LARGEST, 5, 5, 5});
  EXPECT_EQ(choices.choose(LARGEST), LARGEST);
  EXPECT_EQ(choices.choose(5), 5U);
  EXPECT_EQ(choices.choose(4), 4U);
  EXPECT_EQ(choices.choose(0), 0U);
  EXPECT_EQ(choices.recorded(), (Choices{LARGEST, 5, 4, 0}));
}

TEST(PropertyChoicesTest, ReplayGivesZeroAfterTheLastChoice) {
  ChoiceStream choices(Choices{7});
  EXPECT_EQ(choices.choose(9), 7U);
  EXPECT_EQ(choices.choose(9), 0U);
  EXPECT_EQ(choices.choose(LARGEST), 0U);
  EXPECT_EQ(choices.recorded(), (Choices{7, 0, 0}));
}

TEST(PropertyChoicesTest, EmptyReplayGivesZero) {
  ChoiceStream choices(Choices{});
  EXPECT_EQ(choices.recorded(), Choices{});
  EXPECT_EQ(choices.choose(9), 0U);
}

constexpr std::uint64_t MAX_ZEROS = ChoiceStream::MAX_ZEROS_AFTER_REPLAY;

std::uint64_t zeros_after(ChoiceStream& choices) {
  std::uint64_t zeros = 0;
  while (zeros <= MAX_ZEROS && choices.choose(LARGEST) == 0) {
    ++zeros;
  }
  return zeros;
}

TEST(PropertyChoicesTest, ReplayGivesAFixedSequenceAfterManyZeros) {
  static_assert(MAX_ZEROS == 100'000);
  ChoiceStream choices(Choices{7, 0});
  EXPECT_EQ(choices.choose(9), 7U);
  EXPECT_EQ(choices.choose(9), 0U);
  EXPECT_EQ(zeros_after(choices), MAX_ZEROS);
  std::mt19937_64 fixed = engine_with(std::mt19937_64::default_seed);
  EXPECT_EQ(choices.recorded().back(), fixed());
  EXPECT_EQ(choices.choose(LARGEST), fixed());
  EXPECT_EQ(choices.recorded().size(), MAX_ZEROS + 4);
}

TEST(PropertyChoicesTest, AStreamOfAnEngineHasNoLimitOfZeros) {
  std::mt19937_64 engine = engine_with(42);
  ChoiceStream choices(engine);
  for (std::uint64_t draw = 0; draw <= MAX_ZEROS; ++draw) {
    ASSERT_EQ(choices.choose(0), 0U);
  }
  EXPECT_EQ(choices.choose(LARGEST), engine_with(42)());
}

}  // namespace
