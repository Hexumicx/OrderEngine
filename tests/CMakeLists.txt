# GoogleTest
include(FetchContent)
set(gtest_build_tests OFF CACHE BOOL "" FORCE)
set(gmock_build_tests OFF CACHE BOOL "" FORCE)
set(BUILD_GMOCK OFF CACHE BOOL "" FORCE)
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
FetchContent_Declare(
    googletest
    URL https://github.com/google/googletest/archive/refs/tags/v1.14.0.zip
)
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

enable_testing()

add_executable(orderbook_tests test_orderbook.cpp test_pool.cpp test_ordermap.cpp)
target_link_libraries(orderbook_tests 
    PRIVATE 
        order_engine_lib
        GTest::gtest_main
)

include(GoogleTest)

gtest_add_tests(
    TARGET orderbook_tests
    SOURCES test_orderbook.cpp
)