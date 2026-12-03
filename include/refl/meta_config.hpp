#pragma once

#include <concepts>
#include <cstddef>
#include <string_view>
#include <tuple>
#include <type_traits>

#include "refl/attrs.hpp"
#include "refl/config.hpp"

namespace refl {

template <auto MemberPtr, typename... Attrs>
  requires std::is_member_object_pointer_v<
               std::remove_cvref_t<decltype(MemberPtr)>> &&
           (MemberPtr != nullptr)
struct field_descriptor;

namespace detail {

template <typename T>
struct is_field_descriptor : std::false_type {};

template <auto MemberPtr, typename... Attrs>
struct is_field_descriptor<field_descriptor<MemberPtr, Attrs...>>
    : std::true_type {};

template <typename Tuple>
struct is_field_descriptor_tuple : std::false_type {};

template <typename... Ts>
struct is_field_descriptor_tuple<std::tuple<Ts...>>
    : std::bool_constant<(is_field_descriptor<std::remove_cvref_t<Ts>>::value &&
                          ...)> {};

template <typename Tuple>
struct is_std_tuple : std::false_type {};

template <typename... Ts>
struct is_std_tuple<std::tuple<Ts...>> : std::true_type {};

template <typename V>
concept safe_static_name =
    std::same_as<std::remove_cvref_t<V>, std::string_view> ||
    std::same_as<std::remove_cvref_t<V>, const char*> ||
    (std::is_lvalue_reference_v<V> &&
     ((std::is_bounded_array_v<std::remove_reference_t<V>> &&
       std::same_as<
           std::remove_cv_t<std::remove_extent_t<std::remove_reference_t<V>>>,
           char>) ||
      requires(V v) {
        { v.view() } -> std::same_as<std::string_view>;
      }));

}  // namespace detail

// Primary template left undefined; specialize for non-aggregates or custom
// field metadata (aliases, skipped fields, schema tags, custom name, etc.).
template <typename T>
struct meta_config;

template <typename T>
concept has_meta_config = requires {
  meta_config<std::remove_cvref_t<T>>::fields;
} && detail::is_field_descriptor_tuple<
    std::remove_cvref_t<decltype(meta_config<std::remove_cvref_t<T>>::fields)>>::value;

template <typename T>
concept has_meta_config_name = requires {
  { meta_config<std::remove_cvref_t<T>>::name } -> detail::safe_static_name;
};

template <typename T>
concept has_meta_config_attrs = requires {
  meta_config<std::remove_cvref_t<T>>::attrs;
} && detail::is_std_tuple<
    std::remove_cvref_t<decltype(meta_config<std::remove_cvref_t<T>>::attrs)>>::value;

// Macro-free extension point for intrusive / private-member reflection.
// Classes can expose `static constexpr auto refl_fields()` (and optionally
// `static constexpr std::string_view refl_name()` / `refl_attrs()`) and
// declare `friend struct refl::reflect_access;`.
struct reflect_access {
  template <typename T>
  static constexpr auto fields()
    requires requires { std::remove_cvref_t<T>::refl_fields(); } &&
             detail::is_field_descriptor_tuple<
                 std::remove_cvref_t<decltype(std::remove_cvref_t<T>::refl_fields())>>::value
  {
    return std::remove_cvref_t<T>::refl_fields();
  }

  template <typename T>
  static constexpr std::string_view name()
    requires requires {
      { std::remove_cvref_t<T>::refl_name() } -> detail::safe_static_name;
    }
  {
    return std::string_view(std::remove_cvref_t<T>::refl_name());
  }

