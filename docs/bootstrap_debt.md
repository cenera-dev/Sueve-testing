# Bootstrap debt

sueve cannot run its own tests yet.
This list shows each bootstrap file that has behaviour but no test.

- Add a row when you add a bootstrap file with behaviour.
- Write the name of the test in "Covered by" when a test in `sueve_tests` checks the behaviour.
- Delete the row when that test passes.

When `sueve_tests` covers all rows, delete this file.

| File | Untested behaviour | Covered by |
| --- | --- | --- |
| `include/sueve/sueve_core_export.hpp` | On Windows, `SUEVE_API` is `__declspec(dllexport)` in the shared build and `__declspec(dllimport)` in projects that use the shared build. With GCC-compatible compilers on other platforms, `SUEVE_API` gives default visibility in the shared build and in projects that use it. `SUEVE_API` is empty in all other cases | |
| `src/include/core/sueve_core_config.hpp` | `SUEVE_HAS_EXCEPTIONS` is defined only when the compiler has exceptions turned on | |
| `src/core/sueve_core_registry.cpp` | `register_test()` adds the test case to one registry and returns `true`. The registry works during static initialization, before `main()`. `registered_tests()` gives the test cases in registration order. In the shared build, the shared library and the executable use the same registry | |
| `include/sueve/sueve_core_events.hpp` | Each `Reporter` event function does nothing unless a derived reporter overrides it | |
| `src/core/sueve_core_static_checks.cpp` | A default `RunConfig` has the filter `*`, one repeat, seed 0, `ColorMode::AUTO` and `LocationStyle::AUTO`. All its flags are `false`. `TestStatus` has the values `PASSED` = 0, `FAILED` = 1 and `SKIPPED` = 2. Each enum has the base `std::uint8_t`. The `static_assert` checks stop the build when one of these changes | |
| `include/sueve/sueve_host.hpp` | By default, `OutputSink::flush()` does nothing and `OutputSink::supports_color()` returns `false`. By default, `Host::default_location_style()` returns `LocationStyle::GCC` | |
| `src/core/sueve_core_filter.cpp` | `Filter` reads `POSITIVE[-NEGATIVE]`. Each part is a list of patterns, with `:` between them. An empty pattern has no effect. When the positive part has no pattern, it is `*`. In a pattern, `*` matches zero or more characters and `?` matches one character. `selects()` compares the patterns with `Suite.Name`. It returns `true` when the name matches a positive pattern and no negative pattern. The `static_assert` checks cover the examples of the filter syntax | |
| `src/core/sueve_core_context.cpp` | `begin_test_case()` starts a new test case context. `report_failure()` adds a failure to the current test case and sends `on_assertion_failed` to each reporter of the context. A reporter can report a failure during `on_assertion_failed`. `fatal_failure_count()` gives the number of fatal failures in the current test case. After a fatal failure, `has_fatal_failure()` returns `true` until `end_test_case()`. `report_skip()` keeps the reason and the location of the first skip, and `is_skipped()` then returns `true` until `end_test_case()`. `end_test_case()` gives a `TestResult` with the status `FAILED` when the test case has a failure, else `SKIPPED` after a skip, else `PASSED`. This `TestResult` holds the reason of the first skip in `skip_reason` and its location in `skip_file` and `skip_line`. Outside a test case, `report_failure()` adds a run-level failure. Outside a test case, `report_skip()` adds a fatal run-level failure. Its message tells that `SKIP()` was called outside a test case, and holds the reason. Outside a test case, `fatal_failure_count()` returns 0 and `has_fatal_failure()` returns `false`. `clear_run_level_failures()` removes all run-level failures. In the shared build, the shared library and the executable use the same context | |
| `include/sueve/sueve_host_std.hpp` | `StdHost::output()` returns one `StdOutputSink` and `StdHost::timer()` returns one `StdTimer`. Each call returns the same object. `StdHost::default_location_style()` returns `LocationStyle::GCC` | |
| `src/host/std/sueve_host_std.cpp` | `StdOutputSink::write()` writes the text to `std::cout` without changes. `StdOutputSink::flush()` flushes `std::cout`. `StdOutputSink::supports_color()` returns `false`. `StdTimer::now_ns()` returns the `std::chrono::steady_clock` time in nanoseconds, and the value never decreases | |
| `src/host/std/sueve_host_std_default.cpp` | On platforms other than Windows, `default_host()` returns one `StdHost`. Each call returns the same object | |
| `include/sueve/sueve_host_windows.hpp` | `WindowsHost::output()` returns one `WindowsOutputSink` and `WindowsHost::timer()` returns one `StdTimer`. Each call returns the same object. `WindowsHost::default_location_style()` returns `LocationStyle::MSVC` | |
| `src/host/windows/sueve_host_windows.cpp` | `WindowsOutputSink` writes through `std::cout`. When stdout is a console, the constructor enables `ENABLE_VIRTUAL_TERMINAL_PROCESSING`. `supports_color()` returns `true` only when this operation succeeds. When stdout goes to a file or a pipe, `supports_color()` returns `false` | |
| `src/host/windows/sueve_host_windows_default.cpp` | On Windows, `default_host()` returns one `WindowsHost`. Each call returns the same object | |
