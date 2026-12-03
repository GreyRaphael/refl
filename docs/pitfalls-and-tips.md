# 生产注意事项、已知边界与最佳实践

本篇总结上线前团队成员最容易踩到的 C++20 反射限制、性能习惯以及多编译单元/跨平台要点。

---

## 1. C++20 自动反射的语言级边界

自动聚合体反射基于 C++20 结构化绑定与列表初始化探测实现，以下类型**无法**在不做配置的情况下直接自动反射，需要按表处理：

| 类型情况 | 自动行为 | 推荐处理方式 |
| :--- | :--- | :--- |
| **含位域（bitfield）或匿名联合体（anonymous union）的结构体** | C++20 无法在 SFINAE 上下文探测结构化绑定，访问时会硬编译报错 | 特化 `refl::is_reflect_excluded_v<T> = true;` 排除，或用 `refl::meta_config<T>` 仅列出可取地址的普通成员 |
| **有继承基类的聚合体** | `refl::reflectable<Derived>` 为 `false`（刻意拒绝，防止漏掉基类字段） | 特化 `refl::meta_config<Derived>` 显式列出基类与派生类成员（或实验性 C++26 后端会自动收集） |
| **非聚合体（带自定义构造 / private 成员 / 虚函数）** | `refl::reflectable<T>` 为 `false` | 特化 `refl::meta_config<T>`，或类内声明 `friend struct refl::reflect_access;` + `refl_fields()` |
| **含引用、`explicit` 默认构造或禁止默认构造的成员** | `refl::reflectable<T>` 为 `false`（即使成员带 `m{7}` 默认值，只要无法 `{}` 复制列表初始化） | 特化 `refl::meta_config<T>` |
| **`volatile` 修饰的对象或类型** | `refl::reflectable<volatile T>` 为 `false` | 移除 `volatile` 后再传入反射接口 |
| **字段数超过 128 个的聚合体** | `refl::reflectable<T>` 为 `false` | 用 `python3 scripts/gen_bind.py --max-fields 256` 重新生成 `bind_gen.hpp` 并运行 `--check` 校验，或改用 `meta_config<T>` |

---

## 2. 常见踩坑与避坑方式

### 坑 1：多 `.cpp` 文件中特化位置不一致导致 ODR 隐患

**错误做法**：在 `a.cpp` 里写了 `template <> struct refl::meta_config<Order> { ... };`，但 `b.cpp` 没有包含这段特化直接调用 `refl::meta<Order>`（在 `b.cpp` 里会按自动规则反射甚至编译失败，构成违反 ODR）。

**正确做法**：对 `refl::meta_config<T>`、`refl::enum_config<E>`、`refl::enum_range<E>` 和 `refl::is_reflect_excluded_v<T>` 的特化，**必须写在定义 `T` / `E` 的头文件（或集中引入的公共头文件）中**，保证全工程每个编译单元看到完全一致的元数据定义。

### 坑 2：反序列化热路径不用 `with_hint`

在解析 JSON / Protobuf / 配置表时，字段大概率按结构体声明顺序到达。直接用 `dispatch_by_name` 每次都要走哈希计算与探查；改用 `dispatch_by_name_with_hint(obj, key, hint, visitor)` 可以在顺序命中时降为一次 `hint` 下标直接比对，末尾字段命中后还会自动回绕 `hint = 0`，未命中时保持原有 `hint` 不受脏键干扰。

### 坑 3：空结构体 + 泛型 lambda 返回 `bool` 或 `expected`

对于没有任何激活字段（或所有字段均被 `refl::skip`）的结构体：
```cpp
struct Empty {};
```
如果传入一个泛型 lambda `[](auto& f) -> MyExpected { ... }`，由于没有任何字段可用来实例化 `auto&`，编译器无法从外部推导出返回值是 `MyExpected` 还是 `void`。请显式指定第一模板参数：
```cpp
auto res = refl::for_each_field<MyExpected>(empty, visitor);
auto hit = refl::dispatch_by_name<MyExpected>(empty, "x", visitor);
```
如果 lambda 参数类型不是泛型（或者只是返回 `void`），则无需显式指定。

### 坑 4：试图把临时 `refl::fixed_string` 隐式转成 `std::string_view`

`refl::fixed_string` 构造函数为 `consteval`（只允许编译期常量字符数组构造），且**显式删除了右值向 `std::string_view` 的转换**（`operator std::string_view() const&& = delete;`），防止 `std::string_view sv = refl::fixed_string("abc");` 产生悬垂视图。请直接使用字面量、`std::string_view` 或具有静态存储期的 `constexpr fixed_string` 变量。

### 坑 5：无固定底层类型的旧式 `enum`

在 Clang 20+ 与严格标准模式下，把未指定底层类型的传统 `enum`（如 `enum Code { A = 1, B = 2 };`）在常量表达式中强转为范围外整数属于 UB / 编译失败。**团队规范建议一律使用 `enum class` 或为旧式枚举加上固定底层类型 `enum Code : int`**；枚举值稀疏或跨度超过 `4096` 时直接使用 `refl::enum_config<E>`。

### 坑 6：同一字段重复 `alias` 或不同字段名称冲突

- 同一个 `refl::field<...>` 内写多个 `refl::alias<...>` 会在访问 `names` / `field_info` 时触发 `static_assert`。
- 不同字段有效名称冲突在实例化 `meta<T>::name_map`（或 `find_field_index`、`dispatch_by_name`）时触发编译期失败。
- `refl::field<nullptr>()` 在约束层即被拒绝，避免运行时空成员指针解引用 UB。

---

## 3. 编译选项与跨平台提示

- **Zero-SIOF 保证**：`refl` 在编译期仅通过 `union`（默认激活空占位 `char dummy{}`）提取字段信息，不会触发任何全局静态构造函数与析构函数（Zero-SIOF），适合在全局初始化前和多线程只读并发场景安全使用。
- **无异常与无 RTTI**：核心头完全兼容 `-fno-exceptions -fno-rtti`（适合嵌入式、游戏引擎与高性能微服务）。
- **Windows / MSVC 注意事项**：
  - `refl::refl` 自身不向消费端强塞全局编译选项；请在项目侧开启 `/std:c++20`（或更高）。
  - 如反射包含大量字段的超大结构体或包含中文字符串字面量，建议消费端按需添加 `/bigobj` 与 `/utf-8`。
  - 支持 `clang-cl`（自动识别 MSVC ABI `[[msvc::no_unique_address]]` 与 Clang `__PRETTY_FUNCTION__` 路径）。
- **C++26 P2996 预览后端（`REFL_ENABLE_CXX26=ON`）**：
  - 当前默认关闭（`OFF`），仅作为面向 P2996 试验编译器的预览能力；**生产环境请始终使用默认 C++20+ 后端**。
