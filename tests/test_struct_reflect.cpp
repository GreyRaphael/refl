#include "refl/refl.hpp"

#include <array>
#include <atomic>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <list>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <thread>
#include <tuple>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>

#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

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

struct OffsetZeroInner {
  int first;
  int second;
};

struct OffsetZeroOuter {
  OffsetZeroInner inner;
  int tail;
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

struct EscapeEdge {
  int ___;
  int ____x;
  int ___type;
};

struct Struct1 {
  int f0;
};

struct Struct8 {
  int f0, f1, f2, f3, f4, f5, f6, f7;
};

struct Struct9 {
  int f0, f1, f2, f3, f4, f5, f6, f7, f8;
};

struct Struct32 {
  int f00, f01, f02, f03, f04, f05, f06, f07;
  int f08, f09, f10, f11, f12, f13, f14, f15;
  int f16, f17, f18, f19, f20, f21, f22, f23;
  int f24, f25, f26, f27, f28, f29, f30, f31;
};

struct Struct33 {
  int f00, f01, f02, f03, f04, f05, f06, f07;
  int f08, f09, f10, f11, f12, f13, f14, f15;
  int f16, f17, f18, f19, f20, f21, f22, f23;
  int f24, f25, f26, f27, f28, f29, f30, f31;
  int f32;
};

struct LargeStruct40 {
  int f00, f01, f02, f03, f04, f05, f06, f07, f08, f09;
  int f10, f11, f12, f13, f14, f15, f16, f17, f18, f19;
  int f20, f21, f22, f23, f24, f25, f26, f27, f28, f29;
  int f30, f31, f32, f33, f34, f35, f36, f37, f38, f39;
};

struct Struct64 {
  int f00, f01, f02, f03, f04, f05, f06, f07, f08, f09, f10, f11, f12, f13, f14, f15;
  int f16, f17, f18, f19, f20, f21, f22, f23, f24, f25, f26, f27, f28, f29, f30, f31;
  int f32, f33, f34, f35, f36, f37, f38, f39, f40, f41, f42, f43, f44, f45, f46, f47;
  int f48, f49, f50, f51, f52, f53, f54, f55, f56, f57, f58, f59, f60, f61, f62, f63;
};

struct Struct128 {
  int f000, f001, f002, f003, f004, f005, f006, f007, f008, f009, f010, f011, f012, f013, f014, f015;
  int f016, f017, f018, f019, f020, f021, f022, f023, f024, f025, f026, f027, f028, f029, f030, f031;
  int f032, f033, f034, f035, f036, f037, f038, f039, f040, f041, f042, f043, f044, f045, f046, f047;
  int f048, f049, f050, f051, f052, f053, f054, f055, f056, f057, f058, f059, f060, f061, f062, f063;
  int f064, f065, f066, f067, f068, f069, f070, f071, f072, f073, f074, f075, f076, f077, f078, f079;
  int f080, f081, f082, f083, f084, f085, f086, f087, f088, f089, f090, f091, f092, f093, f094, f095;
  int f096, f097, f098, f099, f100, f101, f102, f103, f104, f105, f106, f107, f108, f109, f110, f111;
  int f112, f113, f114, f115, f116, f117, f118, f119, f120, f121, f122, f123, f124, f125, f126, f127;
};

struct Fields129 {
  int f000, f001, f002, f003, f004, f005, f006, f007, f008, f009, f010, f011, f012, f013, f014, f015;
  int f016, f017, f018, f019, f020, f021, f022, f023, f024, f025, f026, f027, f028, f029, f030, f031;
  int f032, f033, f034, f035, f036, f037, f038, f039, f040, f041, f042, f043, f044, f045, f046, f047;
  int f048, f049, f050, f051, f052, f053, f054, f055, f056, f057, f058, f059, f060, f061, f062, f063;
  int f064, f065, f066, f067, f068, f069, f070, f071, f072, f073, f074, f075, f076, f077, f078, f079;
  int f080, f081, f082, f083, f084, f085, f086, f087, f088, f089, f090, f091, f092, f093, f094, f095;
  int f096, f097, f098, f099, f100, f101, f102, f103, f104, f105, f106, f107, f108, f109, f110, f111;
  int f112, f113, f114, f115, f116, f117, f118, f119, f120, f121, f122, f123, f124, f125, f126, f127;
  int f128;
};

struct MoveOnlyStruct {
  int id;
  std::unique_ptr<int> ptr;
};

struct ArrayTupleStruct {
  int arr1d[3];
  int mat2d[2][3];
  std::unique_ptr<int> move_arr[2];
};

struct EmptyBase {};
struct DerivedEmpty : EmptyBase {
  int x;
};

struct NonEmptyBase {
  int b;
};
struct DerivedNonEmpty : NonEmptyBase {
  int x;
};

struct VolStruct {
  int x;
};

union PlainUnion {
  int a;
  double b;
};

struct ExcludedBits {
  unsigned a : 3;
  unsigned b : 5;
};

struct ExcludedAnonUnion {
  int tag;
  union {
    int i;
    double d;
  };
};

struct HasRefMember {
  int& ref;
};

struct NoDefaultStruct {
  NoDefaultStruct() = delete;
  int x;
};

struct EmptyTagA {};
struct EmptyTagB {};

struct WithEmptyMember {
  EmptyTagA tag;
  int x;
};

struct TrailingEmpty {
  int x;
  EmptyTagA tag;
};

struct NoUniqueAddr {
  [[no_unique_address]] EmptyTagA a;
  [[no_unique_address]] EmptyTagB b;
  int val;
};

struct NonMovableExplicit {
  NonMovableExplicit() = default;
  explicit NonMovableExplicit(int v) : v_(v) {}
  NonMovableExplicit(const NonMovableExplicit&) = delete;
  NonMovableExplicit(NonMovableExplicit&&) = delete;
  int v_{7};
};

struct WithNonMovableExplicit {
  NonMovableExplicit first;
  int second;
};

// Bases/members with unconstrained converting constructors must not confuse
// base-class detection.
struct AnyCtor {
  AnyCtor() = default;
  template <typename U>
  AnyCtor(U&&) {}
};

struct AnyConstRefCtor {
  AnyConstRefCtor() = default;
  template <typename U>
  AnyConstRefCtor(const U&) {}
};

struct AnyByValCtor {
  AnyByValCtor() = default;
  template <typename U>
  AnyByValCtor(U) {}
};

struct ExplicitAnyCtor {
  ExplicitAnyCtor() = default;
  template <typename U>
  explicit ExplicitAnyCtor(U&&) {}
};

struct DerivedAnyCtor : AnyCtor {
  int x;
};
struct DerivedAnyConstRef : AnyConstRefCtor {
  int x;
};
struct DerivedAnyByVal : AnyByValCtor {
  int x;
};
struct DerivedExplicitAny : ExplicitAnyCtor {
  int x;
};

struct HasAnyCtorMember {
  AnyCtor m;
  int x;
};
struct HasAnyConstRefMember {
  AnyConstRefCtor m;
  int x;
};

struct InterleavedEmptyAndArray {
  EmptyTagA e1;
  int a;
  EmptyTagB e2;
  int arr[3];
  int tail;
};

struct ExplicitDefault {
  explicit ExplicitDefault() = default;
  int v{3};
};

struct WithExplicitDefault {
  ExplicitDefault e1;
  int a;
  EmptyTagA e2;
  int arr[3];
  int tail;
};

struct NoDefaultMember {
  explicit NoDefaultMember(int v) : v_(v) {}
  int v_;
};

struct WithNoDefaultMember {
  int a;
  NoDefaultMember m{7};
  int arr[2];
  int tail;
};

struct SiofProbe {
  inline static int ctors = 0;
  inline static int dtors = 0;
  SiofProbe() noexcept { ++ctors; }
  SiofProbe(const SiofProbe&) noexcept { ++ctors; }
  ~SiofProbe() noexcept { ++dtors; }
};

struct SideEffect {
  SiofProbe probe;
  int value;
};

const int g_siof_ctors_during_reflection = [] {
  const auto n = refl::field_name<SideEffect, 0>();
  const auto& names = refl::meta<SideEffect>::names;
  return (n == "probe" && names.size() == 2 && names[1] == "value")
             ? SiofProbe::ctors
             : -1;
}();

consteval int constexpr_dispatch_suite() noexcept {
  Point p{10, 20};
  int sum = 0;
  refl::for_each_field(p, [&](const auto& f) { sum += f; });
  refl::dispatch_by_index(p, 1, [](auto& f) { f += 5; });
  refl::dispatch_by_name(p, "x", [](auto& f) { f += 3; });
  std::size_t hint = 0;
  refl::dispatch_by_name_with_hint(p, "y", hint, [](auto& f) { f += 2; });
  auto tied = refl::tie_fields(p);
  std::get<0>(tied) += 1;
  const auto idx = refl::find_field_index(p, p.y);
  const auto nm = refl::name_of(p, p.x);
  if (!idx.has_value() || *idx != 1 || nm != "x") {
    return -1;
  }
  return sum + p.x + p.y + static_cast<int>(hint);
}

}  // namespace struct_test

