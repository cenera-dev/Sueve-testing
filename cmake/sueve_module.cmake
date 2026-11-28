include("${CMAKE_CURRENT_LIST_DIR}/sueve_target_settings.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/sueve_target_sources.cmake")

function(sueve_add_module target)
    add_library(${target} OBJECT)
    sueve_target_sources(${target} ${ARGN})
    sueve_target_compile_options(${target})
    sueve_target_library_code(${target})
    target_include_directories(${target} PRIVATE
        ${SUEVE_PUBLIC_INCLUDE_DIR} ${SUEVE_PRIVATE_INCLUDE_DIR})
endfunction()
