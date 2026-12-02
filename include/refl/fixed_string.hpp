#pragma once

#include <compare>
#include <cstddef>
#include <string_view>

#include "refl/config.hpp"

namespace refl {

template <std::size_t N>
struct fixed_string {
  static_assert(N >= 1, "fixed_string requires null terminator");
  char data[N]{};

  constexpr fixed_string() = default;
  constexpr fixed_string(const char (&str)[N]) noexcept {
    if (str[N - 1] != '\0') {
      detail::consteval_fail("fixed_string requires null terminator");
    }
    for (std::size_t i = 0; i + 1 < N; ++i) {
      data[i] = str[i];
    }
    data[N - 1] = '\0';
  }

  [[nodiscard]] constexpr std::string_view view() const noexcept {
    return std::string_view(data, N - 1);
  }

  [[nodiscard]] constexpr operator std::string_view() const& noexcept {
    return view();
  }

  constexpr operator std::string_view() const&& = delete;

  [[nodiscard]] constexpr const char* c_str() const noexcept { return data; }
  [[nodiscard]] constexpr std::size_t size() const noexcept { return N - 1; }
  [[nodiscard]] constexpr bool empty() const noexcept { return N <= 1; }

  template <std::size_t M>
  friend constexpr bool operator==(const fixed_string& a,
                                   const fixed_string<M>& b) noexcept {
    return a.view() == b.view();
  }

  template <std::size_t M>
  friend constexpr std::strong_ordering operator<=>(
      const fixed_string& a, const fixed_string<M>& b) noexcept {
    const std::size_t min_len = a.size() < b.size() ? a.size() : b.size();
    for (std::size_t i = 0; i < min_len; ++i) {
      if (a.data[i] != b.data[i]) {
        return static_cast<unsigned char>(a.data[i]) <=>
               static_cast<unsigned char>(b.data[i]);
      }
    }
    return a.size() <=> b.size();
  }
};

template <std::size_t N>
fixed_string(const char (&)[N]) -> fixed_string<N>;

}  // namespace refl