template <>
inline constexpr bool refl::is_reflect_excluded_v<struct_test::ExcludedBits> =
    true;

template <>
inline constexpr bool
    refl::is_reflect_excluded_v<struct_test::ExcludedAnonUnion> = true;

TEST_CASE("Zero-SIOF aggregate metadata causes zero constructor/destructor calls") {
  CHECK(struct_test::g_siof_ctors_during_reflection == 0);
  CHECK(struct_test::SiofProbe::dtors == 0);
  static_assert(refl::field_name<struct_test::SideEffect, 0>() == "probe");
  static_assert(refl::meta<struct_test::SideEffect>::names[1] == "value");
}

TEST_CASE("non-reflectable exclusions and SFINAE safety") {
  static_assert(!refl::reflectable<int>);
  static_assert(!refl::reflectable<bool>);
  static_assert(!refl::reflectable<char>);
  static_assert(!refl::reflectable<wchar_t>);
  static_assert(!refl::reflectable<char8_t>);
  static_assert(!refl::reflectable<char16_t>);
  static_assert(!refl::reflectable<char32_t>);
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
  static_assert(!refl::reflectable<std::span<int>>);
  static_assert(!refl::reflectable<std::atomic<int>>);
  static_assert(!refl::reflectable<int[3]>);
  static_assert(!refl::reflectable<int[]>);

  static_assert(!refl::reflectable<struct_test::DerivedEmpty>);
  static_assert(!refl::reflectable<struct_test::DerivedNonEmpty>);
  static_assert(!refl::reflectable<struct_test::DerivedAnyCtor>);
  static_assert(!refl::reflectable<struct_test::DerivedAnyConstRef>);
  static_assert(!refl::reflectable<struct_test::DerivedAnyByVal>);
  static_assert(!refl::reflectable<struct_test::DerivedExplicitAny>);
  static_assert(refl::reflectable<struct_test::HasAnyCtorMember>);
  static_assert(refl::field_count_v<struct_test::HasAnyCtorMember> == 2);
  static_assert(refl::reflectable<struct_test::HasAnyConstRefMember>);
  static_assert(refl::field_count_v<struct_test::HasAnyConstRefMember> == 2);
  static_assert(!refl::reflectable<struct_test::Fields129>);
  static_assert(!refl::reflectable<volatile struct_test::VolStruct>);
  static_assert(!refl::reflectable<struct_test::PlainUnion>);
  static_assert(!refl::reflectable<struct_test::ExcludedBits>);
  static_assert(!refl::reflectable<struct_test::ExcludedAnonUnion>);
  static_assert(!refl::reflectable<struct_test::HasRefMember>);
  static_assert(!refl::reflectable<struct_test::NoDefaultStruct>);
}

