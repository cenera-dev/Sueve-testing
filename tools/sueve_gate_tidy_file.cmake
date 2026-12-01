cmake_minimum_required(VERSION 3.29)

# One stage of the pipeline in sueve_gate_tidy.cmake.

list(TRANSFORM DEFINITIONS PREPEND -D)
execute_process(
  COMMAND "${CLANG_TIDY}" "--config-file=${ROOT}/.clang-tidy"
          "--warnings-as-errors=*" --quiet "${ROOT}/${SOURCE}"
          -- -std=c++20 -H -fmacro-backtrace-limit=0 ${DEFINITIONS}
          "-I${ROOT}/include" "-I${ROOT}/src/include" "-I${ROOT}/test"
  TIMEOUT ${SECONDS}
  RESULT_VARIABLE exit_code
  OUTPUT_FILE "${LOG}.out"
  ERROR_FILE "${LOG}.err")
file(WRITE "${LOG}.exit" "${exit_code}")
