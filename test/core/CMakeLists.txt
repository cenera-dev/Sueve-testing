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
        test_core_cli.cpp
        test_core_config.cpp
        test_core_console_reporter.cpp
        test_core_context.cpp
        test_core_entry.cpp
        test_core_filter.cpp
        test_core_ndebug.cpp
        test_core_payload.cpp
        test_core_registry.cpp
        test_core_run_access.cpp
        test_core_runner_bench.cpp
        test_core_runner_failures.cpp
        test_core_runner_order.cpp
        test_core_runner_stops.cpp
        test_core_trial_scope.cpp
    HEADERS
        test_core_early_failures.hpp
        test_core_empty_registry.hpp
        test_core_event_recorder.hpp
        test_core_fake_host.hpp
)

set_source_files_properties(test_core_config.cpp
    TARGET_DIRECTORY sueve_tests
    PROPERTIES COMPILE_DEFINITIONS
        "SUEVE_TEST_EXPECTS_EXCEPTIONS=$<BOOL:${SUEVE_EXCEPTIONS}>")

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
