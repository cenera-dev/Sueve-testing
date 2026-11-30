include("${PROJECT_SOURCE_DIR}/cmake/sueve_test_manifest.cmake")
include("${PROJECT_SOURCE_DIR}/cmake/sueve_test_targets.cmake")

sueve_add_object_test_executable(sueve_tests)
sueve_add_library_test_executable(sueve_public_tests)

add_subdirectory(bench)
add_subdirectory(bootstrap)
add_subdirectory(compile)
add_subdirectory(core)
add_subdirectory(host)
add_subdirectory(process)
add_subdirectory(property)
add_subdirectory(report)
add_subdirectory(unit)

sueve_call_at_end(sueve_write_test_manifest "${PROJECT_SOURCE_DIR}" "${PROJECT_BINARY_DIR}")
