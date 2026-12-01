sueve_add_tests(
    PUBLIC
        test_unit_assertions.cpp
        test_unit_compare.cpp
        test_unit_compare_messages.cpp
        test_unit_test.cpp
    PRIVATE
        test_unit_check_count.cpp
        test_unit_lifecycle.cpp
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
