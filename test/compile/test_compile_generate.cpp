#include <array>
#include <optional>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

// Before the header, so that it would hide a generator that sueve looks for.
extern int generate;

#include "sueve/sueve_property_generate.hpp"

namespace game {

struct Complete {
  bool flag = false;
};

struct Alone {};

class Pinned {
 public:
  Pinned() = default;
  Pinned(const Pinned&) = delete;
  Pinned& operator=(const Pinned&) = delete;
};

Complete generate(std::type_identity<Complete> /*type*/,
                  sueve::Source& source) {
  return {.flag = source.boolean()};
}

Pinned generate(std::type_identity<Pinned> /*type*/,
                sueve::Source& /*source*/) {
  return {};
}

struct WithDeleted {};

WithDeleted generate(std::type_identity<WithDeleted> /*type*/,
                     sueve::Source& /*source*/) {
  return {};
}

std::optional<WithDeleted> generate(
    std::type_identity<std::optional<WithDeleted>> type,
    sueve::Source& source) = delete;

template <typename First>
std::pair<First, WithDeleted> generate(
    std::type_identity<std::pair<First, WithDeleted>> /*type*/,
    sueve::Source& /*source*/) {
  return {};
}

template <typename Second>
std::pair<WithDeleted, Second> generate(
    std::type_identity<std::pair<WithDeleted, Second>> /*type*/,
    sueve::Source& /*source*/) {
  return {};
}

class Explicit {
 public:
  explicit Explicit(int number = 0) : _number(number) {}

  int number() const { return _number; }

 private:
  int _number;
};

Explicit generate(std::type_identity<Explicit> /*type*/,
                  sueve::Source& /*source*/) {
  return Explicit(1);
}

}  // namespace game

namespace {

using sueve::detail::generated;

// COMPILE_ERROR WITHOUT_GENERATOR: the type has no generator: declare
#ifdef WITHOUT_GENERATOR
using Value = game::Alone;
#else
using Value = game::Complete;
#endif

// COMPILE_ERROR IN_AN_ARRAY: an element of a standard container has no
#ifdef IN_AN_ARRAY
using OfArray = game::Alone;
#else
using OfArray = game::Complete;
#endif

// COMPILE_ERROR IN_A_PAIR: an element of a standard container has no
#ifdef IN_A_PAIR
using OfPair = game::Alone;
#else
using OfPair = game::Complete;
#endif

// COMPILE_ERROR IN_A_TUPLE: an element of a standard container has no
#ifdef IN_A_TUPLE
using OfTuple = game::Alone;
#else
using OfTuple = game::Complete;
#endif

// COMPILE_ERROR IN_AN_OPTIONAL: an element of a standard container has no
#ifdef IN_AN_OPTIONAL
using OfOptional = game::Alone;
#else
using OfOptional = game::Complete;
#endif

// COMPILE_ERROR IN_A_VECTOR: an element of a standard container has no
#ifdef IN_A_VECTOR
using OfVector = game::Alone;
#else
using OfVector = game::Complete;
#endif

// COMPILE_ERROR IN_A_NESTED_CONTAINER: the type has no generator: declare
#ifdef IN_A_NESTED_CONTAINER
using Nested = game::Alone;
#else
using Nested = game::Complete;
#endif

// COMPILE_ERROR THAT_CANNOT_MOVE: a standard container cannot be generated
#ifdef THAT_CANNOT_MOVE
using Moved = game::Pinned;
#else
using Moved = game::Complete;
#endif

// COMPILE_ERROR WITH_A_DELETED_GENERATOR: your own for the container is ambig
#ifdef WITH_A_DELETED_GENERATOR
using Deleted = game::WithDeleted;
#else
using Deleted = game::Complete;
#endif

// COMPILE_ERROR WITH_TWO_GENERATORS: your own for the container is ambig
#ifdef WITH_TWO_GENERATORS
using WithTwo = game::WithDeleted;
#else
using WithTwo = game::Complete;
#endif

// COMPILE_ERROR WITH_EXPLICIT_CONSTRUCTOR: type of an empty array is expl
#ifdef WITH_EXPLICIT_CONSTRUCTOR
using InEmptyArray = game::Explicit;
#else
using InEmptyArray = game::Complete;
#endif

// COMPILE_ERROR OF_CONST: must have no const, volatile or reference
#ifdef OF_CONST
using OfConst = const game::Complete;
#else
using OfConst = game::Complete;
#endif

// COMPILE_ERROR WITH_CONST: must have no const, volatile or reference
#ifdef WITH_CONST
using Unqualified = const game::Complete;
#else
using Unqualified = game::Complete;
#endif

[[maybe_unused]] void use_generators(sueve::Source& source) {
  generated<Value>(source);
  generated<std::array<OfArray, 2>>(source);
  generated<std::pair<bool, OfPair>>(source);
  generated<std::tuple<bool, OfTuple>>(source);
  generated<std::optional<OfOptional>>(source);
  generated<std::vector<OfVector>>(source);
  generated<std::array<std::optional<Nested>, 2>>(source);
  generated<game::Pinned>(source);
  generated<std::optional<Moved>>(source);
  generated<game::WithDeleted>(source);
  generated<std::optional<Deleted>>(source);
  generated<std::pair<WithTwo, game::WithDeleted>>(source);
  generated<game::Explicit>(source);
  generated<std::array<InEmptyArray, 0>>(source);
  generated<std::optional<OfConst>>(source);
  generated<Unqualified>(source);
}

}  // namespace
