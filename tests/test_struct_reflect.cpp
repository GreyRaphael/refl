#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

#include <array>
#include <cstdint>
#include <deque>
#include <list>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <tuple>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>

#include "refl/meta.hpp"

namespace struct_test {

struct Empty {};

struct Point {
  int x;
  int y;
};

struct NestedInner {
  std::string label;
  double weight;
};

struct ComplexAggregate {
  int id;
  std::string name;
  std::string_view sv;
  std::vector<int> vec;
  std::deque<double> deq;
  std::list<int> lst;
  std::map<std::string, int> mp;
  std::unordered_map<std::string, std::string> ump;
  std::set<int> st;
  std::optional<int> opt;
  std::variant<int, std::string, double> var;
  std::unique_ptr<int> uptr;
  std::shared_ptr<int> sptr;
  std::array<int, 3> arr;
  std::tuple<int, std::string> tup;
  std::pair<int, int> pr;
  NestedInner inner;
  int c_arr[2];
  int ___class;  // keyword escaping via leading ___
};

struct LargeStruct40 {
  int f00, f01, f02, f03, f04, f05, f06, f07, f08, f09;
  int f10, f11, f12, f13, f14, f15, f16, f17, f18, f19;
  int f20, f21, f22, f23, f24, f25, f26, f27, f28, f29;
  int f30, f31, f32, f33, f34, f35, f36, f37, f38, f39;
};

struct MoveOnlyStruct {
  int id;
  std::unique_ptr<int> ptr;
};

}  // namespace struct_test

TEST_CASE("non-reflectable primitive and std container exclusions") {
  static_assert(!refl::reflectable<int>);
  static_assert(!refl::reflectable<bool>);
  static_assert(!refl::reflectable<char>);
  static_assert(!refl::reflectable<std::string>);
  static_assert(!refl::reflectable<std::string_view>);
  static_assert(!refl::reflectable<std::vector<int>>);
  static_assert(!refl::reflectable<std::map<std::string, int>>);
  static_assert(!refl::reflectable<std::set<int>>);
  static_assert(!refl::reflectable<std::optional<int>>);
  static_assert(!refl::reflectable<std::variant<int, double>>);
  static_assert(!refl::reflectable<std::unique_ptr<int>>);
  static_assert(!refl::reflectable<std::shared_ptr<int>>);
  static_assert(!refl::reflectable<std::tuple<int, int>>);
  static_assert(!refl::reflectable<std::pair<int, int>>);
  static_assert(!refl::reflectable<std::array<int, 3>>);
  static_assert(!refl::reflectable<int[3]>);
}

TEST_CASE("empty and constexpr aggregate reflection") {
  static_assert(refl::reflectable<struct_test::Empty>);
  static_assert(refl::field_count_v<struct_test::Empty> == 0);
  static_assert(refl::meta<struct_test::Empty>::names.empty());

  static_assert(refl::reflectable<struct_test::Point>);
  static_assert(refl::field_count_v<struct_test::Point> == 2);
  static_assert(refl::field_name<struct_test::Point, 0>() == "x");
  static_assert(refl::field_name<struct_test::Point, 1>() == "y");
  static_assert(refl::index_of<struct_test::Point, "x">() == 0);
  static_assert(refl::index_of<struct_test::Point, "y">() == 1);
  static_assert(refl::index_of<&struct_test::Point::x>() == 0);
  static_assert(refl::index_of<&struct_test::Point::y>() == 1);
  static_assert(refl::find_field_index<struct_test::Point>("y") == 1);
  static_assert(!refl::find_field_index<struct_test::Point>("z").has_value());

  static_assert(
      std::same_as<refl::meta<struct_test::Point>::field_types,
                   std::tuple<int, int>>);

  constexpr struct_test::Point cpt{11, 22};
  static_assert(refl::get<0>(cpt) == 11);
  static_assert(refl::get<"y">(cpt) == 22);
  static_assert(std::get<1>(refl::to_tuple(cpt)) == 22);

  struct_test::Point pt{1, 2};
  refl::get<"x">(pt) = 100;
  std::get<1>(refl::tie_fields(pt)) = 200;
  CHECK(pt.x == 100);
  CHECK(pt.y == 200);
  CHECK(refl::index_of(pt, pt.y) == 1);
  CHECK(refl::name_of(pt, pt.x) == "x");
  int unrelated = 0;
  CHECK(refl::index_of(pt, unrelated) == 2);
  CHECK(refl::name_of(pt, unrelated).empty());
}

TEST_CASE("complex 19-field aggregate, raw_name vs name, and const access") {
  using M = refl::meta<struct_test::ComplexAggregate>;
  static_assert(M::count == 19);
  static_assert(decltype(M::name_map)::use_hash);
  static_assert(M::names[0] == "id");
  static_assert(M::names[10] == "var");
  static_assert(M::names[16] == "inner");
  static_assert(M::names[17] == "c_arr");
  static_assert(M::names[18] == "class");
  static_assert(M::field_info<18>::raw_name == "___class");
  static_assert(M::field_info<18>::name == "class");
  static_assert(refl::index_of<&struct_test::ComplexAggregate::___class>() == 18);

  struct_test::ComplexAggregate obj{};
  obj.id = 7;
  obj.inner = {"ok", 3.5};
  obj.___class = 42;
  const auto& cobj = obj;
  CHECK(refl::get<0>(cobj) == 7);
  CHECK(refl::get<"inner">(cobj).label == "ok");
  CHECK(refl::get<"class">(cobj) == 42);
  CHECK(refl::name_of(cobj, cobj.___class) == "class");
}

TEST_CASE("large struct > 32 fields jump table and move-only to_tuple") {
  using M = refl::meta<struct_test::LargeStruct40>;
  static_assert(M::count == 40);
  static_assert(decltype(M::name_map)::use_hash);
  static_assert(M::name_map.find("f00") == 0);
  static_assert(M::name_map.find("f39") == 39);

  struct_test::LargeStruct40 big{};
  for (size_t i = 0; i < M::count; ++i) {
    CHECK(refl::dispatch_by_index(big, i, [i](auto& f) {
      f = static_cast<int>(i * 3);
    }));
  }
  CHECK(big.f00 == 0);
  CHECK(big.f33 == 99);
  CHECK(big.f39 == 117);

  struct_test::MoveOnlyStruct m{5, std::make_unique<int>(88)};
  auto moved_tp = refl::to_tuple(std::move(m));
  CHECK(std::get<0>(moved_tp) == 5);
  REQUIRE(std::get<1>(moved_tp) != nullptr);
  CHECK(*std::get<1>(moved_tp) == 88);
}
