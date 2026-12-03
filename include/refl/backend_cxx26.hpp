#pragma once

// =============================================================================
// EXPERIMENTAL / PREVIEW BACKEND (C++26 P2996 Static Reflection)
// C++20+ is the default production baseline. This backend is an experimental
// preview gated behind REFL_HAS_CXX26_REFLECTION (REFL_ENABLE_CXX26=ON).
// =============================================================================

#include "refl/config.hpp"

namespace refl {

// Explicit opt-in trait for reflecting private/protected members in C++26 mode.
// By default, C++26 reflection uses access_context::current() so private state
// is not leaked unintentionally into serialization or generic reflection.
// Declared unconditionally so cross-standard headers can specialize it under
// C++20 builds as well.
//
// Note (P2996 splice access rules): access_context::unchecked() relaxes
// reflection discovery, whereas member splice expressions (`obj.[:m:]`) inside
// `detail::backend_cxx26` remain subject to C++ member access rules unless `T`
// grants access (e.g., via `friend struct refl::reflect_access;` / `meta_config`)
// or exposes public members.
template <typename T>
inline constexpr bool allow_private_reflection_v = false;

}  // namespace refl

#if REFL_HAS_CXX26_REFLECTION

#include <array>
#include <concepts>
#include <cstddef>
#include <meta>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

#include "refl/attrs.hpp"
#include "refl/meta_config.hpp"

namespace refl::detail {

template <std::meta::info Info>
consteval auto annotations_array() {
  return std::define_static_array(std::meta::annotations_of(Info));
}

template <std::meta::info Info, template <typename> typename Predicate>
consteval bool has_annotation() noexcept {
  static constexpr auto anns = annotations_array<Info>();
  template for (constexpr auto ann : anns) {
    using ann_t = std::remove_cvref_t<typename[:std::meta::type_of(ann):]>;
    if constexpr (Predicate<ann_t>::value) {
      return true;
    }
  }
  return false;
}

template <std::meta::info Base>
consteval bool should_skip_base() noexcept {
  constexpr auto base_type = std::meta::dealias(std::meta::type_of(Base));
  using base_t = std::remove_cvref_t<typename[:base_type:]>;
  if constexpr (skip_base_v<base_t>) {
    return true;
  }
  else if constexpr (has_annotation<Base, is_skip_base_attr>()) {
    return true;
  }
  else {
    return has_annotation<base_type, is_skip_base_attr>();
  }
}

template <std::meta::info Member>
consteval bool is_supported_data_member() noexcept {
  return !std::meta::is_bit_field(Member) && std::meta::has_identifier(Member);
}

template <std::meta::info Member>
consteval bool should_skip_member() noexcept {
  if constexpr (!is_supported_data_member<Member>()) {
    return true;
  }
  else {
    return has_annotation<Member, is_skip_attr>();
  }
}

template <std::meta::info Target>
consteval auto extract_attrs() noexcept {
  static constexpr auto anns = annotations_array<Target>();
  return [&]<std::size_t... Is>(std::index_sequence<Is...>) {
    auto single = []<std::size_t K>() consteval {
      constexpr auto ann = anns[K];
      using ann_t = std::remove_cvref_t<typename[:std::meta::type_of(ann):]>;
      if constexpr (std::derived_from<ann_t, attr_tag>) {
        return std::tuple<ann_t>{[:ann:]};
      }
      else {
        return std::tuple<>{};
      }
    };
    return std::tuple_cat(single.template operator()<Is>()...);
  }(std::make_index_sequence<anns.size()>{});
}

consteval bool contains_meta_info(const std::vector<std::meta::info>& list,
                                  std::meta::info target) noexcept {
  for (std::meta::info item : list) {
    if (item == target) {
      return true;
    }
  }
  return false;
}

template <std::meta::info Type>
consteval void append_data_members(
    std::vector<std::meta::info>& out,
    std::vector<std::meta::info>& visited_vbases) {
  constexpr auto type_info = std::meta::dealias(Type);
  using cur_t = std::remove_cvref_t<typename[:type_info:]>;
  constexpr auto ctx = allow_private_reflection_v<cur_t>
                           ? std::meta::access_context::unchecked()
                           : std::meta::access_context::current();
  static constexpr auto bases =
      std::define_static_array(std::meta::bases_of(type_info, ctx));
  template for (constexpr auto base : bases) {
    if constexpr (!should_skip_base<base>()) {
      constexpr auto base_type =
          std::meta::dealias(std::meta::type_of(base));
      if constexpr (std::meta::is_virtual(base)) {
        if (!contains_meta_info(visited_vbases, base_type)) {
          visited_vbases.push_back(base_type);
          append_data_members<base_type>(out, visited_vbases);
        }
      }
      else {
        append_data_members<base_type>(out, visited_vbases);
      }
    }
  }

  static constexpr auto direct_members = std::define_static_array(
      std::meta::nonstatic_data_members_of(type_info, ctx));
  template for (constexpr auto member : direct_members) {
    if constexpr (!should_skip_member<member>()) {
      out.push_back(member);
    }
  }
}

template <std::meta::info Type>
consteval bool has_any_reflectable_member(
    std::vector<std::meta::info>& visited_vbases) {
  constexpr auto type_info = std::meta::dealias(Type);
  using cur_t = std::remove_cvref_t<typename[:type_info:]>;
  constexpr auto ctx = allow_private_reflection_v<cur_t>
                           ? std::meta::access_context::unchecked()
                           : std::meta::access_context::current();
  static constexpr auto direct_members = std::define_static_array(
      std::meta::nonstatic_data_members_of(type_info, ctx));
  template for (constexpr auto member : direct_members) {
    if constexpr (is_supported_data_member<member>()) {
      return true;
    }
  }

  static constexpr auto bases =
      std::define_static_array(std::meta::bases_of(type_info, ctx));
  template for (constexpr auto base : bases) {
    if constexpr (!should_skip_base<base>()) {
      constexpr auto base_type =
          std::meta::dealias(std::meta::type_of(base));
      if constexpr (std::meta::is_virtual(base)) {
        if (!contains_meta_info(visited_vbases, base_type)) {
          visited_vbases.push_back(base_type);
          if (has_any_reflectable_member<base_type>(visited_vbases)) {
            return true;
          }
        }
      }
      else if (has_any_reflectable_member<base_type>(visited_vbases)) {
        return true;
      }
    }
  }
  return false;
}

consteval bool is_in_std_namespace(std::meta::info type_info) noexcept {
  auto cur = std::meta::dealias(type_info);
  while (std::meta::has_parent(cur)) {
    cur = std::meta::parent_of(cur);
    if (cur == ^^std) {
      return true;
    }
  }
  return false;
}

template <typename T>
consteval bool compute_cxx26_reflectable() noexcept {
  using U = std::remove_cvref_t<T>;
  if constexpr (!std::is_class_v<U>) {
    return false;
  }
  else if constexpr (!requires { sizeof(U); }) {
    return false;
  }
  else if constexpr (std::is_abstract_v<U> || std::is_polymorphic_v<U>) {
    return false;
  }
  else if constexpr (is_in_std_namespace(^^U)) {
    return false;
  }
  else if constexpr (std::is_empty_v<U>) {
    return true;
  }
  else {
    std::vector<std::meta::info> visited_vbases;
    return has_any_reflectable_member<^^U>(visited_vbases);
  }
}

template <typename T>
inline constexpr bool is_cxx26_reflectable_v = compute_cxx26_reflectable<T>();

template <typename T>
struct backend_cxx26 {
  using type = std::remove_cvref_t<T>;
  static constexpr bool allow_private = allow_private_reflection_v<type>;

