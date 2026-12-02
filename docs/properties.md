# Properties

A property is a test case that runs its body with many generated arguments.
Each run of the body is one case. This page tells how sueve shrinks a failed case.

```cpp
#include "sueve/sueve_property.hpp"

PROPERTY(Health, StaysBelowTheLimit, int value) { EXPECT_LT(value, 1000); }
```

## Shrinking

When a case fails, sueve does not report it at once. It looks for a smaller case that also fails.
This is shrinking. Each smaller case that fails is one shrink.

The run prints this text, for example:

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

### Generators of your own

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