TEST_CASE("empty, constexpr, and tricky empty-member/non-movable aggregates") {
  static_assert(refl::reflectable<struct_test::Empty>);
  static_assert(refl::field_count_v<struct_test::Empty> == 0);
  static_assert(refl::meta<struct_test::Empty>::names.empty());

  static_assert(refl::reflectable<struct_test::WithEmptyMember>);
  static_assert(refl::field_count_v<struct_test::WithEmptyMember> == 2);
  static_assert(refl::meta<struct_test::WithEmptyMember>::names[0] == "tag");
  static_assert(refl::meta<struct_test::WithEmptyMember>::names[1] == "x");

  static_assert(refl::reflectable<struct_test::TrailingEmpty>);
  static_assert(refl::field_count_v<struct_test::TrailingEmpty> == 2);
  static_assert(refl::meta<struct_test::TrailingEmpty>::names[0] == "x");
  static_assert(refl::meta<struct_test::TrailingEmpty>::names[1] == "tag");

  static_assert(refl::reflectable<struct_test::NoUniqueAddr>);
  static_assert(refl::field_count_v<struct_test::NoUniqueAddr> == 3);
  static_assert(refl::meta<struct_test::NoUniqueAddr>::names[0] == "a");
  static_assert(refl::meta<struct_test::NoUniqueAddr>::names[1] == "b");
  static_assert(refl::meta<struct_test::NoUniqueAddr>::names[2] == "val");

  static_assert(refl::reflectable<struct_test::WithNonMovableExplicit>);
  static_assert(refl::field_count_v<struct_test::WithNonMovableExplicit> == 2);
  static_assert(refl::meta<struct_test::WithNonMovableExplicit>::names[0] ==
                "first");
  static_assert(refl::meta<struct_test::WithNonMovableExplicit>::names[1] ==
                "second");

  struct_test::NoUniqueAddr nu{{}, {}, 99};
  CHECK(refl::name_of(nu, nu.a) == "a");
  CHECK(refl::name_of(nu, nu.b) == "b");
  CHECK(refl::name_of(nu, nu.val) == "val");

  static_assert(struct_test::constexpr_dispatch_suite() == 30 + 14 + 27 + 0);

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

  // Offset-0 nested member must NOT match outer field.
  struct_test::OffsetZeroOuter outer{{10, 20}, 30};
  CHECK(refl::name_of(outer, outer.inner) == "inner");
  CHECK(!refl::find_field_index(outer, outer.inner.first).has_value());
  CHECK(refl::name_of(outer, outer.inner.first).empty());
}

