sueve_add_tests(
    PUBLIC
        test_unit_assertions.cpp
        test_unit_compare.cpp
        test_unit_compare_messages.cpp
        test_unit_param.cpp
        test_unit_param_values.cpp
        test_unit_test.cpp
        test_unit_trace.cpp
        test_unit_typed.cpp
    PRIVATE
        test_unit_check_count.cpp
        test_unit_lifecycle.cpp
        test_unit_param_run.cpp
        test_unit_trace_results.cpp
        test_unit_typed_run.cpp
    HEADERS
        test_unit_expanded_text.hpp
        test_unit_nested_test.hpp
        test_unit_result_recorder.hpp
)

if(SUEVE_EXCEPTIONS)
    sueve_add_tests(PRIVATE test_unit_lifecycle_exceptions.cpp)
else()
    sueve_add_tests(NOT_BUILT test_unit_lifecycle_exceptions.cpp)
endif()

# The NaN tests read the floating-point flags. With optimization, Clang can
# turn the bit test of a NaN into a comparison that raises FE_INVALID.
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    if(CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
        set(strict_fp_exceptions /clang:-ffp-exception-behavior=strict)
    else()
        set(strict_fp_exceptions -ffp-exception-behavior=strict)
    endif()
    set_source_files_properties(test_unit_compare.cpp
        TARGET_DIRECTORY sueve_tests sueve_public_tests
        PROPERTIES COMPILE_OPTIONS "${strict_fp_exceptions}")
endif()

# MinGW refuses the name of the locale.
if(MSVC)
    sueve_add_tests(
        PUBLIC
            test_unit_compare_named_locale.cpp
    )
else()
    sueve_add_tests(
        NOT_BUILT
            test_unit_compare_named_locale.cpp
    )
endif()
