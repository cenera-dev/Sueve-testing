sueve_add_tests(
    PRIVATE
        test_report_collector.cpp
        test_report_environment.cpp
        test_report_json_fixed_text.hpp
        test_report_json_reader.cpp
        test_report_json_text.cpp
        test_report_results_reader.cpp
        test_report_results_text.cpp
)

set_source_files_properties(test_report_environment.cpp
    TARGET_DIRECTORY sueve_tests
    PROPERTIES COMPILE_DEFINITIONS
        "SUEVE_TEST_EXPECTS_EXCEPTIONS=$<BOOL:${SUEVE_EXCEPTIONS}>;SUEVE_TEST_EXPECTED_COMPILER=\"${CMAKE_CXX_COMPILER_ID} ${CMAKE_CXX_COMPILER_VERSION}\"")
