#pragma once

#include <cstddef>
#include <string_view>
#include <type_traits>

#include "refl/config.hpp"

namespace refl {

namespace detail {

template <typename Y>
consteval std::string_view raw_type_signature() noexcept {
#if REFL_COMPILER_MSVC
  return __FUNCSIG__;
#else
  return __PRETTY_FUNCTION__;
#endif
}

constexpr std::string_view extract_short_name(std::string_view full) noexcept {
  size_t depth = 0;
  size_t last_sep = 0;
  for (size_t i = 0; i < full.size(); ++i) {
    const char c = full[i];
    if (c == '<' || c == '(') {
      ++depth;
    }
    else if ((c == '>' || c == ')') && depth > 0) {
      --depth;
    }
    else if (depth == 0 && c == ':' && i + 1 < full.size() &&
             full[i + 1] == ':') {
      last_sep = i + 2;
      ++i;
    }
  }
  return full.substr(last_sep);
}

}  // namespace detail

template <typename T>
[[nodiscard]] consteval std::string_view type_name() noexcept {
  using U = std::remove_cvref_t<T>;
  constexpr std::string_view s = detail::raw_type_signature<int>();
  constexpr size_t p = s.find("int");
  constexpr size_t suf = s.size() - p - 3;
  constexpr std::string_view cur = detail::raw_type_signature<U>();
  std::string_view name = cur.substr(p, cur.size() - p - suf);
#if REFL_COMPILER_MSVC
  for (std::string_view prefix : {"struct ", "class ", "union ", "enum "}) {
    if (name.starts_with(prefix)) {
      name.remove_prefix(prefix.size());
      break;
    }
  }
#endif
  return name;
}

template <typename T>
[[nodiscard]] consteval std::string_view short_type_name() noexcept {
  return detail::extract_short_name(type_name<T>());
}

}  // namespace refl
