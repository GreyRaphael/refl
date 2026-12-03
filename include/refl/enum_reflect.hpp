#pragma once

#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <string_view>
#include <type_traits>
#include <utility>

#include "refl/config.hpp"
#include "refl/static_map.hpp"

#if REFL_HAS_CXX26_REFLECTION
#  include <meta>
#endif

// Note: Casting out-of-range values to an unscoped enum without a fixed
// underlying type is UB/ill-formed in constant expressions (and a hard error in
// Clang 20+); give unscoped enums a fixed underlying type (e.g. `enum E : int`)
// or specialize `enum_config<E>` when targeting Clang 20+ / strict conformance.
#if REFL_COMPILER_CLANG && defined(__has_warning)
#  if __has_warning("-Wenum-constexpr-conversion")
#    define REFL_HAS_ENUM_CONSTEXPR_WARNING 1
#  endif
#endif

#if defined(REFL_HAS_ENUM_CONSTEXPR_WARNING)
#  pragma clang diagnostic push
#  pragma clang diagnostic ignored "-Wenum-constexpr-conversion"
#endif

#if REFL_COMPILER_GCC
#  pragma GCC diagnostic push
#  pragma GCC diagnostic ignored "-Wconversion"
#endif

namespace refl {

// Optional user customization for sparse enums or custom enum names:
//   template <> struct refl::enum_config<MyEnum> {
//     static constexpr std::array values = { MyEnum::A, MyEnum::B };
//     // OR (supports refl::enum_entry<MyEnum> or std::pair):
//     // static constexpr std::array entries = {
//     //   refl::enum_entry<MyEnum>{MyEnum::A, "alpha"},
//     //   refl::enum_entry<MyEnum>{MyEnum::B, "beta"}
//     // };
//   };
template <typename E>
struct enum_config;

// Configurable probing bounds for automatic C++20 enum reflection.
template <typename E>
struct enum_range {
  static constexpr int min =
      std::is_signed_v<std::underlying_type_t<E>> ? -16 : 0;
  static constexpr int max = 64;
};

template <typename E>
struct enum_entry {
  E value{};
  std::string_view name{};
  constexpr bool operator==(const enum_entry&) const noexcept = default;
};

namespace detail {

template <typename E>
concept has_enum_entries = requires { enum_config<E>::entries; };

template <typename E>
concept has_enum_values = requires { enum_config<E>::values; };

template <typename Entry>
constexpr auto enum_entry_value(const Entry& e) noexcept {
  if constexpr (requires { e.value; }) {
    return e.value;
  }
  else {
    return e.first;
  }
}

template <typename Entry>
constexpr std::string_view enum_entry_name(const Entry& e) noexcept {
  if constexpr (requires { e.name; }) {
    return e.name;
  }
  else {
    return e.second;
  }
}

inline constexpr std::size_t max_auto_enum_scan_span = 4096;
inline constexpr std::size_t enum_probe_chunk_size = 64;
inline constexpr std::size_t max_enum_probe_chunks =
    (max_auto_enum_scan_span + enum_probe_chunk_size - 1) /
    enum_probe_chunk_size;

template <auto V>
consteval std::string_view raw_enum_sig() noexcept {
#if REFL_COMPILER_MSVC
  return std::string_view{__FUNCSIG__, sizeof(__FUNCSIG__) - 1};
#else
  return std::string_view{__PRETTY_FUNCTION__, sizeof(__PRETTY_FUNCTION__) - 1};
#endif
}

struct enum_sig_slice {
  std::size_t prefix{};
  std::size_t suffix{};
  bool valid{};
};

consteval enum_sig_slice compute_enum_sig_slice() noexcept {
  const std::string_view sample = raw_enum_sig<5>();
  const std::size_t pos = sample.find('5');
  if (pos == std::string_view::npos) {
    return {0, 0, false};
  }
  return {pos, sample.size() - pos - 1, true};
}

inline constexpr enum_sig_slice enum_sig_bounds = compute_enum_sig_slice();

constexpr bool is_enum_ident_start(char c) noexcept {
  return c == '_' || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

constexpr bool is_enum_ident_char(char c) noexcept {
  return is_enum_ident_start(c) || (c >= '0' && c <= '9');
}

template <typename E, E V>
consteval std::pair<bool, std::string_view> try_enum_name() noexcept {
  if constexpr (!enum_sig_bounds.valid) {
    ::refl::detail::consteval_fail(
        "failed to compute enum signature slice from raw_enum_sig<5>()");
    return {false, {}};
  }
  constexpr std::string_view raw = raw_enum_sig<V>();
  if constexpr (raw.size() < enum_sig_bounds.prefix + enum_sig_bounds.suffix) {
    return {false, {}};
  }
  constexpr std::string_view body = raw.substr(
      enum_sig_bounds.prefix,
      raw.size() - enum_sig_bounds.prefix - enum_sig_bounds.suffix);
  const std::size_t n = body.size();
  if (n == 0) {
    return {false, {}};
  }
  // Extract the trailing identifier after the final `::` (or the whole body
  // for unscoped global enumerators) while tolerating `(` / `)` / `<` / `>` in
  // anonymous namespaces, function-local scopes, and template parameters.
  std::size_t i = n;
  while (i > 0) {
    const char c = body[i - 1];
    if (is_enum_ident_char(c)) {
      --i;
      continue;
    }
    if (c == ':' && i >= 2 && body[i - 2] == ':') {
      break;
    }
    return {false, {}};
  }
  const std::string_view tail = body.substr(i);
  if (tail.empty() || !is_enum_ident_start(tail[0])) {
    return {false, {}};
  }
  if (tail == "true" || tail == "false") {
    return {false, {}};
  }
  return {true, tail};
}

template <typename E, E V>
struct enum_nttp_probe {};

template <typename E, auto V>
concept valid_enum_nttp = requires {
  typename enum_nttp_probe<E, static_cast<E>(V)>;
};

template <typename E, typename ValT, ValT V>
consteval std::pair<bool, std::string_view> try_enum_name_val() noexcept {
  if constexpr (valid_enum_nttp<E, V>) {
    return try_enum_name<E, static_cast<E>(V)>();
  }
  else {
    return {false, {}};
  }
}

template <typename E, typename ValT, ValT Base, std::size_t... Is>
consteval auto probe_range_chunk_batch(std::index_sequence<Is...>) noexcept {
  return std::array<std::pair<bool, std::string_view>, sizeof...(Is)>{
      try_enum_name_val<
          E, ValT,
          static_cast<ValT>(static_cast<std::uint64_t>(Base) +
                            static_cast<std::uint64_t>(Is))>()...};
}

template <typename E, std::size_t Offset, std::size_t... Is>
consteval auto probe_config_values_batch(std::index_sequence<Is...>) noexcept {
  constexpr auto& vals = enum_config<E>::values;
  return std::array<std::pair<bool, std::string_view>, sizeof...(Is)>{
      try_enum_name<E, vals[Offset + Is]>()...};
}

template <typename T>
consteval auto normalize_range_bound(T v) noexcept {
  if constexpr (std::is_enum_v<T>) {
    return normalize_range_bound(static_cast<std::underlying_type_t<T>>(v));
  }
  else if constexpr (std::same_as<T, bool>) {
    return static_cast<int>(v);
  }
  else if constexpr (std::same_as<T, char> || std::same_as<T, wchar_t> ||
                     std::same_as<T, char8_t> || std::same_as<T, char16_t> ||
                     std::same_as<T, char32_t>) {
    using widened_t = std::conditional_t<std::is_signed_v<T>, std::int64_t,
                                         std::uint64_t>;
    return static_cast<widened_t>(v);
  }
  else {
    return v;
  }
}

struct enum_scan_bounds {
  bool is_signed{};
  bool has_range{};
  std::int64_t min_s{};
  std::int64_t max_s{};
  std::uint64_t min_u{};
  std::uint64_t max_u{};
  std::size_t span{};
};

template <typename E>
consteval enum_scan_bounds compute_enum_scan_bounds() noexcept {
  using U = std::underlying_type_t<E>;
  constexpr auto min_int = normalize_range_bound(enum_range<E>::min);
  constexpr auto max_int = normalize_range_bound(enum_range<E>::max);
  static_assert(!std::cmp_less(max_int, min_int),
                "enum_range<E>::max must be >= min");

  enum_scan_bounds res{};
  if constexpr (std::same_as<U, bool>) {
    res.is_signed = false;
    if (std::cmp_greater(min_int, std::uint64_t{1}) ||
        std::cmp_less(max_int, std::uint64_t{0})) {
      res.has_range = false;
      return res;
    }
    res.min_u = std::cmp_less(min_int, std::uint64_t{0})
                    ? std::uint64_t{0}
                    : static_cast<std::uint64_t>(min_int);
    res.max_u = std::cmp_greater(max_int, std::uint64_t{1})
                    ? std::uint64_t{1}
                    : static_cast<std::uint64_t>(max_int);
    res.has_range = res.max_u >= res.min_u;
    if (res.has_range) {
      res.span = static_cast<std::size_t>(res.max_u - res.min_u + 1ULL);
    }
    return res;
  }
  else if constexpr (std::is_signed_v<U>) {
    res.is_signed = true;
    constexpr std::int64_t u_min =
        static_cast<std::int64_t>(std::numeric_limits<U>::min());
    constexpr std::int64_t u_max =
        static_cast<std::int64_t>(std::numeric_limits<U>::max());
    if (std::cmp_greater(min_int, u_max) || std::cmp_less(max_int, u_min)) {
      res.has_range = false;
      return res;
    }
    res.min_s = std::cmp_less(min_int, u_min)
                    ? u_min
                    : static_cast<std::int64_t>(min_int);
    res.max_s = std::cmp_greater(max_int, u_max)
                    ? u_max
                    : static_cast<std::int64_t>(max_int);
    res.has_range = res.max_s >= res.min_s;
    if (res.has_range) {
      const std::uint64_t diff =
          static_cast<std::uint64_t>(res.max_s) -
          static_cast<std::uint64_t>(res.min_s);
      if (diff >= max_auto_enum_scan_span) {
        ::refl::detail::consteval_fail(
            "enum_range span exceeds max_auto_enum_scan_span; specialize "
            "enum_config<E> instead");
        res.has_range = false;
        return res;
      }
      res.span = static_cast<std::size_t>(diff + 1ULL);
    }
    return res;
  }
  else {
    res.is_signed = false;
    constexpr std::uint64_t u_max =
        static_cast<std::uint64_t>(std::numeric_limits<U>::max());
    if (std::cmp_greater(min_int, u_max) ||
        std::cmp_less(max_int, std::uint64_t{0})) {
      res.has_range = false;
      return res;
    }
    res.min_u = std::cmp_less(min_int, std::uint64_t{0})
                    ? std::uint64_t{0}
                    : static_cast<std::uint64_t>(min_int);
    res.max_u = std::cmp_greater(max_int, u_max)
                    ? u_max
                    : static_cast<std::uint64_t>(max_int);
    res.has_range = res.max_u >= res.min_u;
    if (res.has_range) {
      const std::uint64_t diff = res.max_u - res.min_u;
      if (diff >= max_auto_enum_scan_span) {
        ::refl::detail::consteval_fail(
            "enum_range span exceeds max_auto_enum_scan_span; specialize "
            "enum_config<E> instead");
        res.has_range = false;
        return res;
      }
      res.span = static_cast<std::size_t>(diff + 1ULL);
    }
    return res;
  }
}

struct enum_scan_plan {
  std::size_t count{};
  std::size_t total_packed_bytes{};
  std::array<std::uint64_t, max_enum_probe_chunks> valid_masks{};
};

template <typename E, typename ValT, ValT MinV, std::size_t Offset,
          std::size_t Remaining>
consteval void summarize_range_chunks(enum_scan_plan& plan,
                                      std::size_t chunk_idx) noexcept {
  if constexpr (Remaining == 0) {
    return;
  }
  else {
    constexpr std::size_t chunk_len =
        Remaining < enum_probe_chunk_size ? Remaining : enum_probe_chunk_size;
    constexpr ValT base = static_cast<ValT>(
        static_cast<std::uint64_t>(MinV) + static_cast<std::uint64_t>(Offset));
    constexpr auto batch =
        probe_range_chunk_batch<E, ValT, base>(std::make_index_sequence<chunk_len>{});
    std::uint64_t mask = 0;
    for (std::size_t i = 0; i < chunk_len; ++i) {
      if (batch[i].first) {
        mask |= (std::uint64_t{1} << i);
        ++plan.count;
        plan.total_packed_bytes += batch[i].second.size() + 1;
      }
    }
    plan.valid_masks[chunk_idx] = mask;
    if constexpr (Remaining > chunk_len) {
      summarize_range_chunks<E, ValT, MinV, Offset + chunk_len,
                             Remaining - chunk_len>(plan, chunk_idx + 1);
    }
  }
}

template <typename E, typename ValT, ValT MinV, std::size_t Offset,
          std::size_t Remaining, std::size_t PackedBytes>
consteval void fill_packed_names_from_range(
    const enum_scan_plan& plan,
    std::size_t chunk_idx,
    std::array<char, PackedBytes>& names,
    std::size_t& byte_pos) noexcept {
  if constexpr (Remaining == 0) {
    return;
  }
  else {
    constexpr std::size_t chunk_len =
        Remaining < enum_probe_chunk_size ? Remaining : enum_probe_chunk_size;
    const std::uint64_t mask = plan.valid_masks[chunk_idx];
    if (mask != 0) {
      constexpr ValT base = static_cast<ValT>(
          static_cast<std::uint64_t>(MinV) + static_cast<std::uint64_t>(Offset));
      constexpr auto batch = probe_range_chunk_batch<E, ValT, base>(
          std::make_index_sequence<chunk_len>{});
      for (std::size_t i = 0; i < chunk_len; ++i) {
        if ((mask & (std::uint64_t{1} << i)) != 0) {
          const auto sv = batch[i].second;
          for (std::size_t c = 0; c < sv.size(); ++c) {
            names[byte_pos + c] = sv[c];
          }
          names[byte_pos + sv.size()] = '\0';
          byte_pos += sv.size() + 1;
        }
      }
    }
    if constexpr (Remaining > chunk_len) {
      fill_packed_names_from_range<E, ValT, MinV, Offset + chunk_len,
                                   Remaining - chunk_len>(
          plan, chunk_idx + 1, names, byte_pos);
    }
  }
}

template <typename E, std::size_t Offset, std::size_t Remaining>
consteval void summarize_config_values_chunks(enum_scan_plan& plan) noexcept {
  if constexpr (Remaining == 0) {
    return;
  }
  else {
    constexpr std::size_t chunk_len =
        Remaining < enum_probe_chunk_size ? Remaining : enum_probe_chunk_size;
    constexpr auto batch = probe_config_values_batch<E, Offset>(
        std::make_index_sequence<chunk_len>{});
    for (std::size_t i = 0; i < chunk_len; ++i) {
      if (!batch[i].first) {
        ::refl::detail::consteval_fail(
            "enum_config<E>::values contains a value without a valid enumerator name");
        return;
      }
      ++plan.count;
      plan.total_packed_bytes += batch[i].second.size() + 1;
    }
    if constexpr (Remaining > chunk_len) {
      summarize_config_values_chunks<E, Offset + chunk_len,
                                     Remaining - chunk_len>(plan);
    }
  }
}

template <typename E, std::size_t Offset, std::size_t Remaining,
          std::size_t PackedBytes>
consteval void fill_packed_names_from_values(
    std::array<char, PackedBytes>& names,
    std::size_t& byte_pos) noexcept {
  if constexpr (Remaining == 0) {
    return;
  }
  else {
    constexpr std::size_t chunk_len =
        Remaining < enum_probe_chunk_size ? Remaining : enum_probe_chunk_size;
    constexpr auto batch = probe_config_values_batch<E, Offset>(
        std::make_index_sequence<chunk_len>{});
    for (std::size_t i = 0; i < chunk_len; ++i) {
      const auto sv = batch[i].second;
      for (std::size_t c = 0; c < sv.size(); ++c) {
        names[byte_pos + c] = sv[c];
      }
      names[byte_pos + sv.size()] = '\0';
      byte_pos += sv.size() + 1;
    }
    if constexpr (Remaining > chunk_len) {
      fill_packed_names_from_values<E, Offset + chunk_len,
                                    Remaining - chunk_len>(names, byte_pos);
    }
  }
}

template <typename E>
consteval enum_scan_plan compute_enum_scan_plan() noexcept {
  enum_scan_plan plan{};
  if constexpr (has_enum_entries<E>) {
    constexpr auto& src = enum_config<E>::entries;
    constexpr std::size_t n = std::size(src);
    plan.count = n;
    for (std::size_t i = 0; i < n; ++i) {
      plan.total_packed_bytes += enum_entry_name(src[i]).size();
    }
    return plan;
  }
  else if constexpr (has_enum_values<E>) {
    constexpr std::size_t n = std::size(enum_config<E>::values);
    summarize_config_values_chunks<E, 0, n>(plan);
    return plan;
  }
#if REFL_HAS_CXX26_REFLECTION
  else {
    static constexpr auto enums =
        std::define_static_array(std::meta::enumerators_of(^^E));
    plan.count = enums.size();
    for (std::size_t i = 0; i < enums.size(); ++i) {
      plan.total_packed_bytes += std::meta::identifier_of(enums[i]).size();
    }
    return plan;
  }
#else
  else {
    constexpr enum_scan_bounds bounds = compute_enum_scan_bounds<E>();
    if constexpr (!bounds.has_range) {
      return plan;
    }
    else if constexpr (bounds.is_signed) {
      summarize_range_chunks<E, std::int64_t, bounds.min_s, 0, bounds.span>(
          plan, 0);
      return plan;
    }
    else {
      summarize_range_chunks<E, std::uint64_t, bounds.min_u, 0, bounds.span>(
          plan, 0);
      return plan;
    }
  }
#endif
}

template <typename E>
struct enum_reflection_cache {
  static constexpr enum_scan_plan plan = compute_enum_scan_plan<E>();
  static constexpr std::size_t count = plan.count;

  static consteval auto build_packed_names() noexcept {
    std::array<char, plan.total_packed_bytes> names{};
    if constexpr (count == 0) {
      return names;
    }
    else if constexpr (has_enum_entries<E>) {
      constexpr auto& src = enum_config<E>::entries;
      std::size_t byte_pos = 0;
      for (std::size_t i = 0; i < count; ++i) {
        const auto sv = enum_entry_name(src[i]);
        for (std::size_t c = 0; c < sv.size(); ++c) {
          names[byte_pos + c] = sv[c];
        }
        byte_pos += sv.size();
      }
      return names;
    }
    else if constexpr (has_enum_values<E>) {
      constexpr std::size_t n = std::size(enum_config<E>::values);
      std::size_t byte_pos = 0;
      fill_packed_names_from_values<E, 0, n>(names, byte_pos);
      return names;
    }
#if REFL_HAS_CXX26_REFLECTION
    else {
      static constexpr auto enums =
          std::define_static_array(std::meta::enumerators_of(^^E));
      std::size_t byte_pos = 0;
      for (std::size_t i = 0; i < enums.size(); ++i) {
        const auto sv = std::meta::identifier_of(enums[i]);
        for (std::size_t c = 0; c < sv.size(); ++c) {
          names[byte_pos + c] = sv[c];
        }
        byte_pos += sv.size();
      }
      return names;
    }
#else
    else {
      constexpr enum_scan_bounds bounds = compute_enum_scan_bounds<E>();
      if constexpr (bounds.has_range) {
        std::size_t byte_pos = 0;
        if constexpr (bounds.is_signed) {
          fill_packed_names_from_range<E, std::int64_t, bounds.min_s, 0,
                                       bounds.span>(plan, 0, names, byte_pos);
        }
        else {
          fill_packed_names_from_range<E, std::uint64_t, bounds.min_u, 0,
                                       bounds.span>(plan, 0, names, byte_pos);
        }
      }
      return names;
    }
#endif
  }

  static constexpr auto packed_names = build_packed_names();

  static consteval auto make_entries() noexcept {
    std::array<enum_entry<E>, count> arr{};
    if constexpr (count == 0) {
      return arr;
    }
    else if constexpr (has_enum_entries<E>) {
      constexpr auto& src = enum_config<E>::entries;
      std::size_t byte_pos = 0;
      for (std::size_t i = 0; i < count; ++i) {
        const auto sv = enum_entry_name(src[i]);
        const std::size_t len = sv.size();
        arr[i] = enum_entry<E>{
            enum_entry_value(src[i]),
            std::string_view(packed_names.data() + byte_pos, len)};
        byte_pos += len;
      }
      return arr;
    }
    else if constexpr (has_enum_values<E>) {
      constexpr auto& vals = enum_config<E>::values;
      std::size_t byte_pos = 0;
      for (std::size_t i = 0; i < count; ++i) {
        std::size_t len = 0;
        while (packed_names[byte_pos + len] != '\0') {
          ++len;
        }
        arr[i] = enum_entry<E>{
            vals[i],
            std::string_view(packed_names.data() + byte_pos, len)};
        byte_pos += len + 1;
      }
      return arr;
    }
#if REFL_HAS_CXX26_REFLECTION
    else {
      static constexpr auto enums =
          std::define_static_array(std::meta::enumerators_of(^^E));
      std::size_t byte_pos = 0;
      for (std::size_t i = 0; i < count; ++i) {
        const std::size_t len = std::meta::identifier_of(enums[i]).size();
        arr[i] = enum_entry<E>{
            std::meta::extract<E>(enums[i]),
            std::string_view(packed_names.data() + byte_pos, len)};
        byte_pos += len;
      }
      return arr;
    }
#else
    else {
      constexpr enum_scan_bounds bounds = compute_enum_scan_bounds<E>();
      constexpr std::size_t num_chunks =
          (bounds.span + enum_probe_chunk_size - 1) / enum_probe_chunk_size;
      std::size_t out_idx = 0;
      std::size_t byte_pos = 0;
      for (std::size_t chunk = 0; chunk < num_chunks; ++chunk) {
        const std::uint64_t mask = plan.valid_masks[chunk];
        if (mask == 0) {
          continue;
        }
        const std::size_t remaining = bounds.span - chunk * enum_probe_chunk_size;
        const std::size_t chunk_len =
            remaining < enum_probe_chunk_size ? remaining : enum_probe_chunk_size;
        for (std::size_t i = 0; i < chunk_len; ++i) {
          if ((mask & (std::uint64_t{1} << i)) == 0) {
            continue;
          }
          const std::uint64_t offset =
              static_cast<std::uint64_t>(chunk * enum_probe_chunk_size + i);
          E val{};
          if constexpr (bounds.is_signed) {
            val = static_cast<E>(static_cast<std::int64_t>(
                static_cast<std::uint64_t>(bounds.min_s) + offset));
          }
          else {
            val = static_cast<E>(bounds.min_u + offset);
          }
          std::size_t len = 0;
          while (packed_names[byte_pos + len] != '\0') {
            ++len;
          }
          arr[out_idx++] = enum_entry<E>{
              val, std::string_view(packed_names.data() + byte_pos, len)};
          byte_pos += len + 1;
        }
      }
      return arr;
    }
#endif
  }

  static constexpr auto entries = make_entries();

  using underlying_t = std::underlying_type_t<E>;

  static consteval bool are_values_strictly_increasing() noexcept {
    for (std::size_t i = 1; i < count; ++i) {
      if (!(static_cast<underlying_t>(entries[i].value) >
            static_cast<underlying_t>(entries[i - 1].value))) {
        return false;
      }
    }
    return true;
  }

  static consteval std::size_t count_unique_values() noexcept {
    if constexpr (count <= 1) {
      return count;
    }
    else if (are_values_strictly_increasing()) {
      return count;
    }
    else {
      struct val_idx {
        underlying_t val;
        std::size_t idx;
      };
      std::array<val_idx, count> sorted{};
      for (std::size_t i = 0; i < count; ++i) {
        sorted[i] = {static_cast<underlying_t>(entries[i].value), i};
      }
      std::sort(sorted.begin(), sorted.end(),
                [](const val_idx& a, const val_idx& b) {
                  return a.val < b.val || (a.val == b.val && a.idx < b.idx);
                });
      std::size_t unique = 1;
      for (std::size_t i = 1; i < count; ++i) {
        if (sorted[i].val != sorted[i - 1].val) {
          ++unique;
        }
      }
      return unique;
    }
  }

  static constexpr std::size_t unique_value_count = count_unique_values();

  static consteval auto make_int_entries() noexcept {
    std::array<int_map_entry<E>, unique_value_count> res{};
    if constexpr (unique_value_count == 0) {
      return res;
    }
    else if (are_values_strictly_increasing()) {
      for (std::size_t i = 0; i < count; ++i) {
        res[i] = int_map_entry<E>{entries[i].value, i};
      }
      return res;
    }
    else {
      // Preserve the first/primary enumerator index for each distinct value so
      // aliases (e.g. Ok = 0, Success = 0) never trigger duplicate-key errors.
      struct val_idx {
        underlying_t val;
        std::size_t idx;
      };
      std::array<val_idx, count> sorted{};
      for (std::size_t i = 0; i < count; ++i) {
        sorted[i] = {static_cast<underlying_t>(entries[i].value), i};
      }
      std::sort(sorted.begin(), sorted.end(),
                [](const val_idx& a, const val_idx& b) {
                  return a.val < b.val || (a.val == b.val && a.idx < b.idx);
                });
      std::size_t out = 0;
      res[out++] = int_map_entry<E>{static_cast<E>(sorted[0].val), sorted[0].idx};
      for (std::size_t i = 1; i < count; ++i) {
        if (sorted[i].val != sorted[i - 1].val) {
          res[out++] =
              int_map_entry<E>{static_cast<E>(sorted[i].val), sorted[i].idx};
        }
      }
      return res;
    }
  }

  static consteval auto make_str_entries() noexcept {
    std::array<string_map_entry, count> res{};
    for (std::size_t i = 0; i < count; ++i) {
      res[i] = string_map_entry{entries[i].name, i};
    }
    return res;
  }

  static constexpr auto int_entries = make_int_entries();
  static constexpr auto value_to_index = make_static_int_map<int_entries>();
  static constexpr static_string_map<count> name_to_index{make_str_entries()};
};

template <typename Fn>
struct enum_fn_return_type {
  using type = void;
};

template <typename R, typename... Args>
struct enum_fn_return_type<R (*)(Args...)> {
  using type = R;
};

template <typename R, typename... Args>
struct enum_fn_return_type<R (*)(Args...) noexcept> {
  using type = R;
};

template <typename R, typename C, typename... Args>
struct enum_fn_return_type<R (C::*)(Args...)> {
  using type = R;
};

template <typename R, typename C, typename... Args>
struct enum_fn_return_type<R (C::*)(Args...) const> {
  using type = R;
};

template <typename R, typename C, typename... Args>
struct enum_fn_return_type<R (C::*)(Args...) noexcept> {
  using type = R;
};

template <typename R, typename C, typename... Args>
struct enum_fn_return_type<R (C::*)(Args...) const noexcept> {
  using type = R;
};

template <typename R, typename C, typename... Args>
struct enum_fn_return_type<R (C::*)(Args...)&> {
  using type = R;
};

template <typename R, typename C, typename... Args>
struct enum_fn_return_type<R (C::*)(Args...) const&> {
  using type = R;
};

template <typename R, typename C, typename... Args>
struct enum_fn_return_type<R (C::*)(Args...) & noexcept> {
  using type = R;
};

template <typename R, typename C, typename... Args>
struct enum_fn_return_type<R (C::*)(Args...) const & noexcept> {
  using type = R;
};

template <typename R, typename C, typename... Args>
struct enum_fn_return_type<R (C::*)(Args...)&&> {
  using type = R;
};

template <typename R, typename C, typename... Args>
struct enum_fn_return_type<R (C::*)(Args...) const&&> {
  using type = R;
};

template <typename R, typename C, typename... Args>
struct enum_fn_return_type<R (C::*)(Args...) && noexcept> {
  using type = R;
};

template <typename R, typename C, typename... Args>
struct enum_fn_return_type<R (C::*)(Args...) const && noexcept> {
  using type = R;
};

// Inspect return type of non-template callables without instantiating generic
// visitor bodies on empty enums (count == 0).
template <typename Visitor>
consteval auto non_template_enum_return_identity() noexcept {
  using V = std::remove_cvref_t<Visitor>;
  if constexpr (std::is_pointer_v<V> &&
                std::is_function_v<std::remove_pointer_t<V>>) {
    return std::type_identity<typename enum_fn_return_type<V>::type>{};
  }
  else if constexpr (std::is_function_v<V>) {
    return std::type_identity<typename enum_fn_return_type<V*>::type>{};
  }
  else if constexpr (requires { &V::operator(); }) {
    return std::type_identity<
        typename enum_fn_return_type<decltype(&V::operator())>::type>{};
  }
  else {
    return std::type_identity<void>{};
  }
}

template <typename DefaultRet, typename Visitor>
using enum_empty_return_t = std::conditional_t<
    !std::is_void_v<DefaultRet>, DefaultRet,
    typename decltype(non_template_enum_return_identity<Visitor>())::type>;

template <typename E, typename Visitor>
constexpr decltype(auto) invoke_enum_visitor(Visitor& visitor,
                                             const enum_entry<E>& entry,
                                             std::size_t index) {
  if constexpr (std::is_invocable_v<Visitor&, E, std::string_view, std::size_t>) {
    return visitor(entry.value, entry.name, index);
  }
  else if constexpr (std::is_invocable_v<Visitor&, E, std::string_view>) {
    return visitor(entry.value, entry.name);
  }
  else if constexpr (std::is_invocable_v<Visitor&, const enum_entry<E>&>) {
    return visitor(entry);
  }
  else if constexpr (std::is_invocable_v<Visitor&, E>) {
    return visitor(entry.value);
  }
  else {
    static_assert(sizeof(Visitor) == 0,
                  "enum visitor must accept (E, string_view, size_t), "
                  "(E, string_view), (enum_entry<E>), or (E)");
  }
}

}  // namespace detail

template <typename E>
  requires std::is_enum_v<std::remove_cvref_t<E>>
[[nodiscard]] constexpr std::optional<std::string_view> enum_to_name(
    E value) noexcept {
  using Enum = std::remove_cvref_t<E>;
  using cache = detail::enum_reflection_cache<Enum>;
  if constexpr (cache::count == 0) {
    (void)value;
    return std::nullopt;
  }
  else {
    auto idx = cache::value_to_index.find(value);
    if (!idx) {
      return std::nullopt;
    }
    return cache::entries[*idx].name;
  }
}

template <typename E>
  requires std::is_enum_v<std::remove_cvref_t<E>>
[[nodiscard]] constexpr std::optional<std::remove_cvref_t<E>> name_to_enum(
    std::string_view name) noexcept {
  using Enum = std::remove_cvref_t<E>;
  using cache = detail::enum_reflection_cache<Enum>;
  if constexpr (cache::count == 0) {
    (void)name;
    return std::nullopt;
  }
  else {
    auto idx = cache::name_to_index.find(name);
    if (!idx) {
      return std::nullopt;
    }
    return cache::entries[*idx].value;
  }
}

template <typename E>
  requires std::is_enum_v<std::remove_cvref_t<E>>
[[nodiscard]] consteval std::size_t enum_count() noexcept {
  return detail::enum_reflection_cache<std::remove_cvref_t<E>>::count;
}

template <typename E>
  requires std::is_enum_v<std::remove_cvref_t<E>>
[[nodiscard]] constexpr const auto& enum_entries() noexcept {
  return detail::enum_reflection_cache<std::remove_cvref_t<E>>::entries;
}

template <typename E>
  requires std::is_enum_v<std::remove_cvref_t<E>>
[[nodiscard]] consteval auto enum_values() noexcept {
  using Enum = std::remove_cvref_t<E>;
  constexpr auto& entries = detail::enum_reflection_cache<Enum>::entries;
  std::array<Enum, entries.size()> res{};
  for (std::size_t i = 0; i < entries.size(); ++i) {
    res[i] = entries[i].value;
  }
  return res;
}

template <typename E>
  requires std::is_enum_v<std::remove_cvref_t<E>>
[[nodiscard]] consteval auto enum_names() noexcept {
  using Enum = std::remove_cvref_t<E>;
  constexpr auto& entries = detail::enum_reflection_cache<Enum>::entries;
  std::array<std::string_view, entries.size()> res{};
  for (std::size_t i = 0; i < entries.size(); ++i) {
    res[i] = entries[i].name;
  }
  return res;
}

template <typename E, typename DefaultRet = void, typename Visitor>
  requires std::is_enum_v<std::remove_cvref_t<E>>
constexpr decltype(auto) for_each_enum(Visitor&& visitor) {
  using Enum = std::remove_cvref_t<E>;
  using cache = detail::enum_reflection_cache<Enum>;
  if constexpr (cache::count == 0) {
    (void)visitor;
    using ret_t = detail::enum_empty_return_t<DefaultRet, Visitor>;
    if constexpr (std::same_as<std::remove_cvref_t<ret_t>, bool>) {
      return true;
    }
    else {
      return;
    }
  }
  else {
    using ret_t = decltype(detail::invoke_enum_visitor<Enum>(
        visitor, cache::entries[0], std::size_t{0}));
    if constexpr (std::same_as<std::remove_cvref_t<ret_t>, bool>) {
      for (std::size_t i = 0; i < cache::count; ++i) {
        if (!detail::invoke_enum_visitor<Enum>(visitor, cache::entries[i], i)) {
          return false;
        }
      }
      return true;
    }
    else {
      for (std::size_t i = 0; i < cache::count; ++i) {
        (void)detail::invoke_enum_visitor<Enum>(visitor, cache::entries[i], i);
      }
    }
  }
}

}  // namespace refl

#if REFL_COMPILER_GCC
#  pragma GCC diagnostic pop
#endif

#if defined(REFL_HAS_ENUM_CONSTEXPR_WARNING)
#  pragma clang diagnostic pop
#  undef REFL_HAS_ENUM_CONSTEXPR_WARNING
#endif
