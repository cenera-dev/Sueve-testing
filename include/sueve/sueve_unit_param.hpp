#ifndef SUEVE_UNIT_PARAM_HPP
#define SUEVE_UNIT_PARAM_HPP

#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <iterator>
#include <list>
#include <ranges>
#include <source_location>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

#include "sueve/sueve_core_context.hpp"
#include "sueve/sueve_core_registry.hpp"
#include "sueve/sueve_unit_test.hpp"

namespace sueve {

namespace detail {

template <typename List, typename Param>
concept value_list_of = requires(const List& list) {
  { list.template values_as<Param>() } -> std::same_as<std::vector<Param>>;
};

template <typename T>
class SameTypeValues {
 public:
  explicit SameTypeValues(std::vector<T> values) : _values(std::move(values)) {}

  template <typename Param>
    requires std::convertible_to<const T&, Param>
  std::vector<Param> values_as() const {
    return std::vector<Param>(_values.begin(), _values.end());
  }

 private:
  std::vector<T> _values;
};

template <typename... Ts>
class MixedValues {
 public:
  explicit MixedValues(Ts... values) : _values(std::move(values)...) {}

  template <typename Param>
    requires(std::convertible_to<const Ts&, Param> && ...)
  std::vector<Param> values_as() const {
    return std::apply(
        [](const Ts&... values) {
          return std::vector<Param>{static_cast<Param>(values)...};
        },
        _values);
  }

 private:
  std::tuple<Ts...> _values;
};

template <typename Param, typename... Lists>
struct CombinesTo : std::false_type {};

template <typename... Params, typename... Lists>
  requires(sizeof...(Params) == sizeof...(Lists))
struct CombinesTo<std::tuple<Params...>, Lists...>
    : std::bool_constant<(value_list_of<Lists, Params> && ...)> {};

// The last position changes first, as in nested loops.
template <std::size_t Count>
std::array<std::size_t, Count> positions_of(
    std::size_t number, const std::array<std::size_t, Count>& sizes) {
  std::array<std::size_t, Count> positions{};
  for (std::size_t index = Count; index > 0; --index) {
    positions[index - 1] = number % sizes[index - 1];
    number /= sizes[index - 1];
  }
  return positions;
}

template <typename... Lists>
class Combination {
 public:
  explicit Combination(Lists... lists) : _lists(std::move(lists)...) {}

  template <typename Param>
    requires CombinesTo<Param, Lists...>::value
  std::vector<Param> values_as() const {
    return combined<Param>(std::index_sequence_for<Lists...>{});
  }

 private:
  template <typename Param, std::size_t... Indices>
  std::vector<Param> combined(
      std::index_sequence<Indices...> /*indices*/) const {
    const std::tuple parts{
        std::get<Indices>(_lists)
            .template values_as<std::tuple_element_t<Indices, Param>>()...};
    const std::array<std::size_t, sizeof...(Indices)> sizes{
        std::get<Indices>(parts).size()...};
    std::size_t count = 1;
    for (const std::size_t size : sizes) {
      count *= size;
    }
    std::vector<Param> values;
    values.reserve(count);
    for (std::size_t number = 0; number < count; ++number) {
      const auto positions = positions_of(number, sizes);
      values.emplace_back(std::get<Indices>(parts)[positions[Indices]]...);
    }
    return values;
  }

  std::tuple<Lists...> _lists;
};

template <typename T>
class ParamScope {
 public:
  explicit ParamScope(const T& param) : _outer(next_param<T>()) {
    next_param<T>() = &param;
  }
  ~ParamScope() { next_param<T>() = _outer; }
  ParamScope(const ParamScope&) = delete;
  ParamScope& operator=(const ParamScope&) = delete;

