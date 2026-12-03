# sueve_discover_tests(<target>
#     [TEST_PREFIX <text>] [TEST_SUFFIX <text>]
#     [EXTRA_ARGS <argument>...] [DISCOVERY_EXTRA_ARGS <argument>...]
#     [WORKING_DIRECTORY <folder>] [PROPERTIES <name> <value>...]
#     [DISCOVERY_TIMEOUT <seconds>] [DISCOVERY_MODE POST_BUILD|PRE_TEST]
#     [TEST_LIST <variable>] [SKIP_EXIT_CODE <code>])
#
# Makes one CTest test for each test case of <target>. See docs/running.md.
#
# The same file does the discovery. CMake runs it as a script after the build,
# and CTest includes it before the tests. Both set SUEVE_DISCOVERY_SETTINGS.

function(sueve_discover_tests target)
    cmake_parse_arguments(PARSE_ARGV 1 arg ""
        "TEST_PREFIX;TEST_SUFFIX;WORKING_DIRECTORY;DISCOVERY_TIMEOUT;DISCOVERY_MODE;TEST_LIST;SKIP_EXIT_CODE"
        "EXTRA_ARGS;DISCOVERY_EXTRA_ARGS;PROPERTIES")
    sueve_require_discovery_arguments(${target})
    sueve_set_discovery_default(arg_WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
    sueve_set_discovery_default(arg_DISCOVERY_TIMEOUT 5)
    sueve_set_discovery_default(arg_DISCOVERY_MODE POST_BUILD)
    sueve_set_discovery_default(arg_TEST_LIST ${target}_TESTS)
    sueve_set_discovery_default(arg_SKIP_EXIT_CODE 77)
    sueve_require_discovery_values()

    sueve_next_discovery_number(${target} number)
    set(base "${CMAKE_CURRENT_BINARY_DIR}/${target}_sueve_discovery_${number}")
    set(settings_file "${base}_settings-$<CONFIG>.cmake")
    set(tests_file "${base}_tests-$<CONFIG>.cmake")
    sueve_write_discovery_settings(${target} "${settings_file}" "${tests_file}")

    if(arg_DISCOVERY_MODE STREQUAL "POST_BUILD")
        add_custom_command(TARGET ${target} POST_BUILD
            BYPRODUCTS "${tests_file}"
            COMMAND "${CMAKE_COMMAND}"
                    "-DSUEVE_DISCOVERY_SETTINGS=${settings_file}"
                    -P "${CMAKE_CURRENT_FUNCTION_LIST_FILE}"
            VERBATIM)
    endif()
    sueve_cmake_arguments(not_built "${arg_TEST_PREFIX}${target}_NOT_BUILT${arg_TEST_SUFFIX}")
    # Also after the build: new settings do not build the executable again.
    string(CONCAT include_content
        "if(EXISTS [==[$<TARGET_FILE:${target}>]==] AND\n"
        "   (NOT EXISTS [==[${tests_file}]==] OR\n"
        "    NOT [==[${tests_file}]==] IS_NEWER_THAN [==[$<TARGET_FILE:${target}>]==] OR\n"
        "    NOT [==[${tests_file}]==] IS_NEWER_THAN [==[${settings_file}]==]))\n"
        "  set(SUEVE_DISCOVERY_SETTINGS [==[${settings_file}]==])\n"
        "  include([==[${CMAKE_CURRENT_FUNCTION_LIST_FILE}]==])\n"
        "  unset(SUEVE_DISCOVERY_SETTINGS)\n"
        "endif()\n"
        "if(EXISTS [==[${tests_file}]==])\n"
        "  include([==[${tests_file}]==])\n"
        "else()\n"
        "  add_test(${not_built} ${not_built})\n"
        "endif()\n")
    sueve_write_discovery_include("${base}" "${include_content}" "${not_built}")
endfunction()

macro(sueve_set_discovery_default variable value)
    if(NOT DEFINED ${variable})
        set(${variable} "${value}")
    endif()
endmacro()

macro(sueve_require_discovery_arguments target)
    if(arg_UNPARSED_ARGUMENTS)
        message(FATAL_ERROR
            "sueve_discover_tests: unknown arguments: ${arg_UNPARSED_ARGUMENTS}")
    endif()
    if(NOT TARGET ${target})
        message(FATAL_ERROR "sueve_discover_tests: ${target} is not a target")
    endif()
    get_target_property(type ${target} TYPE)
    if(NOT type STREQUAL "EXECUTABLE")
        message(FATAL_ERROR "sueve_discover_tests: ${target} is not an executable")
    endif()
    get_target_property(aliased ${target} ALIASED_TARGET)
    if(aliased)
        message(FATAL_ERROR
            "sueve_discover_tests: ${target} is an alias: give the name ${aliased}")
    endif()
    get_target_property(imported ${target} IMPORTED)
    if(imported AND NOT arg_DISCOVERY_MODE STREQUAL "PRE_TEST")
        message(FATAL_ERROR
            "sueve_discover_tests: ${target} is imported and is not built here: "
            "use DISCOVERY_MODE PRE_TEST")
    endif()
endmacro()

macro(sueve_require_discovery_values)
    if(NOT arg_DISCOVERY_MODE MATCHES "^(POST_BUILD|PRE_TEST)$")
        message(FATAL_ERROR
            "sueve_discover_tests: DISCOVERY_MODE must be POST_BUILD or PRE_TEST, "
            "not '${arg_DISCOVERY_MODE}'")
    endif()
    if(NOT arg_DISCOVERY_TIMEOUT MATCHES "^[0-9]+(\\.[0-9]+)?$" OR arg_DISCOVERY_TIMEOUT EQUAL 0)
        message(FATAL_ERROR
            "sueve_discover_tests: DISCOVERY_TIMEOUT must be a number of seconds above 0, "
            "not '${arg_DISCOVERY_TIMEOUT}'")
    endif()
    if(NOT arg_SKIP_EXIT_CODE MATCHES "^[0-9]+$" OR
       (NOT arg_SKIP_EXIT_CODE EQUAL 0 AND
        (arg_SKIP_EXIT_CODE LESS 4 OR arg_SKIP_EXIT_CODE GREATER 255)))
        message(FATAL_ERROR
            "sueve_discover_tests: SKIP_EXIT_CODE must be 0 or 4 to 255, "
            "not '${arg_SKIP_EXIT_CODE}'")
    endif()
endmacro()

# Two calls for one target get different files.
function(sueve_next_discovery_number target out)
    get_target_property(number ${target} SUEVE_DISCOVERY_COUNT)
    if(NOT number)
        set(number 0)
    endif()
    math(EXPR number "${number} + 1")
    set_target_properties(${target} PROPERTIES SUEVE_DISCOVERY_COUNT ${number})
    set(${out} ${number} PARENT_SCOPE)
endfunction()

function(sueve_write_discovery_settings target settings_file tests_file)
    set(arg_EXECUTABLE "$<TARGET_FILE:${target}>")
    set(arg_TESTS_FILE "${tests_file}")
    set(arg_TARGET "${target}")
    set(content "")
    foreach(name IN ITEMS
            EXECUTABLE TESTS_FILE TARGET
            WORKING_DIRECTORY DISCOVERY_TIMEOUT TEST_PREFIX TEST_SUFFIX TEST_LIST
            SKIP_EXIT_CODE EXTRA_ARGS DISCOVERY_EXTRA_ARGS PROPERTIES)
        string(TOLOWER "${name}" variable)
        string(APPEND content "set(sueve_${variable}")
        # An element with a ';', for example LABELS "fast;gpu", stays one.
        foreach(element IN LISTS arg_${name})
            string(REPLACE ";" "\\;" element "${element}")
            sueve_cmake_arguments(element "${element}")
            string(APPEND content " ${element}")
        endforeach()
        string(APPEND content ")\n")
    endforeach()
    file(GENERATE OUTPUT "${settings_file}" CONTENT "${content}")
endfunction()

# A multi-configuration generator has one include file for each configuration.
# CTest finds the configuration of 'ctest -C' without case, as for its own tests.
# Without 'ctest -C', the configuration is empty: the NOT_BUILT test shows it.
function(sueve_write_discovery_include base content not_built)
    get_property(is_multi_config GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
    file(GENERATE OUTPUT "${base}_include-$<CONFIG>.cmake" CONTENT "${content}")
    if(is_multi_config)
        set(include_file "${base}_include.cmake")
        string(CONCAT selection
            "string(TOLOWER \"\${CTEST_CONFIGURATION_TYPE}\" sueve_ctest_configuration)\n"
            "set(sueve_configuration_file \"\")\n")
        foreach(configuration IN LISTS CMAKE_CONFIGURATION_TYPES)
            string(TOLOWER "${configuration}" lower_configuration)
            string(APPEND selection
                "if(sueve_ctest_configuration STREQUAL [==[${lower_configuration}]==])\n"
                "  set(sueve_configuration_file [==[${base}_include-${configuration}.cmake]==])\n"
                "endif()\n")
        endforeach()
        file(WRITE "${include_file}" "${selection}"
            "if(EXISTS \"\${sueve_configuration_file}\")\n"
            "  include(\"\${sueve_configuration_file}\")\n"
            "else()\n"
            "  add_test(${not_built} ${not_built})\n"
            "endif()\n")
    else()
        set(include_file "${base}_include-${CMAKE_BUILD_TYPE}.cmake")
    endif()
    set_property(DIRECTORY APPEND PROPERTY TEST_INCLUDE_FILES "${include_file}")
endfunction()

# Each argument as a bracket argument. CMake reads the text back unchanged.
# ARGV keeps an argument with a ';' whole, ARGN would split it.
function(sueve_cmake_arguments out)
    set(arguments "")
    foreach(index RANGE 1 ${ARGC})
        if(index EQUAL ARGC)
            break()
        endif()
        set(text "${ARGV${index}}")
        set(equals "")
        string(LENGTH "${text}" length)
        while(TRUE)
            string(FIND "${text}]${equals}]" "]${equals}]" position)
            if(position EQUAL length)
                break()
            endif()
            string(APPEND equals "=")
        endwhile()
        set(first_line_end "")
        if(text MATCHES "^[\r\n]")
            set(first_line_end "\n")
        endif()
        string(APPEND arguments " [${equals}[${first_line_end}${text}]${equals}]")
    endforeach()
    string(STRIP "${arguments}" arguments)
    set(${out} "${arguments}" PARENT_SCOPE)
endfunction()

# Each element of a list, an empty one or one with a ';' included.
function(sueve_list_arguments out list_variable)
    set(arguments "")
    foreach(element IN LISTS ${list_variable})
        sueve_cmake_arguments(element "${element}")
        string(APPEND arguments " ${element}")
    endforeach()
    string(STRIP "${arguments}" arguments)
    set(${out} "${arguments}" PARENT_SCOPE)
endfunction()

function(sueve_decode_list_field field out)
    set(text "")
    while(field MATCHES "^([^%]*)%([0-9A-F][0-9A-F])(.*)$")
        set(before "${CMAKE_MATCH_1}")
        set(rest "${CMAKE_MATCH_3}")
        math(EXPR code "0x${CMAKE_MATCH_2}")
        if(code EQUAL 0)
            sueve_fail_discovery("a name or a file has a zero byte (%00)." "")
        endif()
        string(ASCII ${code} character)
        string(APPEND text "${before}${character}")
        set(field "${rest}")
    endwhile()
    string(APPEND text "${field}")
    set(${out} "${text}" PARENT_SCOPE)
endfunction()

function(sueve_fail_discovery text details)
    message(FATAL_ERROR
        "sueve_discover_tests: ${text}\n"
        "  Target: ${sueve_target}\n"
        "  Executable: ${sueve_executable}\n"
        "${details}")
endfunction()

# The lines of the machine form after its header.
function(sueve_list_test_cases out)
    sueve_cmake_arguments(executable "${sueve_executable}")
    sueve_list_arguments(extra_args sueve_discovery_extra_args)
    # An unquoted list would lose empty arguments and split those with a ';'.
    cmake_language(EVAL CODE "
        execute_process(
            COMMAND ${executable} --filter=* ${extra_args}
                    --list-tests --list-format=machine
            WORKING_DIRECTORY \"\${sueve_working_directory}\"
            TIMEOUT \${sueve_discovery_timeout}
            RESULT_VARIABLE result
            OUTPUT_VARIABLE output
            ERROR_VARIABLE errors)")
    if(NOT result STREQUAL "0")
        sueve_fail_discovery("the executable cannot list its test cases."
            "  Result: ${result}\n  Output:\n${output}${errors}")
    endif()
    string(REPLACE "\r" "" list "\n${output}")
    string(FIND "${list}" "\nsueve-list 1\n" position)
    if(position EQUAL -1)
        sueve_fail_discovery("the output has no line 'sueve-list 1'."
            "  Output:\n${output}${errors}")
    endif()
    math(EXPR position "${position} + 14")
    string(SUBSTRING "${list}" ${position} -1 list)
    string(REPLACE "\n" ";" list "${list}")
    set(${out} "${list}" PARENT_SCOPE)
endfunction()

function(sueve_write_discovered_tests)
    sueve_list_test_cases(lines)
    set(run_arguments "")
    set(properties "")
    if(NOT sueve_skip_exit_code EQUAL 0)
        set(run_arguments "--skip-exit-code=${sueve_skip_exit_code}")
        set(properties "SKIP_RETURN_CODE ${sueve_skip_exit_code}")
    endif()
    sueve_list_arguments(extra_args sueve_extra_args)
    sueve_list_arguments(user_properties sueve_properties)
    sueve_cmake_arguments(working_directory "${sueve_working_directory}")
    sueve_cmake_arguments(executable "${sueve_executable}")
    string(APPEND run_arguments " ${extra_args}")
    string(APPEND properties " WORKING_DIRECTORY ${working_directory} ${user_properties}")
    set(content "")
    set(names "")
    foreach(line IN LISTS lines)
        if(line STREQUAL "")
            continue()
        endif()
        if(NOT line MATCHES "^([^ ]*) ([^ ]*) ([^ ]+) ([^ ]*) ([0-9]+)$")
            sueve_fail_discovery("the list has an unexpected line." "  Line: ${line}\n")
        endif()
        set(line_number "${CMAKE_MATCH_5}")
        sueve_decode_list_field("${CMAKE_MATCH_1}" suite)
        sueve_decode_list_field("${CMAKE_MATCH_2}" case_name)
        sueve_decode_list_field("${CMAKE_MATCH_3}" filter)
        sueve_decode_list_field("${CMAKE_MATCH_4}" file)
        set(test_name "${sueve_test_prefix}${suite}.${case_name}${sueve_test_suffix}")
        sueve_cmake_arguments(name "${test_name}")
        sueve_cmake_arguments(filter "--filter=${filter}")
        sueve_cmake_arguments(location "${file}:${line_number}")
        string(APPEND content
            "add_test(${name} ${executable} ${run_arguments} ${filter})\n"
            "set_tests_properties(${name} PROPERTIES DEF_SOURCE_LINE ${location} ${properties})\n")
        string(REPLACE ";" "\\;" listed_name "${test_name}")
        sueve_cmake_arguments(listed_name "${listed_name}")
        string(APPEND names " ${listed_name}")
    endforeach()
    sueve_cmake_arguments(list_variable "${sueve_test_list}")
    string(APPEND content "set(${list_variable}${names})\n")
    file(WRITE "${sueve_tests_file}" "${content}")
endfunction()

# A function, so that the settings do not reach the scope of CTest.
function(sueve_discover_with_settings settings_file)
    include("${settings_file}")
    sueve_write_discovered_tests()
endfunction()

if(DEFINED SUEVE_DISCOVERY_SETTINGS)
    sueve_discover_with_settings("${SUEVE_DISCOVERY_SETTINGS}")
endif()
