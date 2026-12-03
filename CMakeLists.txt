cmake_minimum_required(VERSION 3.20)
project(refl VERSION 1.0.0 LANGUAGES CXX)

# 1. Build options
string(COMPARE EQUAL "${CMAKE_SOURCE_DIR}" "${CMAKE_CURRENT_SOURCE_DIR}" REFL_IS_TOP_LEVEL)
set(_refl_tests_default ${REFL_IS_TOP_LEVEL})
if(DEFINED BUILD_TESTING AND NOT BUILD_TESTING)
    set(_refl_tests_default OFF)
endif()

option(REFL_BUILD_TESTS       "Build refl unit tests" ${_refl_tests_default})
option(REFL_BUILD_EXAMPLES    "Build refl examples"   ${REFL_IS_TOP_LEVEL})
option(REFL_BUILD_BENCHMARKS  "Build refl benchmarks" OFF)
option(REFL_ENABLE_SANITIZERS "Enable AddressSanitizer and UndefinedBehaviorSanitizer" OFF)
option(REFL_ENABLE_CXX26      "Enable experimental C++26 P2996 reflection preview flags" OFF)
option(REFL_WERROR            "Treat compiler warnings as errors in refl dev targets" OFF)
option(REFL_INSTALL           "Generate install target for refl" ${REFL_IS_TOP_LEVEL})

# 2. Core header-only library
add_library(refl INTERFACE)
add_library(refl::refl ALIAS refl)
target_include_directories(refl INTERFACE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
)
if(REFL_ENABLE_CXX26)
    if(MSVC)
        target_compile_options(refl INTERFACE /std:c++latest)
    else()
        target_compile_options(refl INTERFACE -std=gnu++26 -freflection)
    endif()
else()
    target_compile_features(refl INTERFACE cxx_std_20)
endif()

if(REFL_INSTALL)
    include(GNUInstallDirs)
    include(CMakePackageConfigHelpers)

    install(TARGETS refl EXPORT reflTargets)
    install(DIRECTORY include/refl DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}")
    install(EXPORT reflTargets
        FILE reflTargets.cmake
        NAMESPACE refl::
        DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/refl"
    )

    configure_package_config_file(
        "${CMAKE_CURRENT_SOURCE_DIR}/cmake/reflConfig.cmake.in"
        "${CMAKE_CURRENT_BINARY_DIR}/reflConfig.cmake"
        INSTALL_DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/refl"
    )
    write_basic_package_version_file(
        "${CMAKE_CURRENT_BINARY_DIR}/reflConfigVersion.cmake"
        VERSION "${PROJECT_VERSION}"
        COMPATIBILITY SameMajorVersion
        ARCH_INDEPENDENT
    )
    install(FILES
        "${CMAKE_CURRENT_BINARY_DIR}/reflConfig.cmake"
        "${CMAKE_CURRENT_BINARY_DIR}/reflConfigVersion.cmake"
        DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/refl"
    )
endif()

if(NOT (REFL_BUILD_TESTS OR REFL_BUILD_EXAMPLES OR REFL_BUILD_BENCHMARKS))
    return()
endif()

# 3. Shared flags for tests, examples, and benchmarks
if(REFL_IS_TOP_LEVEL AND NOT DEFINED CMAKE_CXX_EXTENSIONS)
    set(CMAKE_CXX_EXTENSIONS OFF)
endif()

add_library(refl_dev INTERFACE)
target_link_libraries(refl_dev INTERFACE refl::refl)

if(MSVC)
    target_compile_options(refl_dev INTERFACE /W4 $<$<CXX_COMPILER_ID:MSVC>:/Zc:__cplusplus;/bigobj>)
    if(REFL_WERROR)
        target_compile_options(refl_dev INTERFACE /WX)
    endif()
    if(REFL_ENABLE_SANITIZERS)
        message(WARNING "REFL_ENABLE_SANITIZERS is only supported on GCC/Clang; ignoring on MSVC.")
    endif()
else()
    target_compile_options(refl_dev INTERFACE -Wall -Wextra -Wpedantic)
    if(REFL_WERROR)
        target_compile_options(refl_dev INTERFACE -Werror)
    endif()
    if(REFL_ENABLE_SANITIZERS)
        target_compile_options(refl_dev INTERFACE -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer -g)
        target_link_options(refl_dev INTERFACE -fsanitize=address,undefined)
    endif()
endif()

# 4. Targets
if(REFL_BUILD_TESTS)
    enable_testing()
    find_package(Threads REQUIRED)

    add_library(refl_test INTERFACE)
    target_link_libraries(refl_test INTERFACE refl_dev)
    target_include_directories(refl_test SYSTEM INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/third_party/doctest")
    if(CMAKE_CXX_FLAGS MATCHES "(^|[ \t])(-fno-exceptions|/EHs-c?|/GX-)([ \t]|$)")
        target_compile_definitions(refl_test INTERFACE DOCTEST_CONFIG_NO_EXCEPTIONS_BUT_WITH_ALL_ASSERTS)
    endif()

    function(refl_add_test name)
        add_executable(${name} ${ARGN})
        target_link_libraries(${name} PRIVATE refl_test)
        add_test(NAME ${name} COMMAND ${name})
    endfunction()

    foreach(name IN ITEMS static_map type_name struct_reflect meta_config dispatch enum_reflect macros)
        refl_add_test(test_${name} tests/test_${name}.cpp)
    endforeach()
    target_link_libraries(test_struct_reflect PRIVATE Threads::Threads)
    refl_add_test(test_multi_tu tests/test_multi_tu_a.cpp tests/test_multi_tu_b.cpp)
endif()

if(REFL_BUILD_EXAMPLES)
    foreach(ex IN ITEMS basic_usage struct_printer macro_private_members)
        add_executable(${ex} examples/${ex}.cpp)
        target_link_libraries(${ex} PRIVATE refl_dev)
        target_compile_options(${ex} PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)
    endforeach()
endif()

if(REFL_BUILD_BENCHMARKS)
    add_executable(bench_dispatch benchmarks/bench_dispatch.cpp)
    target_link_libraries(bench_dispatch PRIVATE refl_dev)
endif()
