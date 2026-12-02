cmake_minimum_required(VERSION 3.20)
project(refl VERSION 0.1.0 LANGUAGES CXX)

# 1. Build options
string(COMPARE EQUAL "${CMAKE_SOURCE_DIR}" "${CMAKE_CURRENT_SOURCE_DIR}" REFL_IS_TOP_LEVEL)
set(_refl_build_tests_default ${REFL_IS_TOP_LEVEL})
if(DEFINED BUILD_TESTING AND NOT BUILD_TESTING)
    set(_refl_build_tests_default OFF)
endif()

option(REFL_BUILD_TESTS       "Build refl unit tests" ${_refl_build_tests_default})
option(REFL_BUILD_EXAMPLES    "Build refl examples"   ${REFL_IS_TOP_LEVEL})
option(REFL_BUILD_BENCHMARKS  "Build refl benchmarks" OFF)
option(REFL_ENABLE_SANITIZERS "Enable AddressSanitizer and UndefinedBehaviorSanitizer" OFF)
option(REFL_ENABLE_CXX26      "Enable experimental C++26 P2996 reflection preview flags" OFF)
option(REFL_WERROR            "Treat compiler warnings as errors in refl dev targets" OFF)

# 2. Core header-only library
add_library(refl INTERFACE)
add_library(refl::refl ALIAS refl)
target_include_directories(refl INTERFACE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
)
if(NOT REFL_ENABLE_CXX26)
    target_compile_features(refl INTERFACE cxx_std_20)
endif()

if(NOT (REFL_BUILD_TESTS OR REFL_BUILD_EXAMPLES OR REFL_BUILD_BENCHMARKS))
    return()
endif()

# 3. Shared flags for tests, examples, and benchmarks
add_library(refl_dev INTERFACE)
target_link_libraries(refl_dev INTERFACE refl::refl)

if(NOT REFL_ENABLE_CXX26)
    if(REFL_IS_TOP_LEVEL AND NOT DEFINED CMAKE_CXX_STANDARD)
        set(CMAKE_CXX_STANDARD 20)
    endif()
    if(REFL_IS_TOP_LEVEL AND NOT DEFINED CMAKE_CXX_STANDARD_REQUIRED)
        set(CMAKE_CXX_STANDARD_REQUIRED ON)
    endif()
    if(REFL_IS_TOP_LEVEL AND NOT DEFINED CMAKE_CXX_EXTENSIONS)
        set(CMAKE_CXX_EXTENSIONS OFF)
    endif()
endif()

if(MSVC)
    target_compile_options(refl_dev INTERFACE
        $<$<COMPILE_LANGUAGE:CXX>:/W4>
        $<$<AND:$<COMPILE_LANGUAGE:CXX>,$<CXX_COMPILER_ID:MSVC>>:/Zc:__cplusplus;/bigobj>
    )
    if(REFL_WERROR)
        target_compile_options(refl_dev INTERFACE $<$<COMPILE_LANGUAGE:CXX>:/WX>)
    endif()
    if(REFL_ENABLE_CXX26)
        target_compile_options(refl_dev INTERFACE $<$<COMPILE_LANGUAGE:CXX>:/std:c++latest>)
    endif()
    if(REFL_ENABLE_SANITIZERS)
        message(WARNING "REFL_ENABLE_SANITIZERS is only supported on GCC/Clang; ignoring on MSVC.")
    endif()
else()
    target_compile_options(refl_dev INTERFACE
        $<$<COMPILE_LANGUAGE:CXX>:-Wall;-Wextra;-Wpedantic>
    )
    if(REFL_WERROR)
        target_compile_options(refl_dev INTERFACE $<$<COMPILE_LANGUAGE:CXX>:-Werror>)
    endif()
    if(REFL_ENABLE_CXX26)
        target_compile_options(refl_dev INTERFACE $<$<COMPILE_LANGUAGE:CXX>:-std=gnu++26;-freflection>)
    endif()
    if(REFL_ENABLE_SANITIZERS)
        target_compile_options(refl_dev INTERFACE
            -fsanitize=address,undefined
            -fno-sanitize-recover=all
            -fno-omit-frame-pointer
            -g
        )
        target_link_options(refl_dev INTERFACE -fsanitize=address,undefined)
    endif()
endif()

# 4. Targets
if(REFL_BUILD_TESTS)
    enable_testing()
    find_package(Threads REQUIRED)
    set(_refl_no_exceptions OFF)
    if(CMAKE_CXX_FLAGS MATCHES "(^|[ \t])(-fno-exceptions|/EHs-c?|/GX-)([ \t]|$)")
        set(_refl_no_exceptions ON)
    endif()
    foreach(name IN ITEMS static_map type_name struct_reflect meta_config dispatch enum_reflect)
        add_executable(test_${name} tests/test_${name}.cpp)
        target_link_libraries(test_${name} PRIVATE refl_dev)
        target_include_directories(test_${name} SYSTEM PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/third_party/doctest")
        if(_refl_no_exceptions)
            target_compile_definitions(test_${name} PRIVATE DOCTEST_CONFIG_NO_EXCEPTIONS_BUT_WITH_ALL_ASSERTS)
        endif()
        add_test(NAME test_${name} COMMAND test_${name})
    endforeach()
    target_link_libraries(test_struct_reflect PRIVATE Threads::Threads)

    add_executable(test_multi_tu tests/test_multi_tu_a.cpp tests/test_multi_tu_b.cpp)
    target_link_libraries(test_multi_tu PRIVATE refl_dev)
    target_include_directories(test_multi_tu SYSTEM PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/third_party/doctest")
    if(_refl_no_exceptions)
        target_compile_definitions(test_multi_tu PRIVATE DOCTEST_CONFIG_NO_EXCEPTIONS_BUT_WITH_ALL_ASSERTS)
    endif()
    add_test(NAME test_multi_tu COMMAND test_multi_tu)
endif()

if(REFL_BUILD_EXAMPLES)
    add_executable(basic_usage examples/basic_usage.cpp)
    target_link_libraries(basic_usage PRIVATE refl_dev)
    target_compile_options(basic_usage PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)
endif()

if(REFL_BUILD_BENCHMARKS)
    add_executable(bench_dispatch benchmarks/bench_dispatch.cpp)
    target_link_libraries(bench_dispatch PRIVATE refl_dev)
endif()
