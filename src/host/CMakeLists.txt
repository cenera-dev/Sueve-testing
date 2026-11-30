set(sueve_host_default_sources
    std/sueve_host_std_default.cpp
    std/sueve_host_std_environment.cpp)
set(sueve_host_windows_sources
    windows/sueve_host_windows.cpp
    windows/sueve_host_windows_default.cpp
    windows/sueve_host_windows_environment.cpp)
set(sueve_host_platform_headers)
if(WIN32)
    set(sueve_host_platform_sources ${sueve_host_windows_sources})
    set(sueve_host_platform_headers
        ${SUEVE_PUBLIC_INCLUDE_DIR}/sueve/sueve_host_windows.hpp)
else()
    set(sueve_host_platform_sources ${sueve_host_default_sources})
endif()

sueve_add_module(sueve_host
    SOURCES
        std/sueve_host_std.cpp
        std/sueve_host_std_file_system.cpp
        ${sueve_host_platform_sources}
    HEADERS
        ${SUEVE_PUBLIC_INCLUDE_DIR}/sueve/sueve_host.hpp
        ${SUEVE_PUBLIC_INCLUDE_DIR}/sueve/sueve_host_std.hpp
        ${SUEVE_PRIVATE_INCLUDE_DIR}/host/sueve_host_environment.hpp
        ${SUEVE_PRIVATE_INCLUDE_DIR}/host/sueve_host_std_file_system.hpp
        ${sueve_host_platform_headers})
# Each platform checks that its own list is built. So a file that no platform
# builds fails only on the platform of its list.
set_target_properties(sueve_host PROPERTIES
    SUEVE_WINDOWS_SOURCES "${sueve_host_windows_sources}"
    SUEVE_NON_WINDOWS_SOURCES "${sueve_host_default_sources}")

if(WIN32)
    target_compile_definitions(sueve_host PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
endif()
