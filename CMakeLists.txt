cmake_minimum_required(VERSION 3.24)

project(sueve VERSION 0.1.0 LANGUAGES CXX)

option(SUEVE_BUILD_SHARED "Build sueve as a shared library" OFF)
option(SUEVE_BUILD_TESTS  "Build the sueve self-tests"     ${PROJECT_IS_TOP_LEVEL})
option(SUEVE_EXCEPTIONS   "Build sueve with exceptions and RTTI" ON)

set(CMAKE_CXX_EXTENSIONS OFF)

# The test executables load sueve.dll at run time, so a build with tests puts
# all binaries in one folder. The user or a parent project can choose others.
function(sueve_default_output_directory kind folder)
    if((PROJECT_IS_TOP_LEVEL OR SUEVE_BUILD_TESTS)
       AND NOT DEFINED CMAKE_${kind}_OUTPUT_DIRECTORY)
        set(CMAKE_${kind}_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/${folder}" PARENT_SCOPE)
    endif()
endfunction()
sueve_default_output_directory(RUNTIME bin)
sueve_default_output_directory(LIBRARY lib)
sueve_default_output_directory(ARCHIVE lib)

include("${PROJECT_SOURCE_DIR}/cmake/sueve_module.cmake")
include("${PROJECT_SOURCE_DIR}/cmake/sueve_discover_tests.cmake")
sueve_remove_inherited_exception_flags()

set(SUEVE_PUBLIC_INCLUDE_DIR  "${PROJECT_SOURCE_DIR}/include")
set(SUEVE_PRIVATE_INCLUDE_DIR "${PROJECT_SOURCE_DIR}/src/include")

if(SUEVE_BUILD_SHARED)
    add_library(sueve SHARED)
else()
    add_library(sueve STATIC)
endif()
add_library(sueve::sueve ALIAS sueve)

if(SUEVE_BUILD_SHARED)
    target_compile_definitions(sueve INTERFACE SUEVE_DLL)
    set_target_properties(sueve PROPERTIES WINDOWS_EXPORT_ALL_SYMBOLS OFF)
endif()
sueve_target_exception_usage(sueve)

target_compile_features(sueve INTERFACE cxx_std_20)
target_include_directories(sueve
    INTERFACE $<BUILD_INTERFACE:${SUEVE_PUBLIC_INCLUDE_DIR}>
              $<INSTALL_INTERFACE:include>)

add_subdirectory(src/core)
add_subdirectory(src/unit)
add_subdirectory(src/host)
add_subdirectory(src/bench)
add_subdirectory(src/property)
add_subdirectory(src/report)
add_subdirectory(src/main)

target_sources(sueve PRIVATE
    $<TARGET_OBJECTS:sueve_core>
    $<TARGET_OBJECTS:sueve_unit>
    $<TARGET_OBJECTS:sueve_host>
    $<TARGET_OBJECTS:sueve_bench>
    $<TARGET_OBJECTS:sueve_property>
    $<TARGET_OBJECTS:sueve_report>)

# An old manifest would let the check scripts run old executables.
file(REMOVE_RECURSE "${PROJECT_BINARY_DIR}/sueve_test_manifest")

if(SUEVE_BUILD_TESTS)
    add_subdirectory(test)
    add_subdirectory(tools/inventory)
endif()
