cmake_minimum_required(VERSION 3.14)

project(CRAZY_CACHE LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
add_compile_options(-Wall -Wextra)

include(FetchContent)

FetchContent_Declare(
    googletest
    URL https://github.com/google/googletest/archive/refs/tags/v1.18.0.zip
)
FetchContent_Declare(
    googlebench
    URL https://github.com/google/benchmark/archive/refs/tags/v1.10.0.zip
)

# check sanitizer
#[[
    SANITIZER "" = create a variable SANITIZER whose default is empty.
    CACHE = save this variable in the CMakeCache.txt file in build/ so 
            CMake remembers our choice across future builds.
    STRING = tell CMake and GUI tools that this variable holds text.
    " ... " = description string shown in CMake GUIs.

    workflow of how SANITIZER takes value:
    command-line --> cache file in build/ --> SANITIZER variable.
]]
set(SANITIZER "" CACHE STRING "address, thread, or empty")

# add_compile_options & add_link_options will affect all targets created after it
if(SANITIZER STREQUAL "address")
    add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer)
    add_link_options(-fsanitize=address,undefined)
elseif(SANITIZER STREQUAL "thread")
    add_compile_options(-fsanitize=thread)
    add_link_options(-fsanitize=thread)
endif()

FetchContent_MakeAvailable(googletest)
set(BENCHMARK_ENABLE_TESTING OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googlebench)

enable_testing()
include(GoogleTest)
#[[
    TODO: add all test files to ... in the future.
    GoogleTest collects every TEST(...) from all files linked to it.
]]
# the cache's building blocks, shared by tests, benchmarks and transports
add_library(core
    core/latency_histogram/latency_histogram.cpp
    core/scoped_timer/scoped_timer.cpp
)

# specify header search path
target_include_directories(
    core 
    PUBLIC 
    ${CMAKE_CURRENT_SOURCE_DIR}/core/latency_histogram
    ${CMAKE_CURRENT_SOURCE_DIR}/core/scoped_timer
)

# create an executable
add_executable(core_tests
    tests/smoke_test.cpp
    tests/latency_histogram_test.cpp
    tests/scoped_timer_test.cpp
)
# link the GoogleTest framework into the core_tests executable.
target_link_libraries(
    core_tests
    PRIVATE
    core
    GTest::gtest_main
)
gtest_discover_tests(core_tests)

#[[
    TODO: add all benchmark files to ... in the future.
]]
# create an executable
# add_executable(core_bench bench/...)
# link the GoogleBench framework into the core_bench executable.
# target_link_libraries(
#     core_bench
#     PRIVATE 
#     benchmark::benchmark_main
# )