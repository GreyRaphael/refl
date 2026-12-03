#pragma once

#include <array>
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

constexpr bool is_type_ident_char(char c) noexcept {
  return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
         (c >= '0' && c <= '9') || c == '_';
}

constexpr bool is_hex_digit_char(char c) noexcept {
  return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') ||
         (c >= 'A' && c <= 'F');
}

constexpr std::size_t skip_quoted_literal(std::string_view sv, std::size_t i,
                                          char quote) noexcept {
  ++i;
  while (i < sv.size()) {
    if (sv[i] == '\\' && i + 1 < sv.size()) {
      i += 2;
      continue;
    }
    if (sv[i] == quote) {
      return i;
    }
    ++i;
  }
  return sv.size() - 1;
}

constexpr std::size_t skip_backtick_quoted(std::string_view sv,
                                           std::size_t i) noexcept {
  ++i;
  while (i < sv.size()) {
    if (sv[i] == '\'') {
      return i;
    }
    ++i;
  }
  return sv.size() - 1;
}

constexpr std::size_t match_msvc_tag_prefix(std::string_view sv,
                                            std::size_t i) noexcept {
  if (i > 0 && is_type_ident_char(sv[i - 1])) {
    return 0;
  }
  const std::string_view rest = sv.substr(i);
  for (std::string_view prefix : {"struct ", "class ", "union ", "enum "}) {
    if (rest.starts_with(prefix)) {
      return prefix.size();
    }
  }
  return 0;
}

constexpr std::size_t msvc_clean_length(std::string_view raw) noexcept {
  std::size_t len = 0;
  for (std::size_t i = 0; i < raw.size(); ++i) {
    const char c = raw[i];
    if (c == '`') {
      const std::size_t end = skip_backtick_quoted(raw, i);
      len += end - i + 1;
      i = end;
      continue;
    }
    if (c == '"') {
      const std::size_t end = skip_quoted_literal(raw, i, '"');
      len += end - i + 1;
      i = end;
      continue;
    }
    if (c == '\'' &&
        (i == 0 || (!is_hex_digit_char(raw[i - 1]) && raw[i - 1] != '\''))) {
      const std::size_t end = skip_quoted_literal(raw, i, '\'');
      len += end - i + 1;
      i = end;
      continue;
    }
    const std::size_t skip_len = match_msvc_tag_prefix(raw, i);
    if (skip_len > 0) {
      i += skip_len - 1;
      continue;
    }
    ++len;
  }
  return len;
}

template <std::size_t OutLen>
consteval std::array<char, OutLen + 1> strip_msvc_tags(
    std::string_view raw) noexcept {
  std::array<char, OutLen + 1> buf{};
  std::size_t pos = 0;
  for (std::size_t i = 0; i < raw.size(); ++i) {
    const char c = raw[i];
    if (c == '`') {
      const std::size_t end = skip_backtick_quoted(raw, i);
      for (std::size_t k = i; k <= end; ++k) {
        buf[pos++] = raw[k];
      }
      i = end;
      continue;
    }
    if (c == '"') {
      const std::size_t end = skip_quoted_literal(raw, i, '"');
      for (std::size_t k = i; k <= end; ++k) {
        buf[pos++] = raw[k];
      }
      i = end;
      continue;
    }
    if (c == '\'' &&
        (i == 0 || (!is_hex_digit_char(raw[i - 1]) && raw[i - 1] != '\''))) {
      const std::size_t end = skip_quoted_literal(raw, i, '\'');
      for (std::size_t k = i; k <= end; ++k) {
        buf[pos++] = raw[k];
      }
      i = end;
      continue;
    }
    const std::size_t skip_len = match_msvc_tag_prefix(raw, i);
    if (skip_len > 0) {
      i += skip_len - 1;
      continue;
    }
    buf[pos++] = c;
  }
  buf[pos] = '\0';
  return buf;
}

inline constexpr sig_slice type_sig_bounds = compute_sig_slice(
    raw_type_signature<int>(), raw_type_signature<double>(), "int", "double");

template <typename U>
consteval std::string_view raw_sliced_type_name() noexcept {
  return slice_sig(raw_type_signature<U>(), type_sig_bounds,
                   "failed to slice type name from compiler signature");
}

template <std::size_t Len>
consteval std::array<char, Len + 1> copy_to_nul_array(
    std::string_view sv) noexcept {
  std::array<char, Len + 1> buf{};
  for (std::size_t i = 0; i < Len; ++i) {
    buf[i] = sv[i];
  }
  buf[Len] = '\0';
  return buf;
}

