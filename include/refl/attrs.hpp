#pragma once

#include <concepts>
#include <cstddef>
#include <string_view>
#include <tuple>
#include <type_traits>

#include "refl/fixed_string.hpp"

namespace refl {

// Base marker for all reflection attributes (extensible by downstream libraries).
struct attr_tag {};

template <fixed_string Name>
struct alias_t : attr_tag {
  static constexpr std::string_view value = Name.view();
};

template <fixed_string Name>
inline constexpr alias_t<Name> alias{};

template <fixed_string Name>
struct struct_name_t : attr_tag {
  static constexpr std::string_view value = Name.view();
};

template <fixed_string Name>
inline constexpr struct_name_t<Name> struct_name{};

struct skip_t : attr_tag {};
inline constexpr skip_t skip{};

struct required_t : attr_tag {};
inline constexpr required_t required{};

struct skip_base_t : attr_tag {};
inline constexpr skip_base_t skip_base{};

// Type trait allowing external base classes (e.g. framework bases) to be excluded
// from C++26 recursive base-class member collection without modifying them.
template <typename T>
inline constexpr bool skip_base_v = false;

template <typename T>
struct is_alias_attr : std::false_type {};

template <fixed_string Name>
struct is_alias_attr<alias_t<Name>> : std::true_type {};

template <typename T>
struct is_struct_name_attr : std::false_type {};

template <fixed_string Name>
struct is_struct_name_attr<struct_name_t<Name>> : std::true_type {};

template <typename T>
struct is_skip_attr : std::false_type {};

template <>
struct is_skip_attr<skip_t> : std::true_type {};

template <typename T>
struct is_skip_base_attr : std::false_type {};

template <>
struct is_skip_base_attr<skip_base_t> : std::true_type {};

namespace detail {

template <typename Tag, typename Tuple>
struct has_attr_impl : std::false_type {};

template <typename Tag, typename... Ts>
struct has_attr_impl<Tag, std::tuple<Ts...>>
    : std::bool_constant<(... || std::same_as<std::remove_cvref_t<Ts>, Tag>)> {
};

template <template <typename> class Pred, typename Tuple>
struct has_attr_if_impl : std::false_type {};

template <template <typename> class Pred, typename... Ts>
struct has_attr_if_impl<Pred, std::tuple<Ts...>>
    : std::bool_constant<(... || Pred<std::remove_cvref_t<Ts>>::value)> {};

template <template <typename> class Pred, size_t I, typename Tuple>
consteval size_t find_attr_index_if() noexcept {
  if constexpr (I >= std::tuple_size_v<Tuple>) {
    return std::tuple_size_v<Tuple>;
  }
  else if constexpr (Pred<std::remove_cvref_t<
                         std::tuple_element_t<I, Tuple>>>::value) {
    return I;
  }
  else {
    return find_attr_index_if<Pred, I + 1, Tuple>();
  }
}

template <typename Tag, size_t I, typename Tuple>
consteval size_t find_attr_index() noexcept {
  if constexpr (I >= std::tuple_size_v<Tuple>) {
    return std::tuple_size_v<Tuple>;
  }
  else if constexpr (std::same_as<
                         std::remove_cvref_t<std::tuple_element_t<I, Tuple>>,
                         Tag>) {
    return I;
  }
  else {
    return find_attr_index<Tag, I + 1, Tuple>();
  }
}

}  // namespace detail

template <typename Tag, typename Tuple>
inline constexpr bool has_attr_v =
    detail::has_attr_impl<Tag, std::remove_cvref_t<Tuple>>::value;

template <template <typename> class Pred, typename Tuple>
inline constexpr bool has_attr_if_v =
    detail::has_attr_if_impl<Pred, std::remove_cvref_t<Tuple>>::value;

template <typename Tag, typename Tuple>
[[nodiscard]] consteval auto get_attr(const Tuple& attrs) noexcept {
  constexpr size_t idx = detail::find_attr_index<Tag, 0, Tuple>();
  static_assert(idx < std::tuple_size_v<Tuple>, "attribute not found");
  return std::get<idx>(attrs);
}

template <template <typename> class Pred, typename Tuple>
[[nodiscard]] consteval auto get_attr_if(const Tuple& attrs) noexcept {
  constexpr size_t idx = detail::find_attr_index_if<Pred, 0, Tuple>();
  static_assert(idx < std::tuple_size_v<Tuple>, "attribute not found");
  return std::get<idx>(attrs);
}

template <typename Tuple>
[[nodiscard]] consteval std::string_view get_alias_or(
    const Tuple& attrs, std::string_view fallback) noexcept {
  if constexpr (has_attr_if_v<is_alias_attr, Tuple>) {
    constexpr size_t idx =
        detail::find_attr_index_if<is_alias_attr, 0, Tuple>();
    return std::tuple_element_t<idx, Tuple>::value;
  }
  else {
    (void)attrs;
    return fallback;
  }
}

}  // namespace refl
