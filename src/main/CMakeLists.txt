add_library(sueve_main STATIC)
sueve_target_sources(sueve_main
    SOURCES
    HEADERS)
sueve_target_compile_options(sueve_main)
target_link_libraries(sueve_main PRIVATE sueve::sueve)
