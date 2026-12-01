cmake_minimum_required(VERSION 3.29)

# Runs check scripts one after the other and stops after the first one that
# fails. The output and the exit code of each script go to files: the gate reads
# them, because a pipeline keeps only the output of its last stage.

foreach(script IN LISTS SCRIPTS)
  execute_process(
    COMMAND "${CMAKE_COMMAND}" "-DBUILD_DIR=${BUILD_DIR}" "-DCONFIG=${CONFIG}" "-DMODE=${MODE}"
            -P "${CMAKE_CURRENT_LIST_DIR}/${script}.cmake"
    TIMEOUT ${SECONDS}
    RESULT_VARIABLE exit_code
    OUTPUT_FILE "${LOG_DIR}/${script}.out"
    ERROR_FILE "${LOG_DIR}/${script}.out")
  file(WRITE "${LOG_DIR}/${script}.exit" "${exit_code}")
  if(NOT "${exit_code}" STREQUAL "0")
    cmake_language(EXIT 1)
  endif()
endforeach()
