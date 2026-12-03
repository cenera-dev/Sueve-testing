include("${PROJECT_SOURCE_DIR}/cmake/sueve_compile_cases.cmake")

sueve_add_compile_cases(
    test_compile_assertions.cpp
    test_compile_benchmark.cpp
    test_compile_compare.cpp
    test_compile_export.cpp
    test_compile_generate.cpp
    test_compile_param.cpp
    test_compile_property.cpp
    test_compile_static_checks.cpp
    test_compile_suite_hooks.cpp
    test_compile_typed.cpp
)

set_source_files_properties(test_compile_export.cpp PROPERTIES COMPILE_DEFINITIONS
    "SUEVE_TEST_USES_DECLSPEC=$<OR:$<BOOL:${WIN32}>,$<BOOL:${CYGWIN}>>;SUEVE_TEST_IS_SHARED=$<BOOL:${SUEVE_BUILD_SHARED}>")

# The objects of the second target have the same test names as its source.
sueve_add_library_test_executable(sueve_equal_names_one test_compile_assertions.cpp)
sueve_add_library_test_executable(sueve_equal_names_two test_compile_assertions.cpp)
target_sources(sueve_equal_names_two PRIVATE $<TARGET_OBJECTS:sueve_test_compile_assertions>)
sueve_expect_build_failure(sueve_equal_names_two
    "EqualNames_Linked_SueveTest::sueve_detail_body" "two equal test names")

sueve_add_library_test_executable(sueve_equal_benchmarks_one test_compile_benchmark.cpp)
sueve_add_library_test_executable(sueve_equal_benchmarks_two test_compile_benchmark.cpp)
target_sources(sueve_equal_benchmarks_two PRIVATE
    $<TARGET_OBJECTS:sueve_test_compile_benchmark>)
sueve_expect_build_failure(sueve_equal_benchmarks_two
    "EqualBenchmarks_Linked_SueveTest::sueve_detail_benchmark_body"
    "two equal benchmark names")

sueve_add_library_test_executable(sueve_equal_properties_one test_compile_equal_property.cpp)
sueve_add_library_test_executable(sueve_equal_properties_two test_compile_equal_property.cpp)
target_sources(sueve_equal_properties_two PRIVATE
    $<TARGET_OBJECTS:sueve_test_compile_property>)
sueve_expect_build_failure(sueve_equal_properties_two
    "EqualProperties_Linked_SueveTest::sueve_detail_run_property"
    "two equal property names with other parameters")

sueve_list_test_files(test_compile_permissive.cpp)
sueve_add_normal_compile_target(sueve_test_compile_permissive test_compile_permissive.cpp)
if(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
    # Replaced: cl gives warning D9025 when both options are on its command line.
    get_target_property(options sueve_test_compile_permissive COMPILE_OPTIONS)
    list(TRANSFORM options REPLACE "^/permissive-$" "/permissive")
    set_target_properties(sueve_test_compile_permissive PROPERTIES COMPILE_OPTIONS "${options}")
    target_compile_definitions(sueve_test_compile_permissive PRIVATE SUEVE_TEST_IS_PERMISSIVE)
endif()

# Users compile without /Zc:preprocessor: it is a private option of sueve.
sueve_list_test_files(test_compile_traditional.cpp)
sueve_add_normal_compile_target(sueve_test_compile_traditional test_compile_traditional.cpp)
if(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
    get_target_property(options sueve_test_compile_traditional COMPILE_OPTIONS)
    list(REMOVE_ITEM options /Zc:preprocessor)
    set_target_properties(sueve_test_compile_traditional PROPERTIES COMPILE_OPTIONS "${options}")
    target_compile_definitions(sueve_test_compile_traditional PRIVATE SUEVE_TEST_IS_TRADITIONAL)
endif()

# Outside src/host/, only the test files that the spec permits include an OS
# header, so CMake writes the source.
if(WIN32)
    set(windows_source "${CMAKE_CURRENT_BINARY_DIR}/test_compile_windows.cpp")
    set(windows_code
        "#undef NOGDI"
        "#include <windows.h>"
        "#include \"sueve/sueve.hpp\""
        "#ifndef ERROR"
        "#error \"this check needs the ERROR macro of windows.h\""
        "#endif"
        "TEST(Windows, ERROR) { EXPECT_EQ(1, 1)\; }"
        "static_assert(sizeof(Windows_ERROR_SueveTest) > 0)\;"
        "#ifndef DELETE"
        "#error \"this check needs the DELETE macro of windows.h\""
        "#endif"
        "BENCHMARK(Windows, DELETE) { EXPECT_EQ(1, 1)\; }"
        "static_assert(sizeof(Windows_DELETE_SueveTest) > 0)\;"
        "#ifndef near"
        "#error \"this check needs the near macro of windows.h\""
        "#endif"
        "PROPERTY(Windows, near, int value) { ASSUME(value == 0)\; }"
        "static_assert(sizeof(Windows_near_SueveTest) > 0)\;"
        "")
    list(JOIN windows_code "\n" windows_text)
    file(CONFIGURE OUTPUT "${windows_source}" CONTENT "${windows_text}" @ONLY)
    sueve_add_normal_compile_target(sueve_test_compile_windows "${windows_source}")
    sueve_add_normal_compile_target(sueve_test_compile_windows_lean "${windows_source}")
    target_compile_definitions(sueve_test_compile_windows_lean PRIVATE WIN32_LEAN_AND_MEAN)
endif()
