# Google Benchmark
set(BENCHMARK_ENABLE_TESTING OFF CACHE BOOL "" FORCE)
set(BENCHMARK_ENABLE_EXCEPTION ON CACHE BOOL "" FORCE)
set(BENCHMARK_ENABLE_INSTALL OFF CACHE BOOL "" FORCE)

FetchContent_Declare(
    googlebenchmark
    URL https://github.com/google/benchmark/archive/refs/tags/v1.8.3.zip
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_MakeAvailable(googlebenchmark)

add_executable(orderbook_benchmarks bench_orderbook.cpp)
add_executable(bench_latency bench_latency.cpp)

target_link_libraries(bench_latency PRIVATE order_engine_lib)
target_link_libraries(orderbook_benchmarks
    PRIVATE
        order_engine_lib
        benchmark::benchmark
)