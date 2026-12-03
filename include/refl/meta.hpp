#pragma once

#include <array>
#include <concepts>
#include <cstddef>
#include <memory>
#include <optional>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>

#include "refl/attrs.hpp"
#include "refl/config.hpp"
#if !REFL_HAS_CXX26_REFLECTION
#  include "refl/backend_cxx20.hpp"
#endif
#include "refl/backend_cxx26.hpp"
#include "refl/concepts.hpp"
#include "refl/fixed_string.hpp"
#include "refl/meta_config.hpp"
#include "refl/static_map.hpp"
#include "refl/type_name.hpp"

namespace refl {

// Format-agnostic exclusion trait (e.g. wrapper types or custom codecs).
template <typename T>
inline constexpr bool is_reflect_excluded_v = false;

template <typename T>
concept reflectable =
    !std::is_volatile_v<std::remove_reference_t<T>> &&
    !is_reflect_excluded_v<std::remove_cvref_t<T>> &&
    !arithmetic_type<T> && !bool_type<T> && !char_type<T> && !enum_type<T> &&
    !string_like<T> && !optional_type<T> && !smart_ptr_type<T> &&
    !variant_type<T> && !pair_type<T> && !tuple_type<T> &&
    !fixed_array_type<T> && !map_container<T> && !set_container<T> &&
    !sequence_container<T> &&
    (has_meta_config<T> || has_intrusive_meta<T> ||
#if REFL_HAS_CXX26_REFLECTION
     detail::is_cxx26_reflectable_v<T>
#else
     detail::is_cxx20_aggregate<T>
#endif
    );

namespace detail {

template <typename T>
consteval auto get_descriptor_tuple() noexcept {
  using U = std::remove_cvref_t<T>;
  if constexpr (has_meta_config<U>) {
    return meta_config<U>::fields;
  }
  else {
    return reflect_access::fields<U>();
  }
}

template <typename Tuple, std::size_t... Is>
consteval std::size_t count_active_descriptors(
    std::index_sequence<Is...>) noexcept {
  return (std::size_t{0} + ... +
          (std::tuple_element_t<Is, Tuple>::is_skipped ? std::size_t{0}
                                                       : std::size_t{1}));
}

template <typename Tuple>
consteval std::size_t active_descriptor_count() noexcept {
  constexpr std::size_t N = std::tuple_size_v<Tuple>;
  if constexpr (N == 0) {
    return 0;
  }
  else {
    return count_active_descriptors<Tuple>(std::make_index_sequence<N>{});
  }
}

template <typename Tuple, std::size_t ActiveCount>
consteval std::array<std::size_t, ActiveCount>
compute_active_indices() noexcept {
  std::array<std::size_t, ActiveCount> res{};
  constexpr std::size_t N = std::tuple_size_v<Tuple>;
  if constexpr (N > 0 && ActiveCount > 0) {
    constexpr auto skipped = []<std::size_t... Is>(std::index_sequence<Is...>) {
      return std::array<bool, N>{
          std::tuple_element_t<Is, Tuple>::is_skipped...};
    }(std::make_index_sequence<N>{});
    std::size_t pos = 0;
    for (std::size_t i = 0; i < N; ++i) {
      if (!skipped[i]) {
        res[pos++] = i;
      }
    }
  }
  return res;
}

template <typename T, typename Visitor, typename Field, typename MetaInfo>
REFL_FORCE_INLINE constexpr decltype(auto) invoke_visitor(Visitor& visitor,
                                                          Field& field,
                                                          MetaInfo info) {
  if constexpr (std::is_invocable_v<Visitor&, Field&, MetaInfo>) {
    return visitor(field, info);
  }
  else if constexpr (std::is_invocable_v<Visitor&, Field&, std::string_view>) {
    return visitor(field, info.name);
  }
  else if constexpr (std::is_invocable_v<Visitor&, Field&, std::string_view,
                                         std::size_t>) {
    return visitor(field, info.name, info.index);
  }
  else if constexpr (std::is_invocable_v<Visitor&, Field&>) {
    return visitor(field);
  }
  else {
    static_assert(sizeof(Visitor) == 0,
                  "visitor must accept (field&, field_info), "
                  "(field&, string_view), (field&, string_view, size_t), "
                  "or (field&)");
  }
}

template <typename F>
struct fn_return_type {
  using type = void;
};

template <typename R, typename... Args>
struct fn_return_type<R (*)(Args...)> {
  using type = R;
};

template <typename R, typename... Args>
struct fn_return_type<R (*)(Args...) noexcept> {
  using type = R;
};

template <typename R, typename C, typename... Args>
struct fn_return_type<R (C::*)(Args...)> {
  using type = R;
};

template <typename R, typename C, typename... Args>
struct fn_return_type<R (C::*)(Args...) const> {
  using type = R;
};

template <typename R, typename C, typename... Args>
struct fn_return_type<R (C::*)(Args...) noexcept> {
  using type = R;
};

template <typename R, typename C, typename... Args>
struct fn_return_type<R (C::*)(Args...) const noexcept> {
  using type = R;
};

template <typename R, typename C, typename... Args>
struct fn_return_type<R (C::*)(Args...) &> {
  using type = R;
};

template <typename R, typename C, typename... Args>
struct fn_return_type<R (C::*)(Args...) const &> {
  using type = R;
};

template <typename R, typename C, typename... Args>
struct fn_return_type<R (C::*)(Args...) & noexcept> {
  using type = R;
};

template <typename R, typename C, typename... Args>
struct fn_return_type<R (C::*)(Args...) const & noexcept> {
  using type = R;
};

template <typename R, typename C, typename... Args>
struct fn_return_type<R (C::*)(Args...) &&> {
  using type = R;
};

template <typename R, typename C, typename... Args>
struct fn_return_type<R (C::*)(Args...) const &&> {
  using type = R;
};

template <typename R, typename C, typename... Args>
struct fn_return_type<R (C::*)(Args...) && noexcept> {
  using type = R;
};

template <typename R, typename C, typename... Args>
struct fn_return_type<R (C::*)(Args...) const && noexcept> {
  using type = R;
};

// Inspect return type of non-template callables without instantiating generic
// visitor bodies on empty structs (N == 0).
template <typename Visitor>
consteval auto non_template_return_identity() noexcept {
  using V = std::remove_cvref_t<Visitor>;
  if constexpr (std::is_pointer_v<V> &&
                std::is_function_v<std::remove_pointer_t<V>>) {
    return std::type_identity<typename fn_return_type<V>::type>{};
  }
  else if constexpr (std::is_function_v<V>) {
    return std::type_identity<typename fn_return_type<V*>::type>{};
  }
  else if constexpr (requires { &V::operator(); }) {
    return std::type_identity<
        typename fn_return_type<decltype(&V::operator())>::type>{};
  }
  else {
    return std::type_identity<void>{};
  }
}

template <typename DefaultExpected, typename Visitor>
using empty_struct_return_t = std::conditional_t<
    !std::is_void_v<DefaultExpected>, DefaultExpected,
    typename decltype(non_template_return_identity<Visitor>())::type>;

// How a visitor's return values drive iteration: all `bool`, all the same
// `expected<void, E>`-like type (both short-circuit), or anything else (ignored).
enum class visit_kind { plain, boolean, expected };

template <typename... Rs>
inline constexpr bool all_return_bool_v =
    sizeof...(Rs) > 0 && (std::same_as<std::remove_cvref_t<Rs>, bool> && ...);

template <typename... Rs>
inline constexpr bool all_return_expected_v = false;

template <typename R0, typename... Rs>
inline constexpr bool all_return_expected_v<R0, Rs...> =
    expected_void_like<R0> &&
    (std::same_as<std::remove_cvref_t<R0>, std::remove_cvref_t<Rs>> && ...);

template <typename... Rs>
inline constexpr visit_kind visit_kind_v =
    all_return_expected_v<Rs...> ? visit_kind::expected
    : all_return_bool_v<Rs...>   ? visit_kind::boolean
                                 : visit_kind::plain;

template <bool IsLvalue, typename Field>
constexpr auto to_tuple_value(Field& f) {
  if constexpr (std::is_array_v<Field>) {
    constexpr std::size_t N = std::extent_v<Field>;
    using elem_t = std::remove_cv_t<decltype(to_tuple_value<IsLvalue>(f[0]))>;
    return [&]<std::size_t... Is>(std::index_sequence<Is...>) {
      return std::array<elem_t, N>{to_tuple_value<IsLvalue>(f[Is])...};
    }(std::make_index_sequence<N>{});
  }
  else if constexpr (IsLvalue) {
    return f;
  }
  else {
    return std::move(f);
  }
}

}  // namespace detail

template <typename T>
struct meta {
  using type = std::remove_cvref_t<T>;
  static_assert(reflectable<type>, "T is not reflectable by refl");

