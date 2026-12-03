# 结构体反射与元数据定制教程

本篇介绍如何使用 `refl` 获取结构体的字段数量、名称、类型、值以及自定义元数据。

---

## 1. 聚合体开箱即用（零宏零配置）

对于满足以下条件的普通聚合体（Aggregate）：
- 默认可构造（且各成员可用 `{}` 默认列表初始化）、非 `union`、非数组、无基类、不含 `volatile` 修饰；
- 不属于标准基础类型 / STL 容器 / 智能指针 / `optional` / `variant` / `tuple` / `pair` / `span`；
- 成员个数不超过 `128`（可通过 `scripts/gen_bind.py` 扩展），且不含位域与匿名联合体；

不需要写任何宏或特化，直接可用：

```cpp
#include <cstdint>
#include <string>
#include <tuple>
#include <type_traits>
#include "refl/refl.hpp"

struct User {
  std::int64_t id;
  std::string name;
  int ___class;  // 用 ___ 前缀规避 C++ 关键字
};

int main() {
  static_assert(refl::reflectable<User>);
  static_assert(refl::field_count_v<User> == 3);

  // 结构体名称（短名与完整限定名）
  static_assert(refl::meta<User>::struct_name() == "User");

  // 字段名与原始成员名（___class 自动映射为 "class"，raw_name 保留 "___class"）
  static_assert(refl::field_name<User, 0>() == "id");
  static_assert(refl::field_name<User, 2>() == "class");
  static_assert(refl::meta<User>::field_info<2>::raw_name == "___class");

  // 编译期下标查找（支持按有效名或成员指针）
  static_assert(refl::index_of<User, "name">() == 1);
  static_assert(refl::index_of<&User::___class>() == 2);

  // 运行时按名查找下标
  auto idx = refl::find_field_index<User>("class");  // std::optional<std::size_t>{2}

  // 获取字段值（编译期下标或名称）
  User u{1001, "alice", 42};
  refl::get<0>(u) = 2002;
  refl::get<"name">(u) = "bob";

  // 通过成员地址反查字段索引 / 字段名
  auto found_name = refl::name_of(u, u.name);  // "name"
  auto found_idx = refl::index_of(u, u.___class);  // 2

  (void)idx;
  (void)found_name;
  (void)found_idx;
}
```

### 关键字转义规则

当字段名与语言或协议关键字冲突时（例如 `class`、`type`、`default`）：
- 在成员名前加上三个下划线 `___`（例如 `int ___class;`），仅当长度 `> 3` 时剥离前 3 个字符。
- 有效字段名（`info.name`、`meta<T>::names[i]`）变为 `"class"`，可用于 JSON/YAML 键名查找与 `refl::get<"class">(obj)`。
- 原始标识符保留在 `meta<T>::field_info<I>::raw_name`（`"___class"`），成员名正好叫 `___` 时不剥离。

---

## 2. 非侵入式定制：`refl::meta_config<T>`

以下场景需要特化模板 `refl::meta_config<T>`：
- 非聚合体（自定义构造函数、私有/保护成员、虚函数等）；
- 有继承关系的类，需要把基类成员一并纳入反射；
- 需要字段别名（`refl::alias<"..." >`）、跳过字段（`refl::skip`）、必填标记（`refl::required`）；
- 需要覆盖结构体名（`name`）或挂载结构体/字段级自定义属性（`attrs`）。

```cpp
#include <cassert>
#include <string>
#include <string_view>
#include <tuple>
#include "refl/refl.hpp"

// 自定义字段/结构体属性：继承 refl::attr_tag 即可
struct Column : refl::attr_tag {
  std::string_view sql_type;
  int max_len;
};

struct TableMeta : refl::attr_tag {
  int schema_version;
};

class Order {
 public:
  Order() = default;
  Order(int id, std::string buyer) : id_(id), buyer_(std::move(buyer)) {}

  int id() const noexcept { return id_; }
  const std::string& buyer() const noexcept { return buyer_; }

 private:
  // 若成员是 private，仅需加这一行 friend（100% 无宏）
  friend struct refl::meta_config<Order>;
  int id_{0};
  std::string buyer_{};
  bool cached_{false};
};

template <>
struct refl::meta_config<Order> {
  static constexpr std::string_view name = "orders";
  static constexpr auto attrs = std::make_tuple(TableMeta{{}, 3});
  static constexpr auto fields = std::make_tuple(
      refl::field<&Order::id_>(refl::alias<"order_id">, refl::required,
                               Column{{}, "BIGINT", 0}),
      refl::field<&Order::buyer_>(refl::alias<"buyer_name">,
                                  Column{{}, "VARCHAR", 64}),
      refl::field<&Order::cached_>(refl::skip));
};

int main() {
  using M = refl::meta<Order>;
  static_assert(M::struct_name() == "orders");
  static_assert(M::has_struct_attr<TableMeta>);
  static_assert(M::get_struct_attr<TableMeta>().schema_version == 3);

  // skipped 字段不计入 active count / names / 遍历 / 分发
  static_assert(M::count == 2);
  static_assert(M::names[0] == "order_id");
  static_assert(M::names[1] == "buyer_name");
  static_assert(!refl::find_field_index<Order>("cached_").has_value());

  // 校验字段属性与索引映射
  using F0 = M::field_info<0>;
  static_assert(F0::is_required);
  static_assert(F0::raw_name == "id_");
  static_assert(F0::has_attr<Column>);
  static_assert(F0::get_attr<Column>().max_len == 0);
  static_assert(refl::index_of<Order, "buyer_name">() == 1);

  Order ord{7, "alice"};
  assert(refl::get<"order_id">(ord) == 7);
}
```

