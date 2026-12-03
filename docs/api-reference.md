# 完整 API 速查手册

除非另有说明，所有公开 API 均位于 `namespace refl` 中，并可通过主入口头文件 `#include "refl/refl.hpp"` 引入。

---

## 1. 结构体元数据与访问（`refl/meta.hpp`）

| API | 性质 | 说明 |
| :--- | :--- | :--- |
| `refl::reflectable<T>` | `concept` | 判断 `T` 是否可反射（支持聚合体、`meta_config<T>`、`reflect_access`，排除 `volatile`、基础类型、容器、智能指针、`is_reflect_excluded_v<T>` 等） |
| `refl::is_reflect_excluded_v<T>` | 变量模板 (`bool`) | 显式排除特定类型（默认 `false`），置 `true` 后 `reflectable<T>` 为 `false` |
| `refl::meta<T>` | 类模板 | 结构体编译期元信息主类，提供以下核心静态成员： |
| `meta<T>::count` | `size_t` | 激活（非跳过）字段数量 |
| `meta<T>::names` | `std::array<string_view, count>` | 全部激活字段有效名称列表 |
| `meta<T>::name_map` | `static_string_map<count>` | 名称到激活下标的编译期查找表 |
| `meta<T>::field_types` | 类型别名 (`std::tuple<...>`) | 全部激活字段值类型（去 cvref）组成的 tuple 类型 |
| `meta<T>::struct_name()` | `consteval string_view` | 结构体短名称（优先取 `meta_config<T>::name` / `refl_name()`，否则 `short_type_name<T>()`） |
| `meta<T>::full_type_name()` | `consteval string_view` | 完整限定类型名（`type_name<T>()`） |
| `meta<T>::has_struct_attr<Tag>` | `bool` | 是否存在指定类型 `Tag` 的结构体级属性 |
| `meta<T>::get_struct_attr<Tag>()` | `consteval auto` | 获取结构体级属性实例 |
| `meta<T>::field_info<I>` | 嵌套结构体 | 第 `I` 个激活字段元数据：`index`、`raw_index`、`name`、`raw_name`、`value_type`、`is_required`、`attrs`、`has_attr<Tag>`、`has_attr_if<Pred>`、`get_attr<Tag>()`、`get_attr_if<Pred>()` |
| `meta<T>::get<I>(obj)` / `meta<T>::get<"name">(obj)` | `constexpr auto&` | 按激活下标或名称获取字段引用 |
| `meta<T>::find_index(key)` | `constexpr optional<size_t>` | 运行时/编译期按名称查找激活下标 |
| `meta<T>::index_of<"name">()` | `consteval size_t` | 编译期按名称查下标（不存在则 `static_assert` 失败） |
| `meta<T>::find_member_index<&T::m>()` | `constexpr optional<size_t>` | 按成员指针查找激活下标（被跳过或非本类返回 `nullopt`） |
| `refl::field_count_v<T>` | `size_t` | 等价于 `meta<remove_cvref_t<T>>::count` |
| `refl::field_names<T>()` | `consteval auto` | 返回 `meta<T>::names` |
| `refl::field_name<T, I>()` | `consteval string_view` | 返回第 `I` 个激活字段有效名称 |
| `refl::find_field_index<T>(key)` | `constexpr optional<size_t>` | 运行时按字符串查字段下标 |
| `refl::find_field_index(obj, field_ref)` | `constexpr optional<size_t>` | 运行时按对象内成员地址（且校验字段类型一致）反查下标 |
| `refl::index_of<T, "name">()` | `consteval size_t` | 编译期按名称查下标 |
| `refl::index_of<&T::m>()` / `index_of<T, &T::m>()` | `consteval size_t` | 编译期按成员指针查下标 |
| `refl::index_of(obj, field_ref)` | `constexpr size_t` | 运行时按成员地址查下标，未找到返回 `meta<T>::count` |
| `refl::name_of(obj, field_ref)` | `constexpr string_view` | 运行时按成员地址查字段名，未找到返回空 `string_view` |
| `refl::get<I>(obj)` / `refl::get<"name">(obj)` | `constexpr auto&` | 按激活下标或名称获取字段引用 |
| `refl::tie_fields(obj)` | `constexpr auto` | 返回全部激活字段左值引用组成的 `std::tuple<Fields&...>` |
| `refl::to_tuple(obj)` | `constexpr auto` | 按值/移动拷贝字段为 `std::tuple`（C 数组递归转为 `std::array`） |

---

## 2. 遍历与运行时分发（`refl/meta.hpp`）