TEST_CASE("empty members interleaved with arrays and non-default members") {
  using I = refl::meta<struct_test::InterleavedEmptyAndArray>;
  static_assert(I::count == 5);
  static_assert(I::names[0] == "e1");
  static_assert(I::names[2] == "e2");
  static_assert(I::names[3] == "arr");
  static_assert(I::names[4] == "tail");
  struct_test::InterleavedEmptyAndArray ia{{}, 1, {}, {2, 3, 4}, 5};
  CHECK(refl::get<"arr">(ia)[2] == 4);
  CHECK(refl::get<4>(ia) == 5);

  using E = refl::meta<struct_test::WithExplicitDefault>;
  static_assert(E::count == 5);
  static_assert(E::names[0] == "e1");
  static_assert(E::names[3] == "arr");
  static_assert(E::names[4] == "tail");

  using N = refl::meta<struct_test::WithNoDefaultMember>;
  static_assert(N::count == 4);
  static_assert(N::names[1] == "m");
  static_assert(N::names[3] == "tail");
}

TEST_CASE("complex 19-field aggregate, keyword escaping, and array to_tuple") {
  using Esc = refl::meta<struct_test::EscapeEdge>;
  static_assert(Esc::count == 3);
  static_assert(Esc::names[0] == "___");
  static_assert(Esc::field_info<0>::raw_name == "___");
  static_assert(Esc::names[1] == "_x");
  static_assert(Esc::field_info<1>::raw_name == "____x");
  static_assert(Esc::names[2] == "type");
  static_assert(Esc::field_info<2>::raw_name == "___type");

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
  static_assert(refl::index_of<&struct_test::ComplexAggregate::___class>() ==
                18);

  struct_test::ComplexAggregate obj{};
  obj.id = 7;
  obj.name = "alpha";
  obj.sv = "view";
  obj.vec = {1, 2};
  obj.deq = {3.5};
  obj.lst = {9};
  obj.mp["k"] = 4;
  obj.ump["u"] = "v";
  obj.st = {5};
  obj.opt = 8;
  obj.var = std::string("variant");
  obj.uptr = std::make_unique<int>(11);
  obj.sptr = std::make_shared<int>(12);
  obj.arr = {1, 2, 3};
  obj.tup = {6, "tup"};
  obj.pr = {13, 14};
  obj.inner = {"ok", 3.5};
  obj.c_arr[0] = 21;
  obj.c_arr[1] = 22;
  obj.___class = 42;

  std::size_t seen = 0;
  refl::for_each_field(obj, [&](const auto&, auto) { ++seen; });
  CHECK(seen == 19);

  const auto& cobj = obj;
  CHECK(refl::get<0>(cobj) == 7);
  CHECK(refl::get<"vec">(cobj).size() == 2);
  CHECK(*refl::get<"uptr">(cobj) == 11);
  CHECK(refl::get<"inner">(cobj).label == "ok");
  CHECK(refl::get<"c_arr">(cobj)[1] == 22);
  CHECK(refl::get<"class">(cobj) == 42);
  CHECK(refl::name_of(cobj, cobj.___class) == "class");
  // Element 0 of C-array has type int (not int[2]) so must not match c_arr.
  CHECK(refl::name_of(cobj, cobj.c_arr[0]).empty());
  CHECK(refl::name_of(cobj, cobj.c_arr) == "c_arr");

  struct_test::ArrayTupleStruct arr_s{
      {1, 2, 3},
      {{4, 5, 6}, {7, 8, 9}},
      {std::make_unique<int>(10), std::make_unique<int>(20)},
  };
  auto arr_tp = refl::to_tuple(std::move(arr_s));
  static_assert(
      std::same_as<std::tuple_element_t<0, decltype(arr_tp)>, std::array<int, 3>>);
  static_assert(
      std::same_as<std::tuple_element_t<1, decltype(arr_tp)>,
                   std::array<std::array<int, 3>, 2>>);
  static_assert(
      std::same_as<std::tuple_element_t<2, decltype(arr_tp)>,
                   std::array<std::unique_ptr<int>, 2>>);
  CHECK(std::get<0>(arr_tp)[2] == 3);
  CHECK(std::get<1>(arr_tp)[1][2] == 9);
  REQUIRE(std::get<2>(arr_tp)[1] != nullptr);
  CHECK(*std::get<2>(arr_tp)[1] == 20);
}

