# 遍历、转换与高性能分发教程

本篇介绍如何遍历结构体字段/元信息、按运行时名称或下标分发字段操作，以及利用返回协议实现无异常的校验与错误处理。

---

## 1. 字段遍历：`for_each_field` 与 `for_each_meta`

### `refl::for_each_field(obj, visitor)`

遍历对象所有非跳过（active）字段，按声明顺序依次调用 `visitor`。`visitor` 可以是泛型 lambda（`auto&` / `const auto&`），**支持以下 4 种签名（按优先级匹配）**：

1. `visitor(field, info)`：`field` 为字段引用（保留 `const` 性），`info` 为 `meta<T>::field_info<I>` 值。
2. `visitor(field, name)`：`name` 为 `std::string_view`。
3. `visitor(field, name, index)`：`index` 为 `std::size_t`（编译期激活索引）。
4. `visitor(field)`：仅传入字段引用。

```cpp
#include <iostream>
#include <string>
#include "refl/refl.hpp"

struct Metric {
  std::string name;
  double value;
  int count;
};

int main() {
  Metric m{"qps", 1250.5, 10};

  // 使用 (field, info) 签名：可在编译期访问字段元信息与属性
  refl::for_each_field(m, [](const auto& field, auto info) {
    using Info = decltype(info);
    std::cout << '[' << Info::index << "] " << Info::name
              << " (required=" << Info::is_required << ") = " << field << '\n';
  });
}
```

### `refl::for_each_meta<T>(visitor)`

**不需要构造对象实例**，仅在类型层面遍历每个字段的 `field_info<I>`，适合在序列化/反序列化前做 schema 注册、表头生成或静态检查：

```cpp
std::string headers;
refl::for_each_meta<Metric>([&](auto info) {
  if constexpr (decltype(info)::index > 0) {
    headers += ',';
  }
  headers += info.name;
});
// headers == "name,value,count"
```

---

## 2. 三种返回协议（自动短路 & `expected` 传播）

`for_each_field`、`for_each_meta`、`dispatch_by_index`、`dispatch_by_name`、`dispatch_by_name_with_hint` 会检查 **全部字段** 调用 `visitor` 的返回类型，并自动进入以下三种协议之一：

| 全部字段的返回类型（去 cvref） | 遍历行为 (`for_each_*`) | 分发行为 (`dispatch_by_*`) |
| :--- | :--- | :--- |
| 同一种 `expected<void, E>`-like 类型 | 遇错误立即短路停止，返回该 `expected<void, E>`；全部成功返回默认构造的 `expected<void, E>{}` | 命中时执行回调：回调出错返回对应错误 `expected<bool, E>`，回调成功返回 `true`；未命中返回 `expected<bool, E>(false)` |
| 全部为 `bool` | 遇 `false` 立即短路停止，返回 `false`；全部返回 `true` 则返回 `true` | 命中时返回回调的 `bool` 结果；未命中返回 `false` |
| `void` 或各字段返回类型不同 | 全部执行完毕（忽略返回值），返回 `void` | 命中时执行回调并返回 `true`；未命中返回 `false` |

> **关键设计**：即使结构体的第 0 个字段恰好是 `bool`，只要其它字段返回了不同类型（例如 `[](auto& f) { return f; }`），`refl` 也会识别为**异构普通返回**而非 `bool` 短路，避免误判与编译报错。

### 示例：用 `bool` 短路查找首个不合法字段

```cpp
struct Item {
  int id;
  int score;
  int age;
};

Item item{1, -5, 20};
std::string bad_field;
bool ok = refl::for_each_field(item, [&](const auto& v, auto info) -> bool {
  if (v < 0) {
    bad_field = info.name;
    return false;  // 立即停止，不再访问后续字段 age
  }
  return true;
});
// ok == false, bad_field == "score"
```

### 示例：接入自定义 `expected<void, E>`（或 C++23 `std::expected`）

在 C++23 环境下，`std::expected<void, E>` **无需任何适配**即可直接使用。如果你在 C++20 项目中已有自己的 `Result<T, E>` / `tl::expected<T, E>` / `iguana::expected<T, E>`：
- 只要类型满足 `value_type`、`error_type`、`unexpected_type`、`operator bool()`、`error()` 且支持 `rebind`（二参模板 `Exp<T, E>` 自动生效），就会自动被 `refl::expected_traits` 识别；
- 否则特化 `refl::expected_traits<MyVoidResult>` 即可：

