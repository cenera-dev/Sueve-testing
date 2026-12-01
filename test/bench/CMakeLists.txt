sueve_add_tests(
    PUBLIC
        test_bench_benchmark.cpp
        test_bench_macro.cpp
    PRIVATE
        test_bench_baseline.cpp
        test_bench_baseline_file.cpp
        test_bench_baseline_run.cpp
        test_bench_compare.cpp
        test_bench_measure.cpp
        test_bench_ndebug.cpp
        test_bench_run.cpp
        test_bench_statistics.cpp
    HEADERS
        test_bench_baseline_host.hpp
        test_bench_fake_run.hpp
)

if(SUEVE_EXCEPTIONS)
    sueve_add_tests(PRIVATE test_bench_measure_exceptions.cpp)
else()
    sueve_add_tests(NOT_BUILT test_bench_measure_exceptions.cpp)
endif()
