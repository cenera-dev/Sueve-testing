#include <concepts>
#include <cstddef>
#include <cstdint>
#include <string>
#include <type_traits>

#include "sueve/sueve_property_generate.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

using sueve::Source;

template <typename T>
concept integer_type = requires(Source& source, T bound) {
  { source.integer(bound, bound) } -> std::same_as<T>;
};

template <typename T>
concept real_type = requires(Source& source, T bound) {
  { source.real(bound, bound) } -> std::same_as<T>;
};

static_assert(integer_type<std::int8_t> && integer_type<std::uint8_t>);
static_assert(integer_type<std::int16_t> && integer_type<std::uint16_t>);
static_assert(integer_type<std::int32_t> && integer_type<std::uint32_t>);
static_assert(integer_type<std::int64_t> && integer_type<std::uint64_t>);
static_assert(integer_type<std::ptrdiff_t> && integer_type<std::size_t>);
static_assert(integer_type<decltype(0L)> && integer_type<decltype(0UL)>);
static_assert(integer_type<decltype(0LL)> && integer_type<decltype(0ULL)>);
static_assert(!integer_type<bool> && !integer_type<double>);
static_assert(!integer_type<char> && !integer_type<char8_t>);
static_assert(!integer_type<char16_t> && !integer_type<char32_t>);
static_assert(!integer_type<wchar_t>);

static_assert(real_type<float> && real_type<double>);
static_assert(!real_type<decltype(std::stold(""))> && !real_type<int>);

template <typename T>
concept explicit_integer_type =
    requires(Source& source) { source.integer<T>(1, 2); };

static_assert(explicit_integer_type<int> && !explicit_integer_type<const int>);

static_assert(!std::is_copy_constructible_v<Source>);
static_assert(!std::is_copy_assignable_v<Source>);

struct Numbers {
  bool flag;
  std::int8_t small;
  std::uint64_t large;
  float real;
  double precise;
  std::size_t size;
};

// The braces refuse a narrowing conversion.
Numbers numbers_of(Source& source) {
  return Numbers{.flag = source.boolean(),
                 .small = source.integer<std::int8_t>(-5, 5),
                 .large = source.integer<std::uint64_t>(0, 5),
                 .real = source.real(0.0F, 1.0F),
                 .precise = source.real(0.0, 1.0),
                 .size = source.size(3)};
}

// A shared build links it only when sueve exports each function.
TEST(PropertyGeneratePublicTest, FunctionsLinkWithTheLibrary) {
  Numbers (*volatile generator)(Source&) = numbers_of;
  EXPECT_TRUE(generator != nullptr);
}

}  // namespace
