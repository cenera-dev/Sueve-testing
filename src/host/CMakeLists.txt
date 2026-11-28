set(sueve_host_std_sources)
set(sueve_host_platform_sources)
if(WIN32)
    list(APPEND sueve_host_platform_sources)
else()
    list(APPEND sueve_host_platform_sources)
endif()

sueve_add_module(sueve_host
    SOURCES
        ${sueve_host_std_sources}
        ${sueve_host_platform_sources}
    HEADERS
        ${SUEVE_PUBLIC_INCLUDE_DIR}/sueve/sueve_host.hpp)
