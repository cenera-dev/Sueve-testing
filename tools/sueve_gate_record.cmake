# The record of a full pass, for the hook that protects main. The name of the
# record is the commit that the gate checked.

function(record_folder out)
  find_tool(git git)
  run_tool(exit_code folder "${git}" rev-parse --path-format=absolute --git-common-dir)
  if(NOT exit_code STREQUAL "0")
    message(FATAL_ERROR "git found no repository\n${folder}")
  endif()
  set(${out} "${folder}/sueve-gate" PARENT_SCOPE)
endfunction()

function(record_file commit out)
  record_folder(folder)
  set(${out} "${folder}/${commit}" PARENT_SCOPE)
endfunction()

# The results files of the strict runs of a recorded commit. The gate of a
# later change compares its own results with them. The name is the tree and not
# the commit: GitHub merges a pull request with a new commit of the same tree.
function(recorded_results_folder commit out)
  record_folder(folder)
  find_tool(git git)
  run_tool(exit_code tree "${git}" rev-parse --verify --quiet "${commit}^{tree}")
  if(NOT exit_code STREQUAL "0" OR NOT tree MATCHES "^[0-9a-f]+$")
    message(FATAL_ERROR "git found no tree of ${commit}\n${tree}")
  endif()
  set(${out} "${folder}/results/tree-${tree}" PARENT_SCOPE)
endfunction()

function(record_results commit)
  recorded_results_folder(${commit} folder)
  file(REMOVE_RECURSE "${folder}")
  if(EXISTS "${GATE_INVENTORY_DIR}")
    file(COPY "${GATE_INVENTORY_DIR}/" DESTINATION "${folder}")
  endif()
endfunction()

# Only CI has no Pierzu, and it runs the full mode.
function(pierzu_argument_error mode pierzu out)
  if(pierzu STREQUAL "" OR (pierzu STREQUAL "OFF" AND mode STREQUAL "full" AND "$ENV{CI}" STREQUAL "true"))
    set(${out} "" PARENT_SCOPE)
  else()
    set(${out} "PIERZU is '${pierzu}': only CI (CI=true) passes -DPIERZU=OFF, in the full mode" PARENT_SCOPE)
  endif()
endfunction()

# The gate of CI runs without Pierzu. Its mode is never the mode of a record, so
# such a run cannot let main move.
function(mode_of_the_run mode pierzu out)
  if(pierzu STREQUAL "OFF")
    set(${out} "${mode} without pierzu" PARENT_SCOPE)
  else()
    set(${out} "${mode}" PARENT_SCOPE)
  endif()
endfunction()

function(reason_for_no_record mode config commit out)
  set(${out} "" PARENT_SCOPE)
  find_tool(git git)
  if(NOT mode STREQUAL "full" OR NOT config STREQUAL "Debug")
    set(${out} "only a full pass of Debug with pierzu is recorded" PARENT_SCOPE)
    return()
  endif()
  commit_of(HEAD head)
  run_tool(exit_code branch "${git}" symbolic-ref -q HEAD)
  if(NOT exit_code STREQUAL "0" OR NOT head STREQUAL commit)
    set(${out} "HEAD is detached or changed" PARENT_SCOPE)
    return()
  endif()
  run_tool(exit_code changes "${git}" status --porcelain --untracked-files=all)
  if(NOT "${exit_code}${changes}" STREQUAL "0")
    set(${out} "some files are not committed" PARENT_SCOPE)
    return()
  endif()
  run_tool(exit_code files "${git}" ls-files -v)
  if(NOT exit_code STREQUAL "0" OR "\n${files}" MATCHES "\n[a-zS] ")
    set(${out} "some files are marked as unchanged" PARENT_SCOPE)
  endif()
endfunction()

# The newest result of a commit counts: it can pass one time and fail later. A
# run that cannot write a record does not remove one. The kept results stay:
# other commits can have the same tree, and only a pass replaces them.
function(remove_record mode config commit)
  reason_for_no_record("${mode}" "${config}" "${commit}" reason)
  if(reason STREQUAL "")
    record_file(${commit} file)
    file(REMOVE "${file}")
  endif()
endfunction()

# The lines after the commit are the reasons why the change needs the user.
# The hook does not let such a commit become main without the user. A run
# without a record shows them too: in CI, the user reads them before the merge.
function(record_pass mode config commit)
  set(needs_the_user "")
  if(EXISTS "${GATE_NEEDS_USER_FILE}")
    file(READ "${GATE_NEEDS_USER_FILE}" needs_the_user)
    string(STRIP "${needs_the_user}" needs_the_user)
  endif()
  reason_for_no_record("${mode}" "${config}" "${commit}" reason)
  if(reason STREQUAL "")
    record_file(${commit} file)
    set(record_text "${commit}")
    if(NOT needs_the_user STREQUAL "")
      string(APPEND record_text "\n${needs_the_user}")
    endif()
    record_results(${commit})
    # CONFIGURE ends the file with a newline, and it keeps the reasons as they are.
    file(CONFIGURE OUTPUT "${file}" CONTENT "@record_text@" @ONLY NEWLINE_STYLE UNIX)
    message("record: ${commit}")
  else()
    message("record: none, ${reason}")
  endif()
  if(NOT needs_the_user STREQUAL "")
    message("the change needs the user:\n${needs_the_user}")
  endif()
endfunction()