 private:
  const T* _outer;
};

template <std::derived_from<Test> Fixture, std::derived_from<Fixture> TestClass>
void run_param_test_object() {
  static_assert(param_fixture<TestClass>,
                "TEST_P needs a fixture that derives from "
                "sueve::TestWithParam<T>");
  if constexpr (param_fixture<TestClass>) {
    using Param = TestClass::ParamType;
    const void* const instance = ::sueve::detail::active_instance(
        ::sueve::detail::fixture_id_of<Fixture>(),
        &TestClass::sueve_detail_run_case);
    if (instance == nullptr) {
      ::sueve::report_failure(
          std::source_location{}, true,
          "A parameterized test runs only as a test case of its "
          "instantiation.");
      return;
    }
    const ParamScope<Param> scope(*static_cast<const Param*>(instance));
    ::sueve::detail::run_new_test_object<TestClass>();
  }
}

// How TEST_P runs and registers a test case of the fixture.
template <std::derived_from<Test> Fixture>
class ParamTestCase {
 public:
  template <std::derived_from<Fixture> TestClass>
  static void run_test_case() {
    ::sueve::detail::run_param_test_object<Fixture, TestClass>();
  }
  static bool register_test_case(const TestCase& test_case) {
    return ::sueve::detail::register_param_test(test_case);
  }
};

// Never destroyed, because a run from an exit function can read the values. A
// deque keeps the address of each value, also of a bool.
template <typename Param>
std::list<std::deque<Param>>& kept_values() {
  static auto& lists = *new std::list<std::deque<Param>>;
  return lists;
}

template <typename Param, typename List>
std::vector<const void*> kept_instances(const List& list) {
  static_assert(value_list_of<List, Param>,
                "the value list gives no values of the parameter type of the "
                "fixture");
  if constexpr (value_list_of<List, Param>) {
    const std::vector<Param> values = list.template values_as<Param>();
    const std::deque<Param>& kept =
        kept_values<Param>().emplace_back(values.begin(), values.end());
    std::vector<const void*> instances;
    instances.reserve(kept.size());
    for (const Param& value : kept) {
      instances.push_back(&value);
    }
    return instances;
  } else {
    return {};
  }
}

template <typename Step>
bool is_positive_step(const Step& step) {
  if constexpr (std::is_arithmetic_v<Step>) {
    return step > Step{};
  } else {
    return true;
  }
}

template <typename T>
concept range_integer = std::integral<T> && !std::same_as<T, bool>;

// For integers, compares the step with the distance to the end, because
// value + step can wrap or overflow. value is less than end.
template <typename T, typename Step>
bool is_last_value(const T& value, const T& end, const Step& step) {
  if constexpr (range_integer<T> && std::is_arithmetic_v<Step>) {
    using Distance = std::make_unsigned_t<T>;
    const auto distance = static_cast<Distance>(static_cast<Distance>(end) -
                                                static_cast<Distance>(value));
    if constexpr (std::floating_point<Step>) {
      return step >= static_cast<Step>(distance);
    } else {
      return static_cast<std::uintmax_t>(step) >=
             static_cast<std::uintmax_t>(distance);
    }
  } else {
    return false;
  }
}

// Instantiation::sueve_detail_value_list() gives the value list.
template <typename Fixture, typename Instantiation>
std::vector<const void*> param_instances() {
  static_assert(param_fixture<Fixture>,
                "INSTANTIATE_TEST_SUITE_P needs a fixture that derives from "
                "sueve::TestWithParam<T>");
  if constexpr (param_fixture<Fixture>) {
    return kept_instances<typename Fixture::ParamType>(
        Instantiation::sueve_detail_value_list());
  } else {
    return {};
  }
}

}  // namespace detail

template <typename First, typename... Rest>
detail::MixedValues<std::decay_t<First>, std::decay_t<Rest>...> values(
    First&& first, Rest&&... rest) {
  return detail::MixedValues<std::decay_t<First>, std::decay_t<Rest>...>(
      std::forward<First>(first), std::forward<Rest>(rest)...);
}

template <std::ranges::input_range Range>
detail::SameTypeValues<std::ranges::range_value_t<Range>> values_in(
    const Range& range) {
  std::vector<std::ranges::range_value_t<Range>> list;
  std::ranges::copy(range, std::back_inserter(list));
  return detail::SameTypeValues<std::ranges::range_value_t<Range>>(
      std::move(list));
}

template <std::input_iterator Iterator>
detail::SameTypeValues<std::iter_value_t<Iterator>> values_in(Iterator first,
                                                              Iterator last) {
  return values_in(std::ranges::subrange(first, last));
}

// A step that does not make the value larger gives no values.
template <std::totally_ordered T, typename Step>
detail::SameTypeValues<T> range(T begin, T end, Step step) {
  if (!detail::is_positive_step(step)) {
    return detail::SameTypeValues<T>({});
  }
  std::vector<T> list;
  for (T value = begin; value < end;) {
    list.push_back(value);
    if (detail::is_last_value(value, end, step)) {
      break;
    }
    const T next = static_cast<T>(value + step);
    if (!(value < next)) {
      return detail::SameTypeValues<T>({});
    }
    value = next;
  }
  return detail::SameTypeValues<T>(std::move(list));
}

template <std::totally_ordered T>
detail::SameTypeValues<T> range(T begin, T end) {
  return range(begin, end, 1);
}

inline detail::SameTypeValues<bool> booleans() {
  return detail::SameTypeValues<bool>({false, true});
}

template <typename... Lists>
detail::Combination<Lists...> combine(Lists... lists) {
  return detail::Combination<Lists...>(std::move(lists)...);
}

}  // namespace sueve

