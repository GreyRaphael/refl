cmake_minimum_required(VERSION 3.20)
project(refl VERSION 0.1.0 LANGUAGES CXX)

# 1. Core header-only library
add_library(refl INTERFACE)
add_library(refl::refl ALIAS refl)
target_include_directories(refl INTERFACE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
)
target_compile_features(refl INTERFACE cxx_std_20)
if(MSVC)
    target_compile_options(refl INTERFACE /Zc:__cplusplus /utf-8 /bigobj)
endif()

# 2. Build options
string(COMPARE EQUAL "${CMAKE_SOURCE_DIR}" "${CMAKE_CURRENT_SOURCE_DIR}" REFL_IS_TOP_LEVEL)
option(REFL_BUILD_TESTS       "Build refl unit tests" ${REFL_IS_TOP_LEVEL})
option(REFL_BUILD_EXAMPLES    "Build refl examples"   ${REFL_IS_TOP_LEVEL})
option(REFL_BUILD_BENCHMARKS  "Build refl benchmarks" OFF)
option(REFL_ENABLE_SANITIZERS "Enable AddressSanitizer and UndefinedBehaviorSanitizer" OFF)
option(REFL_ENABLE_CXX26      "Enable experimental C++26 P2996 reflection flags" OFF)

if(NOT (REFL_BUILD_TESTS OR REFL_BUILD_EXAMPLES OR REFL_BUILD_BENCHMARKS))
    return()
endif()

# 3. Shared flags for tests, examples, and benchmarks
add_library(refl_dev INTERFACE)
target_link_libraries(refl_dev INTERFACE refl::refl)

if(NOT REFL_ENABLE_CXX26)
    set(CMAKE_CXX_STANDARD 20)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    set(CMAKE_CXX_EXTENSIONS OFF)
endif()

if(MSVC)
    target_compile_options(refl_dev INTERFACE /W4 /WX-)
    if(REFL_ENABLE_CXX26)
        target_compile_options(refl_dev INTERFACE /std:c++latest)
    endif()
else()
    target_compile_options(refl_dev INTERFACE -Wall -Wextra -Wpedantic)
    if(REFL_ENABLE_CXX26)
        target_compile_options(refl_dev INTERFACE -std=gnu++26 -freflection)
    endif()
    if(REFL_ENABLE_SANITIZERS)
        target_compile_options(refl_dev INTERFACE -fsanitize=address,undefined -fno-omit-frame-pointer -g)
        target_link_options(refl_dev INTERFACE -fsanitize=address,undefined)
    endif()
endif()

# 4. Targets
if(REFL_BUILD_TESTS)
    enable_testing()
    foreach(name IN ITEMS static_map type_name struct_reflect meta_config dispatch enum_reflect)
        add_executable(test_${name} tests/test_${name}.cpp)
        target_link_libraries(test_${name} PRIVATE refl_dev)
        target_include_directories(test_${name} PRIVATE third_party/doctest)
        add_test(NAME test_${name} COMMAND test_${name})
    endforeach()
endif()

if(REFL_BUILD_EXAMPLES)
    add_executable(basic_usage examples/basic_usage.cpp)
    target_link_libraries(basic_usage PRIVATE refl_dev)
endif()

if(REFL_BUILD_BENCHMARKS)
    add_executable(bench_dispatch benchmarks/bench_dispatch.cpp)
    target_link_libraries(bench_dispatch PRIVATE refl_dev)
endif()