  static constexpr bool uses_descriptors =
      has_meta_config<type> || has_intrusive_meta<type>;

 private:
  static consteval auto resolve_descriptors() noexcept {
    if constexpr (uses_descriptors) {
      return detail::get_descriptor_tuple<type>();
    }
    else {
      return std::tuple<>{};
    }
  }

  using descriptor_tuple_t = decltype(resolve_descriptors());

#if REFL_HAS_CXX26_REFLECTION
  using auto_backend_t = detail::backend_cxx26<type>;
#else
  using auto_backend_t = detail::backend_cxx20<type>;
#endif

  static consteval std::size_t compute_count() noexcept {
    if constexpr (uses_descriptors) {
      return detail::active_descriptor_count<descriptor_tuple_t>();
    }
    else {
      return auto_backend_t::count;
    }
  }

 public:
  static constexpr std::size_t count = compute_count();

 private:
  static consteval std::array<std::size_t, count> compute_index_map() noexcept {
    if constexpr (uses_descriptors) {
      return detail::compute_active_indices<descriptor_tuple_t, count>();
    }
    else {
      std::array<std::size_t, count> arr{};
      for (std::size_t i = 0; i < count; ++i) {
        arr[i] = i;
      }
      return arr;
    }
  }

  static constexpr std::array<std::size_t, count> active_to_raw =
      compute_index_map();