| API | 性质 | 说明 |
| :--- | :--- | :--- |
| `refl::for_each_meta<T, DefaultRet = void>(visitor)` | `constexpr decltype(auto)` | 无对象遍历每个 `field_info<I>`；支持 `void`/`bool`/`expected<void, E>` 协议 |
| `refl::for_each_field<DefaultExpected = void>(obj, visitor)` | `constexpr decltype(auto)` | 遍历对象各字段；支持 4 种 visitor 签名与 `void`/`bool`/`expected<void, E>` 协议 |
| `refl::dispatch_by_index<DefaultExpected = void>(obj, idx, visitor)` | `constexpr auto` | 安全按运行时下标分发（支持空结构体与越界返回 `false` 或 `expected<bool, E>(false)`） |
| `refl::dispatch_by_index_unchecked(obj, idx, visitor)` | `constexpr decltype(auto)` | 无边界检查高速分发（`N <= 64` 扁平 switch，`N > 64` 二分 switch；要求非空、下标有效且全字段返回类型严格一致） |
| `refl::dispatch_by_name<DefaultExpected = void>(obj, key, visitor)` | `constexpr auto` | 按运行时 `std::string_view` 键 O(1) 查找并分发 |
| `refl::dispatch_by_name_with_hint<DefaultExpected = void>(obj, key, hint_idx, visitor)` | `constexpr auto` | 先比对 `names[hint_idx]`（命中后 `(hint+1)%N`），未命中再查表并更新 `hint_idx` |

---

## 3. 配置与属性标签（`refl/meta_config.hpp`, `refl/attrs.hpp`）

| API | 说明 |
| :--- | :--- |
| `refl::meta_config<T>` | 非侵入式特化点：可定义 `fields`（`std::tuple` of `field_descriptor`）、可选 `name`、可选 `attrs`（`std::tuple`） |
| `refl::reflect_access` | 侵入式友元声明点：类内声明 `friend struct refl::reflect_access;` 与 `static constexpr auto refl_fields()`（可选 `refl_name()` / `refl_attrs()`） |
| `refl::field<&T::member>(attrs...)` | 构造编译期 `field_descriptor`；`member` 必须在编译期非空（`MemberPtr != nullptr`） |
| `refl::attr_tag` | 所有属性标记的基类；自定义属性需继承此类 |
| `refl::alias<"name">` | 字段别名（同一字段不可重复使用） |
| `refl::skip` | 跳过该字段，不参与激活索引、遍历、查找与分发 |
| `refl::required` | 将字段标记为必填（`info.is_required == true`） |
| `refl::struct_name<"name">` | 结构体级名称注解（主要用于 C++26 `[[= refl::struct_name<"...">]]`） |
| `refl::skip_base` / `refl::skip_base_v<Base>` | 跳过指定基类（用于 C++26 递归基类收集排除框架基类） |
| `refl::has_attr_v<Tag, Tuple>` / `has_attr_if_v<Pred, Tuple>` | 判断属性 tuple 中是否包含指定类型或满足谓词的属性 |
| `refl::get_attr<Tag>(tuple)` / `get_attr_if<Pred>(tuple)` | 从属性 tuple 中 `consteval` 提取属性实例 |
| `refl::get_alias_or(tuple, fallback)` | 提取 `alias_t` 值或返回 `fallback`（重复 alias 触发 `static_assert`） |
| `refl::has_meta_config<T>` / `has_intrusive_meta<T>` | 查询 `T` 是否提供了外部或侵入式配置 |

---

## 4. 枚举反射（`refl/enum_reflect.hpp`）

| API | 性质 | 说明 |
| :--- | :--- | :--- |
| `refl::enum_range<E>` | 特化点 | 设置自动扫描闭区间 `min` 与 `max`（默认有符号 `[-16, 64]`，无符号 `[0, 64]`；最大跨度 `4096`） |
| `refl::enum_config<E>` | 特化点 | 配置 `values` 数组（稀疏枚举）或 `entries` 数组（支持 `enum_entry<E>` 或 `std::pair`） |
| `refl::enum_entry<E>` | 结构体 | `{ E value; std::string_view name; }` |
| `refl::enum_to_name(value)` | `constexpr optional<string_view>` | 枚举值转名称，未知值返回 `std::nullopt` |
| `refl::name_to_enum<E>(name)` | `constexpr optional<E>` | 名称转枚举值，未找到返回 `std::nullopt` |
| `refl::enum_count<E>()` | `consteval size_t` | 返回反射到的枚举条目数 |
| `refl::enum_entries<E>()` | `constexpr const array&` | 返回全部 `enum_entry<E>` 的只读数组引用 |
| `refl::enum_values<E>()` | `consteval array<E, N>` | 返回全部枚举值数组 |
| `refl::enum_names<E>()` | `consteval array<string_view, N>` | 返回全部枚举名称数组 |
| `refl::for_each_enum<E, DefaultRet = void>(visitor)` | `constexpr decltype(auto)` | 遍历所有枚举条目，支持 `bool` 短路 |

---

## 5. 类型名、编译期字符串与概念（`refl/type_name.hpp`, `refl/fixed_string.hpp`, `refl/concepts.hpp`）