### 按谓词匹配模板化属性：`has_attr_if` / `get_attr_if`

当自定义属性是一个模板（例如 `Range<0, 100>`）时，可以用谓词模板匹配：

```cpp
template <auto Min, auto Max>
struct Range : refl::attr_tag {
  static constexpr auto min = Min;
  static constexpr auto max = Max;
};

template <typename T>
struct is_range_attr : std::false_type {};

template <auto Min, auto Max>
struct is_range_attr<Range<Min, Max>> : std::true_type {};

// 使用时：
// if constexpr (decltype(info)::template has_attr_if<is_range_attr>) {
//   constexpr auto r = decltype(info)::template get_attr_if<is_range_attr>();
//   ...
// }
```

---

## 3. 侵入式私有成员扩展：`refl::reflect_access`

如果类本身归团队维护、希望把字段声明写在类内部（而不单独在类外写 `meta_config<T>`），可以使用 `refl::reflect_access`：

```cpp
#include <cassert>
#include <string_view>
#include <tuple>
#include "refl/refl.hpp"

class SecretToken {
 public:
  int code() const noexcept { return code_; }

 private:
  friend struct refl::reflect_access;

  // 必选：返回由 refl::field<...>(...) 组成的 tuple
  static constexpr auto refl_fields() noexcept {
    return std::make_tuple(
        refl::field<&SecretToken::code_>(refl::alias<"code">, refl::required));
  }

  // 可选：覆盖结构体名称
  static constexpr std::string_view refl_name() noexcept { return "token"; }

  int code_{200};
};

int main() {
  static_assert(refl::reflectable<SecretToken>);
  static_assert(refl::meta<SecretToken>::struct_name() == "token");

  SecretToken tok;
  refl::get<"code">(tok) = 403;
  assert(tok.code() == 403);
}
```

> 可选接口还包括 `static constexpr auto refl_attrs() noexcept`（返回结构体级属性 `std::tuple`）。

---

## 4. 可选宏方案：`refl/macros.hpp`（唯一宏 `REFL_MEMBERS`）

核心头 `refl/refl.hpp` 默认**不包含**任何用户宏，保持 100% 无宏风格。如果团队只是想省去类内写 `friend struct refl::reflect_access;` + `refl_fields()` 的 5 行样板代码，可按需额外 `#include "refl/macros.hpp"`（完整示例见 [macro_private_members.cpp](../examples/macro_private_members.cpp)）。

`refl/macros.hpp` 刻意**仅提供 `REFL_MEMBERS(Type, ...)` 这一个公共宏**，底层直接展开为第 3 节的 `refl::reflect_access`（不引入额外数据结构或运行时开销），支持最多 `63` 个字段（更多字段可使用无宏 `refl::reflect_access` / `refl::meta_config<T>`），也支持类模板（传注入类名如 `Box`）与嵌套类（如 `Inner`）。

无论类中同时存在 `public`、`protected` 还是 `private` 成员（或受保护的基类成员），只需要把需要反射的字段统一写进同一行 `REFL_MEMBERS(...)` 即可：

