#pragma once

#include <concepts>
#include <cstddef>
#include <string_view>
#include <tuple>
#include <type_traits>

#include "refl/attrs.hpp"
#include "refl/config.hpp"

namespace refl {

// Primary template left undefined; specialize for non-aggregates or custom
// field metadata (aliases, skipped fields, schema tags, custom name, etc.).
template <typename T>
struct meta_config;

template <typename T>
concept has_meta_config = requires { meta_config<std::remove_cvref_t<T>>::fields; };

template <typename T>
concept has_meta_config_name = requires {
  { meta_config<std::remove_cvref_t<T>>::name } -> std::convertible_to<std::string_view>;
};

// Macro-free extension point for intrusive / private-member reflection.
// Classes can expose `static constexpr auto refl_fields()` (and optionally
// `static constexpr std::string_view refl_name()`) and declare
// `friend struct refl::reflect_access;`.
struct reflect_access {
  template <typename T>
  static constexpr auto fields()
    requires requires { std::remove_cvref_t<T>::refl_fields(); }
  {
    return std::remove_cvref_t<T>::refl_fields();
  }

  template <typename T>
  static constexpr std::string_view name()
    requires requires {
      { std::remove_cvref_t<T>::refl_name() } -> std::convertible_to<std::string_view>;
    }
  {
    return std::remove_cvref_t<T>::refl_name();
  }
};

template <typename T>
concept has_intrusive_meta = requires { reflect_access::fields<T>(); };

template <typename T>
concept has_intrusive_name = requires { reflect_access::name<T>(); };

template <typename Ptr>
struct member_ptr_traits;

template <typename MemberT, typename OwnerT>
struct member_ptr_traits<MemberT OwnerT::*> {
  using owner_type = OwnerT;
  using value_type = MemberT;
};

namespace detail {

template <auto V>
consteval std::string_view raw_nttp_signature() noexcept {
#if REFL_COMPILER_MSVC
  return __FUNCSIG__;
#else
  return __PRETTY_FUNCTION__;
#endif
}

constexpr bool is_ident_char(char c) noexcept {
  return c == '_' || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
         (c >= '0' && c <= '9');
}

constexpr std::string_view trim_trailing_non_ident(
    std::string_view sv) noexcept {
  size_t len = sv.size();
  while (len > 0 && !is_ident_char(sv[len - 1])) {
    --len;
  }
  return sv.substr(0, len);
}

#if REFL_COMPILER_MSVC
template <typename Ptr>
struct msvc_member_ptr_box {
  Ptr ptr;
};

template <typename Ptr>
msvc_member_ptr_box(Ptr) -> msvc_member_ptr_box<Ptr>;

template <typename T>
struct msvc_fake_owner {
  inline static std::remove_cvref_t<T> value{};
};

template <auto MemberPtr>
inline constexpr auto msvc_wrapped_member_ptr = msvc_member_ptr_box{
    &(msvc_fake_owner<
        typename member_ptr_traits<decltype(MemberPtr)>::owner_type>::value.*
      MemberPtr)};

template <auto Box>
consteval std::string_view msvc_extract_ptr_name() noexcept {
  constexpr std::string_view sig = __FUNCSIG__;
  constexpr auto end = sig.rfind("}>");
  constexpr auto body = sig.substr(0, end);
  constexpr auto arrow = body.rfind("->");
  constexpr std::string_view raw_tail =
      (arrow != std::string_view::npos)
          ? body.substr(arrow + 2)
          : body.substr(body.find_last_of(".:") + 1);
  return trim_trailing_non_ident(raw_tail);
}
#endif

template <auto Ptr>
consteval std::string_view member_ptr_name() noexcept {
#if REFL_COMPILER_MSVC
  if constexpr (std::is_member_object_pointer_v<decltype(Ptr)> &&
                std::is_default_constructible_v<
                    typename member_ptr_traits<decltype(Ptr)>::owner_type>) {
    return msvc_extract_ptr_name<msvc_wrapped_member_ptr<Ptr>>();
  }
#endif
  constexpr std::string_view sample = raw_nttp_signature<0>();
  constexpr size_t prefix_len = sample.find('0');
  constexpr size_t suffix_len = sample.size() - prefix_len - 1;
  constexpr std::string_view raw = raw_nttp_signature<Ptr>();
  constexpr std::string_view body =
      raw.substr(prefix_len, raw.size() - prefix_len - suffix_len);

  constexpr size_t colon_pos = body.rfind("::");
  constexpr std::string_view tail =
      (colon_pos == std::string_view::npos) ? body : body.substr(colon_pos + 2);

  return trim_trailing_non_ident(tail);
}

constexpr std::string_view normalize_member_name(
    std::string_view name) noexcept {
  if (name.size() > 3 && name[0] == '_' && name[1] == '_' && name[2] == '_') {
    name.remove_prefix(3);
  }
  return name;
}

}  // namespace detail

template <auto MemberPtr, typename... Attrs>
struct field_descriptor {
  using owner_type = typename member_ptr_traits<
      std::remove_cvref_t<decltype(MemberPtr)>>::owner_type;
  using value_type = typename member_ptr_traits<
      std::remove_cvref_t<decltype(MemberPtr)>>::value_type;
  using attrs_type = std::tuple<Attrs...>;

  static constexpr auto member_ptr = MemberPtr;
  attrs_type attrs{};

  static constexpr bool is_skipped = has_attr_v<skip_t, attrs_type>;
  static constexpr bool is_required = has_attr_v<required_t, attrs_type>;

  // Kept as consteval functions (not static data members) for MSVC 17.8+ compatibility.
  static consteval std::string_view raw_name() noexcept {
    return detail::member_ptr_name<MemberPtr>();
  }

  static consteval std::string_view effective_name() noexcept {
    return get_alias_or(attrs_type{}, detail::normalize_member_name(raw_name()));
  }

  template <typename Obj>
    requires requires(Obj& obj) { obj.*MemberPtr; }
  [[nodiscard]] static constexpr auto& get(Obj& obj) noexcept {
    return obj.*MemberPtr;
  }
};

template <auto MemberPtr, typename... Attrs>
[[nodiscard]] consteval auto field(Attrs... attrs) noexcept {
  return field_descriptor<MemberPtr, Attrs...>{std::tuple<Attrs...>{attrs...}};
}

}  // namespace refl
