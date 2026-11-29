# The check scripts in tools/ read one manifest for each configuration. Each
# function that adds a test, a probe or a case adds its lines.
function(sueve_add_manifest_line line)
    set_property(GLOBAL APPEND_STRING PROPERTY SUEVE_TEST_MANIFEST "${line}\n")
endfunction()

# The count script reports each file in test/ that is not in these lists: CMake
# would ignore it without an error.
function(sueve_list_test_files)
    sueve_add_manifest_paths(sueve_listed_test_files ${ARGN})
endfunction()

function(sueve_list_not_built_files)
    sueve_add_manifest_paths(sueve_not_built_files ${ARGN})
endfunction()

function(sueve_add_manifest_paths list)
    foreach(file IN LISTS ARGN)
        cmake_path(ABSOLUTE_PATH file)
        sueve_add_manifest_line("list(APPEND ${list} [==[${file}]==])")
    endforeach()
endfunction()

# At the end of the top folder: a parent project can change the targets after
# it adds sueve.
function(sueve_call_at_end)
    set(arguments "")
    foreach(argument IN LISTS ARGN)
        string(APPEND arguments " [==[${argument}]==]")
    endforeach()
    cmake_language(EVAL CODE "
        cmake_language(DEFER DIRECTORY [==[${CMAKE_SOURCE_DIR}]==] CALL ${arguments})")
endfunction()

# The scripts include the manifest two times, so it starts with empty lists.
function(sueve_write_test_manifest source_dir binary_dir)
    set(header "set(sueve_build_dir [==[${CMAKE_BINARY_DIR}]==])\n")
    string(APPEND header "set(sueve_binary_dir [==[${binary_dir}]==])\n")
    string(APPEND header "set(sueve_source_dir [==[${source_dir}]==])\n")
    sueve_is_excluded_from_all("${source_dir}" excluded)
    string(APPEND header "set(sueve_excluded_from_all ${excluded})\n")
    foreach(list IN ITEMS
            sueve_listed_test_files sueve_not_built_files
            sueve_test_executables sueve_process_cases sueve_build_failures)
        string(APPEND header "set(${list})\n")
    endforeach()
    sueve_add_module_manifest_lines()
    get_property(content GLOBAL PROPERTY SUEVE_TEST_MANIFEST)
    # A build without a build type has the name None.
    set(configuration "$<IF:$<CONFIG:>,None,$<CONFIG>>")
    file(GENERATE
        OUTPUT "${binary_dir}/sueve_test_manifest/${configuration}.cmake"
        CONTENT "${header}${content}")
endfunction()

# The sources of a module are relative to its folder.
function(sueve_add_module_manifest_lines)
    set(platform NON_WINDOWS)
    set(other_platform WINDOWS)
    if(WIN32)
        set(platform WINDOWS)
        set(other_platform NON_WINDOWS)
    endif()
    sueve_add_manifest_line("set(sueve_platform_property SUEVE_${platform}_SOURCES)")
    sueve_add_manifest_line("set(sueve_other_platform_property SUEVE_${other_platform}_SOURCES)")
    get_property(modules GLOBAL PROPERTY SUEVE_MODULES)
    sueve_add_manifest_line("set(sueve_modules [==[${modules}]==])")
    foreach(module IN LISTS modules)
        foreach(property IN ITEMS
                SOURCES SUEVE_WINDOWS_SOURCES SUEVE_NON_WINDOWS_SOURCES SOURCE_DIR)
            sueve_add_manifest_line(
                "set(${module}_${property} [==[$<TARGET_PROPERTY:${module},${property}>]==])")
        endforeach()
    endforeach()
endfunction()

# The normal build would skip sueve, so the checks would run old executables.
function(sueve_is_excluded_from_all source_dir out)
    set(${out} FALSE PARENT_SCOPE)
    set(folder "${source_dir}")
    while(folder)
        get_property(excluded DIRECTORY "${folder}" PROPERTY EXCLUDE_FROM_ALL)
        if(excluded)
            set(${out} TRUE PARENT_SCOPE)
        endif()
        get_property(folder DIRECTORY "${folder}" PROPERTY PARENT_DIRECTORY)
    endwhile()
    get_property(executables GLOBAL PROPERTY SUEVE_NORMAL_BUILD_TARGETS)
    foreach(executable IN LISTS executables)
        get_target_property(excluded ${executable} EXCLUDE_FROM_ALL)
        get_target_property(must_not_build ${executable} SUEVE_MUST_NOT_BUILD)
        if(excluded AND NOT must_not_build)
            set(${out} TRUE PARENT_SCOPE)
        endif()
    endforeach()
endfunction()
