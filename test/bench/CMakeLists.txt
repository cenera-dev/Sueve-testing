sueve_add_tests(
    PUBLIC
        test_bench_benchmark.cpp
    PRIVATE
        test_bench_measure.cpp
        test_bench_statistics.cpp
    HEADERS
        test_bench_fake_run.hpp
)

if(SUEVE_EXCEPTIONS)
    sueve_add_tests(PRIVATE test_bench_measure_exceptions.cpp)
else()
    sueve_add_tests(NOT_BUILT test_bench_measure_exceptions.cpp)
endif()
