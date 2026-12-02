# Results file

[User guide](README.md)

`--results=FILE` writes all results of a run to a JSON file. Other programs can read it, for example a CI job or an AI agent.
The [baseline](benchmarks.md#baseline) of the benchmarks is also a results file.

```console
> engine_tests --seed=7 --filter=Health.* --results=results.json
```

The file is one line, without a line end at the end. This example shows it with line ends. It has the result of the property in [Shrinking](properties.md#shrinking):

```json
{
  "schema": "sueve-results/1",
  "state": "complete",
  "exit_code": 1,
  "environment": {
    "compiler": "MSVC 19.52.37029.0",
    "pointer_bits": 64,
    "ndebug": null,
    "exceptions": true
  },
  "run": { "filter": "Health.*", "repeat": 1, "shuffle": false, "seed": "7", "bench": false },
  "messages": [],
  "run_level_failures": [],
  "gate": null,
  "iterations": [
    {
      "number": 1,
      "duration_ns": 258300,
      "results": [
        {
          "kind": "property",
          "suite": "Health",
          "name": "StaysBelowTheLimit",
          "status": "failed",
          "file": "health_test.cpp",
          "line": 3,
          "duration_ns": 221900,
          "failures": [
            {
              "file": "health_test.cpp",
              "line": 3,
              "fatal": false,
              "message": "Expected: (value) < (1000), actual: 1000 vs 1000\nProperty falsified after 2 cases and 21 shrinks:\n  value = 1000\nReproduce: --filter=Health.StaysBelowTheLimit --seed=7"
            }
          ],
          "skip": null,
          "artifacts": [],
          "checks": 2,
          "succeeds": 0,
          "payload": {
            "cases": 2,
            "discarded": 0,
            "shrinks": 21,
            "seed": "7",
            "counterexample": [ { "name": "value", "text": "1000" } ]
          }
        }
      ]
    }
  ]
}
```

## Top level

| Field | Contents |
| --- | --- |
| `schema` | Always `"sueve-results/1"` in this version |
| `state` | `"complete"`, or `"incomplete"` while the run continues |
| `exit_code` | The exit code of the run. It can be the [skip exit code](running.md#skip-exit-code) |
| `environment` | The build: `compiler`, `pointer_bits`, `ndebug` and `exceptions` |
| `run` | The settings: `filter`, `repeat`, `shuffle`, `seed` and `bench` |
| `messages` | The warnings and errors: `{ "level": "warning" or "error", "text" }` |
| `run_level_failures` | The failures outside a test case, for example in a suite hook |
| `gate` | The strict gate, or `null` without `--strict`. See [Gate in the results file](running.md#gate-in-the-results-file) |
| `iterations` | One entry for each repeat: `number`, `duration_ns` and `results` |

- `ndebug` is `true` when all benchmarks of the executable have `NDEBUG`, `false` when one has none, and `null` without a benchmark.
- `seed` is a text, because a JSON reader can lose digits of a large number.

## Results

Each entry of `results` is one test case:

| Field | Contents |
| --- | --- |
| `kind` | `"unit"`, `"property"` or `"bench"` |
| `suite`, `name` | The two names |
| `status` | `"passed"`, `"failed"` or `"skipped"` |
| `file`, `line` | The location of the macro |
| `duration_ns` | The duration in nanoseconds |
| `failures` | `{ "file", "line", "fatal", "message" }` for each failure |
| `skip` | `null`, or `{ "reason", "file", "line" }` of the first skip |
| `artifacts` | Always empty in this version |
| `checks`, `succeeds` | The [number of checks](running.md#number-of-checks) |
| `payload` | The data of the kind, or `null` |

- A failure of a check has the location of the check. A failure from an exception has an empty `file` and the line 0.
- `skip` is `null` for a failed test case, also when it has a skip.

### Benchmark payload

With `--bench`, a benchmark has this payload. The times are for one iteration.
This payload comes from `--bench --baseline=baseline.json`:

```json
{
  "iterations": 100000,
  "median_ns": 58.2505,
  "low_ns": 58.03,
  "high_ns": 58.627,
  "min_ns": 57.227,
  "max_ns": 76.64,
  "samples_ns": [ 58.512, 58.405, 58.068 ],
  "baseline": { "median_ns": 61.707499999999996, "change": -0.056022363570068366, "verdict": "same" }
}
```

- `samples_ns` has each sample in the order of the run. The example shows only three of 30.
- `baseline` is `null` without `--baseline`.
- `verdict` is `"none"`, `"new"`, `"same"`, `"faster"` or `"regression"`. `"none"` means that sueve did not compare.
- With `"new"`, `median_ns` and `change` are `null`.
- `change` is 0.1 for a median that is 10 % slower.
- Without `--bench`, a benchmark runs one time and has the payload `null`.

### Property payload

| Field | Contents |
| --- | --- |
| `cases` | The number of cases that ran and were not discarded |
| `discarded` | The number of cases that `ASSUME` discarded |
| `shrinks` | The number of smaller cases that failed |
| `seed` | The seed for `--seed`, as a text |
| `counterexample` | `{ "name", "text" }` for each parameter of the smallest failed case |

## When sueve writes the file

```mermaid
flowchart LR
  start["Before the run:<br>state incomplete"] --> run["Run the test cases"]
  run --> done["After the run:<br>state complete"]
  start -- "cannot write" --> two["Exit code 2.<br>No test case runs"]
  done -- "cannot write" --> one["Exit code 1"]
```

- sueve writes the file two times. A crash during the run leaves the `incomplete` file.
- A run that stops early, for example after a registration error, writes a complete file with its message and exit code.
- `--list-tests`, `--help`, an error in a flag and a nested run write no file.
- sueve makes no folders. The folder of the file must exist.
- The file is UTF-8. A byte that is not UTF-8 becomes U+FFFD. Infinity and NaN become `null`.
- A new optional field keeps the schema `sueve-results/1`. A changed or removed field gives a new schema.

Use an absolute path when a test case changes the current folder. See [Limits](limits.md#results-file).

## Folders in the file names

Each `file` is the path that the compiler gives, usually a full path.
It can contain the name of a user or of a folder on your machine. sueve puts no other user or machine name in the file.

With GCC, remove the start of the path with `-ffile-prefix-map`:

```cmake
target_compile_options(engine_tests PRIVATE
    "-ffile-prefix-map=${CMAKE_SOURCE_DIR}/=")
```

The file then has `tests/health_test.cpp` in place of `/home/ana/engine/tests/health_test.cpp`.
The option also changes `__FILE__` and the locations in the console output.
For MSVC, this guide gives no tested option. Remove the start of each `file` after the run, before you share the file.
