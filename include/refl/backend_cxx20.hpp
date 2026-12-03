#pragma once

#include <array>
#include <concepts>
#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>
#include <variant>

#include "refl/concepts.hpp"
#include "refl/config.hpp"
#include "refl/detail/bind_gen.hpp"
#include "refl/meta_config.hpp"

namespace refl::detail {

template <typename T>
struct is_special_braced_type : std::false_type {};

template <typename... Ts>
struct is_special_braced_type<std::variant<Ts...>> : std::true_type {};

template <typename T>
struct is_special_braced_type<std::optional<T>> : std::true_type {};

template <typename T, typename D>
struct is_special_braced_type<std::unique_ptr<T, D>> : std::true_type {};

template <typename T>
struct is_special_braced_type<std::shared_ptr<T>> : std::true_type {};

template <typename Ch, typename Tr, typename Al>
struct is_special_braced_type<std::basic_string<Ch, Tr, Al>> : std::true_type {};

template <typename Ch, typename Tr>
struct is_special_braced_type<std::basic_string_view<Ch, Tr>> : std::true_type {};

template <typename T, std::size_t N>
struct is_special_braced_type<std::array<T, N>> : std::true_type {};

template <typename... Ts>
struct is_special_braced_type<std::tuple<Ts...>> : std::true_type {};

template <typename A, typename B>
struct is_special_braced_type<std::pair<A, B>> : std::true_type {};

struct ubiq_smart {
  template <typename... Ts>
  operator std::variant<Ts...>();
  template <typename T>
  operator std::optional<T>();
  template <typename T, typename D>
  operator std::unique_ptr<T, D>();
  template <typename T>
  operator std::shared_ptr<T>();
  template <typename Ch, typename Tr, typename Al>
  operator std::basic_string<Ch, Tr, Al>();
  template <typename Ch, typename Tr>
  operator std::basic_string_view<Ch, Tr>();
  template <typename T, std::size_t N>
  operator std::array<T, N>();
  template <typename... Ts>
  operator std::tuple<Ts...>();
  template <typename A, typename B>
  operator std::pair<A, B>();
  template <typename T>
    requires(map_container<T> || set_container<T> || sequence_container<T>)
  operator T();
  // Exclude special braced types, containers, pointers, and nullptr_t so GCC/Clang
  // avoid ambiguous or failing braced conversions on std::string_view / std::shared_ptr / ptrs.
  template <typename T>
    requires(!is_special_braced_type<std::remove_cvref_t<T>>::value &&
             !map_container<T> && !set_container<T> && !sequence_container<T> &&
             !std::is_pointer_v<std::remove_cvref_t<T>> &&
             !std::is_null_pointer_v<std::remove_cvref_t<T>>)
  operator T();
};

struct ubiq_variant {
  template <typename... Ts>
  operator std::variant<Ts...>();
};

struct ubiq_optional {
  template <typename T>
  operator std::optional<T>();
};

struct ubiq_unique_ptr {
  template <typename T, typename D>
  operator std::unique_ptr<T, D>();
};

struct ubiq_shared_ptr {
  template <typename T>
  operator std::shared_ptr<T>();
};

struct ubiq_std_string {
  template <typename Ch, typename Tr, typename Al>
  operator std::basic_string<Ch, Tr, Al>();
};

struct ubiq_std_string_view {
  template <typename Ch, typename Tr>
  operator std::basic_string_view<Ch, Tr>();
};

struct ubiq_std_array {
  template <typename T, std::size_t N>
  operator std::array<T, N>();
};

struct ubiq_tuple {
  template <typename... Ts>
  operator std::tuple<Ts...>();
};

struct ubiq_pair {
  template <typename A, typename B>
  operator std::pair<A, B>();
};

struct ubiq_container {
  template <typename T>
    requires(map_container<T> || set_container<T> || sequence_container<T>)
  operator T();
};

struct ubiq_any {
  template <typename T>
  operator T();
};

struct ubiq_integral {
  template <typename T>
    requires std::is_integral_v<T>
  operator T();
};

struct ubiq_nullptr {
  operator std::nullptr_t();
};

// Matches fields that fail `{Probe{}}` aggregate copy-list-initialization:
// empty aggregates (`std::is_empty_v`) and non-aggregate classes that require
// unbraced copy-initialization (e.g. non-movable explicit-ctor types on GCC).
struct ubiq_unbraced_only {
  template <typename T>
    requires(std::is_empty_v<std::remove_cvref_t<T>> ||
             (std::is_class_v<std::remove_cvref_t<T>> &&
              !std::is_aggregate_v<std::remove_cvref_t<T>>))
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

template <typename... Ts>
struct probe_type_list {};

template <typename List, typename Extra>
struct append_probe_type;

template <typename... Ts, typename Extra>
struct append_probe_type<probe_type_list<Ts...>, Extra> {
  using type = probe_type_list<Ts..., Extra>;
};

template <typename List, typename Extra>
using append_probe_type_t = typename append_probe_type<List, Extra>::type;

template <typename List, std::size_t Count, typename Extra>
struct repeat_probe_type {
  using type =
      typename repeat_probe_type<append_probe_type_t<List, Extra>, Count - 1,
                                 Extra>::type;
};

template <typename List, typename Extra>
struct repeat_probe_type<List, 0, Extra> {
  using type = List;
};

template <typename List, std::size_t Count, typename Extra>
using repeat_probe_type_t =
    typename repeat_probe_type<List, Count, Extra>::type;

// Probe prefix layout: braced B1, unbraced U1, braced B2, unbraced U2, braced
// B3. Braced entries expand to `{P{}}`, unbraced ones to `P{}`.
template <typename T, typename B1List, typename U1List, typename B2List,
          typename U2List, typename B3List>
struct aggregate_prober;

template <typename T, typename... B1, typename... U1, typename... B2,
          typename... U2, typename... B3>
struct aggregate_prober<T, probe_type_list<B1...>, probe_type_list<U1...>,
                        probe_type_list<B2...>, probe_type_list<U2...>,
                        probe_type_list<B3...>> {
  template <typename Probe>
  static consteval bool can_braced() noexcept {
    return requires {
      T{{B1{}}..., U1{}..., {B2{}}..., U2{}..., {B3{}}..., {Probe{}}};
    };
  }

  template <std::size_t... Ks>
  static consteval bool can_braced_smart_n(
      std::index_sequence<Ks...>) noexcept {
    return requires {
      T{{B1{}}..., U1{}..., {B2{}}..., U2{}..., {B3{}}...,
        {(static_cast<void>(Ks), ubiq_smart{})}...};
    };
  }

  static consteval bool can_unbraced() noexcept {
    return requires {
      T{{B1{}}..., U1{}..., {B2{}}..., U2{}..., {B3{}}...,
        ubiq_unbraced_only{}};
    };
  }

  static consteval std::size_t total() noexcept {
    return sizeof...(B1) + sizeof...(U1) + sizeof...(B2) + sizeof...(U2) +
           sizeof...(B3);
  }
};

template <typename Prober, std::size_t Lo, std::size_t Hi>
consteval std::size_t bsearch_smart_fields() noexcept {
  if constexpr (Lo >= Hi) {
    return Lo;
  }
  else {
    constexpr std::size_t Mid = Lo + (Hi - Lo + 1) / 2;
    if constexpr (Prober::can_braced_smart_n(std::make_index_sequence<Mid>{})) {
      return bsearch_smart_fields<Prober, Mid, Hi>();
    }
    else {
      return bsearch_smart_fields<Prober, Lo, Mid - 1>();
    }
  }
}

template <typename Prober, std::size_t Prev, std::size_t Step,
          std::size_t MaxAdd>
consteval std::size_t gallop_smart_fields() noexcept {
  if constexpr (MaxAdd == 0) {
    return 0;
  }
  else if constexpr (Step > MaxAdd) {
    return bsearch_smart_fields<Prober, Prev, MaxAdd>();
  }
  else if constexpr (Prober::can_braced_smart_n(
                         std::make_index_sequence<Step>{})) {
    if constexpr (Step == MaxAdd) {
      return Step;
    }
    else {
      constexpr std::size_t Next = (Step * 2 > MaxAdd) ? MaxAdd : (Step * 2);
      return gallop_smart_fields<Prober, Step, Next, MaxAdd>();
    }
  }
  else {
    return bsearch_smart_fields<Prober, Prev, Step - 1>();
  }
}

template <typename Prober, typename... Probes>
struct first_braced_probe {
  using type = void;
};

template <typename Prober, typename First, typename... Rest>
struct first_braced_probe<Prober, First, Rest...> {
  using type = std::conditional_t<
      Prober::template can_braced<First>(), First,
      typename first_braced_probe<Prober, Rest...>::type>;
};

template <typename Prober>
using match_braced_probe_t = typename first_braced_probe<
    Prober, ubiq_any, ubiq_variant, ubiq_optional, ubiq_unique_ptr,
    ubiq_shared_ptr, ubiq_std_string, ubiq_std_string_view, ubiq_std_array,
    ubiq_tuple, ubiq_pair, ubiq_container, ubiq_integral, ubiq_nullptr>::type;

template <typename T, typename B1List, typename U1List, typename B2List,
          typename U2List, typename B3List>
consteval std::size_t aggregate_field_count_impl() noexcept {
  using prober =
      aggregate_prober<T, B1List, U1List, B2List, U2List, B3List>;
  constexpr std::size_t cur = prober::total();
  if constexpr (cur > max_aggregate_fields) {
    return cur;
  }
  else if constexpr (std::same_as<U2List, probe_type_list<>>) {
    constexpr std::size_t max_add = (max_aggregate_fields + 1) - cur;
    constexpr std::size_t k = gallop_smart_fields<prober, 0, 1, max_add>();
    if constexpr (k > 0) {
      if constexpr (std::same_as<U1List, probe_type_list<>> &&
                    std::same_as<B2List, probe_type_list<>>) {
        return aggregate_field_count_impl<
            T, repeat_probe_type_t<B1List, k, ubiq_smart>, U1List, B2List,
            U2List, B3List>();
      }
      else {
        return aggregate_field_count_impl<
            T, B1List, U1List, repeat_probe_type_t<B2List, k, ubiq_smart>,
            U2List, B3List>();
      }
    }
    else {
      using matched_t = match_braced_probe_t<prober>;
      if constexpr (cur >= max_aggregate_fields) {
        if constexpr (!std::same_as<matched_t, void> || prober::can_unbraced()) {
          return cur + 1;
        }
        return cur;
      }
      else if constexpr (!std::same_as<matched_t, void>) {
        if constexpr (std::same_as<U1List, probe_type_list<>> &&
                      std::same_as<B2List, probe_type_list<>>) {
          return aggregate_field_count_impl<
              T, append_probe_type_t<B1List, matched_t>, U1List, B2List,
              U2List, B3List>();
        }
        else {
          return aggregate_field_count_impl<
              T, B1List, U1List, append_probe_type_t<B2List, matched_t>,
              U2List, B3List>();
        }
      }
      else if constexpr (prober::can_unbraced()) {
        if constexpr (std::same_as<B2List, probe_type_list<>>) {
          return aggregate_field_count_impl<
              T, B1List, append_probe_type_t<U1List, ubiq_unbraced_only>,
              B2List, U2List, B3List>();
        }
        else {
          return aggregate_field_count_impl<
              T, B1List, U1List, B2List,
              append_probe_type_t<U2List, ubiq_unbraced_only>, B3List>();
        }
      }
      else {
        return cur;
      }
    }
  }
  else {
    // Braced probes after the second unbraced run go to B3 so they are never
    // expanded unbraced (which would brace-elide into array members).
    using matched_t = match_braced_probe_t<prober>;
    if constexpr (cur >= max_aggregate_fields) {
      if constexpr (!std::same_as<matched_t, void> || prober::can_unbraced()) {
        return cur + 1;
      }
      return cur;
    }
    else if constexpr (!std::same_as<matched_t, void>) {
      return aggregate_field_count_impl<
          T, B1List, U1List, B2List, U2List,
          append_probe_type_t<B3List, matched_t>>();
    }
    else if constexpr (prober::can_unbraced()) {
      if constexpr (std::same_as<B3List, probe_type_list<>>) {
        return aggregate_field_count_impl<
            T, B1List, U1List, B2List,
            append_probe_type_t<U2List, ubiq_unbraced_only>, B3List>();
      }
      else {
        static_assert(sizeof(T) == 0,
                      "unsupported member layout for automatic aggregate "
                      "reflection; specialize refl::meta_config<T>");
        return cur;
      }
    }
    else {
      return cur;
    }
  }
}

// Fast path: `{}` initializes empty, array, aggregate and default-constructible
// members one-to-one, so the field count is the longest valid `{}` prefix.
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
    // A further member that `{}` rejects (explicit or missing default
    // constructor) needs the slower probe-based counter.
    if constexpr (k > max_aggregate_fields ||
                  !empty_brace_probe<U, k>::template has_more<
                      ubiq_unbraced_only>) {
      return k;
    }
    else {
      return aggregate_field_count_impl<
          U, probe_type_list<>, probe_type_list<>, probe_type_list<>,
          probe_type_list<>, probe_type_list<>>();
    }
  }
}