  static consteval std::array<std::string_view, count> compute_names() noexcept {
    std::array<std::string_view, count> arr{};
    if constexpr (count > 0) {
      if constexpr (uses_descriptors) {
        [&]<std::size_t... Is>(std::index_sequence<Is...>) {
          ((arr[Is] = std::tuple_element_t<
                active_to_raw[Is], descriptor_tuple_t>::effective_name()),
           ...);
        }(std::make_index_sequence<count>{});
      }
      else {
        arr = auto_backend_t::field_names();
      }
    }
    return arr;
  }

  static consteval std::string_view compute_struct_name() noexcept {
    if constexpr (has_meta_config_name<type>) {
      return std::string_view(meta_config<type>::name);
    }
    else if constexpr (has_intrusive_name<type>) {
      return reflect_access::name<type>();
    }
    else {
#if REFL_HAS_CXX26_REFLECTION
      constexpr std::string_view backend_name = auto_backend_t::struct_name();
      if constexpr (!backend_name.empty()) {
        return backend_name;
      }
#endif
    }
    return short_type_name<type>();
  }

  static consteval auto compute_struct_attrs() noexcept {
    if constexpr (has_meta_config_attrs<type>) {
      return meta_config<type>::attrs;
    }
    else if constexpr (has_intrusive_attrs<type>) {
      return reflect_access::attrs<type>();
    }
    else {
      return std::tuple<>{};
    }
  }

 public:
  using struct_attrs_type = decltype(compute_struct_attrs());
  static constexpr struct_attrs_type struct_attrs = compute_struct_attrs();

  template <typename Tag>
  static constexpr bool has_struct_attr =
      refl::has_attr_v<Tag, struct_attrs_type>;

  template <typename Tag>
  static consteval auto get_struct_attr() noexcept {
    return refl::get_attr<Tag>(struct_attrs);
  }

  static constexpr std::array<std::string_view, count> names = compute_names();
  static constexpr static_string_map<count> name_map{names};

  [[nodiscard]] static consteval std::string_view struct_name() noexcept {
    return compute_struct_name();
  }

  [[nodiscard]] static consteval std::string_view full_type_name() noexcept {
    return type_name<type>();
  }

  template <std::size_t ActiveIdx>
  struct field_info {
    static_assert(ActiveIdx < count, "field index out of range");
    static constexpr std::size_t index = ActiveIdx;
    static constexpr std::size_t raw_index = active_to_raw[ActiveIdx];
    static constexpr std::string_view name = names[ActiveIdx];

   private:
    static consteval auto compute_attrs() noexcept {
      if constexpr (uses_descriptors) {
        return std::get<raw_index>(resolve_descriptors()).attrs;
      }
      else {
        return auto_backend_t::template field_attrs<raw_index>();
      }
    }

    static consteval std::string_view compute_raw_name() noexcept {
      if constexpr (uses_descriptors) {
        return std::tuple_element_t<raw_index, descriptor_tuple_t>::raw_name();
      }
      else {
        return auto_backend_t::template raw_name<raw_index>();
      }
    }

    static consteval bool compute_required() noexcept {
      if constexpr (uses_descriptors) {
        return std::tuple_element_t<raw_index,
                                    descriptor_tuple_t>::is_required;
      }
      else {
        return auto_backend_t::template is_required<raw_index>();
      }
    }

    static consteval auto deduce_value_type() noexcept {
      if constexpr (uses_descriptors) {
        using desc_t = std::tuple_element_t<raw_index, descriptor_tuple_t>;
        return std::type_identity<
            std::remove_cvref_t<typename desc_t::value_type>>{};
      }
      else {
        return std::type_identity<
            typename auto_backend_t::template field_value_type<raw_index>>{};
      }
    }

   public:
    using attrs_type = decltype(compute_attrs());
    using value_type = typename decltype(deduce_value_type())::type;

    static constexpr std::string_view raw_name = compute_raw_name();
    static constexpr bool is_required = compute_required();
    static constexpr attrs_type attrs = compute_attrs();

    template <typename Tag>
    static constexpr bool has_attr = refl::has_attr_v<Tag, attrs_type>;

    template <template <typename> class Pred>
    static constexpr bool has_attr_if = refl::has_attr_if_v<Pred, attrs_type>;

    template <typename Tag>
    static consteval auto get_attr() noexcept {
      return refl::get_attr<Tag>(attrs);
    }

    template <template <typename> class Pred>
    static consteval auto get_attr_if() noexcept {
      return refl::get_attr_if<Pred>(attrs);
    }
  };

 private:
  static consteval auto compute_field_types() noexcept {
    if constexpr (count == 0) {
      return std::type_identity<std::tuple<>>{};
    }
    else if constexpr (uses_descriptors) {
      return []<std::size_t... Is>(std::index_sequence<Is...>) {
        return std::type_identity<std::tuple<std::remove_cvref_t<
            typename std::tuple_element_t<active_to_raw[Is],
                                          descriptor_tuple_t>::value_type>...>>{};
      }(std::make_index_sequence<count>{});
    }
    else {
      if constexpr (requires { typename auto_backend_t::field_types_tuple; }) {
        return std::type_identity<typename auto_backend_t::field_types_tuple>{};
      }
      else {
        return []<std::size_t... Is>(std::index_sequence<Is...>) {
          return std::type_identity<std::tuple<
              typename auto_backend_t::template field_value_type<
                  active_to_raw[Is]>...>>{};
        }(std::make_index_sequence<count>{});
      }
    }
  }

