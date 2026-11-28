set(sueve_host_std_sources
    std/sueve_host_std.cpp)
set(sueve_host_platform_sources)
set(sueve_host_platform_headers)
if(WIN32)
    list(APPEND sueve_host_platform_sources
        windows/sueve_host_windows.cpp
        windows/sueve_host_windows_default.cpp
        windows/sueve_host_windows_environment.cpp)
    list(APPEND sueve_host_platform_headers
        ${SUEVE_PUBLIC_INCLUDE_DIR}/sueve/sueve_host_windows.hpp)
else()
    list(APPEND sueve_host_platform_sources
        std/sueve_host_std_default.cpp
        std/sueve_host_std_environment.cpp)
endif()

sueve_add_module(sueve_host
    SOURCES
        ${sueve_host_std_sources}
        ${sueve_host_platform_sources}
    HEADERS
        ${SUEVE_PUBLIC_INCLUDE_DIR}/sueve/sueve_host.hpp
        ${SUEVE_PUBLIC_INCLUDE_DIR}/sueve/sueve_host_std.hpp
        ${SUEVE_PRIVATE_INCLUDE_DIR}/host/sueve_host_environment.hpp
        ${sueve_host_platform_headers})

if(WIN32)
    target_compile_definitions(sueve_host PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
endif()
