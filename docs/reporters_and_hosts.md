# Reporters and hosts

[User guide](README.md)

```mermaid
flowchart LR
  config["RunConfig"] --> run["run_all(config, host, reporters)"]
  registry["Registered test cases"] --> run
  run -- events --> console["Console reporter"]
  run -- events --> own["Your reporters"]
  console --> sink
  subgraph host ["Host"]
    sink["OutputSink"]
    timer["Timer"]
    files["FileSystem (optional)"]
  end
  timer -- time --> run
  run -- results file --> files
  files -- baseline, allowed skips --> run
```

## Your own reporter

A reporter gets an event for each step of a run.
Derive from `sueve::Reporter` and override the events that you need:

```cpp
#include <array>
#include <iostream>
#include <string>

#include "sueve/sueve.hpp"

TEST(Door, Opens) { EXPECT_EQ(1, 1); }

TEST(Door, Closes) { EXPECT_EQ(2, 2); }

namespace {

class DotReporter : public sueve::Reporter {
 public:
  void on_test_end(const sueve::TestResult& result) override {
    _dots += result.status == sueve::TestStatus::PASSED ? '.' : 'x';
  }

  void on_run_end(const sueve::RunSummary& summary) override {
    std::cout << _dots << " exit code " << summary.exit_code << '\n';
  }

 private:
  std::string _dots;
};

}  // namespace

int main() {
  DotReporter dots;
  const std::array<sueve::Reporter*, 1> reporters{&dots};
  return sueve::run_all(sueve::RunConfig(), sueve::default_host(), reporters);
}
```

```text
[==========] 2 tests from 1 test suite ran. (0 ms total)
[  PASSED  ] 2 tests.
.. exit code 0
```

The console reporter always gets each event first. Your reporters follow in your order.
`run_all()` ignores null pointers in the list.