 public:
  using field_types = typename decltype(compute_field_types())::type;

  template <std::size_t ActiveIdx>
  [[nodiscard]] static constexpr auto& get(type& obj) noexcept {
    static_assert(ActiveIdx < count, "field index out of range");
    constexpr std::size_t raw_idx = active_to_raw[ActiveIdx];
    if constexpr (uses_descriptors) {
      using desc_t = std::tuple_element_t<raw_idx, descriptor_tuple_t>;
      return desc_t::get(obj);
    }
    else {
      return auto_backend_t::template get<raw_idx>(obj);
    }
  }

  template <std::size_t ActiveIdx>
  [[nodiscard]] static constexpr const auto& get(const type& obj) noexcept {
    static_assert(ActiveIdx < count, "field index out of range");
    constexpr std::size_t raw_idx = active_to_raw[ActiveIdx];
    if constexpr (uses_descriptors) {
      using desc_t = std::tuple_element_t<raw_idx, descriptor_tuple_t>;
      return desc_t::get(obj);
    }
    else {
      return auto_backend_t::template get<raw_idx>(obj);
    }
  }

  [[nodiscard]] static constexpr std::optional<std::size_t> find_index(
      std::string_view key) noexcept {
    return name_map.find(key);
  }

  template <fixed_string Name>
  [[nodiscard]] static consteval std::size_t index_of() noexcept {
    constexpr auto idx = name_map.find(Name.view());
    static_assert(idx.has_value(), "field name not found in refl::meta<T>");
    return *idx;
  }

  template <fixed_string Name>
  [[nodiscard]] static constexpr auto& get(type& obj) noexcept {
    return get<index_of<Name>()>(obj);
  }

  template <fixed_string Name>
  [[nodiscard]] static constexpr const auto& get(const type& obj) noexcept {
    return get<index_of<Name>()>(obj);
  }

 private:
  template <std::size_t ActiveIdx, auto MemberPtr>
  static consteval bool match_descriptor_ptr() noexcept {
    using desc_t =
        std::tuple_element_t<active_to_raw[ActiveIdx], descriptor_tuple_t>;
    if constexpr (std::same_as<
                      std::remove_cvref_t<decltype(desc_t::member_ptr)>,
                      std::remove_cvref_t<decltype(MemberPtr)>>) {
      return desc_t::member_ptr == MemberPtr;
    }
    return false;
  }

  template <auto MemberPtr>
  [[nodiscard]] static consteval std::size_t
  find_member_index_raw() noexcept {
    if constexpr (count == 0 ||
                  !std::is_member_object_pointer_v<
                      std::remove_cvref_t<decltype(MemberPtr)>>) {
      return count;
    }
    else if constexpr (uses_descriptors) {
      constexpr auto matched =
          []<std::size_t... Is>(std::index_sequence<Is...>) {
            return std::array<bool, count>{
                match_descriptor_ptr<Is, MemberPtr>()...};
          }(std::make_index_sequence<count>{});
      for (std::size_t i = 0; i < count; ++i) {
        if (matched[i]) {
          return i;
        }
      }
      return count;
    }
    else {
      using ptr_owner = typename member_ptr_traits<
          std::remove_cvref_t<decltype(MemberPtr)>>::owner_type;
#if REFL_HAS_CXX26_REFLECTION
      constexpr bool compatible_owner = std::is_base_of_v<ptr_owner, type>;
#else
      constexpr bool compatible_owner = std::same_as<type, ptr_owner>;
#endif
      if constexpr (!compatible_owner) {
        return count;
      }
      else {
        constexpr std::string_view target = detail::member_ptr_name<MemberPtr>();
        if constexpr (requires { auto_backend_t::raw_field_names(); }) {
          constexpr auto raw_names = auto_backend_t::raw_field_names();
          for (std::size_t i = 0; i < count; ++i) {
            if (raw_names[active_to_raw[i]] == target) {
              return i;
            }
          }
        }
        else {
          constexpr auto raw_names =
              []<std::size_t... Is>(std::index_sequence<Is...>) {
                return std::array<std::string_view, count>{
                    auto_backend_t::template raw_name<active_to_raw[Is]>()...};
              }(std::make_index_sequence<count>{});
          for (std::size_t i = 0; i < count; ++i) {
            if (raw_names[i] == target) {
              return i;
            }
          }
        }
        return count;
      }
    }
  }

 public:
  template <auto MemberPtr>
  [[nodiscard]] static constexpr std::optional<std::size_t>
  find_member_index() noexcept {
    constexpr std::size_t idx = find_member_index_raw<MemberPtr>();
    if constexpr (idx == count) {
      return std::nullopt;
    }
    else {
      return idx;
    }
  }

