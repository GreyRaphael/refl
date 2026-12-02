#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

#include <string>

#include "refl/meta.hpp"
#include "refl/type_name.hpp"

namespace sample_ns::inner {

struct Point {
  int x;
  int y;
};

template <typename T>
struct Box {
  T value;
};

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

template <>
struct refl::meta_config<sample_ns::inner::AliasedByConfig> {
  static constexpr std::string_view name = "CustomConfigStruct";
  static constexpr auto fields =
      std::make_tuple(refl::field<&sample_ns::inner::AliasedByConfig::v>());
};

TEST_CASE("type_name and short_type_name") {
  static_assert(refl::type_name<int>() == "int");
  static_assert(refl::short_type_name<int>() == "int");
  static_assert(refl::type_name<sample_ns::inner::Point>() ==
                "sample_ns::inner::Point");
  static_assert(refl::short_type_name<sample_ns::inner::Point>() == "Point");
  static_assert(refl::short_type_name<sample_ns::inner::Box<int>>() ==
                "Box<int>");
  constexpr auto box_point =
      refl::short_type_name<sample_ns::inner::Box<sample_ns::inner::Point>>();
  static_assert(box_point.starts_with("Box<"));
  static_assert(box_point.ends_with("Point>"));

  CHECK(refl::type_name<sample_ns::inner::Point>() ==
        "sample_ns::inner::Point");
  CHECK(refl::short_type_name<sample_ns::inner::Point>() == "Point");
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
