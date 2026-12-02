cmake_minimum_required(VERSION 3.20)
project(refl VERSION 0.1.0 LANGUAGES CXX)

string(COMPARE EQUAL "${CMAKE_SOURCE_DIR}" "${CMAKE_CURRENT_SOURCE_DIR}" REFL_IS_TOP_LEVEL)
option(REFL_BUILD_TESTS "Build refl unit tests" ${REFL_IS_TOP_LEVEL})
option(REFL_BUILD_EXAMPLES "Build refl examples" ${REFL_IS_TOP_LEVEL})
option(REFL_BUILD_BENCHMARKS "Build refl benchmarks" OFF)
option(REFL_ENABLE_SANITIZERS "Enable AddressSanitizer and UndefinedBehaviorSanitizer" OFF)
option(REFL_ENABLE_CXX26 "Enable experimental C++26 P2996 reflection flags" OFF)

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

function(refl_configure_target target)
    target_link_libraries(${target} PRIVATE refl::refl)
    if(REFL_ENABLE_CXX26)
        if(MSVC)
            target_compile_options(${target} PRIVATE /std:c++latest)
        else()
            target_compile_options(${target} PRIVATE -std=gnu++26 -freflection)
        endif()
    else()
        set_target_properties(${target} PROPERTIES
            CXX_STANDARD 20
            CXX_STANDARD_REQUIRED ON
            CXX_EXTENSIONS OFF
        )
    endif()

    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /WX-)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
        if(REFL_ENABLE_SANITIZERS)
            target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer -g)
            target_link_options(${target} PRIVATE -fsanitize=address,undefined)
        endif()
    endif()
endfunction()

if(REFL_BUILD_TESTS)
    enable_testing()

    function(refl_add_test name source)
        add_executable(${name} ${source})
        refl_configure_target(${name})
        target_include_directories(${name} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/third_party/doctest)
        add_test(NAME ${name} COMMAND ${name})
    endfunction()

    refl_add_test(test_static_map tests/test_static_map.cpp)
    refl_add_test(test_type_name tests/test_type_name.cpp)
    refl_add_test(test_struct_reflect tests/test_struct_reflect.cpp)
    refl_add_test(test_meta_config tests/test_meta_config.cpp)
    refl_add_test(test_dispatch tests/test_dispatch.cpp)
    refl_add_test(test_enum_reflect tests/test_enum_reflect.cpp)
endif()

if(REFL_BUILD_EXAMPLES)
    add_executable(basic_usage examples/basic_usage.cpp)
    refl_configure_target(basic_usage)
endif()

if(REFL_BUILD_BENCHMARKS)
    add_executable(bench_dispatch benchmarks/bench_dispatch.cpp)
    refl_configure_target(bench_dispatch)
endif()
