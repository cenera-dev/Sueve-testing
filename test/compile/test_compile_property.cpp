#define SUEVE_NO_SHORT_MACROS

#include <optional>
#include <string_view>
#include <type_traits>
#include <utility>

#include "sueve/sueve_bench.hpp"
#include "sueve/sueve_property.hpp"

#define SUEVE_TEXT_OF(...) #__VA_ARGS__
#define SUEVE_EXPANDED_TEXT(...) std::string_view(SUEVE_TEXT_OF(__VA_ARGS__))

static_assert(SUEVE_EXPANDED_TEXT(PROPERTY(A, B, C)) == "PROPERTY(A, B, C)");
static_assert(SUEVE_EXPANDED_TEXT(ASSUME(A)) == "ASSUME(A)");

// The equal_properties targets link it with test_compile_equal_property.cpp,
// which has a property with this name and another parameter.
SUEVE_PROPERTY(EqualProperties, Linked, int) { SUEVE_SUCCEED(); }

namespace {

struct Alone {};

class Pinned {
 public:
  Pinned() = default;
  Pinned(const Pinned&) = delete;
  Pinned& operator=(const Pinned&) = delete;
};

[[maybe_unused]] Pinned generate(std::type_identity<Pinned> /*type*/,
                                 sueve::Source& /*source*/) {
  return {};
}

struct ThrowingDestructor {
  std::optional<int> number;
  ThrowingDestructor() = default;
  ThrowingDestructor(const ThrowingDestructor&) = default;
  ThrowingDestructor& operator=(const ThrowingDestructor&) = default;
  ~ThrowingDestructor() noexcept(false) { number.reset(); }
};

[[maybe_unused]] ThrowingDestructor generate(
    std::type_identity<ThrowingDestructor> /*type*/,
    sueve::Source& /*source*/) {
  return {};
}

class Abstract {
 public:
  Abstract() = default;
  virtual ~Abstract() = default;
  Abstract(const Abstract&) = delete;
  Abstract& operator=(const Abstract&) = delete;
  virtual void stay_abstract() = 0;
};

// COMPILE_ERROR EMPTY_SUITE: empty suite name
#ifdef EMPTY_SUITE
SUEVE_PROPERTY(, Name, bool) { SUEVE_SUCCEED(); }
#endif

// COMPILE_ERROR EMPTY_NAME: empty property name
#ifdef EMPTY_NAME
SUEVE_PROPERTY(Suite, , bool) { SUEVE_SUCCEED(); }
#endif

SUEVE_TEST(EqualNames, OfATest) { SUEVE_SUCCEED(); }
SUEVE_BENCHMARK(EqualNames, OfABenchmark) { SUEVE_SUCCEED(); }
SUEVE_PROPERTY(EqualNames, OfAProperty, bool) { SUEVE_SUCCEED(); }

// COMPILE_ERROR EQUAL_TEST: redefinition
#ifdef EQUAL_TEST
SUEVE_PROPERTY(EqualNames, OfATest, bool) { SUEVE_SUCCEED(); }
#endif

// COMPILE_ERROR EQUAL_BENCHMARK: redefinition
#ifdef EQUAL_BENCHMARK
SUEVE_PROPERTY(EqualNames, OfABenchmark, bool) { SUEVE_SUCCEED(); }
#endif

// COMPILE_ERROR EQUAL_PROPERTY: redefinition
#ifdef EQUAL_PROPERTY
SUEVE_PROPERTY(EqualNames, OfAProperty, int) { SUEVE_SUCCEED(); }
#endif

// COMPILE_ERROR NO_PARAMETER: a property needs at least one parameter
#ifdef NO_PARAMETER
SUEVE_PROPERTY(Parameters, None) { SUEVE_SUCCEED(); }
#endif

// COMPILE_ERROR EMPTY_PARAMETER: a property needs at least one parameter
#ifdef EMPTY_PARAMETER
SUEVE_PROPERTY(Parameters, Empty, ) { SUEVE_SUCCEED(); }
#endif

// COMPILE_ERROR VOID_PARAMETER: a property needs at least one parameter
#ifdef VOID_PARAMETER
SUEVE_PROPERTY(Parameters, Void, void) { SUEVE_SUCCEED(); }
#endif

// COMPILE_ERROR REFERENCE: must be a value or a const&
#ifdef REFERENCE
SUEVE_PROPERTY(Parameters, Reference, int, int&) { SUEVE_SUCCEED(); }
#endif

// COMPILE_ERROR RVALUE_REFERENCE: must be a value or a const&
#ifdef RVALUE_REFERENCE
SUEVE_PROPERTY(Parameters, RvalueReference, int&&) { SUEVE_SUCCEED(); }
#endif

// COMPILE_ERROR VOLATILE_REFERENCE: must be a value or a const&
#ifdef VOLATILE_REFERENCE
SUEVE_PROPERTY(Parameters, VolatileReference, const volatile int&) {}
#endif

// COMPILE_ERROR ARRAY: the type has no generator: declare
#ifdef ARRAY
SUEVE_PROPERTY(Parameters, Array, int values[3]) { SUEVE_SUCCEED(); }
#endif

// COMPILE_ERROR ARRAY_REFERENCE: the type has no generator: declare
#ifdef ARRAY_REFERENCE
SUEVE_PROPERTY(Parameters, ArrayReference, const int (&values)[3]) {}
#endif

// COMPILE_ERROR ABSTRACT_REFERENCE: the type has no generator: declare
#ifdef ABSTRACT_REFERENCE
SUEVE_PROPERTY(Parameters, AbstractReference, const Abstract& value) {}
#endif

// COMPILE_ERROR ABSTRACT_VALUE: abstract
#ifdef ABSTRACT_VALUE
SUEVE_PROPERTY(Parameters, AbstractValue, Abstract value) { SUEVE_SUCCEED(); }
#endif

// COMPILE_ERROR CONST_ELEMENT: must have no const, volatile or reference
#ifdef CONST_ELEMENT
SUEVE_PROPERTY(Parameters, ConstElement, std::optional<const int> value) {}
#endif

// COMPILE_ERROR WITHOUT_GENERATOR: the type has no generator: declare
#ifdef WITHOUT_GENERATOR
SUEVE_PROPERTY(Parameters, WithoutGenerator, int, Alone) { SUEVE_SUCCEED(); }
#endif

// COMPILE_ERROR THAT_CANNOT_MOVE: that cannot move must be a const&
#ifdef THAT_CANNOT_MOVE
SUEVE_PROPERTY(Parameters, ThatCannotMove, Pinned) { SUEVE_SUCCEED(); }
#endif

// COMPILE_ERROR THROWING_DESTRUCTOR: needs a noexcept destructor
#ifdef THROWING_DESTRUCTOR
SUEVE_PROPERTY(Parameters, Throwing, const ThrowingDestructor& value) {}
#endif

// COMPILE_ERROR THROWING_DESTRUCTOR_VALUE: needs a noexcept destructor
#ifdef THROWING_DESTRUCTOR_VALUE
SUEVE_PROPERTY(Parameters, ThrowingValue, ThrowingDestructor value) {}
#endif

// COMPILE_ERROR DEFAULT_ARGUMENT: default argument
#ifdef DEFAULT_ARGUMENT
SUEVE_PROPERTY(Parameters, DefaultArgument, int value = 1) { SUEVE_SUCCEED(); }
#endif

// COMPILE_ERROR VARIADIC: no matching || invalid conversion
#ifdef VARIADIC
SUEVE_PROPERTY(Parameters, Variadic, int value, ...) { SUEVE_SUCCEED(); }
#endif

SUEVE_PROPERTY(Parameters, Accepted, const int, const bool&, const Pinned&,
               const std::optional<std::pair<int, bool>> optional,
               int trailing  // a comment
) {
  SUEVE_ASSUME(optional.has_value() || trailing == 0);
  SUEVE_SUCCEED();
}

}  // namespace
