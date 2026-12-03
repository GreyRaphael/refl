#include "refl/macros.hpp"
#include "refl/refl.hpp"

#include <concepts>
#include <cstddef>
#include <string>
#include <tuple>
#include <type_traits>
#include <utility>

#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

namespace macro_test {

class Account {
 public:
  int id{0};
  std::string tag{};

  Account() = default;
  Account(int id_v, std::string tag_v, int level_v, std::string name_v,
          bool dirty_v)
      : id(id_v),
        tag(std::move(tag_v)),
        level_(level_v),
        name_(std::move(name_v)),
        dirty_(dirty_v) {}

  int level() const noexcept { return level_; }
  const std::string& name() const noexcept { return name_; }
  bool dirty() const noexcept { return dirty_; }

 protected:
  int level_{1};

 private:
  std::string name_{};
  bool dirty_{false};

  REFL_MEMBERS(Account, id, tag, level_, name_)
};

class SinglePrivate {
 private:
  int value_{10};
  // Trailing semicolon after REFL_MEMBERS must also compile cleanly under -Wpedantic.
  REFL_MEMBERS(SinglePrivate, value_);
};

class BasePart {
 protected:
  int base_val_{5};
};

class DerivedMixed : public BasePart {
 public:
  int ___class{7};

 private:
  int sub_val_{9};
  REFL_MEMBERS(DerivedMixed, base_val_, ___class, sub_val_)
};

struct Outer {
  class Inner {
   private:
    int secret_{33};
    REFL_MEMBERS(Inner, secret_)
  };
};

template <typename T>
class TemplateBox {
 public:
  TemplateBox() = default;
  explicit TemplateBox(T v, std::string k) : val_(std::move(v)), key_(std::move(k)) {}

 private:
  T val_{};
  std::string key_{};
  REFL_MEMBERS(TemplateBox, key_, val_)
};

class Wide63 {
 private:
  int f00{0}, f01{1}, f02{2}, f03{3}, f04{4}, f05{5}, f06{6}, f07{7}, f08{8},
      f09{9}, f10{10}, f11{11}, f12{12}, f13{13}, f14{14}, f15{15};
  int f16{16}, f17{17}, f18{18}, f19{19}, f20{20}, f21{21}, f22{22}, f23{23},
      f24{24}, f25{25}, f26{26}, f27{27}, f28{28}, f29{29}, f30{30}, f31{31};
  int f32{32}, f33{33}, f34{34}, f35{35}, f36{36}, f37{37}, f38{38}, f39{39},
      f40{40}, f41{41}, f42{42}, f43{43}, f44{44}, f45{45}, f46{46}, f47{47};
  int f48{48}, f49{49}, f50{50}, f51{51}, f52{52}, f53{53}, f54{54}, f55{55},
      f56{56}, f57{57}, f58{58}, f59{59}, f60{60}, f61{61}, f62{62};
  REFL_MEMBERS(Wide63,
               f00, f01, f02, f03, f04, f05, f06, f07, f08, f09, f10, f11, f12, f13, f14, f15,
               f16, f17, f18, f19, f20, f21, f22, f23, f24, f25, f26, f27, f28, f29, f30, f31,
               f32, f33, f34, f35, f36, f37, f38, f39, f40, f41, f42, f43, f44, f45, f46, f47,
               f48, f49, f50, f51, f52, f53, f54, f55, f56, f57, f58, f59, f60, f61, f62)
};

}  // namespace macro_test

TEST_CASE("REFL_MEMBERS supports mixed public/protected/private, templates, and nested") {
  static_assert(refl::reflectable<macro_test::Account>);
  static_assert(refl::field_count_v<macro_test::Account> == 4);
  static_assert(refl::field_name<macro_test::Account, 0>() == "id");
  static_assert(refl::field_name<macro_test::Account, 1>() == "tag");
  static_assert(refl::field_name<macro_test::Account, 2>() == "level_");
  static_assert(refl::field_name<macro_test::Account, 3>() == "name_");
  static_assert(!refl::find_field_index<macro_test::Account>("dirty_").has_value());

  macro_test::Account acc{1, "alpha", 2, "alice", true};
  const auto& cacc = acc;
  CHECK(refl::get<"id">(cacc) == 1);
  CHECK(refl::get<"level_">(cacc) == 2);
  CHECK(refl::get<"name_">(cacc) == "alice");

  std::size_t hint = 0;
  CHECK(refl::dispatch_by_name_with_hint(acc, "id", hint, [](auto& f) {
    if constexpr (std::same_as<std::remove_cvref_t<decltype(f)>, int>) f = 99;
  }));
  CHECK(refl::dispatch_by_name_with_hint(acc, "tag", hint, [](auto& f) {
    if constexpr (std::same_as<std::remove_cvref_t<decltype(f)>, std::string>) f = "beta";
  }));
  CHECK(refl::dispatch_by_name_with_hint(acc, "level_", hint, [](auto& f) {
    if constexpr (std::same_as<std::remove_cvref_t<decltype(f)>, int>) f = 7;
  }));
  CHECK(refl::dispatch_by_name_with_hint(acc, "name_", hint, [](auto& f) {
    if constexpr (std::same_as<std::remove_cvref_t<decltype(f)>, std::string>) f = "bob";
  }));
  CHECK(hint == 0);
  CHECK(acc.id == 99);
  CHECK(acc.tag == "beta");
  CHECK(acc.level() == 7);
  CHECK(acc.name() == "bob");
  CHECK(acc.dirty());

  auto tup = refl::to_tuple(acc);
  CHECK(std::get<0>(tup) == 99);
  CHECK(std::get<3>(tup) == "bob");

  auto tied = refl::tie_fields(acc);
  std::get<2>(tied) = 12;
  std::get<3>(tied) = "carol";
  CHECK(acc.level() == 12);
  CHECK(acc.name() == "carol");

  macro_test::SinglePrivate sp;
  CHECK(refl::get<"value_">(sp) == 10);

  macro_test::DerivedMixed dm;
  static_assert(refl::field_count_v<macro_test::DerivedMixed> == 3);
  static_assert(refl::field_name<macro_test::DerivedMixed, 0>() == "base_val_");
  static_assert(refl::field_name<macro_test::DerivedMixed, 1>() == "class");
  CHECK(refl::get<"base_val_">(dm) == 5);
  CHECK(refl::get<"class">(dm) == 7);
  CHECK(refl::get<"sub_val_">(dm) == 9);

  macro_test::Outer::Inner inner;
  CHECK(refl::get<"secret_">(inner) == 33);

  macro_test::TemplateBox<int> box{42, "answer"};
  static_assert(refl::field_count_v<macro_test::TemplateBox<int>> == 2);
  CHECK(refl::get<"key_">(box) == "answer");
  CHECK(refl::get<"val_">(box) == 42);

  macro_test::Wide63 w63;
  static_assert(refl::field_count_v<macro_test::Wide63> == 63);
  CHECK(refl::dispatch_by_name(w63, "f00", [](auto& f) { f = 100; }));
  CHECK(refl::dispatch_by_name(w63, "f62", [](auto& f) { f = 620; }));
  CHECK(refl::get<"f00">(w63) == 100);
  CHECK(refl::get<"f62">(w63) == 620);
}
