#ifndef SUEVE_PROPERTY_PROPERTY_HPP
#define SUEVE_PROPERTY_PROPERTY_HPP

#include <cstddef>
#include <memory>
#include <source_location>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

#include "sueve/sueve_core_export.hpp"
#include "sueve/sueve_core_printer.hpp"
#include "sueve/sueve_core_registry.hpp"
#include "sueve/sueve_core_test_case.hpp"
#include "sueve/sueve_property_generate.hpp"
#include "sueve/sueve_unit_compare.hpp"
#include "sueve/sueve_unit_test.hpp"

namespace sueve::detail {

// The arguments of one case, from their generation to the end of the body.
class PropertyCase {
 public:
  PropertyCase() = default;
  virtual ~PropertyCase() = default;
  PropertyCase(const PropertyCase&) = delete;
  PropertyCase& operator=(const PropertyCase&) = delete;

  virtual std::size_t argument_count() const = 0;
  virtual std::string printed_argument(std::size_t index) const = 0;
  // Only one call: an argument that is a value is moved into the body.
  virtual void call_body() = 0;
};

// Makes the cases of one property.
class PropertyFunction {
 public:
  PropertyFunction() = default;
  virtual ~PropertyFunction() = default;
  PropertyFunction(const PropertyFunction&) = delete;
  PropertyFunction& operator=(const PropertyFunction&) = delete;

  virtual std::unique_ptr<PropertyCase> generate(Source& source) const = 0;
};

template <typename Param>
using ArgumentType = std::remove_cvref_t<Param>;

template <std::size_t Index, typename T>
struct GeneratedArgument {
  T value;
};

template <typename Indices, typename... Params>
struct GeneratedArguments;

// An aggregate, because its braces generate the arguments from left to right
// with each compiler, and can contain a type that cannot move.
template <std::size_t... Indices, typename... Params>
struct GeneratedArguments<std::index_sequence<Indices...>, Params...>
    : GeneratedArgument<Indices, ArgumentType<Params>>... {};

template <typename Indices, typename... Params>
class TypedPropertyCase;

template <std::size_t... Indices, typename... Params>
class TypedPropertyCase<std::index_sequence<Indices...>, Params...> final
    : public PropertyCase {
 public:
  TypedPropertyCase(void (*body)(Params...), Source& source)
      : _body(body), _arguments{{generated<ArgumentType<Params>>(source)}...} {}

  std::size_t argument_count() const override { return sizeof...(Params); }

  std::string printed_argument(std::size_t index) const override {
    std::string text;
    ((index == Indices
          ? void(text = detail::printed_value(argument<Indices>(_arguments)))
          : void()),
     ...);
    return text;
  }

  void call_body() override {
    _body(std::forward<Params>(argument<Indices>(_arguments))...);
  }

 private:
  template <std::size_t Index, typename T>
  static T& argument(GeneratedArgument<Index, T>& found) {
    return found.value;
  }

  template <std::size_t Index, typename T>
  static const T& argument(const GeneratedArgument<Index, T>& found) {
    return found.value;
  }

  void (*_body)(Params...);
  GeneratedArguments<std::index_sequence<Indices...>, Params...> _arguments;
};

template <typename... Params>
class TypedPropertyFunction final : public PropertyFunction {
 public:
  explicit TypedPropertyFunction(void (*body)(Params...)) : _body(body) {}

  std::unique_ptr<PropertyCase> generate(Source& source) const override {
    return std::make_unique<
        TypedPropertyCase<std::index_sequence_for<Params...>, Params...>>(
        _body, source);
  }