#define SUEVE_TEST_P(fixture, test_name)                                     \
  SUEVE_DETAIL_TEST(fixture##_##test_name##_SueveTest, #fixture, #test_name, \
                    fixture, ::sueve::detail::ParamTestCase<fixture>)
#define SUEVE_INSTANTIATE_TEST_SUITE_P(prefix, fixture, ...)              \
  SUEVE_DETAIL_INSTANTIATE(prefix##_##fixture##_SueveInstantiation,       \
                           prefix##_##fixture##_SueveRegistered, #prefix, \
                           #fixture, fixture, __VA_ARGS__)

// The value list is one argument, also with a comma in it. A const variable
// that is not inline is initialized after the variables above it in the source
// file, so the value list can use them.
#define SUEVE_DETAIL_INSTANTIATE(instantiation, registered, prefix_text,  \
                                 fixture_text, fixture, ...)              \
  class instantiation {                                                   \
   public:                                                                \
    static auto sueve_detail_value_list() { return __VA_ARGS__; }         \
                                                                          \
   private:                                                               \
    static_assert(sizeof(prefix_text) > 1, "empty instantiation prefix"); \
  };                                                                      \
  [[maybe_unused]] const bool registered =                                \
      ::sueve::detail::register_param_instantiation(                      \
          {.prefix = (prefix_text),                                       \
           .suite = (fixture_text),                                       \
           .fixture_id = ::sueve::detail::fixture_id_of<fixture>(),       \
           .instances =                                                   \
               &::sueve::detail::param_instances<fixture, instantiation>})

#ifndef SUEVE_NO_SHORT_MACROS
#define TEST_P(fixture, test_name)                                           \
  SUEVE_DETAIL_TEST(fixture##_##test_name##_SueveTest, #fixture, #test_name, \
                    fixture, ::sueve::detail::ParamTestCase<fixture>)
#define INSTANTIATE_TEST_SUITE_P(prefix, fixture, ...)                    \
  SUEVE_DETAIL_INSTANTIATE(prefix##_##fixture##_SueveInstantiation,       \
                           prefix##_##fixture##_SueveRegistered, #prefix, \
                           #fixture, fixture, __VA_ARGS__)
#endif

#endif  // SUEVE_UNIT_PARAM_HPP
