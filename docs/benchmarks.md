# Benchmarks

[User guide](README.md)

A benchmark measures the time of a loop. sueve takes many samples and gives the median and an interval.
It can compare the times with a baseline, and report a regression.

## BENCHMARK

`BENCHMARK(Suite, Name)` starts a benchmark. Put the code that you measure in the loop:

```cpp
#include <numeric>
#include <vector>

#include "sueve/sueve_bench.hpp"

namespace {

int total(const std::vector<int>& values) {
  return std::accumulate(values.begin(), values.end(), 0);
}

}  // namespace

BENCHMARK(Inventory, Total) {
  std::vector<int> values(1000, 1);
  while (bench.keep_running()) {
    sueve::do_not_optimize(values);
    sueve::do_not_optimize(total(values));
  }
}

TEST(Inventory, StartsEmpty) { EXPECT_EQ(total({}), 0); }
```

- Include `sueve/sueve_bench.hpp`. It also gives `TEST` and all checks.
- The body gets the parameter `bench`. Call `bench.keep_running()` in one `while` loop.
- The code before and after the loop is not measured. It runs again for each sample, also in the warm-up.
- You can use checks in the body. A benchmark needs no check, also with `--strict`.
- A benchmark has no fixture and no suite hooks. Use a different suite name than the `TEST_F` suites.
- The names follow the rules of `TEST`. See [Names](test_cases.md#names).

## A usual run

Without `--bench`, each benchmark runs one time, as a test case. The loop does one iteration.
This shows that the body works. sueve measures nothing:

```console
> engine_tests
[==========] Running 2 tests from 1 test suite.
[----------] 2 tests from Inventory
[ RUN      ] Inventory.Total
[       OK ] Inventory.Total (0 ms)
[ RUN      ] Inventory.StartsEmpty
[       OK ] Inventory.StartsEmpty (0 ms)
[----------] 2 tests from Inventory (0 ms total)

[==========] 2 tests from 1 test suite ran. (0 ms total)
[  PASSED  ] 2 tests.
```

## Measure

`--bench` measures the benchmarks and runs no other test cases:

```console
> engine_tests --bench
[==========] Running 1 test from 1 test suite.
[----------] 1 test from Inventory
[ RUN      ] Inventory.Total
[    BENCH ] Inventory.Total: median 57.3 ns [57.2 ns, 57.7 ns], 30 x 200000
[       OK ] Inventory.Total (469 ms)
[----------] 1 test from Inventory (469 ms total)

[==========] 1 test from 1 test suite ran. (470 ms total)
[  PASSED  ] 1 test.
```

| Part of the `BENCH` line | Meaning |
| --- | --- |
| `median 57.3 ns` | The median time of one iteration |
| `[57.2 ns, 57.7 ns]` | An interval that contains the true median with a probability of 95 % or more. With 5 samples, the probability is less. See [Limits](limits.md#benchmarks) |
| `30 x 200000` | 30 samples, each with 200,000 iterations |

| Flag | Effect |
| --- | --- |
| `--bench` | Measure the benchmarks. Run no other test cases |
| `--bench-samples=N` | Take `N` samples of each benchmark. The default is 30. `N` is 5 or more |
| `--bench-time=MS` | Measure each sample for about `MS` milliseconds. The default is 10. `MS` is 1 or more |

The other benchmark flags need `--bench`. Without it, they are usage errors, and the exit code is 2.

```mermaid
flowchart LR
  scale["Find the iterations:<br>one sample takes --bench-time"] --> warm["Warm up<br>for 100 ms"]
  warm --> samples["Take --bench-samples samples<br>with equal iterations"]
  samples --> statistics["Median, interval,<br>minimum, maximum"]
  statistics --> compare["Compare with<br>the baseline (optional)"]
```

- sueve increases the iterations until one sample takes `--bench-time`. The maximum is 1,000,000,000 iterations.
- Then it warms up for 100 ms, and takes the samples. All samples have the same number of iterations.
- The times are per iteration. The units are ns, us, ms and s, with three significant digits.
- A failure in a sample stops the measurement. The benchmark then has no result line.

### Release builds

Measure a build with `NDEBUG`, for example the Release configuration.
When a selected benchmark is built without `NDEBUG`, `--bench` prints a warning first:

```text
A benchmark is built without NDEBUG: its times can be longer than in a release build.
```

With `--strict`, such a benchmark also fails the gate with the reason `bench_without_ndebug`.

### do_not_optimize

The compiler can remove code whose result nobody uses. Then the benchmark measures nothing.
`sueve::do_not_optimize(value)` tells the compiler that other code can read the value:

- Give the result of the measured code to `do_not_optimize()`.
- Give a fixed input to `do_not_optimize()` in the loop. The input must be a variable that is not `const`.
  Otherwise, the compiler can calculate the result one time, before the loop.

The example above does both: `values` is the input, and `total(values)` is the result.

### Failures of a benchmark

| Message | Cause |
| --- | --- |
| `The benchmark never called keep_running().` | The body has no loop |
| `The benchmark left the loop before keep_running() returned false.` | A `break` or a `return` in the loop |
| `The timer did not move during the benchmark.` | A sample took 0 ns. While sueve finds the iterations, only a sample with the maximum iterations counts |
| `The timer went backwards during the benchmark.` | The timer gave a smaller time than before |
| `The benchmark has no valid samples.` | The samples are not finite numbers |

These failures are fatal. Their location is the `BENCHMARK` line.

## Baseline

A baseline is a results file of an earlier `--bench` run. sueve compares each benchmark with its entry in the baseline.

1. Write a baseline: `engine_tests --bench --results=baseline.json`.
2. Change your code.
3. Compare: `engine_tests --bench --baseline=baseline.json`.

After a change that makes the benchmark slower, the comparison prints a regression:

```console
> engine_tests --bench --baseline=baseline.json
[==========] Running 1 test from 1 test suite.
[----------] 1 test from Inventory
[ RUN      ] Inventory.Total
[    BENCH ] Inventory.Total: median 214 ns [211 ns, 256 ns], 30 x 40000
[    BENCH ] Inventory.Total: regression +246% (baseline median 61.7 ns)
[       OK ] Inventory.Total (431 ms)
[----------] 1 test from Inventory (431 ms total)

[==========] 1 test from 1 test suite ran. (431 ms total)
[  PASSED  ] 1 test.

 1 BENCHMARK REGRESSION
```

- The regression line and the last line are yellow. The test case still passes.
- A regression does not change the exit code. With `--fail-on-regression`, the exit code is 1.
- The results file has the verdict of each benchmark. See [Results file](results.md#benchmark-payload).

| Flag | Effect |
| --- | --- |
| `--baseline=FILE` | Compare with the results in `FILE`. Needs `--bench` |
| `--bench-threshold=N` | Ignore a change of `N` percent or less. The default is 10. Needs `--bench` |
| `--fail-on-regression` | A regression gives the exit code 1. Needs `--bench` and `--baseline` |

### Verdicts

| Verdict | When |
| --- | --- |
| `regression` | All three: the median is slower by more than the threshold, the intervals do not overlap, and the minimum is slower by more than the threshold |
| `faster` | The same three conditions, but faster |
| `same` | Neither of the two above |
| `new` | The baseline has no entry for the benchmark |

- The change is (new median - baseline median) / baseline median. `+246%` is 3.46 times the baseline median.
- The key of an entry is the suite and the name. With more than one repeat in the file, the last repeat counts.
- A benchmark that did not pass in the baseline, or that ran only one time, has no entry.
- Measure the baseline and the new times on the same machine, when the machine is quiet.

### Other builds

sueve compares the compiler, the pointer size and the `NDEBUG` state with the baseline.
When one of them is different, it prints a warning and compares nothing:

```text
The baseline has a different compiler, pointer size or NDEBUG. The benchmarks are not compared.
```

With `--fail-on-regression`, this is an error instead. No test case runs, and the exit code is 2.

### Errors

A baseline that sueve cannot use stops the run before a test case runs. The exit code is 2:

```console
> engine_tests --bench --baseline=missing.json
Cannot read the baseline file 'missing.json'. No test cases ran.
```

- A damaged file, an `incomplete` file and a file of another schema are errors too.
- With `--fail-on-regression`, a baseline without a benchmark that sueve can compare is an error.
- With `--fail-on-regression`, the baseline and the results file must be different files.

See [Limits](limits.md#benchmarks) and [Limits](limits.md#baseline).
