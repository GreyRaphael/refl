#include "refl/type_name.hpp"

#include <string>
#include <string_view>
#include <tuple>
#include <utility>

#include "refl/refl.hpp"

#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

namespace ns1::ns2 {

struct Plain {
  int value;
};

}  // namespace ns1::ns2

namespace sample_ns::inner {

struct Point {
  int x;
  int y;
};

struct Outer {
  struct Inner {
    int z;
  };
};

template <typename T>
struct Box {
  T value;
};

template <refl::fixed_string S>
struct StrTag {};

template <typename Sig>
struct OpHolder {};

struct AliasedByConfig {
  int v;
};

class AliasedIntrusive {
 private:
  friend struct refl::reflect_access;
  static constexpr std::string_view refl_name() noexcept {
    return "IntrusiveAlias";
  }
  static constexpr auto refl_fields() noexcept {
    return std::make_tuple(refl::field<&AliasedIntrusive::x_>());
  }
  int x_{0};
};

}  // namespace sample_ns::inner

namespace {

struct AnonType {
  int a;
};

}  // namespace

template <>
struct refl::meta_config<sample_ns::inner::AliasedByConfig> {
  static constexpr std::string_view name = "CustomConfigStruct";
  static constexpr auto fields =
      std::make_tuple(refl::field<&sample_ns::inner::AliasedByConfig::v>());
};

TEST_CASE("type_name and short_type_name") {
  static_assert(refl::type_name<int>() == "int");
  static_assert(refl::short_type_name<int>() == "int");
  static_assert(refl::type_name<const int&>() == "int");
  static_assert(refl::type_name<volatile int&&>() == "int");

  static_assert(refl::type_name<sample_ns::inner::Point>() ==
                "sample_ns::inner::Point");
  static_assert(refl::short_type_name<sample_ns::inner::Point>() == "Point");
  static_assert(refl::short_type_name<const sample_ns::inner::Point&>() ==
                "Point");
  static_assert(refl::short_type_name<sample_ns::inner::Outer::Inner>() ==
                "Inner");
  static_assert(refl::type_name<sample_ns::inner::Outer::Inner>() ==
                "sample_ns::inner::Outer::Inner");

  static_assert(refl::short_type_name<sample_ns::inner::Box<int>>() ==
                "Box<int>");
  static_assert(
      refl::short_type_name<sample_ns::inner::Box<sample_ns::inner::Point>>() ==
      "Box<sample_ns::inner::Point>");

  // Quoted string literals with `>` and `::` inside NTTPs must not split.
  constexpr auto str_tag_short =
      refl::short_type_name<sample_ns::inner::StrTag<"a>b::c">>();
  static_assert(str_tag_short.starts_with("StrTag<"));
  static_assert(str_tag_short.ends_with('>'));
#if !REFL_COMPILER_MSVC
  static_assert(str_tag_short.find("a>b::c") != std::string_view::npos);
#endif
  static_assert(
      refl::detail::extract_short_name(
          "sample_ns::inner::StrTag<\"a>b::c\">") ==
      "StrTag<\"a>b::c\">");
  static_assert(
      refl::detail::extract_short_name("`anonymous namespace'::Foo") == "Foo");
  static_assert(
      refl::detail::extract_short_name(
          "`void __cdecl foo(void)'::`2'::LocalStruct") == "LocalStruct");

  // Compound pointer, member-pointer, array, and function-sig template types.
  constexpr auto ptr_short = refl::short_type_name<const ns1::ns2::Plain*>();
  static_assert(ptr_short == refl::type_name<const ns1::ns2::Plain*>());
  static_assert(ptr_short.starts_with("const ns1::ns2::Plain"));
  static_assert(ptr_short.ends_with('*'));

  constexpr auto mptr_short = refl::short_type_name<int ns1::ns2::Plain::*>();
  static_assert(mptr_short == refl::type_name<int ns1::ns2::Plain::*>());
  static_assert(mptr_short.find("Plain") != std::string_view::npos);
  static_assert(mptr_short.find('*') != std::string_view::npos);
  static_assert(mptr_short != "*");

  constexpr auto op_short =
      refl::short_type_name<sample_ns::inner::OpHolder<void()>>();
  static_assert(op_short.starts_with("OpHolder<void"));
  static_assert(op_short.ends_with(")>"));

  constexpr auto pair_short = refl::short_type_name<
      std::pair<ns1::ns2::Plain, sample_ns::inner::Point>>();
  static_assert(pair_short.starts_with("pair<"));
  static_assert(pair_short.find("ns1::ns2::Plain") != std::string_view::npos);

  // Anonymous namespace, function-local struct, and lambda types.
  static_assert(refl::short_type_name<AnonType>() == "AnonType");
  struct LocalStruct {
    int v;
  };
  static_assert(refl::short_type_name<LocalStruct>() == "LocalStruct");
  auto lam = [] {};
  static_assert(!refl::type_name<decltype(lam)>().empty());
  static_assert(!refl::short_type_name<decltype(lam)>().empty());

  CHECK(refl::type_name<sample_ns::inner::Point>() ==
        "sample_ns::inner::Point");
  CHECK(refl::short_type_name<sample_ns::inner::Point>() == "Point");
  CHECK(refl::short_type_name<AnonType>() == "AnonType");
  CHECK(refl::short_type_name<LocalStruct>() == "LocalStruct");
}

TEST_CASE("meta struct_name and custom aliases") {
  static_assert(refl::meta<sample_ns::inner::Point>::struct_name() == "Point");
  static_assert(refl::meta<sample_ns::inner::Point>::full_type_name() ==
                "sample_ns::inner::Point");
  static_assert(refl::meta<sample_ns::inner::AliasedByConfig>::struct_name() ==
                "CustomConfigStruct");
  static_assert(refl::meta<sample_ns::inner::AliasedIntrusive>::struct_name() ==
                "IntrusiveAlias");

  CHECK(refl::meta<sample_ns::inner::AliasedByConfig>::struct_name() ==
        "CustomConfigStruct");
}

TEST_CASE("concepts string_like, c_string_type, and container disambiguation") {
  static_assert(refl::string_like<std::string>);
  static_assert(refl::string_like<std::wstring>);
  static_assert(refl::string_like<std::u8string>);
  static_assert(refl::string_like<std::u16string>);
  static_assert(refl::string_like<std::u32string>);
  static_assert(refl::string_like<std::string_view>);
  static_assert(refl::string_like<std::wstring_view>);
  static_assert(refl::string_like<std::u8string_view>);
  static_assert(refl::string_like<std::u16string_view>);
  static_assert(refl::string_like<std::u32string_view>);

  static_assert(!refl::sequence_container<std::wstring>);
  static_assert(!refl::sequence_container<std::u8string>);
  static_assert(!refl::sequence_container<std::u16string>);
  static_assert(!refl::sequence_container<std::u32string>);

  static_assert(refl::c_string_type<const char*>);
  static_assert(refl::c_string_type<const wchar_t*>);
  static_assert(refl::c_string_type<char8_t*>);
  static_assert(!refl::c_string_type<const int*>);
}
