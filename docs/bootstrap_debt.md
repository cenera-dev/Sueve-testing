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