  template <typename T>
  static constexpr auto attrs()
    requires requires { std::remove_cvref_t<T>::refl_attrs(); } &&
             detail::is_std_tuple<
                 std::remove_cvref_t<decltype(std::remove_cvref_t<T>::refl_attrs())>>::value
  {
    return std::remove_cvref_t<T>::refl_attrs();
  }
};

template <typename T>
concept has_intrusive_meta = requires { reflect_access::fields<T>(); };

template <typename T>
concept has_intrusive_name = requires { reflect_access::name<T>(); };

template <typename T>
concept has_intrusive_attrs = requires { reflect_access::attrs<T>(); };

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
  std::size_t len = sv.size();
  while (len > 0 && !is_ident_char(sv[len - 1])) {
    --len;
  }
  return sv.substr(0, len);
}

// Zero-SIOF compile-time member address source: initializes `dummy` (never
// `value`), so T's constructor and destructor never run at runtime and no
// global runtime object storage is emitted when used inside consteval.
template <typename T, bool = std::is_trivially_destructible_v<T>>
struct fake_union {
  union storage {
    char dummy{};
    T value;
    constexpr storage() noexcept : dummy{} {}
#if REFL_COMPILER_MSVC
    constexpr ~storage() noexcept = default;
#else
    constexpr ~storage() noexcept {}
#endif
  };
  inline static constexpr storage instance{};
};

#if REFL_COMPILER_MSVC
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

template <typename Ptr>
struct msvc_member_ptr_box {
  Ptr ptr;
};

template <typename Ptr>
msvc_member_ptr_box(Ptr) -> msvc_member_ptr_box<Ptr>;

template <auto MemberPtr>
inline constexpr auto msvc_wrapped_member_ptr = msvc_member_ptr_box{
    &(fake_union<std::remove_cvref_t<
          typename member_ptr_traits<decltype(MemberPtr)>::owner_type>>::
          instance.value.*MemberPtr)};

template <auto Box>
consteval std::string_view msvc_extract_ptr_name() noexcept {
  constexpr std::string_view sig = __FUNCSIG__;
  constexpr auto end = sig.rfind("}>");
  if constexpr (end == std::string_view::npos) {
    ::refl::detail::consteval_fail("failed to parse MSVC member pointer sig");
    return {};
  }
  else {
    constexpr auto body = sig.substr(0, end);
    constexpr auto arrow = body.rfind("->");
    if constexpr (arrow != std::string_view::npos) {
      return trim_trailing_non_ident(body.substr(arrow + 2));
    }
    else {
      constexpr auto sep = body.find_last_of(".:");
      if constexpr (sep == std::string_view::npos) {
        ::refl::detail::consteval_fail("failed to locate MSVC member separator");
        return {};
      }
      else {
        return trim_trailing_non_ident(body.substr(sep + 1));
      }
    }
  }
}
#endif

inline constexpr sig_slice nttp_sig_bounds = compute_sig_slice(
    raw_nttp_signature<0>(), raw_nttp_signature<1>(), "0", "1");

template <auto Ptr>
consteval std::string_view member_ptr_name() noexcept {
#if REFL_COMPILER_MSVC
  if constexpr (std::is_member_object_pointer_v<decltype(Ptr)>) {
    return msvc_extract_ptr_name<msvc_wrapped_member_ptr<Ptr>>();
  }
  else {
#endif
    constexpr std::string_view body = slice_sig(
        raw_nttp_signature<Ptr>(), nttp_sig_bounds,
        "failed to slice NTTP member signature");

    constexpr std::size_t colon_pos = body.rfind("::");
    constexpr std::string_view tail =
        (colon_pos == std::string_view::npos) ? body : body.substr(colon_pos + 2);

    return trim_trailing_non_ident(tail);
#if REFL_COMPILER_MSVC
  }
#endif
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
  requires std::is_member_object_pointer_v<
               std::remove_cvref_t<decltype(MemberPtr)>> &&
           (MemberPtr != nullptr)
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
  requires std::is_member_object_pointer_v<
               std::remove_cvref_t<decltype(MemberPtr)>> &&
           (MemberPtr != nullptr)
[[nodiscard]] consteval auto field(Attrs... attrs) noexcept {
  return field_descriptor<MemberPtr, Attrs...>{std::tuple<Attrs...>{attrs...}};
}

}  // namespace refl
