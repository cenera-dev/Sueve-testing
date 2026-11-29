# A compile case file has lines of this form:
#   // COMPILE_ERROR <MACRO>: <text> [|| <other text>]
# Without a macro, the file must compile, so it is part of the normal build.
# With a macro, it must not compile, and the compiler must print one of the
# texts. A text has no ';', '[', ']' or '$<': CMake lists and generator
# expressions would change it, and a case could get lost.
function(sueve_add_compile_cases)
    sueve_list_test_files(${ARGN})
    foreach(file IN LISTS ARGN)
        cmake_path(ABSOLUTE_PATH file)
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${file}")
        cmake_path(GET file STEM name)
        sueve_add_normal_compile_target(sueve_${name} "${file}")
        sueve_add_compile_error_targets(sueve_${name} "${file}")
    endforeach()
endfunction()

function(sueve_add_compile_target target file)
    add_library(${target} OBJECT "${file}")
    sueve_target_compile_options(${target})
    target_link_libraries(${target} PRIVATE sueve::sueve)
endfunction()

function(sueve_add_normal_compile_target target file)
    sueve_add_compile_target(${target} "${file}")
    set_property(GLOBAL APPEND PROPERTY SUEVE_NORMAL_BUILD_TARGETS ${target})
endfunction()

function(sueve_add_compile_error_targets target file)
    set(error_line "^ *// COMPILE_ERROR ([A-Z0-9_]+): (.+)$")
    file(STRINGS "${file}" lines REGEX "COMPILE_ERROR" ENCODING UTF-8)
    set(macros "")
    foreach(line IN LISTS lines)
        if(line MATCHES "[][;]" OR NOT line MATCHES "${error_line}")
            message(FATAL_ERROR "${file}: expected ${error_line}, found ${line}")
        endif()
        set(macro "${CMAKE_MATCH_1}")
        set(text "${CMAKE_MATCH_2}")
        list(APPEND macros ${macro})
        sueve_next_failure_target(failure)
        sueve_add_compile_target(${failure} "${file}")
        target_compile_definitions(${failure} PRIVATE ${macro})
        sueve_expect_build_failure(${failure} "${text}" "${target} ${macro}")
    endforeach()
    sueve_require_compile_errors("${file}" "${macros}")
endfunction()

# A COMPILE_ERROR line with a wrong spelling would be lost without an error.
function(sueve_require_compile_errors file macros)
    # clang-format wraps a long comment, and the rest would be lost.
    file(READ "${file}" text)
    string(REPLACE "// COMPILE_ERROR" "@" text "${text}")
    if(text MATCHES "@[^\n]*\n *//")
        message(FATAL_ERROR "${file}: a COMPILE_ERROR line continues on the next line")
    endif()
    file(STRINGS "${file}" conditions REGEX "^ *# *(if|elif)" ENCODING UTF-8)
    foreach(condition IN LISTS conditions)
        string(REGEX REPLACE "^ *# *ifdef ([A-Z0-9_]+)$" "\\1" macro "${condition}")
        if(NOT macro IN_LIST macros)
            message(FATAL_ERROR "${file}: '${condition}' is not #ifdef <COMPILE_ERROR macro>")
        endif()
    endforeach()
    if(NOT macros)
        message(FATAL_ERROR "${file}: no COMPILE_ERROR line")
    endif()
endfunction()

# Also for a target that must not link. Put its correct form in the normal
# build, so that the failure has only the expected cause.
function(sueve_expect_build_failure target text description)
    string(REPLACE " || " ";" alternatives "${text}")
    foreach(alternative IN LISTS alternatives ITEMS "")
        string(STRIP "${alternative}" alternative)
        string(LENGTH "${alternative}" length)
        list(APPEND lengths ${length})
    endforeach()
    list(POP_BACK lengths)
    list(SORT lengths COMPARE NATURAL)
    list(GET lengths 0 shortest)
    if(text MATCHES "[][;]|[$]<" OR shortest LESS 5)
        message(FATAL_ERROR "${description}: this text cannot be checked: '${text}'")
    endif()
    # clang-tidy would report the errors that the target must have.
    set_target_properties(${target} PROPERTIES
        EXCLUDE_FROM_ALL ON
        SUEVE_MUST_NOT_BUILD ON
        EXPORT_COMPILE_COMMANDS OFF)
    sueve_add_manifest_line("list(APPEND sueve_build_failures ${target})")
    sueve_add_manifest_line("set(${target}_text [==[${text}]==])")
    sueve_add_manifest_line("set(${target}_description [==[${description}]==])")
endfunction()

# A short name: MSBuild puts the name of a target in a path two times, and a
# path that is too long stops the second build of a target that failed.
function(sueve_next_failure_target out)
    get_property(number GLOBAL PROPERTY SUEVE_FAILURE_TARGET_COUNT)
    if(NOT number)
        set(number 0)
    endif()
    math(EXPR number "${number} + 1")
    set_property(GLOBAL PROPERTY SUEVE_FAILURE_TARGET_COUNT ${number})
    set(${out} sueve_failure_${number} PARENT_SCOPE)
endfunction()