TEST_CASE("arity boundaries 1, 8, 9, 32, 33, 40, 64, 128 and move-only") {
  static_assert(refl::field_count_v<struct_test::Struct1> == 1);
  static_assert(refl::field_count_v<struct_test::Struct8> == 8);
  static_assert(refl::field_count_v<struct_test::Struct9> == 9);
  static_assert(refl::field_count_v<struct_test::Struct32> == 32);
  static_assert(refl::field_count_v<struct_test::Struct33> == 33);
  static_assert(refl::field_count_v<struct_test::LargeStruct40> == 40);
  static_assert(refl::field_count_v<struct_test::Struct64> == 64);
  static_assert(refl::field_count_v<struct_test::Struct128> == 128);
  static_assert(
      std::tuple_size_v<refl::meta<struct_test::Struct128>::field_types> == 128);

  struct_test::Struct1 s1{};
  struct_test::Struct8 s8{};
  struct_test::Struct9 s9{};
  struct_test::Struct32 s32{};
  struct_test::Struct33 s33{};
  struct_test::Struct64 s64{};
  struct_test::Struct128 s128{};

  CHECK(refl::dispatch_by_name(s1, "f0", [](auto& f) { f = 1; }));
  CHECK(refl::dispatch_by_index(s8, 7, [](auto& f) { f = 8; }));
  CHECK(refl::dispatch_by_index(s9, 8, [](auto& f) { f = 9; }));
  CHECK(refl::dispatch_by_index(s32, 31, [](auto& f) { f = 32; }));
  CHECK(refl::dispatch_by_index(s33, 32, [](auto& f) { f = 33; }));
  CHECK(refl::dispatch_by_index(s64, 63, [](auto& f) { f = 64; }));
  CHECK(refl::dispatch_by_name(s128, "f127", [](auto& f) { f = 128; }));
  CHECK(s1.f0 == 1);
  CHECK(s8.f7 == 8);
  CHECK(s9.f8 == 9);
  CHECK(s32.f31 == 32);
  CHECK(s33.f32 == 33);
  CHECK(s64.f63 == 64);
  CHECK(s128.f127 == 128);

  using M = refl::meta<struct_test::LargeStruct40>;
  static_assert(M::count == 40);
  static_assert(decltype(M::name_map)::use_hash);
  static_assert(M::name_map.find("f00") == 0);
  static_assert(M::name_map.find("f39") == 39);

  struct_test::LargeStruct40 big{};
  for (std::size_t i = 0; i < M::count; ++i) {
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

TEST_CASE("concurrent multi-thread read and dispatch safety") {
  const struct_test::LargeStruct40 shared{
      0,  1,  2,  3,  4,  5,  6,  7,  8,  9,  10, 11, 12, 13,
      14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27,
      28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39};
  std::atomic<int> failures{0};
  std::vector<std::thread> threads;
  for (int t = 0; t < 4; ++t) {
    threads.emplace_back([&]() {
      std::size_t hint = 0;
      for (int iter = 0; iter < 500; ++iter) {
        int sum = 0;
        refl::for_each_field(shared, [&](const auto& f) { sum += f; });
        if (sum != 780) {
          failures.fetch_add(1);
        }
        const std::size_t idx = static_cast<std::size_t>(iter % 40);
        int val = -1;
        if (!refl::dispatch_by_name_with_hint(
                shared, refl::meta<struct_test::LargeStruct40>::names[idx],
                hint, [&](const auto& f) { val = f; }) ||
            val != static_cast<int>(idx)) {
          failures.fetch_add(1);
        }
      }
    });
  }
  for (auto& th : threads) {
    th.join();
  }
  CHECK(failures.load() == 0);
}
