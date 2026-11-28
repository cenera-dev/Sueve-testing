# Bootstrap debt

sueve cannot run its own tests yet.
This list shows each bootstrap file that has behaviour but no test.

- Add a row when you add a bootstrap file with behaviour.
- Write the name of the test in "Covered by" when a test in `sueve_tests` checks the behaviour.
- Delete the row when that test passes.

When `sueve_tests` covers all rows, delete this file.

| File | Untested behaviour | Covered by |
| --- | --- | --- |
| `include/sueve/sueve_core_export.hpp` | `SUEVE_API` is `__declspec(dllexport)` in the DLL build, `__declspec(dllimport)` in projects that use the DLL, and empty in all other builds | |
| `src/include/core/sueve_core_config.hpp` | `SUEVE_HAS_EXCEPTIONS` is defined only when the compiler has exceptions turned on | |
