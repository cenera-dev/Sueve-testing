# Value printing

[User guide](README.md)

When a check fails, its message shows the values of the operands.
sueve prints each type. You can select how your types print.

## Your own types

### print_to

Write a function `print_to()` in the namespace of the type:

```cpp
#include <ostream>

#include "sueve/sueve_unit.hpp"

namespace engine {

struct Vec2 {
  int x = 0;
  int y = 0;

  bool operator==(const Vec2&) const = default;
};

void print_to(const Vec2& value, std::ostream& os) {
  os << '(' << value.x << ", " << value.y << ')';
}

}  // namespace engine

TEST(Printing, PrintTo) {
  const engine::Vec2 position{.x = 1, .y = 2};
  EXPECT_EQ(position, engine::Vec2());
}
```

```text
printing_test.cpp(22): error: Expected equality of these values:
  position
    Which is: (1, 2)
  engine::Vec2()
    Which is: (0, 0)
```

sueve uses `print_to()` before all other rules. No other library uses it, so your other output does not change.

### operator<<

A type that has an `operator<<` for `std::ostream` prints with that operator:

```cpp
#include <ostream>

#include "sueve/sueve_unit.hpp"

namespace engine {

struct Angle {
  int degrees = 0;

  bool operator==(const Angle&) const = default;
};

std::ostream& operator<<(std::ostream& os, const Angle& angle) {
  return os << angle.degrees << " degrees";
}

}  // namespace engine

TEST(Printing, Operator) {
  const engine::Angle turn{.degrees = 90};
  EXPECT_EQ(turn, engine::Angle());
}
```

```text
  turn
    Which is: 90 degrees
```

### Enumerations

An enumeration prints its number. Write `print_to()` to print a name.
An `operator<<` does not change how an operand prints, because the enumeration rule comes first:

```cpp
#include <cstdint>
#include <ostream>

#include "sueve/sueve_unit.hpp"

namespace engine {

enum class Team : std::uint8_t { RED, BLUE };
enum class Level : std::uint8_t { FOREST, DESERT };

void print_to(const Team& team, std::ostream& os) {
  os << (team == Team::RED ? "RED" : "BLUE");
}

}  // namespace engine

TEST(Printing, Enumerations) {
  const engine::Team team = engine::Team::RED;
  EXPECT_EQ(team, engine::Team::BLUE);
  const engine::Level level = engine::Level::FOREST;
  EXPECT_EQ(level, engine::Level::DESERT);
}
```

```text
  team
    Which is: RED
  engine::Team::BLUE
    Which is: BLUE
```

```text
  level
    Which is: 0
  engine::Level::DESERT
    Which is: 1
```

## Rule order

sueve uses the first rule that applies:

| Order | Type | Output | Example |
| --- | --- | --- | --- |
| 1 | A type with a `print_to()` in its namespace | The text that `print_to()` writes | `(1, 2)` |
| 2 | `bool` | The word | `true` |
| 3 | `char`, `wchar_t` and the Unicode character types | The character and its number | `'a' (97)` |
| 4 | `signed char`, `unsigned char`, `std::byte` | The number | `255` |
| 5 | `char*`, `char` arrays, `std::string`, `std::string_view` | The text in quotes, with C escapes | `"two\nlines"` |
| 6 | Other pointers, `nullptr` and functions | The address | `0x000001F4A0B0C0D0` |
| 7 | Floating-point types | The shortest text that gives the same value | `0.1` |
| 8 | Enumerations | The number | `2` |
| 9 | A type with `operator<<` | The text that the operator writes | `90 degrees` |
| 10 | `std::optional` | The value, or `(nullopt)` | `(nullopt)` |
| 11 | `std::pair`, `std::tuple` | The elements | `(1, "a")` |
| 12 | Ranges that you can iterate when they are `const`, and arrays that are not `char` arrays | The elements, 32 at most | `{ 1, 2, 3 }` |
| 13 | Other types that are trivially copyable | The bytes | `<2-byte object 01 00>` |
| 14 | All other types | A fixed text | `<unprintable object>` |

- A null `char*` prints `NULL`. Other null pointers print `(nullptr)`.
- Elements of optionals, pairs, tuples and ranges use the same rules again.
- A range can give a proxy object for each element, as `std::vector<bool>` does. If the value type of that range is arithmetic, sueve converts each element to the value type. The `print_to()` and `operator<<` of the proxy are not used. If the value type is not arithmetic, the element uses the rules again.
- An empty range prints `{}`.

This example shows some of the rules:

```cpp
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "sueve/sueve_unit.hpp"

TEST(Printing, Rules) {
  const std::vector<int> scores{1, 2, 3};
  EXPECT_EQ(scores, std::vector<int>());
  const std::pair<int, std::string> entry(1, "two\nlines");
  EXPECT_EQ(entry, std::make_pair(0, std::string()));
  const std::optional<double> speed = 0.1;
  EXPECT_EQ(speed, std::nullopt);
  const char letter = 'a';
  EXPECT_EQ(letter, 'b');
  const std::vector<bool> flags{true, false};
  EXPECT_EQ(flags, std::vector<bool>());
}
```

```text
  scores
    Which is: { 1, 2, 3 }
  std::vector<int>()
    Which is: {}
```

```text
  entry
    Which is: (1, "two\nlines")
  std::make_pair(0, std::string())
    Which is: (0, "")
```

```text
  speed
    Which is: 0.1
  std::nullopt
    Which is: (nullopt)
```

```text
  letter
    Which is: 'a' (97)
  'b'
    Which is: 'b' (98)
```

```text
  flags
    Which is: { true, false }
  std::vector<bool>()
    Which is: {}
```

`Which is:` does not appear when the text of the value is equal to the text of the expression.

## Print a value yourself

`sueve::print_value()` writes a value to a stream with the same rules:

```cpp
#include <sstream>
#include <vector>

#include "sueve/sueve_core_printer.hpp"
#include "sueve/sueve_unit.hpp"

TEST(Printing, PrintValue) {
  std::ostringstream os;
  sueve::print_value(os, std::vector<int>{4, 5});
  EXPECT_EQ(os.str(), "{ 4, 5 }");
}
```

See [Limits](limits.md#value-printing) for the cases that can surprise you.
