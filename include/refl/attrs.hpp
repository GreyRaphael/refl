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

template <typename T>
struct is_required_attr : std::false_type {};

template <>
struct is_required_attr<required_t> : std::true_type {};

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

template <template <typename> class Pred, typename Tuple>
struct count_attr_if_impl : std::integral_constant<std::size_t, 0> {};

template <template <typename> class Pred, typename... Ts>
struct count_attr_if_impl<Pred, std::tuple<Ts...>>
    : std::integral_constant<
          std::size_t,
          (std::size_t{0} + ... +
           (Pred<std::remove_cvref_t<Ts>>::value ? std::size_t{1}
                                                 : std::size_t{0}))> {};

template <template <typename> class Pred, std::size_t I, typename Tuple>
consteval std::size_t find_attr_index_if() noexcept {
  using tuple_t = std::remove_cvref_t<Tuple>;
  if constexpr (I >= std::tuple_size_v<tuple_t>) {
    return std::tuple_size_v<tuple_t>;
  }
  else if constexpr (Pred<std::remove_cvref_t<
                         std::tuple_element_t<I, tuple_t>>>::value) {
    return I;
  }
  else {
    return find_attr_index_if<Pred, I + 1, tuple_t>();
  }
}

template <typename Tag, std::size_t I, typename Tuple>
consteval std::size_t find_attr_index() noexcept {
  using tuple_t = std::remove_cvref_t<Tuple>;
  if constexpr (I >= std::tuple_size_v<tuple_t>) {
    return std::tuple_size_v<tuple_t>;
  }
  else if constexpr (std::same_as<
                         std::remove_cvref_t<std::tuple_element_t<I, tuple_t>>,
                         Tag>) {
    return I;
  }
  else {
    return find_attr_index<Tag, I + 1, tuple_t>();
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
  using tuple_t = std::remove_cvref_t<Tuple>;
  constexpr std::size_t idx = detail::find_attr_index<Tag, 0, tuple_t>();
  static_assert(idx < std::tuple_size_v<tuple_t>, "attribute not found");
  if constexpr (idx < std::tuple_size_v<tuple_t>) {
    return std::get<idx>(attrs);
  }
}

template <template <typename> class Pred, typename Tuple>
[[nodiscard]] consteval auto get_attr_if(const Tuple& attrs) noexcept {
  using tuple_t = std::remove_cvref_t<Tuple>;
  constexpr std::size_t idx = detail::find_attr_index_if<Pred, 0, tuple_t>();
  static_assert(idx < std::tuple_size_v<tuple_t>, "attribute not found");
  if constexpr (idx < std::tuple_size_v<tuple_t>) {
    return std::get<idx>(attrs);
  }
}

template <typename Tuple>
[[nodiscard]] consteval std::string_view get_alias_or(
    const Tuple& attrs, std::string_view fallback) noexcept {
  using tuple_t = std::remove_cvref_t<Tuple>;
  constexpr std::size_t alias_count =
      detail::count_attr_if_impl<is_alias_attr, tuple_t>::value;
  static_assert(alias_count <= 1, "duplicate alias attribute on the same field");
  if constexpr (alias_count == 1) {
    constexpr std::size_t idx =
        detail::find_attr_index_if<is_alias_attr, 0, tuple_t>();
    return std::remove_cvref_t<std::tuple_element_t<idx, tuple_t>>::value;
  }
  else {
    (void)attrs;
    return fallback;
  }
}

}  // namespace refl
