#pragma once

#include <array>
#include <concepts>
#include <cstddef>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>

#include "refl/config.hpp"
#include "refl/detail/bind_gen.hpp"
#include "refl/meta_config.hpp"

namespace refl::detail {

struct ubiq_any {
  template <typename T>
  operator T();
};

template <typename Derived>
struct ubiq_base_of {
  template <typename Base>
    requires(!std::same_as<std::remove_cvref_t<Base>, Derived> &&
             std::is_base_of_v<std::remove_cvref_t<Base>, Derived>)
  operator Base() const;
};

struct ubiq_nothing {};

// An aggregate has a base class iff its first initializer can be a base-class
// subobject: `{ubiq_base_of{}}` is accepted while an unrelated `ubiq_nothing`
// is not. Bases with unconstrained converting constructors accept both, and
// then neither probe can tell, so both lvalues are passed as `const&`.
template <typename T>
concept has_aggregate_base =
    std::is_aggregate_v<std::remove_cvref_t<T>> &&
    (requires {
      std::remove_cvref_t<T>{std::declval<const ubiq_nothing&>()};
    } != requires {
      std::remove_cvref_t<T>{
          std::declval<const ubiq_base_of<std::remove_cvref_t<T>>&>()};
    });

// Counts leading members that `{}` initializes one-to-one.
template <typename T, std::size_t Lo, std::size_t Hi>
consteval std::size_t bsearch_empty_brace_fields() noexcept {
  if constexpr (Lo >= Hi) {
    return Lo;
  }
  else {
    constexpr std::size_t Mid = Lo + (Hi - Lo + 1) / 2;
    if constexpr (empty_brace_probe<T, Mid>::ok) {
      return bsearch_empty_brace_fields<T, Mid, Hi>();
    }
    else {
      return bsearch_empty_brace_fields<T, Lo, Mid - 1>();
    }
  }
}

template <typename T>
consteval std::size_t aggregate_field_count() noexcept {
  using U = std::remove_cvref_t<T>;
  if constexpr (std::is_empty_v<U>) {
    return 0;
  }
  else {
    constexpr std::size_t k =
        bsearch_empty_brace_fields<U, 0, max_aggregate_fields + 1>();
    // Reject aggregates containing members that refuse `{}` initialization
    // (e.g. explicit default ctors or NSDMI non-default members) so users get
    // reflectable<T> == false and specialize refl::meta_config<T> cleanly.
    if constexpr (k <= max_aggregate_fields &&
                  empty_brace_probe<U, k>::template has_more<ubiq_any>) {
      return max_aggregate_fields + 1;
    }
    else {
      return k;
    }
  }
}

#if REFL_COMPILER_MSVC
// Keep wrapped member pointer at namespace scope for MSVC 17.8+ NTTP rules.
template <typename T, std::size_t I>
inline constexpr auto wrapped_member_ptr = member_ptr_box{
    std::get<I>(object_binder<const std::remove_cvref_t<T>,
                              aggregate_field_count<T>()>::
                    to_ptr_tuple(fake_union<std::remove_cvref_t<T>>::instance.value))};
#endif

template <auto Box>
consteval std::string_view extract_raw_member_name() noexcept {
#if REFL_COMPILER_MSVC
  return msvc_extract_ptr_name<Box>();
#elif REFL_COMPILER_CLANG
  constexpr std::string_view sig = __PRETTY_FUNCTION__;
  constexpr auto end = sig.rfind("}]");
  constexpr auto body = (end != std::string_view::npos)
                            ? sig.substr(0, end)
                            : sig.substr(0, sig.size() - 2);
  constexpr auto pos = body.find_last_of(":.");
  if constexpr (pos == std::string_view::npos) {
    ::refl::detail::consteval_fail("failed to locate Clang member separator");
    return {};
  }
  return trim_trailing_non_ident(body.substr(pos + 1));
#else
  constexpr std::string_view sig = __PRETTY_FUNCTION__;
  constexpr auto end = sig.rfind(")}");
  if constexpr (end == std::string_view::npos) {
    ::refl::detail::consteval_fail("failed to parse GCC member signature");
    return {};
  }
  constexpr auto body = sig.substr(0, end);
  constexpr auto pos = body.find_last_of(":.");
  if constexpr (pos == std::string_view::npos) {
    ::refl::detail::consteval_fail("failed to locate GCC member separator");
    return {};
  }
  return trim_trailing_non_ident(body.substr(pos + 1));
#endif
}

#if !REFL_COMPILER_MSVC
struct cxx20_member_name_extractor {
  template <auto Box>
  static consteval std::string_view name() noexcept {
    return extract_raw_member_name<Box>();
  }
};
#endif

template <typename T>
consteval auto extract_raw_field_names() noexcept {
  constexpr std::size_t N = aggregate_field_count<T>();
  if constexpr (N == 0) {
    return std::array<std::string_view, 0>{};
  }
#if REFL_COMPILER_MSVC
  else {
    return []<std::size_t... Is>(std::index_sequence<Is...>) consteval {
      return std::array<std::string_view, N>{
          extract_raw_member_name<wrapped_member_ptr<T, Is>>()...};
    }(std::make_index_sequence<N>{});
  }
#else
  else {
    return object_binder<const T, N>::template extract_names<
        fake_union<T>::instance, cxx20_member_name_extractor>();
  }
#endif
}

struct cxx20_name_metrics {
  std::size_t norm_total{1};
  std::size_t raw_total{1};
  bool all_same{true};
};

template <typename T, std::size_t Count>
consteval cxx20_name_metrics compute_cxx20_name_metrics() noexcept {
  if constexpr (Count == 0) {
    return {};
  }
  else {
    const auto raw = extract_raw_field_names<T>();
    cxx20_name_metrics m{};
    m.norm_total = 0;
    m.raw_total = 0;
    for (std::size_t i = 0; i < Count; ++i) {
      const std::string_view r = raw[i];
      const std::string_view n = normalize_member_name(r);
      if (n != r) {
        m.all_same = false;
      }
      m.norm_total += n.size() + 1;
      m.raw_total += r.size() + 1;
    }
    return m;
  }
}

struct empty_raw_name_storage {};

template <std::size_t N, std::size_t Cap>
consteval std::array<std::string_view, N> unpack_nul_names(
    const std::array<char, Cap>& buf) noexcept {
  std::array<std::string_view, N> out{};
  std::size_t pos = 0;
  for (std::size_t i = 0; i < N; ++i) {
    const std::size_t start = pos;
    while (pos < Cap && buf[pos] != '\0') {
      ++pos;
    }
    out[i] = std::string_view(buf.data() + start, pos - start);
    if (pos < Cap) {
      ++pos;
    }
  }
  return out;
}

template <std::size_t Target, std::size_t Cap>
consteval std::string_view nth_nul_name(
    const std::array<char, Cap>& buf) noexcept {
  std::size_t pos = 0;
  std::size_t idx = 0;
  while (idx < Target && pos < Cap) {
    while (pos < Cap && buf[pos] != '\0') {
      ++pos;
    }
    if (pos < Cap) {
      ++pos;
    }
    ++idx;
  }
  const std::size_t start = pos;
  while (pos < Cap && buf[pos] != '\0') {
    ++pos;
  }
  return std::string_view(buf.data() + start, pos - start);
}

#if defined(__has_builtin)
#  if __has_builtin(__type_pack_element)
#    define REFL_HAS_BUILTIN_TYPE_PACK_ELEMENT 1
#  endif
#endif

#if defined(REFL_HAS_BUILTIN_TYPE_PACK_ELEMENT)
template <std::size_t I, typename List>
struct pack_type_at;

template <std::size_t I, typename... Ts>
struct pack_type_at<I, field_type_list<Ts...>> {
  using type = __type_pack_element<I, Ts...>;
};
#else
template <std::size_t I, typename T>
struct indexed_type_box {
  using type = T;
};

template <typename Seq, typename... Ts>
struct type_lookup_table;

template <std::size_t... Is, typename... Ts>
struct type_lookup_table<std::index_sequence<Is...>, Ts...>
    : indexed_type_box<Is, Ts>... {};

template <std::size_t I, typename T>
constexpr indexed_type_box<I, T> select_indexed_type(
    indexed_type_box<I, T>) noexcept;

template <std::size_t I, typename List>
struct pack_type_at;

template <std::size_t I, typename... Ts>
struct pack_type_at<I, field_type_list<Ts...>> {
  using table_t =
      type_lookup_table<std::make_index_sequence<sizeof...(Ts)>, Ts...>;
  using type = typename decltype(select_indexed_type<I>(table_t{}))::type;
};
#endif

template <typename List>
struct field_type_list_to_tuple;

template <typename... Ts>
struct field_type_list_to_tuple<field_type_list<Ts...>> {
  using type = std::tuple<Ts...>;
};

// Note: C++20 cannot SFINAE-detect bitfields or anonymous union members without
// triggering a non-immediate error inside structured bindings ([temp.deduct]/8).
// Exclude such structs with `refl::is_reflect_excluded_v<T> = true` or
// customize them via `refl::meta_config<T>`.
template <typename T>
concept is_cxx20_aggregate =
    std::is_aggregate_v<std::remove_cvref_t<T>> &&
    std::is_default_constructible_v<std::remove_cvref_t<T>> &&
    !std::is_union_v<std::remove_cvref_t<T>> &&
    !std::is_array_v<std::remove_cvref_t<T>> &&
    !has_aggregate_base<std::remove_cvref_t<T>> &&
    (aggregate_field_count<std::remove_cvref_t<T>>() <= max_aggregate_fields);

template <typename T>
struct backend_cxx20 {
  using type = std::remove_cvref_t<T>;
  static constexpr std::size_t count = aggregate_field_count<type>();