- **类型名（`refl/type_name.hpp`）**：
  - `refl::type_name<T>()`：`consteval std::string_view`，去除顶层 cvref 后返回编译器规范化完整类型名（MSVC 自动剥离 `struct `/`class `/`union `/`enum ` 前缀）。
  - `refl::short_type_name<T>()`：`consteval std::string_view`，提取末级短名（如 `ns::Box<int>` -> `Box<int>`；指针/引用/数组/成员指针保留完整修饰名）。
- **编译期字符串（`refl/fixed_string.hpp`）**：
  - `refl::fixed_string<N>`：`consteval` 构造自字面量（校验末尾 `'\0'`），提供 `view()`、`c_str()`、`size()`、`empty()`、`==`、`<=>`；禁止右值隐式转 `std::string_view`（防悬垂）。
- **类型分类概念（`refl/concepts.hpp`）**：
  - 标量：`char_type`、`bool_type`、`integral_type`（排除 `bool` 与字符）、`floating_type`、`arithmetic_type`、`enum_type`。
  - 字符串与指针：`string_type`、`string_view_type`、`string_like`、`c_string_type`。
  - 标准容器与包装：`optional_type`、`unique_ptr_type`、`shared_ptr_type`、`smart_ptr_type`、`variant_type`、`pair_type`、`tuple_type`、`std_array_type`、`c_array_type`、`span_type`、`fixed_array_type`、`map_container`、`set_container`、`sequence_container`。
  - 错误传播协议：`refl::expected_traits<T>`、`refl::expected_void_like<T>`。

---

## 6. 编译期查找表（`refl/static_map.hpp`）

可单独用于路由表、命令码、关键字字典等业务场景：

- `refl::fnv1a_64(std::string_view)`：`constexpr std::uint64_t` FNV-1a 哈希。
- `refl::next_pow2(std::size_t)`：`consteval std::size_t` 向上取 2 的幂。
- `refl::static_string_map<N>`：`N <= 4` 时线性扫描，`N > 4` 时采用长度掩码预过滤 + `fmix64(FNV-1a)` 开放寻址哈希表（`consteval` 构造，最大 `65534` 项，查重且禁止超长键）；`find(key)` 返回 `std::optional<std::size_t>`。
- `refl::make_static_int_map<Entries>()`：根据 `std::array<int_map_entry<KeyT>, N>` 自动构造 `static_int_map`（跨度 `< 1024` 且密度 `>= 1/4` 时自动选用 O(1) 稠密表并按值域选最小槽位类型，否则选用无分支二分查找）。

```cpp
#include <array>
#include <string_view>
#include "refl/static_map.hpp"

constexpr std::array<refl::string_map_entry, 2> kCmds{{{"ping", 1}, {"quit", 2}}};
constexpr refl::static_string_map<2> kCmdMap(kCmds);
static_assert(kCmdMap.find("ping") == 1);

constexpr std::array<refl::int_map_entry<int>, 3> kCodes{{{200, 0}, {404, 1}, {500, 2}}};
constexpr auto kCodeMap = refl::make_static_int_map<kCodes>();
static_assert(kCodeMap.find(404) == 1);
```

---

## 7. 版本、编译器宏与 C++26 预览扩展（`refl/config.hpp`, `refl/backend_cxx26.hpp`）

- 版本宏：`REFL_VERSION_MAJOR`、`REFL_VERSION_MINOR`、`REFL_VERSION_PATCH`。
- 平台/编译器检测宏（互斥）：`REFL_COMPILER_MSVC`、`REFL_COMPILER_CLANG`、`REFL_COMPILER_GCC`、`REFL_OS_WINDOWS`、`REFL_OS_MACOS`、`REFL_OS_LINUX`。
- 预览开关：`REFL_HAS_CXX26_REFLECTION`（默认 `0`；开启 `REFL_ENABLE_CXX26=ON` 且编译器支持 P2996 `<meta>` 时为 `1`）。
- C++26 预览 trait：`refl::allow_private_reflection_v<T>`（默认 `false` 遵守访问控制，显式置 `true` 时使用 `access_context::unchecked()` 发现非公有成员）。

---

## 8. 可选宏语法糖（`refl/macros.hpp`）

需显式 `#include "refl/macros.hpp"`（不被 `refl/refl.hpp` 默认引入）；底层直接展开为 `refl::reflect_access`，刻意仅暴露单个公共宏（若需字段别名、`required`、自定义属性或类外非侵入配置，请使用无宏的 `refl::meta_config<T>` 或 `refl::reflect_access`）：

| 宏 | 放置位置 | 说明 |
| :--- | :--- | :--- |
| `REFL_MEMBERS(Type, f1, f2, ...)` | 类内（建议 `private:` 区） | 一行注册最多 `63` 个任意访问权限（`public`/`protected`/`private`/基类）成员（更多可用无宏 `reflect_access`/`meta_config`）；支持类模板与嵌套类 |
