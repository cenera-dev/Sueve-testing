cmake_path(GET CMAKE_CURRENT_LIST_DIR PARENT_PATH GATE_ROOT)
set(GATE_WORK_DIR "${GATE_ROOT}/build/vs2026/sueve_gate")
set(GATE_MAIN_DIR "${GATE_WORK_DIR}/main")
set(GATE_CANARY_DIR "${GATE_WORK_DIR}/canary/test")
# The gate clears the folder of these files before the first check.
set(GATE_NEEDS_USER_FILE "${GATE_WORK_DIR}/logs/needs_the_user.txt")
set(GATE_INVENTORY_DIR "${GATE_WORK_DIR}/logs/inventory")

# Build output, private folders and settings that a session can write.
set(GATE_IGNORED_FOLDERS
  "^([.](git|claude|vs|vscode|idea|cache)|out|spec|reports|Testing|vcpkg_installed|[Bb]uild|[Bb]uild-.*|cmake-build-.*)$")
set(GATE_CPP_REGEX "[.](h|hh|hpp|hxx|c|cc|cpp|cxx|ipp|inl|tpp|ixx|cppm|mpp)$")
set(GATE_HEADER_REGEX "[.](h|hh|hpp|hxx|ipp|inl|tpp)$")

# These variables change the compiler, the generator, the language of the
# output or the repository.
function(clean_gate_environment)
  foreach(variable IN ITEMS
      CL _CL_ LINK _LINK_ UseEnv INCLUDE LIB LIBPATH CC CXX CFLAGS CXXFLAGS CPPFLAGS LDFLAGS
      CPATH C_INCLUDE_PATH CPLUS_INCLUDE_PATH CCC_OVERRIDE_OPTIONS
      CMAKE_GENERATOR CMAKE_GENERATOR_PLATFORM CMAKE_GENERATOR_TOOLSET
      CMAKE_GENERATOR_INSTANCE CMAKE_TOOLCHAIN_FILE CMAKE_CXX_COMPILER_LAUNCHER
      CMAKE_CONFIG_TYPE CMAKE_BUILD_TYPE CMAKE_BUILD_PARALLEL_LEVEL
      GIT_DIR GIT_WORK_TREE GIT_INDEX_FILE GIT_OBJECT_DIRECTORY GIT_COMMON_DIR
      GIT_NAMESPACE GIT_PREFIX GIT_ALTERNATE_OBJECT_DIRECTORIES)
    unset(ENV{${variable}})
  endforeach()
  set(ENV{VSLANG} 1033)
endfunction()

function(run_tool out_exit_code out_output)
  execute_process(COMMAND ${ARGN}
    WORKING_DIRECTORY "${GATE_ROOT}"
    TIMEOUT 600
    ENCODING UTF-8
    RESULT_VARIABLE exit_code OUTPUT_VARIABLE output ERROR_VARIABLE output)
  string(REPLACE "\r" "" output "${output}")
  string(STRIP "${output}" output)
  set(${out_exit_code} "${exit_code}" PARENT_SCOPE)
  set(${out_output} "${output}" PARENT_SCOPE)
endfunction()

function(find_tool name out)
  find_program(tool ${name} NO_CACHE ${ARGN})
  if(NOT tool)
    message(FATAL_ERROR "${name} was not found: the gate cannot run without it")
  endif()
  set(${out} "${tool}" PARENT_SCOPE)
endfunction()

function(find_llvm_tool name out)
  find_tool(vswhere vswhere
    PATHS "$ENV{ProgramFiles\(x86\)}/Microsoft Visual Studio/Installer")
  run_tool(exit_code files "${vswhere}" -latest -products * -utf8
    -find "VC/Tools/Llvm/x64/bin/${name}.exe")
  string(REGEX REPLACE "\n.*" "" file "${files}")
  if(NOT exit_code STREQUAL "0" OR file STREQUAL "" OR NOT EXISTS "${file}")
    message(FATAL_ERROR
      "vswhere found no ${name}: install the Clang tools of Visual Studio\n${files}")
  endif()
  set(${out} "${file}" PARENT_SCOPE)
endfunction()

function(commit_of name out)
  find_tool(git git)
  run_tool(exit_code commit "${git}" rev-parse --verify --quiet "${name}^{commit}")
  if(NOT exit_code STREQUAL "0" OR NOT commit MATCHES "^[0-9a-f]+$")
    message(FATAL_ERROR "git found no commit ${name} for ${GATE_ROOT}\n${commit}")
  endif()
  set(${out} "${commit}" PARENT_SCOPE)
endfunction()

# The newest commit of main that this branch has. A branch without the newest
# main must not be checked for the files that other branches changed.
function(base_commit out)
  commit_of(refs/heads/main main)
  find_tool(git git)
  run_tool(exit_code base "${git}" merge-base HEAD ${main})
  if(NOT exit_code STREQUAL "0" OR NOT base MATCHES "^[0-9a-f]+$")
    message(FATAL_ERROR "main and HEAD have no common commit\n${base}")
  endif()
  set(${out} "${base}" PARENT_SCOPE)
endfunction()

# The folder on disk and not the index of git, which can hide a file: ignored,
# excluded, or marked as unchanged.
function(tree_files out)
  file(GLOB entries RELATIVE "${GATE_ROOT}" "${GATE_ROOT}/*")
  list(FILTER entries EXCLUDE REGEX "${GATE_IGNORED_FOLDERS}")
  set(files "")
  foreach(entry IN LISTS entries)
    if(NOT entry STREQUAL "" AND IS_DIRECTORY "${GATE_ROOT}/${entry}")
      file(GLOB_RECURSE folder_files LIST_DIRECTORIES false
        RELATIVE "${GATE_ROOT}" "${GATE_ROOT}/${entry}/*")
      if(NOT folder_files STREQUAL "")
        list(APPEND files "${folder_files}")
      endif()
    else()
      list(APPEND files "${entry}")
    endif()
  endforeach()
  foreach(file IN LISTS files)
    if(file STREQUAL "" OR file MATCHES "[][]" OR NOT EXISTS "${GATE_ROOT}/${file}")
      message(FATAL_ERROR "a path has ';', '[' or ']', or its file is gone: ${file}")
    endif()
  endforeach()
  list(SORT files)
  set(${out} "${files}" PARENT_SCOPE)
endfunction()

function(cpp_files out)
  tree_files(files)
  string(TOLOWER "${files}" lower_files)
  set(result "")
  foreach(file lower_file IN ZIP_LISTS files lower_files)
    if(lower_file MATCHES "${GATE_CPP_REGEX}")
      list(APPEND result "${file}")
    endif()
  endforeach()
  if(result STREQUAL "")
    message(FATAL_ERROR "found no C++ file in ${GATE_ROOT}")
  endif()
  set(${out} "${result}" PARENT_SCOPE)
endfunction()

function(changed_cpp_files out)
  require_file("${GATE_MAIN_DIR}/CMakeLists.txt")
  cpp_files(files)
  set(changed "")
  foreach(file IN LISTS files)
    file(SHA256 "${GATE_ROOT}/${file}" hash)
    set(main_hash "")
    if(EXISTS "${GATE_MAIN_DIR}/${file}")
      file(SHA256 "${GATE_MAIN_DIR}/${file}" main_hash)
    endif()
    if(NOT hash STREQUAL main_hash)
      list(APPEND changed "${file}")
    endif()
  endforeach()
  set(${out} "${changed}" PARENT_SCOPE)
endfunction()

function(require_file file)
  if(NOT EXISTS "${file}")
    message(FATAL_ERROR "${file} does not exist")
  endif()
endfunction()
