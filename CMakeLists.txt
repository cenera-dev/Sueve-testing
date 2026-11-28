cmake_minimum_required(VERSION 3.24)

project(sueve VERSION 0.1.0 LANGUAGES CXX)

option(SUEVE_BUILD_SHARED "Build sueve as a shared library" OFF)
option(SUEVE_BUILD_TESTS  "Build the sueve self-tests"     ON)

set(CMAKE_CXX_EXTENSIONS OFF)

if(WIN32)
    set(SUEVE_DEFAULT_HOST windows)
else()
    set(SUEVE_DEFAULT_HOST std)
endif()

function(sueve_glob_sources out_var)
    list(TRANSFORM ARGN APPEND "/*.cpp" OUTPUT_VARIABLE patterns)
    file(GLOB sources CONFIGURE_DEPENDS ${patterns})
    set(${out_var} ${sources} PARENT_SCOPE)
endfunction()

# CMake rejects a library without sources. While the source folders are
# empty, the target compiles one generated empty file instead.
function(sueve_target_sources target)
    set(sources ${ARGN})
    if(NOT sources)
        set(sources "${PROJECT_BINARY_DIR}/${target}_empty.cpp")
        file(CONFIGURE OUTPUT "${sources}" CONTENT "")
    endif()
    target_sources(${target} PRIVATE ${sources})
endfunction()

function(sueve_target_compile_options target)
    target_compile_features(${target} PUBLIC cxx_std_20)
    if(MSVC)
        target_compile_options(${target} PRIVATE
            /W4 /permissive- /Zc:__cplusplus /Zc:preprocessor /utf-8 /EHsc)
    endif()
endfunction()

if(SUEVE_BUILD_SHARED)
    add_library(sueve SHARED)
else()
    add_library(sueve STATIC)
endif()
add_library(sueve::sueve ALIAS sueve)

# Hidden visibility makes every platform export only SUEVE_API symbols, as
# Windows does, so a missing SUEVE_API fails on every platform.
if(SUEVE_BUILD_SHARED)
    set_target_properties(sueve PROPERTIES
        DEFINE_SYMBOL SUEVE_BUILDING_DLL
        CXX_VISIBILITY_PRESET hidden)
    target_compile_definitions(sueve PUBLIC SUEVE_DLL)
endif()

set(sueve_host_dirs src/host/std src/host/${SUEVE_DEFAULT_HOST})
list(REMOVE_DUPLICATES sueve_host_dirs)
sueve_glob_sources(sueve_module_sources src/core src/unit)
sueve_glob_sources(sueve_host_sources ${sueve_host_dirs})
set(sueve_default_host_source ${sueve_host_sources})
list(FILTER sueve_default_host_source INCLUDE
    REGEX "/src/host/${SUEVE_DEFAULT_HOST}/[^/]*_default\\.cpp$")
list(FILTER sueve_host_sources EXCLUDE REGEX "_default\\.cpp$")
sueve_target_sources(sueve
    ${sueve_module_sources} ${sueve_host_sources} ${sueve_default_host_source})
sueve_target_compile_options(sueve)
target_include_directories(sueve
    PUBLIC  $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>
            $<INSTALL_INTERFACE:include>
    PRIVATE ${PROJECT_SOURCE_DIR}/src/include)

add_library(sueve_main STATIC)
sueve_glob_sources(sueve_main_sources src/main)
sueve_target_sources(sueve_main ${sueve_main_sources})
sueve_target_compile_options(sueve_main)
target_link_libraries(sueve_main PRIVATE sueve::sueve)