 private:
  static constexpr detail::cxx20_name_metrics name_metrics_ =
      detail::compute_cxx20_name_metrics<type, count>();

  static consteval auto make_packed_norm() noexcept {
    std::array<char, name_metrics_.norm_total> buf{};
    if constexpr (count > 0) {
      const auto raw = detail::extract_raw_field_names<type>();
      std::size_t pos = 0;
      for (std::size_t i = 0; i < count; ++i) {
        const auto norm = detail::normalize_member_name(raw[i]);
        for (std::size_t j = 0; j < norm.size(); ++j) {
          buf[pos + j] = norm[j];
        }
        pos += norm.size() + 1;
      }
    }
    return buf;
  }

  static consteval auto make_packed_raw() noexcept {
    if constexpr (name_metrics_.all_same || count == 0) {
      return detail::empty_raw_name_storage{};
    }
    else {
      std::array<char, name_metrics_.raw_total> buf{};
      const auto raw = detail::extract_raw_field_names<type>();
      std::size_t pos = 0;
      for (std::size_t i = 0; i < count; ++i) {
        const auto r = raw[i];
        for (std::size_t j = 0; j < r.size(); ++j) {
          buf[pos + j] = r[j];
        }
        pos += r.size() + 1;
      }
      return buf;
    }
  }

