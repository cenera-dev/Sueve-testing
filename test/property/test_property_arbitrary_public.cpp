#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <memory_resource>
#include <optional>
#include <string>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

#include "sueve/sueve_property_generate.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

using sueve::arbitrary;
using sueve::Source;

struct WithoutGenerator {};

struct WithGenerator {};
[[maybe_unused]] WithGenerator generate(
    std::type_identity<WithGenerator> /*type*/, Source& /*source*/) {
  return {};
}

struct WithWrongResult {};
[[maybe_unused]] int generate(std::type_identity<WithWrongResult> /*type*/,
                              Source& /*source*/) {
  return 0;
}

enum class Color : std::uint8_t { RED };
[[maybe_unused]] Color generate(std::type_identity<Color> /*type*/,
                                Source& /*source*/) {
  return Color::RED;
}

class Hidden {
 private:
  [[maybe_unused]] friend Hidden generate(std::type_identity<Hidden> /*type*/,
                                          Source& /*source*/) {
    return {};
  }
  Hidden() = default;
};

class Pinned {
 public:
  Pinned() = default;
  Pinned(const Pinned&) = delete;
  Pinned& operator=(const Pinned&) = delete;
};
[[maybe_unused]] Pinned generate(std::type_identity<Pinned> /*type*/,
                                 Source& /*source*/) {
  return {};
}

struct MoveOnly {
  std::unique_ptr<int> number;
};
[[maybe_unused]] MoveOnly generate(std::type_identity<MoveOnly> /*type*/,
                                   Source& /*source*/) {
  return {};
}

static_assert(arbitrary<WithGenerator> && arbitrary<Color>);
static_assert(arbitrary<Hidden> && arbitrary<MoveOnly>);
static_assert(!arbitrary<WithoutGenerator> && !arbitrary<WithWrongResult>);
static_assert(!arbitrary<std::unique_ptr<bool>> && !arbitrary<void>);

static_assert(arbitrary<bool>);
static_assert(!arbitrary<char> && !arbitrary<wchar_t> && !arbitrary<char8_t>);
static_assert(!arbitrary<char16_t> && !arbitrary<char32_t>);
static_assert(!arbitrary<std::nullptr_t> && !arbitrary<bool*>);
static_assert(!arbitrary<std::byte> && !arbitrary<std::add_pointer_t<void()>>);

static_assert(!arbitrary<const bool> && !arbitrary<volatile bool>);
static_assert(!arbitrary<bool&> && !arbitrary<const bool&>);
static_assert(!arbitrary<bool&&> && !arbitrary<const WithGenerator>);

template <typename T>
constexpr bool IN_EACH_MOVING_CONTAINER =
    arbitrary<std::optional<T>> && arbitrary<std::pair<T, bool>> &&
    arbitrary<std::pair<bool, T>> && arbitrary<std::tuple<bool, T>> &&
    arbitrary<std::tuple<T>> && arbitrary<std::vector<T>>;

template <typename T>
constexpr bool IN_SOME_MOVING_CONTAINER =
    arbitrary<std::optional<T>> || arbitrary<std::pair<T, bool>> ||
    arbitrary<std::pair<bool, T>> || arbitrary<std::tuple<bool, T>> ||
    arbitrary<std::tuple<T>> || arbitrary<std::vector<T>>;

static_assert(IN_EACH_MOVING_CONTAINER<bool> && arbitrary<std::array<bool, 2>>);
static_assert(IN_EACH_MOVING_CONTAINER<WithGenerator> &&
              arbitrary<std::array<WithGenerator, 2>>);
static_assert(IN_EACH_MOVING_CONTAINER<MoveOnly> &&
              arbitrary<std::array<MoveOnly, 2>>);
static_assert(IN_EACH_MOVING_CONTAINER<Hidden> &&
              arbitrary<std::array<Hidden, 2>>);
static_assert(IN_EACH_MOVING_CONTAINER<std::optional<std::optional<bool>>>);
static_assert(!IN_SOME_MOVING_CONTAINER<Pinned> &&
              arbitrary<std::array<Pinned, 2>>);
static_assert(!IN_SOME_MOVING_CONTAINER<WithoutGenerator> &&
              !arbitrary<std::array<WithoutGenerator, 2>>);
static_assert(!IN_SOME_MOVING_CONTAINER<std::optional<WithoutGenerator>>);
static_assert(!arbitrary<std::optional<const bool>> &&
              !arbitrary<std::array<const bool, 2>>);
static_assert(arbitrary<std::tuple<>> && arbitrary<std::array<bool, 0>>);

static_assert(arbitrary<signed char> && arbitrary<unsigned char>);
static_assert(arbitrary<std::int16_t> && arbitrary<std::uint16_t>);
static_assert(arbitrary<int> && arbitrary<unsigned>);
static_assert(arbitrary<decltype(0L)> && arbitrary<decltype(0UL)>);
static_assert(arbitrary<decltype(0LL)> && arbitrary<decltype(0ULL)>);
static_assert(arbitrary<float> && arbitrary<double>);
static_assert(!arbitrary<decltype(std::stold(""))>);
static_assert(IN_EACH_MOVING_CONTAINER<std::string>);
static_assert(!arbitrary<std::wstring> && !arbitrary<std::pmr::string>);
static_assert(!arbitrary<std::pmr::vector<bool>>);
static_assert(IN_EACH_MOVING_CONTAINER<std::vector<std::vector<int>>>);

struct Tree {
  std::vector<Tree> children;
};
[[maybe_unused]] Tree generate(std::type_identity<Tree> /*type*/,
                               Source& /*source*/) {
  return {};
}

static_assert(IN_EACH_MOVING_CONTAINER<Tree> && arbitrary<std::array<Tree, 2>>);

struct AllValues {
  std::vector<std::tuple<int, std::uint64_t, float, double>> numbers;
  std::array<std::string, 2> texts;
};

AllValues all_values(Source& source) {
  return {.numbers = generate(
              std::type_identity<decltype(AllValues::numbers)>{}, source),
          .texts = generate(std::type_identity<decltype(AllValues::texts)>{},
                            source)};
}

// A shared build links it only when sueve exports each function.
TEST(PropertyArbitraryPublicTest, GeneratorsLinkWithTheLibrary) {
  AllValues (*volatile generator)(Source&) = all_values;
  EXPECT_TRUE(generator != nullptr);
}

}  // namespace
