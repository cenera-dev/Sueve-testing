#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <random>
#include <string>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

#include "property/sueve_property_choices.hpp"
#include "property/test_property_engine.hpp"
#include "sueve/sueve_property_generate.hpp"
#include "sueve/sueve_unit.hpp"

namespace generator_for_each_type {

struct Own {};

template <typename T>
  requires std::is_object_v<T>
T generate(std::type_identity<T> /*type*/, sueve::Source& /*source*/) {
  return T{};
}

bool own_bool(sueve::Source& source) {
  return generate(std::type_identity<bool>{}, source);
}

}  // namespace generator_for_each_type

static_assert(!sueve::arbitrary<const generator_for_each_type::Own>);
static_assert(!sueve::arbitrary<volatile generator_for_each_type::Own>);

// With the parameter Source&, the built-in generators would make each call
// ambiguous or win.
namespace generator_for_each_container {

struct Own {};

Own generate(std::type_identity<Own> /*type*/, sueve::Source& /*source*/) {
  return {};
}

template <typename T, typename Other>
std::optional<T> generate(std::type_identity<std::optional<T>> /*type*/,
                          Other& /*source*/) {
  return T{};
}

template <typename First, typename Second>
std::pair<First, Second> generate(
    std::type_identity<std::pair<First, Second>> /*type*/,
    const sueve::Source& /*source*/) {
  return {};
}

template <typename T>
std::vector<T> generate(std::type_identity<std::vector<T>> /*type*/,
                        sueve::Source& /*source*/) {
  return {T{}};
}

}  // namespace generator_for_each_container

namespace generator_for_one_container {

struct Own {
  int value = 0;
};

Own generate(std::type_identity<Own> /*type*/, sueve::Source& /*source*/) {
  return {};
}

std::optional<Own> generate(std::type_identity<std::optional<Own>> /*type*/,
                            sueve::Source& /*source*/) {
  return Own{7};
}

}  // namespace generator_for_one_container

namespace two_generators {

struct Own {};

Own generate(std::type_identity<Own> /*type*/, sueve::Source& /*source*/) {
  return {};
}

template <typename First>
std::pair<First, Own> generate(std::type_identity<std::pair<First, Own>> type,
                               sueve::Source& source);

template <typename Second>
std::pair<Own, Second> generate(std::type_identity<std::pair<Own, Second>> type,
                                sueve::Source& source);

std::optional<Own> generate(std::type_identity<std::optional<Own>> type,
                            sueve::Source& source) = delete;

}  // namespace two_generators

static_assert(sueve::arbitrary<std::pair<two_generators::Own, bool>>);
static_assert(
    !sueve::arbitrary<std::pair<two_generators::Own, two_generators::Own>>);
static_assert(!sueve::arbitrary<std::optional<two_generators::Own>>);

namespace unrelated_functions {

struct Own {
  bool flag = false;
};

Own generate(std::type_identity<Own> /*type*/, sueve::Source& source) {
  return {source.boolean()};
}

template <typename First, typename Second>
void generate(const First& /*first*/, Second&& /*second*/) {}

template <typename First>
int generate(std::type_identity<std::pair<First, Own>> /*type*/,
             sueve::Source& /*source*/) {
  return 0;
}

}  // namespace unrelated_functions

namespace {

using sueve::Source;
using sueve::detail::Choices;
using sueve::detail::ChoiceStream;
using sueve::detail::generated;
using sueve_test::engine_with;

constexpr std::uint64_t LARGEST = std::numeric_limits<std::uint64_t>::max();

struct Digit {
  int value = 0;
  bool operator==(const Digit&) const = default;
};

Digit generate(std::type_identity<Digit> /*type*/, Source& source) {
  return {source.integer(0, 9)};
}

struct MoveOnly {
  std::unique_ptr<int> number;
};

MoveOnly generate(std::type_identity<MoveOnly> /*type*/, Source& source) {
  return {std::make_unique<int>(source.integer(0, 9))};
}

class Pinned {
 public:
  explicit Pinned(int number) : _number(number) {}
  Pinned(const Pinned&) = delete;
  Pinned& operator=(const Pinned&) = delete;

  int number() const { return _number; }

