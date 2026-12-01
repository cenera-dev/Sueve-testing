#ifndef SUEVE_PROPERTY_PROPERTY_HPP
#define SUEVE_PROPERTY_PROPERTY_HPP

#include <concepts>
#include <cstddef>
#include <memory>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#include "sueve/sueve_core_export.hpp"
#include "sueve/sueve_core_printer.hpp"
#include "sueve/sueve_core_test_case.hpp"
#include "sueve/sueve_property_generate.hpp"
#include "sueve/sueve_unit_compare.hpp"

namespace sueve::detail {

// The arguments of one case, from their generation to the end of the body.
class PropertyCase {
 public:
  PropertyCase() = default;
  virtual ~PropertyCase() = default;
  PropertyCase(const PropertyCase&) = delete;
  PropertyCase& operator=(const PropertyCase&) = delete;

  // When printing stops early, the texts that are missing say it.
  virtual void print_arguments(std::vector<std::string>& texts) const = 0;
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

  void print_arguments(std::vector<std::string>& texts) const override {
    texts.assign(sizeof...(Params), "(not printed)");
    ((texts[Indices] = detail::printed_value(argument<Indices>(_arguments))),
     ...);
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
concept passable = std::is_reference_v<Param> || std::move_constructible<Param>;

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
    static_assert((passable<Params> && ...),
                  "a parameter of a type that cannot move must be a const&");
    if constexpr ((arbitrary<ArgumentType<Params>> && ...) &&
                  (passable<Params> && ...)) {
      run_property_cases(TypedPropertyFunction<Params...>(body), property,
                         parameters);
    }
  }
}

}  // namespace sueve::detail

#endif  // SUEVE_PROPERTY_PROPERTY_HPP