  static consteval auto collect_members() {
    std::vector<std::meta::info> out;
    std::vector<std::meta::info> visited_vbases;
    append_data_members<^^type>(out, visited_vbases);
    return std::define_static_array(out);
  }

  static constexpr auto members = collect_members();
  static constexpr std::size_t count = members.size();

  static consteval std::string_view struct_name() noexcept {
    static constexpr auto anns =
        annotations_array<std::meta::dealias(^^type)>();
    std::string_view found{};
    std::size_t name_count = 0;
    template for (constexpr auto ann : anns) {
      using ann_t = std::remove_cvref_t<typename[:std::meta::type_of(ann):]>;
      if constexpr (is_struct_name_attr<ann_t>::value) {
        found = ann_t::value;
        ++name_count;
      }
    }
    if (name_count > 1) {
      ::refl::detail::consteval_fail(
          "duplicate struct_name annotation on type");
    }
    return found;
  }

  static consteval auto struct_attrs() noexcept {
    return extract_attrs<std::meta::dealias(^^type)>();
  }

  template <std::size_t I>
  static consteval auto field_attrs() noexcept {
    return extract_attrs<members[I]>();
  }

  template <auto MemberPtr>
  static consteval std::size_t find_member_index() noexcept {
    if constexpr (!std::is_member_object_pointer_v<
                      std::remove_cvref_t<decltype(MemberPtr)>> ||
                  MemberPtr == nullptr) {
      return count;
    }
    else {
      using ptr_owner = typename member_ptr_traits<
          std::remove_cvref_t<decltype(MemberPtr)>>::owner_type;
      if constexpr (!std::is_base_of_v<ptr_owner, type>) {
        return count;
      }
      else {
        constexpr std::meta::info owner_info =
            std::meta::dealias(^^ptr_owner);
        constexpr std::string_view target =
            detail::member_ptr_name<MemberPtr>();
        for (std::size_t i = 0; i < count; ++i) {
          if (std::meta::parent_of(members[i]) == owner_info &&
              std::meta::identifier_of(members[i]) == target) {
            return i;
          }
        }
        return count;
      }
    }
  }

  template <std::size_t I>
  static consteval bool is_required() noexcept {
    return has_attr_if_v<is_required_attr, decltype(field_attrs<I>())>;
  }

  template <std::size_t I>
  static consteval std::string_view raw_name() noexcept {
    return std::meta::identifier_of(members[I]);
  }

 private:
  template <std::size_t... Is>
  static consteval std::array<std::string_view, count> field_names_impl(
      std::index_sequence<Is...>) noexcept {
    return {get_alias_or(field_attrs<Is>(),
                         normalize_member_name(raw_name<Is>()))...};
  }

 public:
  static consteval std::array<std::string_view, count> field_names() noexcept {
    if constexpr (count == 0) {
      return {};
    }
    else {
      return field_names_impl(std::make_index_sequence<count>{});
    }
  }

  template <std::size_t I>
  using field_value_type =
      std::remove_cvref_t<typename[:std::meta::type_of(members[I]):]>;

  template <std::size_t I>
  [[nodiscard]] static constexpr auto& get(type& obj) noexcept {
    return obj.[:members[I]:];
  }

  template <std::size_t I>
  [[nodiscard]] static constexpr const auto& get(const type& obj) noexcept {
    return obj.[:members[I]:];
  }

  template <typename Obj, typename Visitor>
  REFL_FORCE_INLINE static constexpr decltype(auto) visit(Obj& obj,
                                                          Visitor&& visitor) {
    return [&]<std::size_t... Is>(std::index_sequence<Is...>) -> decltype(auto) {
      return std::forward<Visitor>(visitor)(obj.[:members[Is]:]...);
    }(std::make_index_sequence<count>{});
  }
};

}  // namespace refl::detail

#endif  // REFL_HAS_CXX26_REFLECTION
