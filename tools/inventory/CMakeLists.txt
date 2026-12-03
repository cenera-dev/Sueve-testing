# The gate compares the results of a change with the results of its base. The
# tool uses the private reader of results files, so it links the module object
# libraries, as sueve_tests does.
add_executable(sueve_inventory_diff)
sueve_target_sources(sueve_inventory_diff SOURCES sueve_inventory_diff.cpp)
sueve_target_compile_options(sueve_inventory_diff)
target_include_directories(sueve_inventory_diff PRIVATE
    ${SUEVE_PUBLIC_INCLUDE_DIR} ${SUEVE_PRIVATE_INCLUDE_DIR})
target_link_libraries(sueve_inventory_diff PRIVATE
    sueve_core sueve_unit sueve_host sueve_bench sueve_property sueve_report)
set_property(GLOBAL APPEND PROPERTY SUEVE_NORMAL_BUILD_TARGETS sueve_inventory_diff)
sueve_add_manifest_line(
    "set(sueve_inventory_diff_file [==[$<TARGET_FILE:sueve_inventory_diff>]==])")
