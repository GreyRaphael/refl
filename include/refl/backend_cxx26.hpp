#pragma once

#include "refl/config.hpp"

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

namespace refl {

// Explicit opt-in trait for reflecting private/protected members in C++26 mode.
// By default, C++26 reflection uses access_context::current() so private state
// is not leaked unintentionally into serialization or generic reflection.
template <typename T>
inline constexpr bool allow_private_reflection_v = false;

namespace detail {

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
  using base_t = std::remove_cvref_t<typename[:std::meta::type_of(Base):]>;
  if constexpr (skip_base_v<base_t>) {
    return true;
  }
  else if constexpr (has_annotation<Base, is_skip_base_attr>()) {
    return true;
  }
  else {
    return has_annotation<std::meta::type_of(Base), is_skip_base_attr>();
  }
}

template <std::meta::info Member>
consteval bool should_skip_member() noexcept {
  return has_annotation<Member, is_skip_attr>();
}

template <std::meta::info Member>
consteval auto extract_member_attrs() noexcept {
  static constexpr auto anns = annotations_array<Member>();
  return [&]<size_t... Is>(std::index_sequence<Is...>) {
    auto single = []<size_t K>() consteval {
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

template <std::meta::info Type, bool AllowPrivate>
consteval void append_data_members(std::vector<std::meta::info>& out) {
  constexpr auto ctx = AllowPrivate ? std::meta::access_context::unchecked()
                                    : std::meta::access_context::current();
  static constexpr auto bases =
      std::define_static_array(std::meta::bases_of(Type, ctx));
  template for (constexpr auto base : bases) {
    if constexpr (!should_skip_base<base>()) {
      append_data_members<std::meta::type_of(base), AllowPrivate>(out);
    }
  }

  static constexpr auto direct_members =
      std::define_static_array(std::meta::nonstatic_data_members_of(Type, ctx));
  template for (constexpr auto member : direct_members) {
    if constexpr (!should_skip_member<member>()) {
      out.push_back(member);
    }
  }
}

template <typename T>
struct backend_cxx26 {
  using type = std::remove_cvref_t<T>;
  static constexpr bool allow_private = allow_private_reflection_v<type>;

  static consteval auto collect_members() {
    std::vector<std::meta::info> out;
    append_data_members<^^type, allow_private>(out);
    return std::define_static_array(out);
  }

  static constexpr auto members = collect_members();
  static constexpr size_t count = members.size();

  static consteval std::string_view struct_name() noexcept {
    static constexpr auto anns = annotations_array<^^type>();
    template for (constexpr auto ann : anns) {
      using ann_t = std::remove_cvref_t<typename[:std::meta::type_of(ann):]>;
      if constexpr (is_struct_name_attr<ann_t>::value) {
        return ann_t::value;
      }
    }
    return {};
  }

  template <size_t I>
  static consteval auto field_attrs() noexcept {
    return extract_member_attrs<members[I]>();
  }

  template <size_t I>
  static consteval bool is_required() noexcept {
    return has_attr_v<required_t, decltype(field_attrs<I>())>;
  }

  template <size_t I>
  static consteval std::string_view raw_name() noexcept {
    return std::meta::identifier_of(members[I]);
  }

 private:
  template <size_t... Is>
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

  template <size_t I>
  using field_value_type =
      std::remove_cvref_t<typename[:std::meta::type_of(members[I]):]>;

  template <size_t I>
  [[nodiscard]] static constexpr auto& get(type& obj) noexcept {
    return obj.[:members[I]:];
  }

  template <size_t I>
  [[nodiscard]] static constexpr const auto& get(const type& obj) noexcept {
    return obj.[:members[I]:];
  }

  template <typename Obj, typename Visitor>
  REFL_FORCE_INLINE static constexpr decltype(auto) visit(Obj& obj,
                                                          Visitor&& visitor) {
    return [&]<size_t... Is>(std::index_sequence<Is...>) -> decltype(auto) {
      return std::forward<Visitor>(visitor)(obj.[:members[Is]:]...);
    }(std::make_index_sequence<count>{});
  }
};

}  // namespace detail
}  // namespace refl

#endif  // REFL_HAS_CXX26_REFLECTION
