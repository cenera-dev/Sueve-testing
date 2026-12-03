#ifndef SUEVE_UNIT_TYPED_HPP
#define SUEVE_UNIT_TYPED_HPP

#include <array>
#include <concepts>
#include <source_location>
#include <string_view>
#include <type_traits>

#include "sueve/sueve_core_registry.hpp"
#include "sueve/sueve_core_test_case.hpp"
#include "sueve/sueve_unit_test.hpp"

namespace sueve {

template <typename... Ts>
struct Types {};

namespace detail {

template <typename List>
struct IsTypes : std::false_type {};

template <typename... Ts>
struct IsTypes<Types<Ts...>> : std::true_type {};

template <typename List>
struct CheckedTypes {
  static_assert(IsTypes<List>::value,
                "TYPED_TEST_SUITE needs a list of types: sueve::Types<...>");
  static_assert(!std::is_same_v<List, Types<>>,
                "TYPED_TEST_SUITE needs at least one type");
  using Checked = List;
};

template <typename List>
using CheckedTypesOf = CheckedTypes<List>::Checked;

template <template <typename> class Fixture, typename T>
struct TypedFixtureOf {
  static_assert(std::derived_from<Fixture<T>, Test>,
                "TYPED_TEST needs a fixture template that derives from "
                "sueve::Test");
  using Type = Fixture<T>;
};

template <template <typename> class Fixture, typename T>
using TypedFixture = TypedFixtureOf<Fixture, T>::Type;

template <typename TestClass>
constexpr TestCase typed_test_case(std::string_view suite,
                                   std::string_view name,
                                   const std::source_location& location) {
  using Fixture = TestClass::TestFixture;
  return {.kind = Kind::UNIT,
          .suite = suite,
          .name = name,
          .location = location,
          .run = &TestClass::sueve_detail_run_case,
          .suite_hooks = suite_hooks_of<Fixture>(),
          .fixture_id = fixture_id_of<Fixture>(),
          .instance = nullptr};
}

template <template <typename...> class TestTemplate, typename... Ts>
bool register_typed_test_of(Types<Ts...> /*types*/, std::string_view suite,
                            std::string_view name,
                            const std::source_location& location) noexcept {
  const std::array<TestCase, sizeof...(Ts)> test_cases{
      typed_test_case<TestTemplate<Ts>>(suite, name, location)...};
  return register_typed_test_cases(test_cases);
}

template <template <typename...> class TestTemplate, typename TypeList>
bool register_typed_test(std::string_view suite, std::string_view name,
                         const std::source_location& location) noexcept {
  return register_typed_test_of<TestTemplate>(TypeList{}, suite, name,
                                              location);
}

}  // namespace detail

}  // namespace sueve

#define SUEVE_TYPED_TEST_SUITE(fixture, ...) \
  using fixture##_SueveTypes = ::sueve::detail::CheckedTypesOf<__VA_ARGS__>
#define SUEVE_TYPED_TEST(fixture, test_name)                                   \
  SUEVE_DETAIL_TYPED_TEST(fixture##_##test_name##_Sueve, fixture##_SueveTypes, \
                          #fixture, #test_name, fixture)

// prefix##Test is a class template with one test class for each type of
// types. The fixture is a default argument: in the class, MSVC with /permissive
// finds the class name of the base before the template name.
#define SUEVE_DETAIL_TYPED_TEST(prefix, types, suite_text, test_text, fixture) \
  template <typename SueveDetailTypeParam,                                     \
            typename SueveDetailFixture =                                      \
                ::sueve::detail::TypedFixture<fixture, SueveDetailTypeParam>>  \
  class prefix##Test final : public SueveDetailFixture {                       \
   public:                                                                     \
    using TestFixture = SueveDetailFixture;                                    \
    using TypeParam = SueveDetailTypeParam;                                    \
    static void sueve_detail_run_case() {                                      \
      ::sueve::detail::PlainTestCase::run_test_case<prefix##Test>();           \
    }                                                                          \
                                                                               \
   private:                                                                    \
    static_assert(sizeof(test_text) > 1, "empty test name");                   \
    void sueve_detail_body() override;                                         \
  };                                                                           \
  [[maybe_unused]] const bool prefix##TypedRegistration =                      \
      ::sueve::detail::register_typed_test<prefix##Test, types>(               \
          (suite_text), (test_text), ::std::source_location::current());       \
  template <typename SueveDetailTypeParam, typename SueveDetailFixture>        \
  void                                                                         \
  prefix##Test<SueveDetailTypeParam, SueveDetailFixture>::sueve_detail_body()

#ifndef SUEVE_NO_SHORT_MACROS
#define TYPED_TEST_SUITE(fixture, ...) \
  using fixture##_SueveTypes = ::sueve::detail::CheckedTypesOf<__VA_ARGS__>
#define TYPED_TEST(fixture, test_name)                                         \
  SUEVE_DETAIL_TYPED_TEST(fixture##_##test_name##_Sueve, fixture##_SueveTypes, \
                          #fixture, #test_name, fixture)
#endif

#endif  // SUEVE_UNIT_TYPED_HPP
