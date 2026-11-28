# CMake rejects a library without sources. While a target lists no source,
# it compiles one generated empty file instead.
function(sueve_target_sources target)
    cmake_parse_arguments(PARSE_ARGV 1 arg "" "" "SOURCES;HEADERS")
    if(arg_UNPARSED_ARGUMENTS)
        message(FATAL_ERROR
            "${target}: put each file after SOURCES or HEADERS: ${arg_UNPARSED_ARGUMENTS}")
    endif()
    set(sources ${arg_SOURCES})
    if(NOT sources)
        set(sources "${PROJECT_BINARY_DIR}/${target}_empty.cpp")
        file(CONFIGURE OUTPUT "${sources}" CONTENT "")
    endif()
    target_sources(${target} PRIVATE ${sources} ${arg_HEADERS})
    # The sources use the same names in their unnamed namespaces.
    set_target_properties(${target} PROPERTIES UNITY_BUILD OFF)
endfunction()
