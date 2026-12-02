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
  operator Base();
};

struct ubiq_nothing {};

template <typename T>
concept has_aggregate_base =
    std::is_aggregate_v<std::remove_cvref_t<T>> &&
    !requires { std::remove_cvref_t<T>{ubiq_nothing{}}; } &&
    requires {
      std::remove_cvref_t<T>{ubiq_base_of<std::remove_cvref_t<T>>{}};
    };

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

template <typename T, typename B1List, typename U1List, typename B2List,
          typename U2List>
struct aggregate_prober;

template <typename T, typename... B1, typename... U1, typename... B2,
          typename... U2>
struct aggregate_prober<T, probe_type_list<B1...>, probe_type_list<U1...>,
                        probe_type_list<B2...>, probe_type_list<U2...>> {
  template <typename Probe>
  static consteval bool can_braced() noexcept {
    return requires {
      T{{B1{}}..., U1{}..., {B2{}}..., U2{}..., {Probe{}}};
    };
  }

  static consteval bool can_unbraced() noexcept {
    return requires {
      T{{B1{}}..., U1{}..., {B2{}}..., U2{}..., ubiq_unbraced_only{}};
    };
  }

  static consteval std::size_t total() noexcept {
    return sizeof...(B1) + sizeof...(U1) + sizeof...(B2) + sizeof...(U2);
  }
};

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
    Prober, ubiq_variant, ubiq_optional, ubiq_unique_ptr, ubiq_shared_ptr,
    ubiq_std_string, ubiq_std_string_view, ubiq_std_array, ubiq_tuple,
    ubiq_pair, ubiq_container, ubiq_any, ubiq_integral, ubiq_nullptr>::type;

template <typename T, typename B1List, typename U1List, typename B2List,
          typename U2List>
consteval std::size_t aggregate_field_count_impl() noexcept {
  using prober = aggregate_prober<T, B1List, U1List, B2List, U2List>;
  constexpr std::size_t cur = prober::total();
  using matched_t = match_braced_probe_t<prober>;
  if constexpr (cur >= max_aggregate_fields) {
    if constexpr (!std::same_as<matched_t, void> || prober::can_unbraced()) {
      return cur + 1;
    }
    return cur;
  }
  else if constexpr (!std::same_as<matched_t, void>) {
    if constexpr (std::same_as<U1List, probe_type_list<>> &&
                  std::same_as<B2List, probe_type_list<>> &&
                  std::same_as<U2List, probe_type_list<>>) {
      return aggregate_field_count_impl<
          T, append_probe_type_t<B1List, matched_t>, U1List, B2List, U2List>();
    }
    else if constexpr (std::same_as<U2List, probe_type_list<>>) {
      return aggregate_field_count_impl<
          T, B1List, U1List, append_probe_type_t<B2List, matched_t>, U2List>();
    }
    else {
      return aggregate_field_count_impl<
          T, B1List, U1List, B2List, append_probe_type_t<U2List, matched_t>>();
    }
  }
  else if constexpr (prober::can_unbraced()) {
    if constexpr (std::same_as<B2List, probe_type_list<>> &&
                  std::same_as<U2List, probe_type_list<>>) {
      return aggregate_field_count_impl<
          T, B1List, append_probe_type_t<U1List, ubiq_unbraced_only>, B2List,
          U2List>();
    }
    else {
      return aggregate_field_count_impl<
          T, B1List, U1List, B2List,
          append_probe_type_t<U2List, ubiq_unbraced_only>>();
    }
  }
  else {
    return cur;
  }
}

template <typename T>
consteval std::size_t aggregate_field_count() noexcept {
  using U = std::remove_cvref_t<T>;
  if constexpr (std::is_empty_v<U>) {
    return 0;
  }
  else {
    return aggregate_field_count_impl<
        U, probe_type_list<>, probe_type_list<>, probe_type_list<>,
        probe_type_list<>>();
  }
}

template <typename Ptr>
struct member_ptr_box {
  Ptr ptr;
};

template <typename Ptr>
member_ptr_box(Ptr) -> member_ptr_box<Ptr>;

// Zero-SIOF compile-time member address source: initializes `dummy` (never
// `value`), so T's constructor and destructor never run at runtime and no
// global runtime object storage is emitted when used inside consteval.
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

template <typename T, std::size_t... Is>
consteval std::array<std::string_view, sizeof...(Is)>
extract_aggregate_names_impl(std::index_sequence<Is...>) noexcept {
#if REFL_COMPILER_MSVC
  return {extract_raw_member_name<wrapped_member_ptr<T, Is>>()...};
#else
  constexpr auto ptrs = object_binder<const T, sizeof...(Is)>::to_ptr_tuple(
      fake_union<T>::instance.value);
  return {extract_raw_member_name<member_ptr_box{std::get<Is>(ptrs)}>()...};
#endif
}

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

  static consteval std::array<std::string_view, count> raw_field_names() noexcept {
    if constexpr (count == 0) {
      return {};
    }
    else {
      return extract_aggregate_names_impl<type>(
          std::make_index_sequence<count>{});
    }
  }

  static consteval std::array<std::string_view, count> field_names() noexcept {
    auto arr = raw_field_names();
    for (std::size_t i = 0; i < count; ++i) {
      arr[i] = normalize_member_name(arr[i]);
    }
    return arr;
  }

  static consteval std::string_view struct_name() noexcept { return {}; }

  template <std::size_t I>
  using field_value_type = std::remove_cvref_t<
      std::tuple_element_t<I, decltype(object_binder<type, count>::to_ref_tuple(
                                  std::declval<type&>()))>>;

  template <std::size_t I>
  [[nodiscard]] static constexpr auto& get(type& obj) noexcept {
    return std::get<I>(object_binder<type, count>::to_ref_tuple(obj));
  }

  template <std::size_t I>
  [[nodiscard]] static constexpr const auto& get(const type& obj) noexcept {
    return std::get<I>(object_binder<const type, count>::to_ref_tuple(obj));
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
    return raw_field_names()[I];
  }
};

}  // namespace refl::detail