```cpp
#include <string>
#include <utility>
#include "refl/refl.hpp"

struct ErrorInfo {
  std::string message;
};

template <typename T>
struct StatusOr {
  bool ok{true};
  T value{};
  ErrorInfo err{};

  explicit constexpr operator bool() const noexcept { return ok; }
  const ErrorInfo& error() const noexcept { return err; }
  ErrorInfo& error() noexcept { return err; }
};

template <>
struct StatusOr<void> {
  bool ok{true};
  ErrorInfo err{};

  explicit constexpr operator bool() const noexcept { return ok; }
  const ErrorInfo& error() const noexcept { return err; }
  ErrorInfo& error() noexcept { return err; }
};

// 适配自定义 StatusOr<void> 到 refl 短路协议
template <>
struct refl::expected_traits<StatusOr<void>> {
  static constexpr bool is_expected_void = true;
  using error_type = ErrorInfo;
  using bool_result_type = StatusOr<bool>;

  static constexpr bool has_value(const StatusOr<void>& e) noexcept {
    return e.ok;
  }
  static bool_result_type make_value(bool v) { return {true, v, {}}; }
  static bool_result_type make_error(ErrorInfo err) {
    return {false, false, std::move(err)};
  }
};
```

> **空结构体注意**：若 `T` 有可能是一个 0 字段空结构体，且 `visitor` 是一个泛型 lambda（返回类型无法在不调用的情况下静态推导），请通过第一个显式模板参数告诉 `refl` 返回类型，例如：
> `refl::for_each_field<StatusOr<void>>(empty_obj, generic_visitor)` 或 `refl::dispatch_by_name<bool>(empty_obj, key, generic_visitor)`。

---

## 3. 按索引与名称分发（序列化 / 反序列化核心）

### 3.1 按名称分发：`dispatch_by_name` 与 `dispatch_by_name_with_hint`

- `dispatch_by_name<DefaultExpected = void>(obj, key, visitor)`：内部使用编译期生成的 `static_string_map`（`<= 4` 字段线性长度过滤比较，`> 4` 字段 `fmix64(FNV-1a)` 开放寻址哈希 + 长度掩码预过滤）做 O(1) 查找并分发。
- `dispatch_by_name_with_hint<DefaultExpected = void>(obj, key, hint_idx, visitor)`：**强力推荐用于 JSON / YAML / KV / RPC 等循环反序列化场景**。

#### 为什么需要 `with_hint`？设计思想与收益

绝大多数序列化报文中的字段顺序与 C++ 结构体成员声明顺序高度一致。普通 `dispatch_by_name` 每次都要计算哈希并探查槽位；`dispatch_by_name_with_hint` 利用这种**顺序局部性**增加了一条快路径：

1. **快路径命中**：先判断 `hint_idx < N && meta<T>::names[hint_idx] == key`，命中后直接将 `hint_idx` 推进到 `(hint_idx + 1) % N`，完全省去哈希计算与查表（顺序模式下 20 字段实测约 ~3.15 ns/iter，比普通按名分发约快 6 倍；完全乱序时也仅多出一次下标比对）。
2. **缺可选字段自愈重同步**：若跳过某个可选字段导致猜测落空，自动回退到 `name_map.find(key)`，命中后把 `hint_idx` 重新同步为 `(*idx + 1) % N`，后续字段立即恢复快路径。
3. **未知字段不污染游标**：`name_map` 未找到时直接返回 miss，**不会修改 `hint_idx`**，避免协议扩展的未知字段打乱正常预测节奏。
4. **末尾自动回绕**：命中最后一个字段 `N - 1` 后，`hint_idx` 自动回绕到 `0`。

#### 参数设计考量

- **为什么 `hint_idx` 由调用方用 `std::size_t&` 持有（而不是库内部用 `static`/`thread_local`）？**
  - **无全局状态与线程安全**：多线程并发反序列化零竞争、零 TLS 开销；
  - **天然支持嵌套结构体**：外层结构体解析过程中递归调用内层结构体解析，各自在栈上维护独立的 `hint`，互不干扰。
- **什么时候需要显式指定 `DefaultExpected`？**
  - 日常调用**省略即可**（默认 `void`，自动按 `visitor` 返回值推导协议）。
  - 仅在编写**泛型模板函数**且 `T` 可能是 0 字段空结构体、`visitor` 为返回 `expected<void, E>` 或 `bool` 的泛型 lambda 时，显式传入 `dispatch_by_name_with_hint<MyExpected>(obj, key, hint, visitor)` 以确保空/非空结构体返回类型一致。

#### `hint_idx` 的取值规则与建议

`hint_idx` **不要求只能取 `0`**；传入任意**已初始化**的 `std::size_t` 都不会越界或影响正确性：