// Pack extracted type names into compact NUL-terminated arrays so runtime
// .rodata does not retain full __PRETTY_FUNCTION__ / __FUNCSIG__ strings.
template <typename U>
struct type_name_storage {
#if REFL_COMPILER_MSVC
  static constexpr std::size_t clean_len =
      msvc_clean_length(raw_sliced_type_name<U>());
  static constexpr auto data =
      strip_msvc_tags<clean_len>(raw_sliced_type_name<U>());
#else
  static constexpr std::size_t clean_len = raw_sliced_type_name<U>().size();
  static constexpr auto data =
      copy_to_nul_array<clean_len>(raw_sliced_type_name<U>());
#endif
  static constexpr std::string_view view{data.data(), clean_len};
};

constexpr std::size_t skip_operator_token(std::string_view full, std::size_t i,
                                          std::size_t depth) noexcept {
  i += 8;  // past "operator"
  while (i < full.size() && full[i] == ' ') {
    ++i;
  }
  if (i >= full.size()) {
    return full.size() - 1;
  }
  const std::string_view rest = full.substr(i);
  if (rest.starts_with("<<=") || rest.starts_with(">>=") ||
      rest.starts_with("<=>")) {
    return i + 2;
  }
  if (rest.starts_with("<<") || rest.starts_with("<=") ||
      rest.starts_with(">=") || rest.starts_with("->*") ||
      rest.starts_with("->") || rest.starts_with("()") ||
      rest.starts_with("[]")) {
    return i + 1;
  }
  if (full[i] == '>') {
    std::size_t gt_run = 0;
    while (i + gt_run < full.size() && full[i + gt_run] == '>') {
      ++gt_run;
    }
    if (gt_run >= 2) {
      if (i + gt_run < full.size() &&
          (full[i + gt_run] != ' ' ||
           (i + gt_run + 1 < full.size() && full[i + gt_run + 1] == '>'))) {
        return i + 1;  // Closing '>' is after ',', ')', or space + '>'.
      }
      if (gt_run > depth) {
        const std::size_t op_gts = (gt_run - depth >= 2) ? 2 : 1;
        return i + op_gts - 1;
      }
    }
    return i;
  }
  if (full[i] == '<') {
    return i;
  }
  return i - 1;
}

constexpr std::string_view extract_short_name(std::string_view full) noexcept {
  std::size_t depth = 0;
  std::size_t last_sep = 0;
  bool has_top_level_compound = false;

  for (std::size_t i = 0; i < full.size(); ++i) {
    const char c = full[i];
    if (c == '`') {
      i = skip_backtick_quoted(full, i);
      continue;
    }
    if (c == '"') {
      i = skip_quoted_literal(full, i, '"');
      continue;
    }
    if (c == '\'' &&
        (i == 0 || (!is_hex_digit_char(full[i - 1]) && full[i - 1] != '\''))) {
      i = skip_quoted_literal(full, i, '\'');
      continue;
    }

    if (depth > 0 && c == 'o' && full.substr(i).starts_with("operator") &&
        (i == 0 || !is_type_ident_char(full[i - 1])) &&
        (i + 8 < full.size() && !is_type_ident_char(full[i + 8]))) {
      i = skip_operator_token(full, i, depth);
      continue;
    }

    if (c == '<' || c == '(' || c == '{') {
      ++depth;
    }
    else if ((c == '>' || c == ')' || c == '}') && depth > 0) {
      --depth;
    }
    else if (depth == 0) {
      if (c == ':' && i + 1 < full.size() && full[i + 1] == ':') {
        if (i + 2 < full.size() && full[i + 2] == '*') {
          has_top_level_compound = true;
        }
        last_sep = i + 2;
        ++i;
      }
      else if (c == ' ' || c == '*' || c == '&' || c == '[') {
        has_top_level_compound = true;
      }
    }
  }
  return has_top_level_compound ? full : full.substr(last_sep);
}

}  // namespace detail

template <typename T>
[[nodiscard]] consteval std::string_view type_name() noexcept {
  return detail::type_name_storage<std::remove_cvref_t<T>>::view;
}

template <typename T>
[[nodiscard]] consteval std::string_view short_type_name() noexcept {
  return detail::extract_short_name(type_name<T>());
}

}  // namespace refl