 private:
  void (*_body)(Params...);
};

// `parameters` is the source text of the parameter list.
SUEVE_API void run_property_cases(const PropertyFunction& function,
                                  const TestCase& property,
                                  std::string_view parameters);

template <typename Param>
concept value_or_const_reference =
    one_of<Param, ArgumentType<Param>, const ArgumentType<Param>&>;

template <typename Param>
concept passable =
    std::is_reference_v<Param> || std::is_convertible_v<Param&&, Param>;

// The class of a case has a virtual destructor, which is noexcept.
template <typename Param>
concept safely_destructible =
    std::is_nothrow_destructible_v<ArgumentType<Param>>;

// The checks come before the types that need them, so that their errors are the
// only ones.
template <typename... Params>
void run_property(void (*body)(Params...), const TestCase& property,
                  std::string_view parameters) {
  constexpr bool has_parameters = sizeof...(Params) > 0;
  constexpr bool has_valid_parameters =
      (value_or_const_reference<Params> && ...);
  static_assert(has_parameters, "a property needs at least one parameter");
  static_assert(has_valid_parameters,
                "a parameter of a property must be a value or a const&");
  if constexpr (has_parameters && has_valid_parameters) {
    static_assert((missing_generator_explained<ArgumentType<Params>>() && ...));
    static_assert((safely_destructible<Params> && ...),
                  "the type of a parameter needs a noexcept destructor");
    static_assert((passable<Params> && ...),
                  "a parameter of a type that cannot move must be a const&");
    if constexpr ((arbitrary<ArgumentType<Params>> && ...) &&
                  (safely_destructible<Params> && ...) &&
                  (passable<Params> && ...)) {
      detail::run_property_cases(TypedPropertyFunction<Params...>(body),
                                 property, parameters);
    }
  }
}

template <boolean_convertible T>
bool is_assumed(const T& condition) {
  return static_cast<bool>(condition);
}

SUEVE_API void discard_case(const std::source_location& location);

}  // namespace sueve::detail

// A parameter is a value or a const&, and its type needs a generator.
#define SUEVE_PROPERTY(suite_name, property_name, ...)                         \
  SUEVE_DETAIL_PROPERTY(suite_name##_##property_name##_SueveTest, #suite_name, \
                        #property_name, "" #__VA_ARGS__, __VA_ARGS__)

#define SUEVE_ASSUME(condition)                 \
  if (::sueve::detail::is_assumed((condition))) \
    ;                                           \
  else                                          \
    return ::sueve::detail::discard_case(::std::source_location::current())

// The members have other names than those of TEST and BENCHMARK. With equal
// ones, a test and a property with one name in two sources would share their
// registration. The run function is not inline, so that two properties with one
// name and other parameters do not link.
#define SUEVE_DETAIL_PROPERTY(test_class, suite_text, property_text,          \
                              parameters_text, ...)                           \
  class test_class final {                                                    \
   public:                                                                    \
    static void sueve_detail_run_property();                                  \
                                                                              \
   private:                                                                   \
    static_assert(sizeof(suite_text) > 1, "empty suite name");                \
    static_assert(sizeof(property_text) > 1, "empty property name");          \
    static void sueve_detail_property_body(__VA_ARGS__);                      \
    static ::sueve::TestCase sueve_detail_property_case() noexcept {          \
      return {.kind = ::sueve::Kind::PROPERTY,                                \
              .suite = (suite_text),                                          \
              .name = (property_text),                                        \
              .location = ::std::source_location::current(),                  \
              .run = &sueve_detail_run_property,                              \
              .suite_hooks = {},                                              \
              .fixture_id = ::sueve::detail::fixture_id_of<::sueve::Test>()}; \
    }                                                                         \
    static bool sueve_detail_register_property() noexcept {                   \
      return ::sueve::register_test(sueve_detail_property_case());            \
    }                                                                         \
    static inline const bool _sueve_detail_property_registered =              \
        sueve_detail_register_property();                                     \
  };                                                                          \
  void test_class::sueve_detail_run_property() {                              \
    ::sueve::detail::run_property(&sueve_detail_property_body,                \
                                  sueve_detail_property_case(),               \
                                  (parameters_text));                         \
  }                                                                           \
  void test_class::sueve_detail_property_body(__VA_ARGS__)

#ifndef SUEVE_NO_SHORT_MACROS
#define PROPERTY(suite_name, property_name, ...)                               \
  SUEVE_DETAIL_PROPERTY(suite_name##_##property_name##_SueveTest, #suite_name, \
                        #property_name, "" #__VA_ARGS__, __VA_ARGS__)
#define ASSUME(condition) SUEVE_ASSUME(condition)
#endif

#endif  // SUEVE_PROPERTY_PROPERTY_HPP