| 初始值 | 行为与影响 | 适用场景 |
| :--- | :--- | :--- |
| **`0`（推荐默认）** | 首次调用先尝试第 `0` 个字段；报文按声明顺序到来时第 1 次即命中快路径 | 绝大多数反序列化循环 |
| **`k`（`0 < k < N`）** | 首次先尝试第 `k` 个字段（可用 `refl::index_of<T, "first_key">()` 编译期获取） | 上游固定从特定中间字段开始发送的协议 |
| **`>= N`（如 `999`）** | `hint_idx < N` 为 `false`，安全跳过快路径走哈希表；命中任意字段后自动修正为 `(*idx + 1) % N`，第 2 次起恢复快路径 | 仅损失第 1 次的快路径优化，结果完全正确 |
| **未初始化（如 `std::size_t hint;`）** | **禁止**：读取未初始化变量属于 C++ 未定义行为（UB） | 务必显式初始化为 `0` 或已知有效下标 |

> **实用习惯**：反序列化对象数组（如 `std::vector<Packet>`）时，建议在**每个对象的解析作用域内**重新定义 `std::size_t hint = 0;`。这样即使前一个对象缺少末尾可选字段，下一个对象也能从第 0 个字段开始稳定命中。

#### 选型建议

- **循环解析多个字段**（反序列化、配置/命令行批处理）→ 优先用 `dispatch_by_name_with_hint`。
- **单次孤立按名读/改单个字段** → 直接用 `dispatch_by_name`，省去维护 `hint` 变量。

```cpp
#include <cassert>
#include <cstddef>
#include <string>
#include <string_view>
#include <utility>
#include "refl/refl.hpp"

struct Packet {
  int seq{};
  std::string topic;
  bool ack{};
};

int main() {
  Packet pkt;
  std::pair<std::string_view, std::string_view> kv_stream[] = {
      {"seq", "42"},
      {"unknown_extra_field", "ignored"},  // 未知字段不破坏 hint（仍指向 topic）
      {"topic", "metrics"},
      {"ack", "1"},
  };

  std::size_t hint = 0;  // 也可指定已知首字段，如 refl::index_of<Packet, "topic">()
  for (const auto& [k, v] : kv_stream) {
    bool hit = refl::dispatch_by_name_with_hint(pkt, k, hint, [&](auto& field) {
      using F = std::remove_cvref_t<decltype(field)>;
      if constexpr (std::same_as<F, int>) {
        field = std::stoi(std::string(v));
      }
      else if constexpr (std::same_as<F, std::string>) {
        field = std::string(v);
      }
      else if constexpr (std::same_as<F, bool>) {
        field = (v == "1" || v == "true");
      }
    });
    (void)hit;
  }

  assert(pkt.seq == 42 && pkt.topic == "metrics" && pkt.ack);
  assert(hint == 0);  // 命中末尾字段 ack 后自动回绕到 0
}
```

### 3.2 按索引分发：`dispatch_by_index` 与 `dispatch_by_index_unchecked`

- `dispatch_by_index(obj, idx, visitor)`：安全版本，支持空结构体与越界检查，支持 `bool` / `expected` / 异构返回。
- `dispatch_by_index_unchecked(obj, idx, visitor)`：极速无边界检查版本，要求：
  1. 结构体非空（`meta<T>::count > 0`）；
  2. 调用方保证 `idx < meta<T>::count`；
  3. `visitor` 对所有字段**必须返回完全相同的 C++ 类型**（静态断言检查）。

适合热点二进制编解码器（如已知字段编号一定合法的循环内部）。

---

## 4. 结构化视图转换：`tie_fields` 与 `to_tuple`

```cpp
#include <cassert>
#include <memory>
#include <tuple>
#include <utility>
#include "refl/refl.hpp"

struct PairBox {
  int x;
  int arr[2];
  std::unique_ptr<int> ptr;
};

int main() {
  PairBox box{10, {1, 2}, std::make_unique<int>(99)};

  // 1. tie_fields：零拷贝左值引用视图（可直接绑定或用于 std::tie 比较）
  auto refs = refl::tie_fields(box);
  std::get<0>(refs) = 20;
  assert(box.x == 20);

  // 2. to_tuple：按值生成 std::tuple（C 风格数组自动转为 std::array，支持右值移动）
  auto moved = refl::to_tuple(std::move(box));
  assert(std::get<0>(moved) == 20);
  assert(std::get<1>(moved)[1] == 2);
  assert(*std::get<2>(moved) == 99);
}
```

> **提示**：对多维 C 数组（如 `int m[2][3]`），`refl::to_tuple` 会递归转换为嵌套 `std::array<std::array<int, 3>, 2>`，并保留 move-only 元素类型的移动语义。