  // Contiguous NUL-delimited name tables keep runtime .rodata free of
  // compiler signature strings (__PRETTY_FUNCTION__).
  static constexpr auto packed_norm_storage = make_packed_norm();
  static constexpr auto packed_raw_storage = make_packed_raw();

 public:
  static consteval std::array<std::string_view, count> raw_field_names() noexcept {
    if constexpr (count == 0) {
      return {};
    }
    else if constexpr (name_metrics_.all_same) {
      return field_names();
    }
    else {
      return detail::unpack_nul_names<count>(packed_raw_storage);
    }
  }

  static consteval std::array<std::string_view, count> field_names() noexcept {
    if constexpr (count == 0) {
      return {};
    }
    else {
      return detail::unpack_nul_names<count>(packed_norm_storage);
    }
  }

  static consteval std::string_view struct_name() noexcept { return {}; }

  using field_types_list = decltype(
      detail::object_binder<type, count>::field_types(std::declval<type&>()));
  using field_types_tuple =
      typename detail::field_type_list_to_tuple<field_types_list>::type;

  template <std::size_t I>
  using field_value_type =
      typename detail::pack_type_at<I, field_types_list>::type;

  template <std::size_t I>
    requires(I < count)
  [[nodiscard]] REFL_FORCE_INLINE static constexpr auto& get(type& obj) noexcept {
    return detail::object_binder<type, count>::template get<I>(obj);
  }

  template <std::size_t I>
    requires(I < count)
  [[nodiscard]] REFL_FORCE_INLINE static constexpr const auto& get(
      const type& obj) noexcept {
    return detail::object_binder<const type, count>::template get<I>(obj);
  }

  template <typename Obj, typename Visitor>
  REFL_FORCE_INLINE static constexpr decltype(auto) visit(Obj& obj,
                                                          Visitor&& visitor) {
    return object_binder<std::remove_reference_t<Obj>, count>::visit(
        obj, std::forward<Visitor>(visitor));
  }

  template <std::size_t I>
  static consteval std::tuple<> field_attrs() noexcept {
    return {};
  }

  template <std::size_t I>
  static consteval bool is_required() noexcept {
    return false;
  }

  template <std::size_t I>
  static consteval std::string_view raw_name() noexcept {
    if constexpr (name_metrics_.all_same) {
      return detail::nth_nul_name<I>(packed_norm_storage);
    }
    else {
      return detail::nth_nul_name<I>(packed_raw_storage);
    }
  }
};

}  // namespace refl::detail

#ifdef REFL_HAS_BUILTIN_TYPE_PACK_ELEMENT
#  undef REFL_HAS_BUILTIN_TYPE_PACK_ELEMENT
#endif
