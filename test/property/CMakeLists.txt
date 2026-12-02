sueve_add_tests(
    PUBLIC
        test_property_arbitrary_public.cpp
        test_property_generate_public.cpp
        test_property_macro.cpp
    PRIVATE
        test_property_arbitrary.cpp
        test_property_assume.cpp
        test_property_case.cpp
        test_property_choices.cpp
        test_property_draw.cpp
        test_property_generate.cpp
        test_property_message.cpp
        test_property_parameters.cpp
        test_property_run.cpp
        test_property_seed.cpp
        test_property_shrink.cpp
    HEADERS
        test_property_case_run.hpp
        test_property_engine.hpp
)

if(SUEVE_EXCEPTIONS)
    sueve_add_tests(PRIVATE test_property_case_exceptions.cpp)
else()
    sueve_add_tests(NOT_BUILT test_property_case_exceptions.cpp)
endif()
