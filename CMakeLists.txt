cmake_minimum_required(VERSION 3.24)

project(sueve VERSION 0.1.0 LANGUAGES CXX)

option(SUEVE_BUILD_SHARED "Build sueve as a shared library" OFF)
option(SUEVE_BUILD_TESTS  "Build the sueve self-tests"     ON)

set(CMAKE_CXX_EXTENSIONS OFF)

include("${PROJECT_SOURCE_DIR}/cmake/sueve_module.cmake")

set(SUEVE_PUBLIC_INCLUDE_DIR  "${PROJECT_SOURCE_DIR}/include")
set(SUEVE_PRIVATE_INCLUDE_DIR "${PROJECT_SOURCE_DIR}/src/include")

if(SUEVE_BUILD_SHARED)
    add_library(sueve SHARED)
else()
    add_library(sueve STATIC)
endif()
add_library(sueve::sueve ALIAS sueve)

if(SUEVE_BUILD_SHARED)
    set_target_properties(sueve PROPERTIES
        DEFINE_SYMBOL SUEVE_BUILDING_DLL
        CXX_VISIBILITY_PRESET hidden)
    target_compile_definitions(sueve PUBLIC SUEVE_DLL)
endif()

sueve_target_compile_options(sueve)
target_include_directories(sueve
    PUBLIC  $<BUILD_INTERFACE:${SUEVE_PUBLIC_INCLUDE_DIR}>
            $<INSTALL_INTERFACE:include>
    PRIVATE ${SUEVE_PRIVATE_INCLUDE_DIR})

add_subdirectory(src/core)
add_subdirectory(src/unit)
add_subdirectory(src/host)
add_subdirectory(src/main)

target_sources(sueve PRIVATE
    $<TARGET_OBJECTS:sueve_core>
    $<TARGET_OBJECTS:sueve_unit>
    $<TARGET_OBJECTS:sueve_host>)
