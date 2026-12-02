# Properties

[User guide](README.md)

A property is a test case that runs its body with many generated arguments.
Each run of the body is one case. A generator makes each argument.
When a case fails, sueve shrinks it to a smaller case and reports that case.

## PROPERTY

`PROPERTY(Suite, Name, parameters)` starts a property. The parameters follow the two names:

```cpp
#include <algorithm>
#include <cstddef>
#include <vector>

#include "sueve/sueve_property.hpp"

PROPERTY(Sorting, KeepsTheSize, std::vector<int> values) {
  const std::size_t size = values.size();
  std::ranges::sort(values);
  EXPECT_EQ(values.size(), size);
}
```

- Include `sueve/sueve_property.hpp`. It also gives all checks.
- A property needs one or more parameters.
- A parameter is a value or a `const&`. A non-const reference does not compile.
- A parameter cannot have a default argument.
- The type of each parameter needs a generator. See [Built-in generators](#built-in-generators) and [Generators of your own](#generators-of-your-own).
- A property has no fixture and no suite hooks. Use a different suite name than the `TEST_F` suites.
- The names follow the rules of `TEST`. See [Names](test_cases.md#names).

A property that passes prints the usual lines. A run with a property prints its seed first:

```console
> engine_tests --seed=7 --filter=Sorting.*
Note: filter = Sorting.*
Note: seed = 7
[==========] Running 1 test from 1 test suite.
[----------] 1 test from Sorting
[ RUN      ] Sorting.KeepsTheSize
[       OK ] Sorting.KeepsTheSize (0 ms)
[----------] 1 test from Sorting (0 ms total)

[==========] 1 test from 1 test suite ran. (0 ms total)
[  PASSED  ] 1 test.
```

## Cases and seed

| Flag | Effect |
| --- | --- |
| `--property-cases=N` | Run `N` cases of each property. The default is 100. `N` is 1 or more |
| `--seed=N` | Set the seed. 0 selects a random seed. The default is 0 |

- sueve makes the cases of a property from the seed and the full name of the property.
- The same seed gives the same cases on all platforms that sueve supports. See [Limits](limits.md#source).
- With `--repeat`, the second repeat uses the seed plus 1, and so on.
- With `--shuffle`, sueve prints only `Note: shuffle seed = N`. Use this seed.

## ASSUME

`ASSUME(condition)` discards the case when the condition is false. The body stops, and the case does not count:

```cpp
#include <cstddef>
#include <vector>

#include "sueve/sueve_property.hpp"

PROPERTY(Inventory, RemoveTakesOneItem, std::vector<int> items) {
  ASSUME(!items.empty());
  const std::size_t before = items.size();
  items.pop_back();
  EXPECT_EQ(items.size(), before - 1);
}
```

- sueve runs more cases until `N` cases are not discarded.
- After more than 10 × `N` discarded cases, the property fails: `The property gave up: too many discarded cases.`
- A failure before a false `ASSUME` counts. A failure after it does not count.
- `ASSUME` contains a `return`. Use it only in the body, or in a function that returns `void`.
- A false `ASSUME` outside a property is a fatal failure: `ASSUME() was called outside a property.`

Prefer a generator that makes only correct values. Many discarded cases make the run slow.

## Failures

A case fails when a check in it fails, or when it throws an exception. sueve then shrinks the case.
The failure has the message of the first failure, the counterexample and a line to run the property again.
[Shrinking](#shrinking) shows an example.

- The counterexample has one line for each parameter: its name and its value. The value printer gives the value. See [Value printing](printing.md).
- When a value has more than one line, each line after the first starts with four spaces.
- When sueve cannot find the name of a parameter, it writes `argument 1`, `argument 2` and so on.
- When the value printer fails or throws, the value is `(not printed)`.
- `SKIP()` in a case skips the property. When a case failed before the skip, the property fails with that case.
- A fatal failure, a false `ASSUME` or a skip in a generator stops the case before the body.

## Built-in generators

| Type | Values |
| --- | --- |
| `bool` | `false` or `true` |
| Integers of 8 to 64 bits, signed and unsigned | Small numbers, the full range, and the smallest and largest values |
| `float`, `double` | Finite values from -2^20 to 2^20 |
| `std::string` | 0 to 32 printable ASCII characters |
| `std::vector<T>` | 0 to 32 elements |
| `std::array<T, N>` | `N` elements |
| `std::pair<A, B>`, `std::tuple<Ts...>` | One value of each type |
| `std::optional<T>` | Empty or one value |

- `char`, `wchar_t`, `char8_t`, `char16_t` and `char32_t` have no generator.
- A `std::vector` with an allocator that is not the default one has no generator.
- In a vector or optional in another vector or optional, the maximum length is 32 divided by 2 for each level.
  At level 6 and deeper, vectors and optionals are empty.
- One case has at most 10,000 elements of vectors and nested optionals, for all arguments together.
  After that, sueve makes these vectors and optionals empty.
- `arbitrary<T>` is true when `T` has a generator. Use it in a `static_assert`.

## Generators of your own

Write a function `generate()` in the namespace of your type. It gets a `sueve::Source` and returns the value:

```cpp
#include <cstdint>
#include <string>
#include <type_traits>
#include <vector>

#include "sueve/sueve_property.hpp"

namespace game {

enum class Team : std::uint8_t { RED, BLUE };

struct Player {
  std::string name;
  Team team = Team::RED;
  float speed = 0.0F;
  std::vector<int> items;
};

Player generate(std::type_identity<Player> /*type*/, sueve::Source& source) {
  Player player;
  player.name = sueve::generate(std::type_identity<std::string>{}, source);
  player.team = source.boolean() ? Team::BLUE : Team::RED;
  player.speed = source.real(0.0F, 10.0F);
  player.items.resize(source.size(4));
  for (int& item : player.items) {
    item = source.integer(1, 99);
  }
  return player;
}

}  // namespace game

static_assert(sueve::arbitrary<game::Player>);

PROPERTY(Players, HaveFewItems, const game::Player& player) {
  EXPECT_LE(player.items.size(), 4U);
  EXPECT_LE(player.speed, 10.0F);
}
```

| Function of `Source` | Result |
| --- | --- |
| `boolean()` | `false` or `true` |
| `integer(low, high)` | An integer from `low` to `high`. Both types must be the same |
| `real(low, high)` | A `float` or a `double` from `low` to `high`. Both types must be the same |
| `size(max)` | A `std::size_t` from 0 to `max` |

- `sueve::generate(std::type_identity<T>{}, source)` calls the built-in generator of `T`.
- Your generator has priority over a built-in generator, also for a standard type such as `std::optional<Player>`.
- Without a generator, the property does not compile. The error tells you to declare `generate()`.
- `integer()` accepts integers of 8 to 64 bits. It does not accept `bool` and character types.
- `low` above `high` is a fatal failure: `Source: the low bound is above the high bound.` The result is `low`.
- A bound of `real()` that is NaN or infinite is a fatal failure: `Source: a bound is not finite.` The result is 0.
- Use only the `Source` for random decisions. Do not use a clock, a global counter or `std::rand()`.

### Recursive types

A type that contains itself needs a `std::vector` or a `std::optional` between the levels.
The built-in generators of these types limit the depth and the number of elements, so the generation ends:

```cpp
#include <type_traits>
#include <vector>

#include "sueve/sueve_property.hpp"

namespace scene {

struct Node {
  int id = 0;
  std::vector<Node> children;
};

Node generate(std::type_identity<Node> /*type*/, sueve::Source& source) {
  return {.id = source.integer(0, 9),
          .children = sueve::generate(std::type_identity<std::vector<Node>>{},
                                      source)};
}

}  // namespace scene

PROPERTY(Scene, IdsAreSmall, const scene::Node& root) {
  for (const scene::Node& child : root.children) {
    EXPECT_LE(child.id, 9);
  }
}
```

A generator that calls itself in a different way needs its own limit. See [Limits](limits.md#generators).

## Shrinking

When a case fails, sueve does not report it at once. It looks for a smaller case that also fails.
This is shrinking. Each smaller case that fails is one shrink.

```cpp
#include "sueve/sueve_property.hpp"

PROPERTY(Health, StaysBelowTheLimit, int value) { EXPECT_LT(value, 1000); }
```

With `--seed=7`, the run prints this text:

```text
[ RUN      ] Health.StaysBelowTheLimit
health_test.cpp(3): error: Expected: (value) < (1000), actual: 1000 vs 1000
Property falsified after 2 cases and 21 shrinks:
  value = 1000
Reproduce: --filter=Health.StaysBelowTheLimit --seed=7
[  FAILED  ] Health.StaysBelowTheLimit (2 ms)
```

- `2 cases` is the number of cases that ran until the failure. The failed case counts.
- `21 shrinks` is the number of smaller cases that failed.
- `value = 1000` is the smallest case that sueve found.
- The failures are those of the smallest case.

### How sueve finds a smaller case

A generator makes each argument from a list of choices. A smaller choice gives a simpler value: `false`, a shorter length, or a number that is closer to 0.
sueve changes the choices of the failed case and runs the case again with them:

1. It deletes one to four choices that are next to each other.
2. It sets one choice to 0.
3. It makes one choice smaller by bisection.
4. When the first three steps find no smaller case, it does the pair step. It makes one choice 1 or 2 smaller.
   It sets the next choice to 2^k or 2^k + 1, for k = 63, 59, 55 and down to 3. A draw with a smaller range gets its largest choice.
   This changes an edge value, for example the largest `int`, into a number that can shrink again.

sueve keeps a case only when it fails and its choices are simpler. Fewer choices are simpler. With the same number of choices, the case with the first smaller choice is simpler.
sueve does not keep a case that passes or that `ASSUME` discards. Each failure counts, also a failure of another check.

The diagram shows the loop:

```text
 failed case
     |
     v
 delete, set to 0, bisect  --- a case was kept --->  (again)
     |
     | no case was kept
     v
 pair step  --- a case was kept --->  (again)
     |
     | no case was kept, or 1000 runs
     v
 run the smallest case again  --->  report
```

### Limits of shrinking

- Shrinking runs at most 1000 more cases for each failed property. The last of them is the second run of the smallest case.
- sueve does not count the cases of shrinking in `N cases` or as checks. It does not report their failures.
- A `SKIP()` while sueve shrinks stops the shrinking. The property fails with the smallest case that failed before the skip.
- The result is small, but it is not always the smallest possible case. A smaller case can need a change of two choices that the pair step does not make.

### The smallest case runs again

sueve runs the smallest case a second time. When it fails again, sueve reports the failures of this run.
When it passes, the property is not deterministic. sueve then reports the failures of the first run of the smallest case.
The first failure has this line before the counterexample:

```text
The property is not deterministic.
```

Make the body and the generators deterministic. Use only their arguments and the `Source`, not a clock or a global counter.

### Reproduce a failure

The `Reproduce:` line gives the flags that run the same cases again. Shrinking does not use the clock or a new seed, so the same flags give the same smallest case.

```text
my_tests --filter=Health.StaysBelowTheLimit --seed=7
```

When the run has another number of cases, the line also has `--property-cases=N`.

- Each character of a name that is not a letter A to Z or a to z, a digit or `_` becomes `?`. A UTF-8 character gives one `?` for each byte.
  The command line of Windows can have another encoding than the name. The `?` matches each encoding.
- A `?` matches any character. A negative part removes each other test case that the `?` also selects.
- A flag with a `?` has double quotes. Then bash, zsh, PowerShell and cmd do not expand the `?`.

For the property `Café.Moves` and a test case `CafXY.Moves`, the line is:

```text
Reproduce: "--filter=Caf??.Moves-CafXY.Moves" --seed=7
```

Two names with the same pattern, for example `Café` and `Cafè`, both match. See [Limits](limits.md#counterexample).

### Your generators and shrinking

Your generator shrinks with the built-in ones. Use the `Source` for each random decision, and put the simplest value at choice 0:

```cpp
#include <type_traits>

#include "sueve/sueve_property.hpp"

namespace game {

struct Hit {
  int damage = 0;
  bool critical = false;
};

Hit generate(std::type_identity<Hit> /*type*/, sueve::Source& source) {
  return {.damage = source.integer(0, 500), .critical = source.boolean()};
}

}  // namespace game

PROPERTY(Combat, DamageIsBelowTheCap, game::Hit hit) {
  EXPECT_LT(hit.damage * (hit.critical ? 2 : 1), 600);
}
```

The smallest case of this property has `critical` true and `damage` 300.

A generator that draws until it gets a choice that is not 0 also works.
When sueve shrinks, a replay gives 0 to each draw after the last choice. After 100,000 such draws, the draws get fixed random choices, and sueve does not keep that case.