  template <typename Obj, typename Visitor>
  REFL_FORCE_INLINE static constexpr decltype(auto) visit_fields(
      Obj& obj, Visitor&& visitor) {
    if constexpr (count == 0) {
      (void)obj;
      return std::forward<Visitor>(visitor)();
    }
    else if constexpr (uses_descriptors) {
      return [&]<std::size_t... Is>(std::index_sequence<Is...>) -> decltype(auto) {
        return std::forward<Visitor>(visitor)(get<Is>(obj)...);
      }(std::make_index_sequence<count>{});
    }
    else {
      return auto_backend_t::visit(obj, std::forward<Visitor>(visitor));
    }
  }
};

namespace detail {

template <typename U, typename Visitor, std::size_t... Is>
consteval visit_kind meta_visit_kind(std::index_sequence<Is...>) noexcept {
  return visit_kind_v<decltype(std::declval<Visitor&>()(
      typename meta<U>::template field_info<Is>{}))...>;
}

template <typename T, typename Obj, typename Visitor, std::size_t I>
using field_ret_t = decltype(invoke_visitor<T>(
    std::declval<Visitor&>(), meta<T>::template get<I>(std::declval<Obj&>()),
    typename meta<T>::template field_info<I>{}));

template <typename T, typename Obj, typename Visitor, std::size_t... Is>
consteval visit_kind field_visit_kind(std::index_sequence<Is...>) noexcept {
  return visit_kind_v<field_ret_t<T, Obj, Visitor, Is>...>;
}

template <typename T, typename Obj, typename Visitor>
inline constexpr visit_kind field_visit_kind_v = field_visit_kind<T, Obj, Visitor>(
    std::make_index_sequence<meta<T>::count>{});

}  // namespace detail

template <typename T>
inline constexpr std::size_t field_count_v = meta<std::remove_cvref_t<T>>::count;

template <typename T>
[[nodiscard]] consteval auto field_names() noexcept {
  return meta<std::remove_cvref_t<T>>::names;
}

template <typename T, std::size_t I>
[[nodiscard]] consteval std::string_view field_name() noexcept {
  return meta<std::remove_cvref_t<T>>::template field_info<I>::name;
}

template <typename T>
[[nodiscard]] constexpr std::optional<std::size_t> find_field_index(
    std::string_view key) noexcept {
  return meta<std::remove_cvref_t<T>>::find_index(key);
}

template <typename T, fixed_string Name>
[[nodiscard]] consteval std::size_t index_of() noexcept {
  return meta<std::remove_cvref_t<T>>::template index_of<Name>();
}

template <typename T, auto MemberPtr>
  requires std::is_member_object_pointer_v<
      std::remove_cvref_t<decltype(MemberPtr)>>
[[nodiscard]] consteval std::size_t index_of() noexcept {
  constexpr auto idx =
      meta<std::remove_cvref_t<T>>::template find_member_index<MemberPtr>();
  static_assert(idx.has_value(), "member pointer is not an active field");
  return *idx;
}

template <auto MemberPtr>
  requires std::is_member_object_pointer_v<
      std::remove_cvref_t<decltype(MemberPtr)>>
[[nodiscard]] consteval std::size_t index_of() noexcept {
  using Owner = typename member_ptr_traits<
      std::remove_cvref_t<decltype(MemberPtr)>>::owner_type;
  constexpr auto idx = meta<Owner>::template find_member_index<MemberPtr>();
  static_assert(idx.has_value(), "member pointer is not an active field");
  return *idx;
}

template <std::size_t I, typename Obj>
  requires reflectable<Obj>
[[nodiscard]] constexpr auto& get(Obj& obj) noexcept {
  return meta<std::remove_cvref_t<Obj>>::template get<I>(obj);
}

template <fixed_string Name, typename Obj>
  requires reflectable<Obj>
[[nodiscard]] constexpr auto& get(Obj& obj) noexcept {
  return meta<std::remove_cvref_t<Obj>>::template get<Name>(obj);
}

template <typename Obj>
  requires reflectable<Obj>
[[nodiscard]] constexpr auto tie_fields(Obj& obj) noexcept {
  using T = std::remove_cvref_t<Obj>;
  return meta<T>::visit_fields(
      obj, [](auto&... fields) noexcept { return std::tie(fields...); });
}

template <typename Obj>
  requires reflectable<Obj>
[[nodiscard]] constexpr auto to_tuple(Obj&& obj) {
  using T = std::remove_cvref_t<Obj>;
  return meta<T>::visit_fields(obj, [](auto&... fields) {
    return std::make_tuple(
        detail::to_tuple_value<std::is_lvalue_reference_v<Obj&&>>(fields)...);
  });
}

template <typename T, typename DefaultRet = void, typename Visitor>
  requires reflectable<T>
constexpr decltype(auto) for_each_meta(Visitor&& visitor) {
  using U = std::remove_cvref_t<T>;
  constexpr std::size_t N = meta<U>::count;
  if constexpr (N == 0) {
    (void)visitor;
    using ret_t = detail::empty_struct_return_t<DefaultRet, Visitor>;
    if constexpr (expected_void_like<ret_t>) {
      return ret_t{};
    }
    else if constexpr (std::same_as<std::remove_cvref_t<ret_t>, bool>) {
      return true;
    }
    else {
      return;
    }
  }
  else {
    constexpr detail::visit_kind kind =
        detail::meta_visit_kind<U, Visitor>(std::make_index_sequence<N>{});
    return [&]<std::size_t... Is>(std::index_sequence<Is...>) {
      if constexpr (kind == detail::visit_kind::expected) {
        using exp_t = std::remove_cvref_t<
            decltype(visitor(typename meta<U>::template field_info<0>{}))>;
        exp_t result{};
        auto step = [&]<std::size_t I>() -> bool {
          auto r = visitor(typename meta<U>::template field_info<I>{});
          if (!expected_traits<exp_t>::has_value(r)) {
            result = std::move(r);
            return false;
          }
          return true;
        };
        (step.template operator()<Is>() && ...);
        return result;
      }
      else if constexpr (kind == detail::visit_kind::boolean) {
        return (static_cast<bool>(
                    visitor(typename meta<U>::template field_info<Is>{})) &&
                ...);
      }
      else {
        ((void)visitor(typename meta<U>::template field_info<Is>{}), ...);
      }
    }(std::make_index_sequence<N>{});
  }
}

template <typename DefaultExpected = void, typename Obj, typename Visitor>
  requires reflectable<Obj>
REFL_FORCE_INLINE constexpr decltype(auto) for_each_field(Obj&& obj,
                                                          Visitor&& visitor) {
  using T = std::remove_cvref_t<Obj>;
  constexpr std::size_t N = meta<T>::count;

  if constexpr (N == 0) {
    (void)obj;
    (void)visitor;
    using ret_t = detail::empty_struct_return_t<DefaultExpected, Visitor>;
    if constexpr (expected_void_like<ret_t>) {
      return ret_t{};
    }
    else if constexpr (std::same_as<std::remove_cvref_t<ret_t>, bool>) {
      return true;
    }
    else {
      return;
    }
  }
  else {
    constexpr detail::visit_kind kind =
        detail::field_visit_kind_v<T, Obj, Visitor>;

    if constexpr (kind == detail::visit_kind::expected) {
      using exp_t = std::remove_cvref_t<detail::field_ret_t<T, Obj, Visitor, 0>>;
      exp_t result{};
      meta<T>::visit_fields(obj, [&](auto&... fields) {
        [&]<std::size_t... Is>(std::index_sequence<Is...>) {
          auto step = [&](auto idx_c, auto& f) -> bool {
            constexpr std::size_t I = decltype(idx_c)::value;
            auto r = detail::invoke_visitor<T>(
                visitor, f, typename meta<T>::template field_info<I>{});
            if (!expected_traits<exp_t>::has_value(r)) {
              result = std::move(r);
              return false;
            }
            return true;
          };
          (step(std::integral_constant<std::size_t, Is>{}, fields) && ...);
        }(std::make_index_sequence<N>{});
      });
      return result;
    }
    else if constexpr (kind == detail::visit_kind::boolean) {
      bool ok = true;
      meta<T>::visit_fields(obj, [&](auto&... fields) {
        [&]<std::size_t... Is>(std::index_sequence<Is...>) {
          ok = (static_cast<bool>(detail::invoke_visitor<T>(
                    visitor, fields,
                    typename meta<T>::template field_info<Is>{})) &&
                ...);
        }(std::make_index_sequence<N>{});
      });
      return ok;
    }
    else {
      meta<T>::visit_fields(obj, [&](auto&... fields) {
        [&]<std::size_t... Is>(std::index_sequence<Is...>) {
          ((void)detail::invoke_visitor<T>(
               visitor, fields, typename meta<T>::template field_info<Is>{}),
           ...);
        }(std::make_index_sequence<N>{});
      });
    }
  }
}

template <typename Obj, typename Field>
  requires reflectable<Obj>
[[nodiscard]] constexpr std::optional<std::size_t> find_field_index(
    const Obj& obj, const Field& field_ref) noexcept {
  const auto target =
      static_cast<const volatile void*>(std::addressof(field_ref));
  std::optional<std::size_t> found;
  for_each_field(obj, [&](const auto& f, auto info) -> bool {
    if constexpr (std::same_as<std::remove_cvref_t<decltype(f)>,
                               std::remove_cvref_t<Field>>) {
      if (static_cast<const volatile void*>(std::addressof(f)) == target) {
        found = decltype(info)::index;
        return false;
      }
    }
    return true;
  });
  return found;
}

template <typename Obj, typename Field>
  requires reflectable<Obj>
[[nodiscard]] constexpr std::size_t index_of(const Obj& obj,
                                             const Field& field_ref) noexcept {
  auto idx = find_field_index(obj, field_ref);
  return idx.value_or(meta<std::remove_cvref_t<Obj>>::count);
}

template <typename Obj, typename Field>
  requires reflectable<Obj>
[[nodiscard]] constexpr std::string_view name_of(
    const Obj& obj, const Field& field_ref) noexcept {
  using T = std::remove_cvref_t<Obj>;
  auto idx = find_field_index(obj, field_ref);
  if (!idx) {
    return {};
  }
  return meta<T>::names[*idx];
}

namespace detail {

#define REFL_DISPATCH_CASE(K)                                                 \
  case (K):                                                                   \
    if constexpr ((K) + 1 < Count) {                                          \
      return detail::invoke_visitor<T>(                                       \
          visitor, meta<T>::template get<Base + (K)>(obj),                    \
          typename meta<T>::template field_info<Base + (K)>{});               \
    }                                                                         \
    [[fallthrough]]

#define REFL_DISPATCH_CASES_4(B)                                              \
  REFL_DISPATCH_CASE((B) + 0);                                                \
  REFL_DISPATCH_CASE((B) + 1);                                                \
  REFL_DISPATCH_CASE((B) + 2);                                                \
  REFL_DISPATCH_CASE((B) + 3)

#define REFL_DISPATCH_CASES_16(B)                                             \
  REFL_DISPATCH_CASES_4((B) + 0);                                             \
  REFL_DISPATCH_CASES_4((B) + 4);                                             \
  REFL_DISPATCH_CASES_4((B) + 8);                                             \
  REFL_DISPATCH_CASES_4((B) + 12)

template <typename T, std::size_t Base, std::size_t Count, typename Obj,
          typename Visitor>
inline constexpr decltype(auto) dispatch_index_switch(Obj& obj, std::size_t idx,
                                                      Visitor& visitor) {
  if constexpr (Count == 1) {
    (void)idx;
    return detail::invoke_visitor<T>(
        visitor, meta<T>::template get<Base>(obj),
        typename meta<T>::template field_info<Base>{});
  }
  else if constexpr (Count <= 8) {
    switch (idx - Base) {
      REFL_DISPATCH_CASES_4(0);
      REFL_DISPATCH_CASE(4);
      REFL_DISPATCH_CASE(5);
      REFL_DISPATCH_CASE(6);
      default:
        return detail::invoke_visitor<T>(
            visitor, meta<T>::template get<Base + Count - 1>(obj),
            typename meta<T>::template field_info<Base + Count - 1>{});
    }
  }
  else if constexpr (Count <= 32) {
    switch (idx - Base) {
      REFL_DISPATCH_CASES_16(0);
      REFL_DISPATCH_CASES_4(16);
      REFL_DISPATCH_CASES_4(20);
      REFL_DISPATCH_CASES_4(24);
      REFL_DISPATCH_CASE(28);
      REFL_DISPATCH_CASE(29);
      REFL_DISPATCH_CASE(30);
      default:
        return detail::invoke_visitor<T>(
            visitor, meta<T>::template get<Base + Count - 1>(obj),
            typename meta<T>::template field_info<Base + Count - 1>{});
    }
  }
  else if constexpr (Count <= 64) {
    switch (idx - Base) {
      REFL_DISPATCH_CASES_16(0);
      REFL_DISPATCH_CASES_16(16);
      REFL_DISPATCH_CASES_16(32);
      REFL_DISPATCH_CASES_4(48);
      REFL_DISPATCH_CASES_4(52);
      REFL_DISPATCH_CASES_4(56);
      REFL_DISPATCH_CASE(60);
      REFL_DISPATCH_CASE(61);
      REFL_DISPATCH_CASE(62);
      default:
        return detail::invoke_visitor<T>(
            visitor, meta<T>::template get<Base + Count - 1>(obj),
            typename meta<T>::template field_info<Base + Count - 1>{});
    }
  }
  else {
    constexpr std::size_t Mid = Count / 2;
    if (idx < Base + Mid) {
      return dispatch_index_switch<T, Base, Mid>(obj, idx, visitor);
    }
    return dispatch_index_switch<T, Base + Mid, Count - Mid>(obj, idx, visitor);
  }
}

#undef REFL_DISPATCH_CASES_16
#undef REFL_DISPATCH_CASES_4
#undef REFL_DISPATCH_CASE

template <typename T, typename Obj, typename Visitor, std::size_t... Is>
consteval bool all_field_returns_same_impl(
    std::index_sequence<Is...>) noexcept {
  using first_t = decltype(invoke_visitor<T>(
      std::declval<Visitor&>(),
      meta<T>::template get<0>(std::declval<Obj&>()),
      typename meta<T>::template field_info<0>{}));
  return (std::same_as<
              decltype(invoke_visitor<T>(
                  std::declval<Visitor&>(),
                  meta<T>::template get<Is>(std::declval<Obj&>()),
                  typename meta<T>::template field_info<Is>{})),
              first_t> &&
          ...);
}

template <typename T, typename Obj, typename Visitor>
consteval bool all_field_returns_same() noexcept {
  constexpr std::size_t N = meta<T>::count;
  if constexpr (N <= 1) {
    return true;
  }
  else {
    return all_field_returns_same_impl<T, Obj, Visitor>(
        std::make_index_sequence<N>{});
  }
}

template <typename DefaultExpected, typename Visitor>
inline constexpr auto empty_dispatch_result() {
  using ret_t = empty_struct_return_t<DefaultExpected, Visitor>;
  if constexpr (expected_void_like<ret_t>) {
    return expected_traits<std::remove_cvref_t<ret_t>>::make_value(false);
  }
  else {
    return false;
  }
}

}  // namespace detail

template <typename Obj, typename Visitor>
  requires reflectable<Obj>
inline constexpr decltype(auto) dispatch_by_index_unchecked(
    Obj& obj, std::size_t idx, Visitor&& visitor) {
  using T = std::remove_cvref_t<Obj>;
  constexpr std::size_t N = meta<T>::count;
  static_assert(N > 0, "dispatch_by_index_unchecked requires non-empty struct");
  static_assert(
      detail::all_field_returns_same<T, Obj, Visitor>(),
      "dispatch_by_index_unchecked visitor must return identical type across "
      "all fields");
  return detail::dispatch_index_switch<T, 0, N>(obj, idx, visitor);
}

namespace detail {

template <typename T, typename Obj, typename Visitor>
inline constexpr auto dispatch_miss_result(Obj& obj, Visitor& visitor) {
  (void)obj;
  (void)visitor;
  if constexpr (field_visit_kind_v<T, Obj, Visitor> == visit_kind::expected) {
    using exp_t = std::remove_cvref_t<field_ret_t<T, Obj, Visitor, 0>>;
    return expected_traits<exp_t>::make_value(false);
  }
  else {
    return false;
  }
}

// Adapts a visitor to return exactly `Ret` for every field so that
// `dispatch_by_index_unchecked` sees one return type regardless of the
// per-field types the user visitor produces.
template <typename T, typename Ret, typename Visitor>
constexpr auto uniform_visitor(Visitor& visitor) noexcept {
  return [&visitor](auto& field, auto info) -> Ret {
    if constexpr (std::is_void_v<Ret>) {
      (void)invoke_visitor<T>(visitor, field, info);
    }
    else {
      return static_cast<Ret>(invoke_visitor<T>(visitor, field, info));
    }
  };
}

template <typename T, typename Obj, typename Visitor>
inline constexpr auto dispatch_found_index(Obj& obj, std::size_t idx,
                                           Visitor&& visitor) {
  constexpr visit_kind kind = field_visit_kind_v<T, Obj, Visitor>;
  if constexpr (kind == visit_kind::expected) {
    using exp_t = std::remove_cvref_t<field_ret_t<T, Obj, Visitor, 0>>;
    auto r = dispatch_by_index_unchecked(
        obj, idx, uniform_visitor<T, exp_t>(visitor));
    if (!expected_traits<exp_t>::has_value(r)) {
      return expected_traits<exp_t>::make_error(std::move(r).error());
    }
    return expected_traits<exp_t>::make_value(true);
  }
  else if constexpr (kind == visit_kind::boolean) {
    return dispatch_by_index_unchecked(obj, idx,
                                       uniform_visitor<T, bool>(visitor));
  }
  else {
    dispatch_by_index_unchecked(obj, idx, uniform_visitor<T, void>(visitor));
    return true;
  }
}

template <typename T, typename Obj, typename Visitor>
inline constexpr auto dispatch_resolved(Obj& obj,
                                        std::optional<std::size_t> idx,
                                        Visitor&& visitor) {
  if (!idx) {
    return dispatch_miss_result<T>(obj, visitor);
  }
  return dispatch_found_index<T>(obj, *idx, std::forward<Visitor>(visitor));
}

}  // namespace detail

template <typename DefaultExpected = void, typename Obj, typename Visitor>
  requires reflectable<Obj>
inline constexpr auto dispatch_by_index(Obj& obj, std::size_t idx,
                                          Visitor&& visitor) {
  using T = std::remove_cvref_t<Obj>;
  constexpr std::size_t N = meta<T>::count;
  if constexpr (N == 0) {
    (void)obj;
    (void)idx;
    (void)visitor;
    return detail::empty_dispatch_result<DefaultExpected, Visitor>();
  }
  else if (idx < N) {
    return detail::dispatch_found_index<T>(obj, idx,
                                           std::forward<Visitor>(visitor));
  }
  else {
    return detail::dispatch_miss_result<T>(obj, visitor);
  }
}

template <typename DefaultExpected = void, typename Obj, typename Visitor>
  requires reflectable<Obj>
inline constexpr auto dispatch_by_name(Obj& obj, std::string_view key,
                                         Visitor&& visitor) {
  using T = std::remove_cvref_t<Obj>;
  if constexpr (meta<T>::count == 0) {
    (void)obj;
    (void)key;
    (void)visitor;
    return detail::empty_dispatch_result<DefaultExpected, Visitor>();
  }
  else {
    const auto idx = meta<T>::name_map.find(key);
    return detail::dispatch_resolved<T>(obj, idx,
                                        std::forward<Visitor>(visitor));
  }
}

template <typename DefaultExpected = void, typename Obj, typename Visitor>
  requires reflectable<Obj>
inline constexpr auto dispatch_by_name_with_hint(
    Obj& obj, std::string_view key, std::size_t& hint_idx, Visitor&& visitor) {
  using T = std::remove_cvref_t<Obj>;
  constexpr std::size_t N = meta<T>::count;
  if constexpr (N == 0) {
    (void)obj;
    (void)key;
    (void)hint_idx;
    (void)visitor;
    return detail::empty_dispatch_result<DefaultExpected, Visitor>();
  }
  else {
    if (hint_idx < N && meta<T>::names[hint_idx] == key) {
      const std::size_t matched = hint_idx;
      hint_idx = (matched + 1 == N) ? 0 : matched + 1;
      return detail::dispatch_found_index<T>(obj, matched,
                                             std::forward<Visitor>(visitor));
    }
    const auto idx = meta<T>::name_map.find(key);
    if (!idx) {
      return detail::dispatch_miss_result<T>(obj, visitor);
    }
    hint_idx = (*idx + 1 == N) ? 0 : *idx + 1;
    return detail::dispatch_found_index<T>(obj, *idx,
                                           std::forward<Visitor>(visitor));
  }
}

}  // namespace refl
