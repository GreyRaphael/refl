#pragma once

#include <cstddef>
#include <string_view>

#define REFL_VERSION_MAJOR 1
#define REFL_VERSION_MINOR 0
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

struct sig_slice {
  std::size_t prefix{};
  std::size_t suffix{};
  bool valid{};
};

// Derives compiler-signature prefix/suffix lengths by diffing two probe calls,
// avoiding fragile substring searches for probe tokens inside type/namespace names.
[[nodiscard]] consteval sig_slice compute_sig_slice(
    std::string_view a, std::string_view b, std::string_view expect_a,
    std::string_view expect_b) noexcept {
  std::size_t p = 0;
  const std::size_t min_len = a.size() < b.size() ? a.size() : b.size();
  while (p < min_len && a[p] == b[p]) {
    ++p;
  }
  std::size_t s = 0;
  while (s < min_len - p && a[a.size() - 1 - s] == b[b.size() - 1 - s]) {
    ++s;
  }
  const bool ok = (a.size() >= p + s) && (b.size() >= p + s) &&
                  (a.substr(p, a.size() - p - s) == expect_a) &&
                  (b.substr(p, b.size() - p - s) == expect_b);
  return {p, s, ok};
}

[[nodiscard]] consteval std::string_view slice_sig(
    std::string_view sig, sig_slice bounds, const char* err_msg) noexcept {
  if (!bounds.valid || sig.size() < bounds.prefix + bounds.suffix) {
    consteval_fail(err_msg);
    return {};
  }
  return sig.substr(bounds.prefix,
                    sig.size() - bounds.prefix - bounds.suffix);
}

}  // namespace refl::detail
