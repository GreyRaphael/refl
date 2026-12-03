#pragma once

#define REFL_VERSION_MAJOR 0
#define REFL_VERSION_MINOR 1
#define REFL_VERSION_PATCH 0

#if defined(_MSVC_LANG)
#  if _MSVC_LANG < 202002L
#    error "refl requires C++20 or later (pass /std:c++20)"
#  endif
#elif __cplusplus < 202002L
#  error "refl requires C++20 or later"
#endif

// Keep REFL_COMPILER_MSVC mutually exclusive with REFL_COMPILER_CLANG so
// clang-cl takes Clang's __PRETTY_FUNCTION__ and NTTP code paths.
#if defined(_MSC_VER) && !defined(__clang__)
#  define REFL_COMPILER_MSVC 1
#else
#  define REFL_COMPILER_MSVC 0
#endif

#if defined(__clang__)
#  define REFL_COMPILER_CLANG 1
#else
#  define REFL_COMPILER_CLANG 0
#endif

#if defined(__GNUC__) && !defined(__clang__)
#  define REFL_COMPILER_GCC 1
#else
#  define REFL_COMPILER_GCC 0
#endif

#if defined(_WIN32) || defined(_WIN64)
#  define REFL_OS_WINDOWS 1
#else
#  define REFL_OS_WINDOWS 0
#endif

#if defined(__APPLE__) && defined(__MACH__)
#  define REFL_OS_MACOS 1
#else
#  define REFL_OS_MACOS 0
#endif

#if defined(__linux__)
#  define REFL_OS_LINUX 1
#else
#  define REFL_OS_LINUX 0
#endif

#if REFL_COMPILER_MSVC
#  define REFL_FORCE_INLINE __forceinline
#  define REFL_NOINLINE __declspec(noinline)
#else
#  define REFL_FORCE_INLINE __attribute__((always_inline)) inline
#  define REFL_NOINLINE __attribute__((noinline))
#endif

#ifndef REFL_HAS_CXX26_REFLECTION
#  if defined(__cpp_impl_reflection) && __cpp_impl_reflection >= 202406L
#    define REFL_HAS_CXX26_REFLECTION 1
#  elif defined(__cpp_reflection) && __cpp_reflection >= 202406L
#    define REFL_HAS_CXX26_REFLECTION 1
#  else
#    define REFL_HAS_CXX26_REFLECTION 0
#  endif
#endif

namespace refl::detail {

// Intentionally non-constexpr so calling it in consteval contexts fails compilation.
inline void consteval_fail(const char*) noexcept {}

}  // namespace refl::detail
