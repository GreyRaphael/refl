# 枚举反射教程

`refl` 提供零宏、编译期打包存储、O(1) 稠密表 / 无分支二分 / 编译期哈希查询的完整枚举反射支持，可单独 `#include "refl/enum_reflect.hpp"` 或通过 `#include "refl/refl.hpp"` 使用。

---

## 1. 基础用法（开箱即用）

支持有作用域 `enum class` 与传统无作用域 `enum`（包括负值、匿名命名空间、函数局部枚举以及 `bool` 底层类型）：

```cpp
#include <cassert>
#include <iostream>
#include <string_view>
#include "refl/enum_reflect.hpp"

enum class Color { Red = 0, Green = 1, Blue = 2 };

enum LegacyMode : int {
  ModeFast = 1,
  ModeSafe = 2,
};

int main() {
  // 1. 编译期查询
  static_assert(refl::enum_count<Color>() == 3);
  static_assert(refl::enum_to_name(Color::Green) == "Green");
  static_assert(refl::name_to_enum<Color>("Blue") == Color::Blue);
  static_assert(!refl::name_to_enum<Color>("Purple").has_value());
  static_assert(!refl::enum_to_name(static_cast<Color>(99)).has_value());

  // 无作用域枚举同样支持
  static_assert(refl::enum_to_name(ModeFast) == "ModeFast");
  static_assert(refl::name_to_enum<LegacyMode>("ModeSafe") == ModeSafe);

  // 2. 获取枚举条目/值/名称数组
  constexpr auto entries = refl::enum_entries<Color>();  // std::array<enum_entry<Color>, 3>
  constexpr auto values = refl::enum_values<Color>();    // {Red, Green, Blue}
  constexpr auto names = refl::enum_names<Color>();      // {"Red", "Green", "Blue"}
  static_assert(entries[0].value == Color::Red && entries[0].name == "Red");
  static_assert(values[2] == Color::Blue && names[1] == "Green");

  // 3. 运行时遍历所有枚举项（支持 4 种回调签名与 bool 短路）
  refl::for_each_enum<Color>([](Color c, std::string_view name, std::size_t idx) {
    std::cout << '[' << idx << "] " << name << " = " << static_cast<int>(c) << '\n';
  });

  // bool 短路示例：遇到目标即停止
  bool all_ok = refl::for_each_enum<Color>([](Color c) {
    return c != Color::Green;  // 停在 Green，返回 false
  });
  assert(!all_ok);
}
```

### `for_each_enum` 支持的回调签名（按优先级）

1. `visitor(value, name, index)` (`E`, `std::string_view`, `std::size_t`)
2. `visitor(value, name)` (`E`, `std::string_view`)
3. `visitor(entry)` (`const refl::enum_entry<E>&`)
4. `visitor(value)` (`E`)

> 若枚举为空（`enum_count<E>() == 0`）且 `visitor` 为泛型 lambda 返回 `bool`，请显式传入第二模板参数：`refl::for_each_enum<EmptyEnum, bool>(...)`。

---

## 2. 扩大自动探测范围：`refl::enum_range<E>`

默认自动探测范围为：
- 有符号底层类型：`[-16, 64]`
- 无符号底层类型：`[0, 64]`
- 自动探测允许的最大跨度为 **`4096`**，且会自动钳制到枚举底层类型的 `[min, max]` 合法区间内（例如 `std::uint8_t` 会自动钳制到 `[0, 255]`）。

若枚举值连续或较密集但超出默认 `[-16, 64]`，特化 `refl::enum_range<E>`：

```cpp
#include "refl/enum_reflect.hpp"

enum class HttpMethod : int { Get = 100, Post = 101, Put = 102, Delete = 103 };

template <>
struct refl::enum_range<HttpMethod> {
  static constexpr int min = 100;
  static constexpr int max = 110;
};

static_assert(refl::enum_count<HttpMethod>() == 4);
static_assert(refl::enum_to_name(HttpMethod::Put) == "Put");
```

> 底层如何优化查询？`static_int_map` 会根据值跨度与密度（`span < 1024` 且 `N * 4 >= span + 1`）自动选择 **O(1) 稠密数组查表** 或 **无分支二分查找**；按名称反查则使用编译期 `static_string_map`。

---

## 3. 稀疏枚举与自定义名称：`refl::enum_config<E>`

对于**大跨度稀疏枚举**（如 HTTP 状态码 `200 / 404 / 500`、64 位位掩码、极值常量），或需要**自定义对外协议字符串**的场景，请特化 `refl::enum_config<E>`（无需再扫描整数区间，编译速度极快且零范围限制）：

### 方式 A：`enum_config<E>::values`（自动提取源码中的枚举名）

```cpp
#include <array>
#include <cstdint>
#include "refl/enum_reflect.hpp"

enum class ErrorCode : std::uint64_t {
  Ok = 0,
  Timeout = 100000,
  TopBit = std::uint64_t{1} << 63,
};

template <>
struct refl::enum_config<ErrorCode> {
  static constexpr std::array values = {
      ErrorCode::Ok,
      ErrorCode::Timeout,
      ErrorCode::TopBit,
  };
};

static_assert(refl::enum_to_name(ErrorCode::TopBit) == "TopBit");
static_assert(refl::name_to_enum<ErrorCode>("Timeout") == ErrorCode::Timeout);
```

### 方式 B：`enum_config<E>::entries`（显式指定名值映射）

同时支持 `refl::enum_entry<E>{val, "name"}`（推荐）与 `std::pair{val, std::string_view{"name"}}`：

```cpp
#include <array>
#include "refl/enum_reflect.hpp"

enum class Status : int { Ok = 0, Success = 0, Fail = 1 };

template <>
struct refl::enum_config<Status> {
  static constexpr std::array entries = {
      refl::enum_entry<Status>{Status::Ok, "ok"},
      refl::enum_entry<Status>{Status::Success, "success"},
      refl::enum_entry<Status>{Status::Fail, "fail"},
  };
};

// 别名处理规则：
// - enum_to_name 保留首个声明的主名（Status::Ok / Status::Success -> "ok"）
// - name_to_enum 支持所有别名（"ok" 和 "success" 均映射为 Status::Ok）
// - for_each_enum 会遍历全部 3 个条目
static_assert(refl::enum_to_name(Status::Success) == "ok");
static_assert(refl::name_to_enum<Status>("success") == Status::Ok);
static_assert(refl::enum_count<Status>() == 3);
```

---

## 4. 注意事项

1. **旧式无作用域 `enum` 与固定底层类型**：在 C++ 标准及 Clang 20+ 中，若旧式 `enum` **未指定固定底层类型**（如 `enum E { A = 1, B = 2 };`），在常量表达式中探测超出其位宽允许范围的整数强转属于 UB / 编译错误。**推荐始终为枚举指定固定底层类型**（如 `enum E : int` 或 `enum class E`），或直接使用 `refl::enum_config<E>`。
2. **模板嵌套枚举在 Clang 下的实例化**：如在类模板内定义 `Holder<T>::Nested` 并在自动探测中依赖编译器枚举实例化，需确保至少在常量上下文引用过其中一个枚举常量（如 `Holder<T>::Nested::Alpha`）。
3. **跨度上限**：自动探测模式单次跨度上限为 `4096`（超出将触发 `consteval_fail` 报错），大枚举或稀疏枚举请务必切到 `refl::enum_config<E>`。
4. **重复名称与空值表**：`entries` 中若存在重复字符串名称会触发编译期报错；`values` 中若传入未命名整数值（如 `static_cast<E>(999)`）也会在编译期报错。