// Zero-SIOF compile-time member address source: initializes `dummy` (never
// `value`), so T's constructor and destructor never run at runtime and no
// global runtime object storage is emitted when used inside consteval.
#if REFL_COMPILER_MSVC
template <typename T, bool = std::is_trivially_destructible_v<T>>
struct fake_union {
  union storage {
    char dummy{};
    T value;
    constexpr storage() noexcept : dummy{} {}
    constexpr ~storage() noexcept = default;
  };
  inline static constexpr storage instance{};
};

template <typename T>
struct fake_union<T, false> {
  union storage {
    char dummy{};
    T value;
    constexpr storage() noexcept : dummy{} {}
    ~storage() noexcept {}
  };
  inline static constinit storage instance{};
};
#else
template <typename T>
struct fake_union {
  union storage {
    char dummy{};
    T value;
    constexpr storage() noexcept : dummy{} {}
    constexpr ~storage() noexcept {}
  };
  inline static constexpr storage instance{};
};
#endif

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
  constexpr std::string_view sig = __FUNCSIG__;
  constexpr auto end = sig.rfind("}>");
  if constexpr (end == std::string_view::npos) {
    ::refl::detail::consteval_fail("failed to parse MSVC member signature");
    return {};
  }
  constexpr auto body = sig.substr(0, end);
  constexpr auto arrow = body.rfind("->");
  if constexpr (arrow != std::string_view::npos) {
    return trim_trailing_non_ident(body.substr(arrow + 2));
  }
  constexpr auto dot = body.find_last_of(".:");
  if constexpr (dot == std::string_view::npos) {
    ::refl::detail::consteval_fail("failed to locate MSVC member separator");
    return {};
  }
  return trim_trailing_non_ident(body.substr(dot + 1));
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
