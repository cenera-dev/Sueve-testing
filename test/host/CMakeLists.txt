if(WIN32)
    sueve_add_tests(
        PUBLIC
            test_host_windows.cpp
            test_host_windows_file_system.cpp
        PRIVATE
            test_host_environment.cpp
        NOT_BUILT
            test_host_std_platform.cpp
    )
else()
    sueve_add_tests(
        PRIVATE
            test_host_std_platform.cpp
        NOT_BUILT
            test_host_environment.cpp
            test_host_windows.cpp
            test_host_windows_file_system.cpp
    )
endif()

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    sueve_add_tests(
        PUBLIC
            test_host_linux_file_system.cpp
        PRIVATE
            test_host_linux_file_limit.cpp
    )
else()
    sueve_add_tests(
        NOT_BUILT
            test_host_linux_file_limit.cpp
            test_host_linux_file_system.cpp
    )
endif()

sueve_add_tests(
    PUBLIC
        test_host_file_system.cpp
        test_host_interfaces.cpp
        test_host_std.cpp
    PRIVATE
        test_host_file_limit.cpp
    HEADERS
        test_host_temporary_file.hpp
)

# The two test executables can run at the same time, so they share no file.
foreach(target IN ITEMS sueve_tests sueve_public_tests)
    target_compile_definitions(${target} PRIVATE
        "SUEVE_TEST_FILE_PREFIX=\"${CMAKE_CURRENT_BINARY_DIR}/${target}_$<CONFIG>_\"")
endforeach()
