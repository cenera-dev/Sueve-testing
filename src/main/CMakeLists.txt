add_library(sueve_main STATIC)
sueve_target_sources(sueve_main
    SOURCES
        sueve_main.cpp)
sueve_register_module(sueve_main)
sueve_target_compile_options(sueve_main)
sueve_target_exception_usage(sueve_main)
target_link_libraries(sueve_main PRIVATE sueve::sueve)
