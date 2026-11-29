add_executable(sueve_smoke)
sueve_target_sources(sueve_smoke
    SOURCES
        test_bootstrap_smoke.cpp)
sueve_target_compile_options(sueve_smoke)
target_link_libraries(sueve_smoke PRIVATE sueve::sueve sueve_main)
