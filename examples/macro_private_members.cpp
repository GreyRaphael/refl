#include <concepts>
#include <cstddef>
#include <iostream>
#include <string>
#include <utility>

#include "refl/macros.hpp"
#include "refl/refl.hpp"

namespace {

bool check(bool cond, const char* msg) {
  if (!cond) {
    std::cerr << "Check failed: " << msg << '\n';
    return false;
  }
  return true;
}

// 1. 极简一行宏：同一行混合列出 public / protected / private 字段（未列出成员自动忽略）
class Account {
 public:
  int id{0};          // public 字段
  std::string tag{};  // public 字段

  Account() = default;
  Account(int id_val, std::string tag_val, int level_val, std::string name_val,
          bool dirty_val)
      : id(id_val),
        tag(std::move(tag_val)),
        level_(level_val),
        name_(std::move(name_val)),
        dirty_(dirty_val) {}

  int level() const noexcept { return level_; }
  const std::string& name() const noexcept { return name_; }
  bool is_dirty() const noexcept { return dirty_; }

 protected:
  int level_{1};  // protected 字段

 private:
  std::string name_{};  // private 字段
  bool dirty_{false};   // 内部状态：不想反射，直接不列即可

  // 建议放在 private 区，避免把 refl_fields() 暴露成类的公有接口
  REFL_MEMBERS(Account, id, tag, level_, name_)
};

// 2. 类模板同样开箱即用（类名直接用注入类名 Box）
template <typename T>
class Box {
 public:
  Box() = default;
  Box(std::string label, T value)
      : label_(std::move(label)), value_(std::move(value)) {}

  const std::string& label() const noexcept { return label_; }
  const T& value() const noexcept { return value_; }

 private:
  std::string label_{};
  T value_{};

  REFL_MEMBERS(Box, label_, value_)
};

}  // namespace

int main() {
  // 验证 Account 的混合权限反射与顺序
  static_assert(refl::reflectable<Account>);
  static_assert(refl::field_count_v<Account> == 4);
  static_assert(refl::field_name<Account, 0>() == "id");
  static_assert(refl::field_name<Account, 1>() == "tag");
  static_assert(refl::field_name<Account, 2>() == "level_");
  static_assert(refl::field_name<Account, 3>() == "name_");
  static_assert(!refl::find_field_index<Account>("dirty_").has_value());

  Account acc{1001, "vip", 3, "alice", true};
  std::cout << refl::meta<Account>::struct_name() << " fields:\n";
  refl::for_each_field(acc, [](const auto& field, auto info) {
    std::cout << "  [" << info.index << "] " << info.name << " = " << field
              << '\n';
  });

  std::size_t hint = 0;
  if (!check(refl::dispatch_by_name_with_hint(acc, "id", hint, [](auto& f) {
        if constexpr (std::same_as<std::remove_cvref_t<decltype(f)>, int>) {
          f = 2002;
        }
      }), "dispatch id") ||
      !check(refl::dispatch_by_name_with_hint(acc, "level_", hint, [](auto& f) {
        if constexpr (std::same_as<std::remove_cvref_t<decltype(f)>, int>) {
          f = 5;
        }
      }), "dispatch level_") ||
      !check(refl::dispatch_by_name_with_hint(acc, "name_", hint, [](auto& f) {
        if constexpr (std::same_as<std::remove_cvref_t<decltype(f)>, std::string>) {
          f = "bob";
        }
      }), "dispatch name_") ||
      !check(hint == 0, "hint wrapped to 0") ||
      !check(!refl::dispatch_by_name(acc, "dirty_", [](auto&) {}), "dirty_ omitted") ||
      !check(acc.id == 2002 && acc.level() == 5 && acc.name() == "bob",
             "acc updated") ||
      !check(acc.is_dirty(), "dirty_ untouched")) {
    return 1;
  }

  // 验证类模板 Box<double>
  Box<double> box{"pi", 3.14};
  if (!check(refl::get<"label_">(box) == "pi" && box.label() == "pi",
             "box label") ||
      !check(refl::get<"value_">(box) > 3.13 && box.value() > 3.13,
             "box value")) {
    return 1;
  }

  std::cout << "macro_private_members OK\n";
  return 0;
}