```cpp
#include <cassert>
#include <string>
#include "refl/macros.hpp"
#include "refl/refl.hpp"

class Account {
 public:
  int id{0};          // public 字段
  std::string tag{};  // public 字段
  bool is_dirty() const noexcept { return dirty_; }

 protected:
  int level_{1};      // protected 字段

 private:
  std::string name_{};  // private 字段
  bool dirty_{false};   // 内部状态：不想反射，直接不列即可

  // 建议放在 private 区，避免把 refl_fields() 暴露成类的公有接口
  REFL_MEMBERS(Account, id, tag, level_, name_)
};

int main() {
  static_assert(refl::field_count_v<Account> == 4);
  static_assert(refl::field_name<Account, 0>() == "id");
  static_assert(refl::field_name<Account, 2>() == "level_");
  static_assert(refl::field_name<Account, 3>() == "name_");
  static_assert(!refl::find_field_index<Account>("dirty_").has_value());

  Account acc{};
  refl::get<"id">(acc) = 42;
  refl::get<"level_">(acc) = 3;
  refl::get<"name_">(acc) = "alice";
  assert(refl::get<"id">(acc) == 42 && refl::get<"name_">(acc) == "alice" &&
         !acc.is_dirty());
}
```

### 使用 `REFL_MEMBERS` 的 4 个注意点

1. **须把要反射的 `public` 成员一并列出**：在 C++20 中，类只要包含非公有数据成员或用户自定义构造，就不再是聚合体，无法再通过结构化绑定自动发现 `public` 成员；需要反射哪些字段，就统一在 `REFL_MEMBERS` 中列出哪些。
2. **未列出成员天然被跳过**：如上例中的 `dirty_`（或 `std::mutex` 等内部状态），只要不写进 `REFL_MEMBERS`，就不会进入反射元数据，无需额外写 `refl::skip`。
3. **顺序与模板类名**：遍历（`for_each_field`）与下标（`get<I>`）顺序按 `REFL_MEMBERS` 所列顺序生效；用于类模板内部时，第 1 参数直接写注入类名（如 `template <typename T> class Box { ... REFL_MEMBERS(Box, label_, value_) };`）。
4. **字段名保留原标识符；进阶需求用无宏接口**：`name_` 默认反射出 `"name_"`（仅剥离关键字转义前缀 `___`）；如果需要字段别名（`refl::alias`）、`refl::required`、自定义属性标签、覆盖结构体名或完全非侵入式类外配置，请直接使用第 2 节的 `refl::meta_config<T>` 或第 3 节的无宏 `refl::reflect_access`。

---

## 5. 显式排除反射：`refl::is_reflect_excluded_v<T>`

当某个聚合体类型属于特定包装器（需要交由自定义编解码器处理），或者包含 C++20 结构化绑定无法探测的成员（如位域、匿名联合体）时，可以显式排除：

```cpp
#include "refl/refl.hpp"

struct Flags {
  unsigned readable : 1;
  unsigned writable : 1;
};

template <>
inline constexpr bool refl::is_reflect_excluded_v<Flags> = true;

static_assert(!refl::reflectable<Flags>);
```

---

## 6. 注意事项

1. **优先级顺序**：`meta_config<T>` > `reflect_access`（侵入式） > 自动反射（C++20 聚合体 / C++26 P2996）。如果对一个聚合体特化了 `meta_config<T>`，将完全按 `meta_config<T>` 的字段列表生效。
2. **禁止空成员指针**：`refl::field<MemberPtr>()` 在约束层强制 `MemberPtr != nullptr`；传入空成员指针将直接被 SFINAE / 编译期拒绝。
3. **alias 与名称唯一性**：
   - 同一个字段上最多只能写一个 `refl::alias<"..." >`，重复写会触发 `static_assert` 失败。
   - 两个激活字段的最终名称（`name`）如果重复，在构造 `meta<T>::name_map`（或调用 `find_field_index` / `dispatch_by_name`）时会触发编译期失败。
4. **`skip` 对索引的影响**：被 `refl::skip` 标记的字段不计入 `meta<T>::count`，也不分配激活索引 `index`；`field_info<I>::raw_index` 保留在原始配置 tuple 中的下标。若把被 `skip` 的字段成员指针传给 `refl::index_of<&T::skipped>()`，会编译失败。
5. **名称生命周期约束**：`meta_config<T>::name` 与 `refl_name()` 只允许静态常量字符串字面量、`std::string_view`、`const char*` 或 `const fixed_string&`（拒绝返回临时 `std::string` 或右值 `fixed_string`），确保零内存分配与无悬垂指针。
6. **跨编译单元 ODR 一致性**：任何对 `refl::meta_config<T>` 或 `refl::is_reflect_excluded_v<T>` 的特化，都必须放在公共头文件中，让所有使用该类型的 `.cpp` 看到同一份特化。
