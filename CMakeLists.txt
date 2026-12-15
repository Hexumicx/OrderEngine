cmake_minimum_required(VERSION 3.15)
project(OrderEngine LANGUAGES CXX)

# Enforce modern C++ (adjust to 17 or 14 if needed)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_DISABLE_FIND_PACKAGE_Python3 TRUE)
set(CMAKE_DISABLE_FIND_PACKAGE_Python TRUE)

# Add .CPP files
add_library(order_engine_lib
    src/core/orderbook.cpp
)

target_include_directories(order_engine_lib
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

if(MSVC)
    target_compile_options(order_engine_lib PRIVATE /W4)
else()
    target_compile_options(order_engine_lib PRIVATE -Wall -Wextra -g)
endif()

# Main Executable
add_executable(order_engine src/main.cpp)
target_link_libraries(order_engine PRIVATE order_engine_lib)

enable_testing()
add_subdirectory(tests)
add_subdirectory(benchmarks)