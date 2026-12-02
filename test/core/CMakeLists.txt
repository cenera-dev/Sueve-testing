sueve_add_tests(
    PUBLIC
        test_core_context_public.cpp
        test_core_entry_public.cpp
        test_core_events.cpp
        test_core_printer.cpp
        test_core_printer_text.cpp
        test_core_registry_public.cpp
        test_core_run_config.cpp
    PRIVATE
        test_core_agent_reporter.cpp
        test_core_agent_run.cpp
        test_core_allowed_skips.cpp
        test_core_cli.cpp
        test_core_comma_locale.cpp
        test_core_config.cpp
        test_core_console_reporter.cpp
        test_core_context.cpp
        test_core_early_failures.cpp
        test_core_entry.cpp
        test_core_filter.cpp
        test_core_gate.cpp
        test_core_strict.cpp
        test_core_ndebug.cpp
        test_core_number.cpp
        test_core_payload.cpp
        test_core_registry.cpp
        test_core_run_access.cpp
        test_core_runner_bench.cpp
        test_core_runner_failures.cpp
        test_core_runner_order.cpp
        test_core_runner_stops.cpp
        test_core_trial_scope.cpp
    HEADERS
        test_core_comma_locale.hpp
        test_core_early_failures.hpp
        test_core_empty_registry.hpp
        test_core_event_recorder.hpp
        test_core_fake_host.hpp
)

set_source_files_properties(test_core_config.cpp
    TARGET_DIRECTORY sueve_tests
    PROPERTIES COMPILE_DEFINITIONS
        "SUEVE_TEST_EXPECTS_EXCEPTIONS=$<BOOL:${SUEVE_EXCEPTIONS}>")

# libstdc++ casts a facet with dynamic_cast when it installs it, so the facet
# needs RTTI also when sueve is built without it. The file has no sueve code.
if(CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "GNU")
    set_source_files_properties(test_core_comma_locale.cpp
        TARGET_DIRECTORY sueve_tests
        PROPERTIES COMPILE_OPTIONS -frtti)
endif()

if(SUEVE_EXCEPTIONS)
    sueve_add_tests(PRIVATE
        test_core_early_failures_exceptions.cpp
        test_core_runner_exceptions.cpp
        test_core_trial_scope_exceptions.cpp)
else()
    sueve_add_tests(NOT_BUILT
        test_core_early_failures_exceptions.cpp
        test_core_runner_exceptions.cpp
        test_core_trial_scope_exceptions.cpp)
endif()