You cannot remove the console reporter. To send its text to a different place, write [your own host](#your-own-host).

`run_all()` with reporters does not use the flags that `init()` read. Fill the `RunConfig` in your own code.

### Events

| Event | When |
| --- | --- |
| `on_run_start` | One time, at the start |
| `on_iteration_start` | At the start of each repeat. The first number is 1 |
| `on_suite_start` | Before `set_up_test_suite()` |
| `on_test_start` | Before each test case |
| `on_assertion_failed` | For each failure in a test case, at once |
| `on_run_level_failure` | For each failure outside a test case |
| `on_bench_result` | With `--bench`, after the samples of a benchmark and before `on_test_end`. Only for a complete measurement |
| `on_test_end` | After each test case, also after a skipped test case |
| `on_suite_end` | After `tear_down_test_suite()` |
| `on_iteration_end` | At the end of each repeat, with the results of that repeat |
| `on_run_end` | One time, with the results of the last repeat and the exit code. A failure in this event can still change the result of `run_all()` to 1 |
| `on_warning` | There are no test cases, or `--bench` finds no benchmarks. In a run, also when the filter matches nothing, when a benchmark is built without `NDEBUG`, or when the baseline is of another build |
| `on_error` | The filter or the `RunConfig` is incorrect, or there is a registration error. Also when sueve cannot use the baseline, read the file of allowed skips or write the results file |

```mermaid
sequenceDiagram
  participant Run
  participant Reporter
  Run->>Reporter: on_run_start
  loop each repeat
    Run->>Reporter: on_iteration_start
    loop each suite
      Run->>Reporter: on_suite_start
      loop each test case
        Run->>Reporter: on_test_start
        Run->>Reporter: on_assertion_failed (zero or more)
        opt a benchmark with --bench
          Run->>Reporter: on_bench_result
        end
        Run->>Reporter: on_test_end
      end
      Run->>Reporter: on_suite_end
    end
    Run->>Reporter: on_iteration_end
  end
  Run->>Reporter: on_run_end
  Run->>Reporter: on_run_level_failure (zero or more)
  opt the results file cannot be written after the run
    Run->>Reporter: on_error
    Run->>Reporter: on_run_level_failure (zero or more)
  end
```

The diagram shows `on_run_level_failure` only after the end of the run.
It can also come after `on_run_start`, in a suite, and before `on_iteration_end` or `on_run_end`.

When sueve cannot write the results file after the run, it sends `on_error` after `on_run_end`.
A failure that the file system reports in that write becomes `on_run_level_failure`. Both change the exit code 0, or the skip exit code, of `run_all()` to 1.

A run that stops early sends no `on_run_start` and no `on_run_end`.
It sends `on_warning`, `on_error` or both. It can also send `on_run_level_failure`.
A list of the test cases sends no events when it succeeds. An error, or a program without test cases, still sends its event.

No event has the reasons of a failed gate. The exit code of `on_run_end` contains the gate.
The exit code of `on_iteration_end` contains the reasons of this repeat and of the earlier repeats.
It is the skip exit code after a skip in this repeat or in an earlier repeat, when nothing failed.
A failure of the output sink while the gate prints becomes `on_run_level_failure`, after `on_run_end`.
A run that stops early sends no `on_run_end`, so no event then shows the gate. See [Strict mode](running.md#strict-mode).
`TestResult::checks` and `TestResult::succeeds` have the [number of checks](running.md#number-of-checks).

### Results of benchmarks and properties

`TestResult` has these members for the other kinds of test cases. The [results file](results.md) has the same data:

| Member | Contents |
| --- | --- |
| `duration_ns` | The duration in nanoseconds. `duration_ms` stays |
| `bench` | A `BenchResult` with `--bench`, after a complete measurement. Else empty |
| `property` | A `PropertyResult` for a property. Else empty |
| `artifacts` | Always empty in this version |

`BenchResult` has the iterations, `samples_ns`, the median, the interval, the minimum and the maximum.
With a baseline, it also has `baseline_median_ns`, `change` and `verdict`.
`PropertyResult` has `cases`, `discarded`, `shrinks`, `seed` and the `counterexample`.

This reporter prints the median of each benchmark:

```cpp
#include <array>
#include <iostream>

#include "sueve/sueve.hpp"

BENCHMARK(Door, Opens) {
  int angle = 0;
  while (bench.keep_running()) {
    sueve::do_not_optimize(++angle);
  }
}

namespace {

class MedianReporter : public sueve::Reporter {
 public:
  void on_bench_result(const sueve::TestCase& test_case,
                       const sueve::BenchResult& result) override {
    std::cout << test_case.suite << '.' << test_case.name << ' '
              << result.median_ns << " ns\n";
  }
};

}  // namespace

int main() {
  MedianReporter medians;
  const std::array<sueve::Reporter*, 1> reporters{&medians};
  const sueve::RunConfig config{.bench = true};
  return sueve::run_all(config, sueve::default_host(), reporters);
}
```

```text
[ RUN      ] Door.Opens
[    BENCH ] Door.Opens: median 0.893 ns [0.877 ns, 0.914 ns], 30 x 8000000
Door.Opens 0.893112 ns
[       OK ] Door.Opens (347 ms)
```

### Rules for reporters

- A reporter must not throw an exception.
- A reference parameter is valid only during the call. Copy the data that you keep.
- A `TestCase` pointer stays valid after the run, until the static objects are destroyed at process exit.
- A `TestCase` pointer does not identify a test case in a different run. Compare `suite` and `name`.
- Keep the reporter object until `run_all()` returns.

See [Limits](limits.md#reporters-and-nested-runs) for failures in reporters.

## Your own host

A host gives the output and the clock. It can also give access to files. Derive from `sueve::Host`, `sueve::OutputSink` and `sueve::Timer`:

```cpp
#include <cstdint>
#include <iostream>
#include <string>
#include <string_view>

#include "sueve/sueve.hpp"

TEST(Door, Opens) { EXPECT_EQ(1, 1); }

namespace {

class EngineLog : public sueve::OutputSink {
 public:
  void write(std::string_view text) override { _text += text; }
  const std::string& text() const { return _text; }

 private:
  std::string _text;
};

class EngineTimer : public sueve::Timer {
 public:
  std::int64_t now_ns() const override { return _clock.now_ns(); }

 private:
  sueve::StdTimer _clock;
};

class EngineHost : public sueve::Host {
 public:
  sueve::OutputSink& output() override { return _log; }
  sueve::Timer& timer() override { return _timer; }
  const std::string& text() const { return _log.text(); }

 private:
  EngineLog _log;
  EngineTimer _timer;
};

}  // namespace

int main() {
  EngineHost host;
  const int exit_code = sueve::run_all(sueve::RunConfig(), host);
  std::cout << "engine log:\n" << host.text();
  return exit_code;
}
```

```text
engine log:
[==========] Running 1 test from 1 test suite.
[----------] 1 test from Door
[ RUN      ] Door.Opens
[       OK ] Door.Opens (0 ms)
[----------] 1 test from Door (0 ms total)

[==========] 1 test from 1 test suite ran. (0 ms total)
[  PASSED  ] 1 test.
```

| Function | Default | Purpose |
| --- | --- | --- |
| `OutputSink::write()` | None: you write it | Write text. The text is not always a complete line |
| `OutputSink::flush()` | It does nothing | Write the text that the sink still keeps |
| `OutputSink::supports_color()` | `false` | Tell if `ColorMode::AUTO` uses colour |
| `Timer::now_ns()` | None: you write it | Give a time in nanoseconds that never goes down |
| `Host::output()`, `Host::timer()` | None: you write them | Return the same object each time |
| `Host::default_location_style()` | `LocationStyle::GCC` | Select the style for `LocationStyle::AUTO` |
| `Host::file_system()` | `nullptr` | Return the same object each time, or `nullptr`. `run_all()` uses it to write the results file. With `results_path` and `nullptr`, the exit code is 2, but not for a list or a nested run. `run_all()` also reads the baseline and the file of allowed skips with it. With `baseline_path` or `allowed_skips_path` and `nullptr`, the exit code is 2, but not for a list |
| `Host::break_into_debugger()` | It does nothing | Break into the attached debugger. With `break_on_failure`, the run flushes the output and calls it at a failure. Without a debugger, return, so that the run continues. See [Break on failure](running.md#break-on-failure) |
| `FileSystem::read()` | None: you write it | Return all bytes of a file. Return `std::nullopt` for an error |
| `FileSystem::write()` | None: you write it | Replace a file. Return `false` for an error |

`sueve::default_host()` returns a `WindowsHost` on Windows, and a `StdHost` on other platforms.
`run_all()` without a host uses it.

| Host | Output | Colour with `auto` | Location style | Break on failure |
| --- | --- | --- | --- | --- |
| `StdHost` | `std::cout` | Off | `gcc` | Does nothing |
| `WindowsHost` | `std::cout` | On in a console | `msvc` | Breaks when a debugger is attached |

Both hosts return a `StdFileSystem`. It does not change line ends and does not make folders.
A path has the same encoding as `argv`. See [Limits](limits.md#files). Your own host can also return a `StdFileSystem`:

```cpp
#include "sueve/sueve.hpp"

namespace {

class FileHost : public sueve::Host {
 public:
  sueve::OutputSink& output() override { return _output; }
  sueve::Timer& timer() override { return _timer; }
  sueve::FileSystem* file_system() override { return &_file_system; }

 private:
  sueve::StdOutputSink _output;
  sueve::StdTimer _timer;
  sueve::StdFileSystem _file_system;
};

}  // namespace

TEST(FileHost, GivesAccessToFiles) {
  FileHost host;
  ASSERT_NE(host.file_system(), nullptr);
  EXPECT_FALSE(host.file_system()->read("missing.txt").has_value());
}
```

## Nested runs

A test case can call `run_all(config, host, reporters)`. This is a nested run.
Use it to test your own checks and reporters. The filter must not select the outer test case:

```cpp
#include <array>
#include <string>
#include <string_view>

#include "sueve/sueve.hpp"

namespace {

class SilentOutput : public sueve::OutputSink {
 public:
  void write(std::string_view /*text*/) override {}
};

class SilentHost : public sueve::Host {
 public:
  sueve::OutputSink& output() override { return _output; }
  sueve::Timer& timer() override { return _timer; }

 private:
  SilentOutput _output;
  sueve::StdTimer _timer;
};

class LastMessage : public sueve::Reporter {
 public:
  void on_assertion_failed(const sueve::TestCase& /*test_case*/,
                           const sueve::Failure& failure) override {
    _text = failure.message;
  }
  const std::string& text() const { return _text; }

 private:
  std::string _text;
};

bool in_nested_run = false;

}  // namespace

TEST(Inner, Fails) {
  if (in_nested_run) {
    FAIL() << "on purpose";
  }
}

TEST(Outer, SeesTheMessage) {
  SilentHost host;
  LastMessage message;
  const std::array<sueve::Reporter*, 1> reporters{&message};
  in_nested_run = true;
  const sueve::RunConfig config{.filter = "Inner.Fails"};
  const int exit_code = sueve::run_all(config, host, reporters);
  in_nested_run = false;
  EXPECT_EQ(exit_code, 1);
  EXPECT_EQ(message.text(), "Failed\non purpose");
}
```

A failed test case of the nested run does not change the result of the outer test case.