 private:
  int _number;
};

Pinned generate(std::type_identity<Pinned> /*type*/, Source& source) {
  return Pinned(source.integer(0, 9));
}

// With a deleted assignment, MSVC would accept a wrong array generator.
class NoCopy {
 public:
  NoCopy() = default;
  NoCopy(const NoCopy&) = delete;
};

struct PinnedAggregate {
  int number = 0;
  NoCopy no_copy;
};

PinnedAggregate generate(std::type_identity<PinnedAggregate> /*type*/,
                         Source& source) {
  return {.number = source.integer(0, 9), .no_copy = {}};
}

struct Tree {
  std::vector<Tree> children;
};

std::size_t depth_of(const Tree& tree) {
  std::size_t depth = 0;
  for (const Tree& child : tree.children) {
    depth = std::max(depth, depth_of(child) + 1);
  }
  return depth;
}

Tree generate(std::type_identity<Tree> /*type*/, Source& source) {
  return {generate(std::type_identity<std::vector<Tree>>{}, source)};
}

struct Link {
  std::unique_ptr<Link> next;
};

std::size_t length_of(const Link& link) {
  return link.next == nullptr ? 0 : length_of(*link.next) + 1;
}

Link generate(std::type_identity<Link> /*type*/, Source& source) {
  auto next = generate(std::type_identity<std::optional<Link>>{}, source);
  return next.has_value() ? Link{std::make_unique<Link>(std::move(*next))}
                          : Link{};
}

struct Bush {
  std::array<std::vector<Bush>, 4> branches;
};

Bush generate(std::type_identity<Bush> /*type*/, Source& source) {
  return {
      generate(std::type_identity<std::array<std::vector<Bush>, 4>>{}, source)};
}

std::size_t elements_of(const Bush& bush) {
  std::size_t count = 0;
  for (const std::vector<Bush>& branch : bush.branches) {
    for (const Bush& child : branch) {
      count += 1 + elements_of(child);
    }
  }
  return count;
}

// One type for each level, so that an error cannot overflow the stack.
template <std::size_t Levels>
struct Thicket {
  std::size_t descendants = 0;
};

template <std::size_t Levels>
Thicket<Levels> generate(std::type_identity<Thicket<Levels>> /*type*/,
                         Source& source) {
  Thicket<Levels> thicket;
  if constexpr (Levels > 0) {
    using Child = std::optional<Thicket<Levels - 1>>;
    for (int branch = 0; branch < 16; ++branch) {
      const auto child = generate(std::type_identity<Child>{}, source);
      thicket.descendants += child.has_value() ? 1 + child->descendants : 0;
    }
  }
  return thicket;
}

template <typename T>
T from_choices(const Choices& given) {
  ChoiceStream choices(given);
  Source source(choices);
  return generated<T>(source);
}

template <typename T>
Choices choices_of(const Choices& given) {
  ChoiceStream choices(given);
  Source source(choices);
  generated<T>(source);
  return choices.recorded();
}

TEST(PropertyArbitraryTest, BoolIsOneChoice) {
  EXPECT_FALSE(from_choices<bool>({0}));
  EXPECT_TRUE(from_choices<bool>({1}));
  EXPECT_EQ(choices_of<bool>({LARGEST}), Choices{1});
}

template <typename T>
constexpr T FARTHEST_INTEGER =
    std::is_signed_v<T> ? std::numeric_limits<T>::min()
                        : std::numeric_limits<T>::max();

template <typename T>
void expect_edge_integers() {
  EXPECT_TRUE(from_choices<T>({15, 0}) == static_cast<T>(~FARTHEST_INTEGER<T>));
  EXPECT_TRUE(from_choices<T>({15, 1}) == FARTHEST_INTEGER<T>);
}

template <typename T>
void expect_complete_range(std::uint64_t odd) {
  EXPECT_TRUE(from_choices<T>({odd, 0}) == T{0});
  EXPECT_TRUE(from_choices<T>({odd, LARGEST}) == FARTHEST_INTEGER<T>);
  EXPECT_EQ(choices_of<T>({odd, 1}), (Choices{odd, 1}));
}

template <typename T>
void expect_bit_length(std::uint64_t even) {
  constexpr std::uint64_t digits = std::numeric_limits<T>::digits;
  constexpr T last = std::is_signed_v<T>
                         ? static_cast<T>(FARTHEST_INTEGER<T> + 1)
                         : FARTHEST_INTEGER<T>;
  EXPECT_EQ(choices_of<T>({even, 0, LARGEST}), (Choices{even, 0, 0}));
  EXPECT_TRUE(from_choices<T>({even, 1, 1}) == T{1});
  EXPECT_TRUE(from_choices<T>({even, LARGEST, LARGEST}) == last);
  EXPECT_EQ(choices_of<T>({even, LARGEST, 0}), (Choices{even, digits, 0}));
}

template <typename T>
void expect_integers() {
  EXPECT_TRUE(from_choices<T>({}) == T{0});
  for (std::uint64_t even = 0; even < 15; even += 2) {
    expect_bit_length<T>(even);
  }
  for (std::uint64_t odd = 1; odd < 15; odd += 2) {
    expect_complete_range<T>(odd);
  }
  expect_edge_integers<T>();
  EXPECT_EQ(choices_of<T>({LARGEST, LARGEST}), (Choices{15, 1}));
}

TEST(PropertyArbitraryTest, IntegerIsAnEdgeOrOfTheRangeOrOfABitLength) {
  expect_integers<std::int8_t>();
  expect_integers<std::uint8_t>();
  expect_integers<std::int16_t>();
  expect_integers<std::uint16_t>();
  expect_integers<std::int32_t>();
  expect_integers<std::uint32_t>();
  expect_integers<std::int64_t>();
  expect_integers<std::uint64_t>();
  expect_integers<decltype(0L)>();
  expect_integers<decltype(0UL)>();
  expect_integers<decltype(0LL)>();
  expect_integers<decltype(0ULL)>();
}

TEST(PropertyArbitraryTest, IntegerOfABitLengthIsOnBothSidesOfZero) {
  EXPECT_EQ(from_choices<int>({0, 3, 13}), 7);
  EXPECT_EQ(from_choices<int>({0, 3, LARGEST}), -7);
  EXPECT_EQ(from_choices<unsigned>({0, 3, LARGEST}), 7U);
  EXPECT_EQ(choices_of<int>({0, 3, LARGEST}), (Choices{0, 3, 14}));
}

// A range around 0 has 2^53 steps. The last two choices are its bounds.
template <typename T>
void expect_reals() {
  constexpr std::uint64_t steps = std::uint64_t{1} << 53U;
  EXPECT_EQ(from_choices<T>({}), T{0});
  EXPECT_EQ(from_choices<T>({0, steps - 1}), T{1});
  EXPECT_EQ(from_choices<T>({0, steps}), T{-1});
  EXPECT_EQ(from_choices<T>({3, steps}), T{-8});
  EXPECT_EQ(from_choices<T>({20, steps - 1}), T{1'048'576});
  EXPECT_EQ(from_choices<T>({20, steps / 2}), T{-524'288});
  EXPECT_EQ(choices_of<T>({LARGEST, 1}), (Choices{20, 1}));
}

TEST(PropertyArbitraryTest, RealIsInAScale) {
  expect_reals<float>();
  expect_reals<double>();
}

TEST(PropertyArbitraryTest, StringHasAChoiceBeforeEachCharacter) {
  EXPECT_EQ(from_choices<std::string>({0, 5}), "");
  EXPECT_EQ(from_choices<std::string>({1, 0, 9, 1, 1, 25}), "abz");
  EXPECT_EQ(choices_of<std::string>({1, 3, 0, 4}), (Choices{1, 3, 0}));
}

TEST(PropertyArbitraryTest, StringHasEachPrintableCharacter) {
  std::string all;
  for (std::uint64_t choice = 0; choice <= 94; ++choice) {
    all += from_choices<std::string>({1, choice, 0});
  }
  EXPECT_EQ(all,
            "abcdefghijklmnopqrstuvwxyz{|}~ !\"#$%&'()*+,-./0123456789:;<=>?@"
            "ABCDEFGHIJKLMNOPQRSTUVWXYZ[\\]^_`");
  EXPECT_EQ(choices_of<std::string>({1, LARGEST, 0}), (Choices{1, 94, 0}));
}

TEST(PropertyArbitraryTest, VectorHasAChoiceBeforeEachElement) {
  using Digits = std::vector<Digit>;
  EXPECT_EQ(from_choices<Digits>({0, 5}), Digits{});
  EXPECT_EQ(from_choices<Digits>({1, 5, 32, 7, 1, 6, 0, 9}),
            (Digits{{5}, {7}, {6}}));
  EXPECT_EQ(choices_of<Digits>({1, 5, 0, 7}), (Choices{1, 5, 0}));
  EXPECT_EQ(from_choices<std::vector<bool>>({1, 1, 1, 0, 1, 1}),
            (std::vector<bool>{true, false, true}));
}

TEST(PropertyArbitraryTest, ChoiceBeforeAnElementGetsSmaller) {
  const Choices all(100, LARGEST);
  Choices expected;
  for (std::uint64_t remaining = 32; remaining > 0; --remaining) {
    expected.insert(expected.end(), {remaining, 1});
  }
  expected.push_back(0);
  EXPECT_EQ(choices_of<std::vector<bool>>(all), expected);
  ASSERT_EQ(choices_of<std::string>(all).size(), expected.size());
  EXPECT_EQ(choices_of<std::string>(all)[62], 1U);
  EXPECT_EQ(from_choices<std::string>(all), std::string(32, '`'));
}

template <typename T>
std::vector<int> length_counts() {
  std::mt19937_64 engine = engine_with(31);
  std::vector<int> counts(40);
  for (int draw = 0; draw < 33'000; ++draw) {
    ChoiceStream choices(engine);
    Source source(choices);
    ++counts.at(std::min<std::size_t>(generated<T>(source).size(), 39));
  }
  return counts;
}

template <typename T>
void expect_each_length_with_the_same_probability() {
  const std::vector<int> counts = length_counts<T>();
  for (std::size_t length = 0; length <= 32; ++length) {
    EXPECT_NEAR(counts[length], 1000, 160);
  }
  EXPECT_EQ(counts[33], 0);
  EXPECT_EQ(counts[39], 0);
}

TEST(PropertyArbitraryTest, EachLengthHasTheSameProbability) {
  expect_each_length_with_the_same_probability<std::vector<bool>>();
  expect_each_length_with_the_same_probability<std::string>();
}

TEST(PropertyArbitraryTest, NestedVectorsAreShorter) {
  const Choices all(20'000, LARGEST);
  using Inner = std::vector<bool>;
  const auto nested = from_choices<std::vector<Inner>>(all);
  ASSERT_EQ(nested.size(), 32U);
  EXPECT_EQ(nested.front().size(), 16U);
  EXPECT_EQ(nested.back().size(), 16U);
  const auto deeper =
      from_choices<std::vector<std::optional<std::vector<Inner>>>>(all);
  ASSERT_EQ(deeper.size(), 32U);
  EXPECT_TRUE(deeper.front().has_value() && deeper.front()->size() == 8 &&
              deeper.front()->front().size() == 4);
}

TEST(PropertyArbitraryTest, EachVectorOfATestStartsWithTheLongestLength) {
  ChoiceStream choices(Choices(200, LARGEST));
  Source source(choices);
  EXPECT_EQ(generated<std::vector<bool>>(source).size(), 32U);
  EXPECT_EQ(generated<std::optional<bool>>(source), true);
  EXPECT_EQ(generated<std::vector<bool>>(source).size(), 32U);
}

TEST(PropertyArbitraryTest, OptionalIsEmptyFromDepth6) {
  const Choices all(100, LARGEST);
  EXPECT_EQ(choices_of<Link>(all), (Choices{1, 1, 1, 1, 1, 1, 0}));
  EXPECT_EQ(length_of(from_choices<Link>(all)), 6U);
}

template <std::size_t Depth>
std::size_t generated_below(Source& source) {
  const sueve::detail::NestingScope scope(source);
  if constexpr (Depth > 1) {
    return generated_below<Depth - 1>(source);
  } else {
    return generated<std::vector<bool>>(source).size() +
           (generated<std::optional<bool>>(source).has_value() ? 1U : 0U);
  }
}

TEST(PropertyArbitraryTest, LengthIsHalvedAtEachDepth) {
  ChoiceStream choices(Choices(1000, LARGEST));
  Source source(choices);
  EXPECT_EQ(generated_below<1>(source), 17U);
  EXPECT_EQ(generated_below<5>(source), 2U);
  EXPECT_EQ(generated_below<6>(source), 0U);
  EXPECT_EQ(generated_below<64>(source), 0U);
  EXPECT_EQ(generated_below<70>(source), 0U);
}

std::size_t elements_of(const std::optional<bool>& value) {
  return value.has_value() ? 1 : 0;
}

template <typename T>
std::size_t elements_of(const std::vector<T>& values) {
  std::size_t count = values.size();
  if constexpr (!std::is_same_v<T, bool>) {
    for (const T& value : values) {
      count += elements_of(value);
    }
  }
  return count;
}

using Large = std::vector<std::vector<std::vector<std::vector<bool>>>>;

TEST(PropertyArbitraryTest, SourceGivesAtMost10000VectorElements) {
  ChoiceStream choices(Choices(100'000, LARGEST));
  Source source(choices);
  EXPECT_EQ(elements_of(generated<Large>(source)), 10'000U);
  const std::size_t recorded = choices.recorded().size();
  EXPECT_EQ(generated<std::vector<bool>>(source), std::vector<bool>{});
  EXPECT_EQ(choices.recorded().size(), recorded + 1);
  EXPECT_EQ(choices.recorded().back(), 0U);
  EXPECT_EQ(generated<std::string>(source).size(), 32U);
  EXPECT_EQ(generated<std::optional<bool>>(source), true);
  EXPECT_EQ(generated<Digit>(source), Digit{9});
}

TEST(PropertyArbitraryTest, ArgumentsShareTheVectorElements) {
  using Medium = std::vector<std::vector<std::vector<bool>>>;
  ChoiceStream choices(Choices(100'000, LARGEST));
  Source source(choices);
  EXPECT_EQ(elements_of(generated<Medium>(source)), 32U + 512U + 4096U);
  EXPECT_EQ(elements_of(generated<Medium>(source)), 32U + 512U + 4096U);
  EXPECT_EQ(elements_of(generated<Medium>(source)), 10'000U - (2U * 4640U));
  EXPECT_EQ(elements_of(generated<Medium>(source)), 0U);
}

TEST(PropertyArbitraryTest, EachSourceHasItsOwnVectorElements) {
  ChoiceStream choices(Choices(100'000, LARGEST));
  Source first(choices);
  EXPECT_EQ(elements_of(generated<Large>(first)), 10'000U);
  Source second(choices);
  EXPECT_EQ(elements_of(generated<std::vector<bool>>(second)), 32U);
}

TEST(PropertyArbitraryTest, NestedOptionalCountsAsAnElement) {
  using Values = std::vector<std::vector<std::optional<bool>>>;
  ChoiceStream choices(Choices(100'000, LARGEST));
  Source source(choices);
  std::size_t count = 0;
  for (int argument = 0; argument < 9; ++argument) {
    EXPECT_EQ(elements_of(generated<Values>(source)), 32U + 512U + 512U);
  }
  for (int argument = 0; argument < 3; ++argument) {
    count += elements_of(generated<Values>(source));
  }
  EXPECT_EQ(count, 10'000U - (9U * 1056U));
}

TEST(PropertyArbitraryTest, EmptyNestedOptionalDoesNotCount) {
  using Nested = std::optional<std::optional<bool>>;
  Choices given;
  for (int draw = 0; draw < 12'000; ++draw) {
    given.insert(given.end(), {1, 0});
  }
  given.insert(given.end(), 100, LARGEST);
  ChoiceStream choices(given);
  Source source(choices);
  for (int draw = 0; draw < 12'000; ++draw) {
    generated<Nested>(source);
  }
  EXPECT_EQ(generated<std::vector<bool>>(source).size(), 32U);
}

TEST(PropertyArbitraryTest, OuterOptionalDoesNotCount) {
  ChoiceStream choices(Choices(30'000, LARGEST));
  Source source(choices);
  std::size_t values = 0;
  for (int draw = 0; draw < 12'000; ++draw) {
    values += elements_of(generated<std::optional<bool>>(source));
  }
  EXPECT_EQ(values, 12'000U);
  EXPECT_EQ(generated<std::vector<bool>>(source).size(), 32U);
}

TEST(PropertyArbitraryTest, NestedOptionalIsEmptyAtTheLimit) {
  using Nested = std::optional<std::optional<bool>>;
  ChoiceStream choices(Choices(100'000, LARGEST));
  Source source(choices);
  EXPECT_EQ(elements_of(generated<Large>(source)), 10'000U);
  const std::size_t recorded = choices.recorded().size();
  EXPECT_EQ(generated<Nested>(source), Nested{std::in_place});
  EXPECT_EQ(choices.recorded().size(), recorded + 2);
  EXPECT_EQ(choices.recorded().back(), 0U);
}

TEST(PropertyArbitraryTest, TypeWithManyOptionalsOfItselfEnds) {
  const Choices all(200'000, LARGEST);
  EXPECT_EQ(from_choices<Thicket<8>>(all).descendants, 10'016U);
}

TEST(PropertyArbitraryTest, TypeWithFourVectorsOfItselfEnds) {
  const Choices all(60'000, LARGEST);
  EXPECT_EQ(elements_of(from_choices<Bush>(all)), 10'000U);
}

TEST(PropertyArbitraryTest, StringInAVectorHasTheCompleteLength) {
  const Choices all(20'000, LARGEST);
  const auto texts = from_choices<std::vector<std::string>>(all);
  ASSERT_EQ(texts.size(), 32U);
  EXPECT_EQ(texts.front().size(), 32U);
  EXPECT_EQ(texts.back().size(), 32U);
}

TEST(PropertyArbitraryTest, TypeThatContainsItselfEnds) {
  const Choices all(100, LARGEST);
  EXPECT_EQ(depth_of(from_choices<Tree>(all)), 6U);
}

TEST(PropertyArbitraryTest, ArrayIsItsElementsInOrder) {
  EXPECT_EQ((from_choices<std::array<Digit, 3>>({5, 7, 6})),
            (std::array<Digit, 3>{{{5}, {7}, {6}}}));
  EXPECT_EQ((choices_of<std::array<Digit, 3>>({5, 7, 6, 1})),
            (Choices{5, 7, 6}));
  EXPECT_EQ((choices_of<std::array<Digit, 0>>({5})), Choices{});
}

TEST(PropertyArbitraryTest, PairIsItsTwoValuesInOrder) {
  EXPECT_EQ((from_choices<std::pair<Digit, bool>>({5, 1})),
            (std::pair{Digit{5}, true}));
  EXPECT_EQ((choices_of<std::pair<bool, Digit>>({1, 5, 7})), (Choices{1, 5}));
}

TEST(PropertyArbitraryTest, TupleIsItsValuesInOrder) {
  EXPECT_EQ((from_choices<std::tuple<Digit, bool, Digit>>({5, 1, 7})),
            (std::tuple{Digit{5}, true, Digit{7}}));
  EXPECT_EQ((choices_of<std::tuple<bool, Digit>>({1, 5, 7})), (Choices{1, 5}));
  EXPECT_EQ(choices_of<std::tuple<>>({5}), Choices{});
  EXPECT_EQ(std::get<0>(
                std::get<0>(from_choices<std::tuple<std::tuple<Digit>>>({5}))),
            Digit{5});
}

TEST(PropertyArbitraryTest, OptionalIsEmptyOrAValue) {
  EXPECT_EQ(from_choices<std::optional<Digit>>({0, 5}), std::nullopt);
  EXPECT_EQ(choices_of<std::optional<Digit>>({0, 5}), Choices{0});
  EXPECT_EQ(from_choices<std::optional<Digit>>({1, 5}), Digit{5});
}

TEST(PropertyArbitraryTest, OptionalCanHoldAnEmptyOptional) {
  using Nested = std::optional<std::optional<Digit>>;
  ASSERT_NE(Nested{std::in_place}, Nested{});
  EXPECT_EQ(from_choices<Nested>({1, 0}), Nested{std::in_place});
  EXPECT_FALSE(from_choices<Nested>({0}).has_value());
  EXPECT_EQ(from_choices<Nested>({1, 1, 5}), Nested{Digit{5}});
}

TEST(PropertyArbitraryTest, ContainersCanBeNested) {
  EXPECT_EQ((from_choices<std::array<std::array<Digit, 1>, 2>>({5, 7})),
            (std::array<std::array<Digit, 1>, 2>{{{{{5}}}, {{{7}}}}}));
}

TEST(PropertyArbitraryTest, ContainersMoveTheirElements) {
  const auto number = from_choices<std::optional<MoveOnly>>({1, 5});
  EXPECT_TRUE(number.has_value() && *number->number == 5);
  const auto array = from_choices<std::array<MoveOnly, 1>>({5});
  EXPECT_EQ(*array.front().number, 5);
  const auto tuple = from_choices<std::tuple<bool, MoveOnly>>({1, 5});
  EXPECT_EQ(*std::get<1>(tuple).number, 5);
  const auto pair = from_choices<std::pair<MoveOnly, bool>>({5, 1});
  EXPECT_EQ(*pair.first.number, 5);
  const auto vector = from_choices<std::vector<MoveOnly>>({1, 5, 0});
  ASSERT_EQ(vector.size(), 1U);
  EXPECT_EQ(*vector[0].number, 5);
}

TEST(PropertyArbitraryTest, ArrayAlsoHoldsValuesThatCannotMove) {
  ChoiceStream choices(Choices{5, 7});
  Source source(choices);
  const auto values = generated<std::array<Pinned, 2>>(source);
  EXPECT_EQ(values.front().number(), 5);
  EXPECT_EQ(values.back().number(), 7);
}

TEST(PropertyArbitraryTest, ArrayAlsoHoldsAggregatesThatCannotMove) {
  ChoiceStream choices(Choices{5, 7});
  Source source(choices);
  const auto values = generated<std::array<PinnedAggregate, 2>>(source);
  EXPECT_EQ(values.front().number, 5);
  EXPECT_EQ(values.back().number, 7);
}

TEST(PropertyArbitraryTest, ArrayCanBeLarge) {
  constexpr std::size_t size = 30'000;
  EXPECT_EQ((choices_of<std::array<bool, size>>({1})).size(), size);
}

class ExplicitPinned {
 public:
  explicit ExplicitPinned(int number = 0) : _number(number) {}
  ExplicitPinned(const ExplicitPinned&) = delete;

  int number() const { return _number; }

 private:
  int _number;
};

ExplicitPinned generate(std::type_identity<ExplicitPinned> /*type*/,
                        Source& /*source*/) {
  return ExplicitPinned(1);
}

static_assert(sueve::arbitrary<std::array<ExplicitPinned, 1>>);
static_assert(!sueve::arbitrary<std::array<ExplicitPinned, 0>>);
static_assert(sueve::arbitrary<std::array<PinnedAggregate, 0>>);

TEST(PropertyArbitraryTest, EmptyArrayNeedsNoElement) {
  EXPECT_EQ((choices_of<std::array<Pinned, 0>>({1})), Choices{});
  EXPECT_EQ((choices_of<std::array<PinnedAggregate, 0>>({1})), Choices{});
  EXPECT_EQ(from_choices<ExplicitPinned>({}).number(), 1);
}

TEST(PropertyArbitraryTest, GeneratorOfTheUserForEachTypeWins) {
  using generator_for_each_type::Own;
  EXPECT_EQ((choices_of<std::array<Own, 2>>({7})), Choices{});
  EXPECT_EQ(choices_of<std::optional<Own>>({1}), Choices{});
  EXPECT_EQ((choices_of<std::pair<Own, bool>>({1})), Choices{});
  EXPECT_EQ((choices_of<std::tuple<Own, bool>>({1})), Choices{});
  EXPECT_EQ(choices_of<std::vector<Own>>({7}), Choices{});
}

TEST(PropertyArbitraryTest, GeneratorOfTheUserForEachContainerWins) {
  using generator_for_each_container::Own;
  EXPECT_TRUE(from_choices<std::optional<Own>>({0}).has_value());
  EXPECT_EQ((choices_of<std::pair<Own, bool>>({1})), Choices{});
  EXPECT_EQ(choices_of<std::vector<Own>>({7}), Choices{});
}

TEST(PropertyArbitraryTest, GeneratorOfTheUserForOneContainerWins) {
  using generator_for_one_container::Own;
  const auto own = from_choices<std::optional<Own>>({0});
  EXPECT_TRUE(own.has_value() && own->value == 7);
  EXPECT_EQ(choices_of<std::vector<Own>>({1, 0}), (Choices{1, 0}));
}

TEST(PropertyArbitraryTest, FunctionThatGivesAnotherTypeIsNoGenerator) {
  using unrelated_functions::Own;
  EXPECT_EQ(choices_of<std::optional<Own>>({1, 1}), (Choices{1, 1}));
  EXPECT_EQ((choices_of<std::array<Own, 2>>({1, 1})), (Choices{1, 1}));
  EXPECT_EQ((choices_of<std::tuple<Own, bool>>({1, 1})), (Choices{1, 1}));
  EXPECT_EQ((choices_of<std::pair<bool, Own>>({1, 1})), (Choices{1, 1}));
  EXPECT_TRUE((from_choices<std::pair<bool, Own>>({1, 1})).second.flag);
  EXPECT_EQ(choices_of<std::vector<Own>>({1, 1}), (Choices{1, 1, 0}));
}

TEST(PropertyArbitraryTest, UserCanCallTheBuiltInGenerators) {
  ChoiceStream choices(Choices{1, 1, 1, 0});
  Source source(choices);
  EXPECT_EQ(generate(std::type_identity<std::optional<bool>>{}, source), true);
  EXPECT_EQ(generate(std::type_identity<std::vector<bool>>{}, source),
            std::vector<bool>{false});
}

TEST(PropertyArbitraryTest, OnlyACallInItsNamespaceFindsAGeneratorForBool) {
  ChoiceStream choices(Choices{1});
  Source source(choices);
  EXPECT_FALSE(generator_for_each_type::own_bool(source));
  EXPECT_TRUE(generated<bool>(source));
}

// Calculated with another implementation of the engine and of the mapping.
TEST(PropertyArbitraryTest, EngineGivesFixedValues) {
  using Optional = std::optional<Digit>;
  std::mt19937_64 engine = engine_with(64);
  ChoiceStream choices(engine);
  Source source(choices);
  EXPECT_EQ((generated<std::array<Digit, 2>>(source)),
            (std::array<Digit, 2>{{{5}, {2}}}));
  EXPECT_EQ(generated<Optional>(source), Digit{3});
  EXPECT_EQ((generated<std::pair<bool, Digit>>(source)),
            (std::pair{true, Digit{4}}));
  EXPECT_EQ((generated<std::tuple<bool, Digit, Optional>>(source)),
            (std::tuple{true, Digit{9}, Optional{}}));
}

template <typename T>
std::vector<T> six_values(Source& source) {
  std::vector<T> values(6);
  for (T& value : values) {
    value = generated<T>(source);
  }
  return values;
}

TEST(PropertyArbitraryTest, EngineGivesFixedIntegers) {
  std::mt19937_64 engine = engine_with(31);
  ChoiceStream choices(engine);
  Source source(choices);
  EXPECT_EQ(six_values<std::int8_t>(source),
            (std::vector<std::int8_t>{-128, 45, 0, 118, 11, 0}));
  EXPECT_EQ(six_values<std::uint8_t>(source),
            (std::vector<std::uint8_t>{4, 177, 0, 57, 60, 42}));
  EXPECT_EQ(six_values<std::int16_t>(source),
            (std::vector<std::int16_t>{-1759, 856, -26, -306, -16159, -1846}));
  EXPECT_EQ(six_values<std::uint16_t>(source),
            (std::vector<std::uint16_t>{15899, 0, 39152, 42419, 62, 4165}));
  EXPECT_EQ(six_values<std::int32_t>(source),
            (std::vector<std::int32_t>{-192453, -62300035, 26553179, 1004745535,
                                       925005869, -366591872}));
  EXPECT_EQ(
      six_values<std::uint32_t>(source),
      (std::vector<std::uint32_t>{25U, 208534201U, 3296538735U, 1464861697U,
                                  3971603017U, 3164185911U}));
  EXPECT_EQ(six_values<std::int64_t>(source),
            (std::vector<std::int64_t>{-1055262762, -4334423749720710683,
                                       5988100105073531917, 4825277991, -113,
                                       31181732899918}));
  EXPECT_EQ(six_values<std::uint64_t>(source),
            (std::vector<std::uint64_t>{
                5576353U, 683919812236U, 3850286132693778305U,
                15813321838804542093U, 3933417133293153017U, 21925543295184U}));
}

TEST(PropertyArbitraryTest, EngineGivesFixedReals) {
  std::mt19937_64 engine = engine_with(31);
  ChoiceStream choices(engine);
  Source source(choices);
  EXPECT_EQ(generated<double>(source), 0x1.8ab93f74963d8p+5);
  EXPECT_EQ(generated<double>(source), 0x1.7245c58b731c2p+9);
  EXPECT_EQ(generated<double>(source), 0x1.0807d59673a50p+2);
  EXPECT_EQ(generated<float>(source), -0x1.fa0c94p+18F);
  EXPECT_EQ(generated<float>(source), 0x1.3a15c2p+3F);
  EXPECT_EQ(generated<float>(source), -0x1.793ae4p+16F);
}

TEST(PropertyArbitraryTest, EngineGivesFixedTextsAndVectors) {
  std::mt19937_64 engine = engine_with(31);
  ChoiceStream choices(engine);
  Source source(choices);
  EXPECT_EQ(generated<std::string>(source), "9YkF)Ve3F|C>g%1=");
  EXPECT_EQ(generated<std::string>(source), "^|\"-F@nRkg[@");
  std::mt19937_64 other_engine = engine_with(56);
  ChoiceStream other_choices(other_engine);
  Source other_source(other_choices);
  EXPECT_EQ(generated<std::vector<std::vector<bool>>>(other_source),
            (std::vector<std::vector<bool>>{
                {true, false, false, false, true}, {}, {false, true, false}}));
}

}  // namespace
