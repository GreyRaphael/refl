#pragma once

#include <array>
#include <concepts>
#include <cstddef>
#include <memory>
#include <optional>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>
#include <variant>

namespace refl {

namespace detail {

template <template <typename...> class Template, typename T>
struct is_specialization_of : std::false_type {};

template <template <typename...> class Template, typename... Args>
struct is_specialization_of<Template, Template<Args...>> : std::true_type {};

template <template <typename...> class Template, typename T>
inline constexpr bool is_specialization_of_v =
    is_specialization_of<Template, std::remove_cvref_t<T>>::value;

template <typename T>
struct is_std_array : std::false_type {};

template <typename T, std::size_t N>
struct is_std_array<std::array<T, N>> : std::true_type {};

template <typename T>
struct is_std_span : std::false_type {};

template <typename T, std::size_t Extent>
struct is_std_span<std::span<T, Extent>> : std::true_type {};

template <typename T>
inline constexpr bool is_char_v = false;
template <> inline constexpr bool is_char_v<char> = true;
template <> inline constexpr bool is_char_v<wchar_t> = true;
template <> inline constexpr bool is_char_v<char8_t> = true;
template <> inline constexpr bool is_char_v<char16_t> = true;
template <> inline constexpr bool is_char_v<char32_t> = true;

template <typename T>
struct is_basic_string : std::false_type {};

template <typename CharT, typename Traits, typename Alloc>
  requires is_char_v<CharT>
struct is_basic_string<std::basic_string<CharT, Traits, Alloc>>
    : std::true_type {};

template <typename T>
struct is_basic_string_view : std::false_type {};

template <typename CharT, typename Traits>
  requires is_char_v<CharT>
struct is_basic_string_view<std::basic_string_view<CharT, Traits>>
    : std::true_type {};

template <typename T>
inline constexpr bool is_c_string_ptr_v = false;

template <typename CharT>
  requires is_char_v<std::remove_const_t<CharT>>
inline constexpr bool is_c_string_ptr_v<CharT*> = true;

}  // namespace detail

template <typename T>
concept char_type = detail::is_char_v<std::remove_cvref_t<T>>;

template <typename T>
concept bool_type = std::same_as<std::remove_cvref_t<T>, bool>;

template <typename T>
concept integral_type =
    std::integral<std::remove_cvref_t<T>> && !bool_type<T> && !char_type<T>;

template <typename T>
concept floating_type = std::floating_point<std::remove_cvref_t<T>>;

template <typename T>
concept arithmetic_type = integral_type<T> || floating_type<T>;

template <typename T>
concept enum_type = std::is_enum_v<std::remove_cvref_t<T>>;

template <typename T>
concept string_type =
    detail::is_basic_string<std::remove_cvref_t<T>>::value;

template <typename T>
concept string_view_type =
    detail::is_basic_string_view<std::remove_cvref_t<T>>::value;

template <typename T>
concept c_string_type =
    detail::is_c_string_ptr_v<std::remove_cvref_t<T>>;

template <typename T>
concept string_like = string_type<T> || string_view_type<T>;

template <typename T>
concept optional_type = detail::is_specialization_of_v<std::optional, T>;

template <typename T>
concept unique_ptr_type = detail::is_specialization_of_v<std::unique_ptr, T>;

template <typename T>
concept shared_ptr_type = detail::is_specialization_of_v<std::shared_ptr, T>;

template <typename T>
concept smart_ptr_type = unique_ptr_type<T> || shared_ptr_type<T>;

template <typename T>
concept variant_type = detail::is_specialization_of_v<std::variant, T>;

template <typename T>
concept pair_type = detail::is_specialization_of_v<std::pair, T>;

template <typename T>
concept tuple_type = detail::is_specialization_of_v<std::tuple, T>;

template <typename T>
concept std_array_type = detail::is_std_array<std::remove_cvref_t<T>>::value;

template <typename T>
concept c_array_type =
    std::is_array_v<std::remove_cvref_t<T>> &&
    (std::extent_v<std::remove_cvref_t<T>> > 0);

template <typename T>
concept span_type = detail::is_std_span<std::remove_cvref_t<T>>::value;

template <typename T>
concept fixed_array_type =
    std_array_type<T> || c_array_type<T> || span_type<T>;

template <typename T>
concept map_container =
    std::ranges::range<std::remove_cvref_t<T>> && !string_like<T> &&
    !fixed_array_type<T> && requires(const std::remove_cvref_t<T>& c) {
      typename std::remove_cvref_t<T>::key_type;
      typename std::remove_cvref_t<T>::mapped_type;
      c.size();
    };

template <typename T>
concept set_container =
    std::ranges::range<std::remove_cvref_t<T>> && !string_like<T> &&
    !fixed_array_type<T> && !map_container<T> &&
    requires(const std::remove_cvref_t<T>& c) {
      typename std::remove_cvref_t<T>::key_type;
      typename std::remove_cvref_t<T>::value_type;
      c.size();
    };

template <typename T>
concept sequence_container =
    std::ranges::forward_range<std::remove_cvref_t<T>> && !string_like<T> &&
    !fixed_array_type<T> && !map_container<T> && !set_container<T> &&
    requires(std::remove_cvref_t<T>& c,
             typename std::remove_cvref_t<T>::value_type v) {
      typename std::remove_cvref_t<T>::value_type;
      c.push_back(std::move(v));
    };

// Generic expected<void, E>-like short-circuit protocol.
// Automatically adapts std::expected, iguana::expected, tl::expected, etc.,
// and can be explicitly specialized for custom result types.
template <typename T>
struct expected_traits {
  static constexpr bool is_expected_void = false;
};

namespace detail {

template <typename T, typename U>
struct expected_rebind_impl {
  using type = void;
};

template <template <typename, typename> class Exp, typename T, typename E,
          typename U>
struct expected_rebind_impl<Exp<T, E>, U> {
  using type = Exp<U, E>;
};

template <typename T, typename U>
struct expected_rebind {
  using type = typename expected_rebind_impl<T, U>::type;
};

template <typename T, typename U>
  requires requires { typename T::template rebind<U>; }
struct expected_rebind<T, U> {
  using type = typename T::template rebind<U>;
};

template <typename T>
concept basic_expected_void_shape =
    requires(const T& ce, T&& mv) {
      typename T::value_type;
      typename T::error_type;
      requires std::same_as<typename T::value_type, void>;
      { static_cast<bool>(ce) } -> std::same_as<bool>;
      ce.error();
      std::move(mv).error();
    } && std::default_initializable<T>;

}  // namespace detail

template <typename T>
  requires detail::basic_expected_void_shape<T> &&
           requires { typename T::unexpected_type; } &&
           (!std::same_as<typename detail::expected_rebind<T, bool>::type,
                          void>) &&
           std::constructible_from<
               typename detail::expected_rebind<T, bool>::type, bool> &&
           std::constructible_from<typename T::unexpected_type,
                                   typename T::error_type> &&
           std::constructible_from<
               typename detail::expected_rebind<T, bool>::type,
               typename T::unexpected_type>
struct expected_traits<T> {
  static constexpr bool is_expected_void = true;
  using error_type = typename T::error_type;
  using bool_result_type = typename detail::expected_rebind<T, bool>::type;

  static constexpr bool has_value(const T& e) noexcept {
    return static_cast<bool>(e);
  }

  static constexpr bool_result_type make_value(bool v) {
    return bool_result_type(v);
  }

  static constexpr bool_result_type make_error(error_type&& err) {
    return bool_result_type(typename T::unexpected_type(std::move(err)));
  }

  static constexpr bool_result_type make_error(const error_type& err) {
    return bool_result_type(typename T::unexpected_type(err));
  }
};

template <typename T>
concept expected_void_like =
    expected_traits<std::remove_cvref_t<T>>::is_expected_void;

}  // namespace refl
