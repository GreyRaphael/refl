# refl (C++20+ Header-Only Reflection)

纯 C++20+、零第三方运行时依赖、100% 无宏风格的 Header-Only 编译期反射库，跨平台支持 **Linux / macOS / Windows**，面向高性能序列化与元编程基础设施设计。默认生产基线为 **C++20+**，同时提供 C++26 P2996 静态反射的**实验性预览特性（Preview，默认 `REFL_ENABLE_CXX26=OFF`）**。

## 核心特性

- **纯 C++20+ Header-Only & 零外部依赖**：以 **C++20+** 为默认生产基线，仅依赖标准库（兼容 `-fno-exceptions`），不依赖 `frozen` 或任何第三方头文件。
- **100% 无宏 & 统一 IR (`refl::meta<T>`)**：
  - 聚合体结构体（默认支持最多 `128` 字段，可通过 `scripts/gen_bind.py` 重新生成）开箱即用，支持 `___` 前缀关键字转义（如 `___class` 映射为 `"class"`，同时保留 `raw_name == "___class"`）。
  - 非聚合体、字段别名（`refl::alias<"name">`）、跳过字段（`refl::skip`）、必填标记（`refl::required`）、类型别名（`meta_config<T>::name`）及自定义属性标签（继承 `refl::attr_tag`）均通过非侵入式 `refl::meta_config<T>` 声明。
  - 为私有成员反射预留无宏侵入式扩展口 `refl::reflect_access`（友元 + `static constexpr auto refl_fields()`），并在 C++26 预览后端提供 `refl::allow_private_reflection_v<T>` 显式 opt-in 开关（默认 `false` 遵守 `access_context::current()`）。
  - **C++20 位域 / 匿名联合体说明**：受限于 C++20 结构化绑定对位域（bitfield）与匿名联合体（anonymous union）成员会在非直接上下文触发硬错误（`[temp.deduct]/8`），包含此类成员的结构体请通过 `template <> inline constexpr bool refl::is_reflect_excluded_v<T> = true;` 显式排除，或使用 `refl::meta_config<T>` 定制字段元数据。
- **Zero-UB & 极速分发**：
  - 彻底杜绝假对象地址偏移算术与未对齐强转，使用编译期联合体与结构化绑定单次访问，彻底消除静默全局构造（Zero-SIOF）与安全指针比较。
  - 编译器自研 `consteval` 查找表：`refl::static_string_map`（`<= 4` 线性扫描，`> 4` 为 `fmix64(FNV-1a)` 开放寻址哈希表与长度掩码预过滤）与 `refl::static_int_map`（跨度 `< 1024` 且密度达标时为 O(1) 稠密表，否则无分支二分查找）。
  - `dispatch_by_index_unchecked` 在 `N <= 64` 时采用扁平 `switch`，`N > 64` 时采用二分分治 `switch`；`dispatch_by_name_with_hint` 支持顺序字段预测与末尾回绕快路径。
- **泛型 `expected`-like 短路协议**：
  - `for_each_field`、`dispatch_by_index`、`dispatch_by_name`、`dispatch_by_name_with_hint` 原生支持返回 `bool` 或任意 `expected<void, E>`（如 `std::expected`、`iguana::expected`、`tl::expected`）并自动短路传播错误，零耦合任何特定错误库。
- **完整枚举反射**：
  - 同时支持有作用域 `enum class` 与旧式无作用域 `enum`，提供 `refl::enum_to_name`、`refl::name_to_enum`、`refl::enum_count`、`refl::enum_entries`、`refl::enum_values`、`refl::enum_names`、`refl::for_each_enum`。
  - 支持自动范围探测（`refl::enum_range<E>`，默认自动探测最大跨度 `4096`，超出需改用 `enum_config<E>`）、稀疏值列表（`enum_config<E>::values`）与自定义名值映射（`enum_config<E>::entries`）；C++26 预览后端下使用 `std::meta::enumerators_of`。
  - **旧式无作用域枚举说明**：无固定底层类型的 `enum` 若在常量表达式中强转超出其位宽范围的枚举值，在 C++ 标准与 Clang 20+ 下属于 UB / 硬错误；需要越界枚举值或严格跨编译器兼容时，请为枚举指定固定底层类型（如 `enum Code : int`）或特化 `refl::enum_config<E>`。
- **C++26 P2996 实验性预览后端（Preview，默认 `REFL_ENABLE_CXX26=OFF`）**：
  - `include/refl/backend_cxx26.hpp` 提供实验性预览支持（需要支持 P2996 `<meta>` 与 `-freflection` 的试验编译器），支持继承体系基类递归收集、`refl::skip_base` / `refl::skip_base_v`、`[[= ...]]` 注解与 `attr_tag` 统一桥接；生产环境请继续使用默认 C++20+ 后端。

## 适用场景与边界

### 适用场景

- **序列化 / 反序列化**：JSON、YAML、TOML、Protobuf、MsgPack、CSV 及二进制编解码；配合 `dispatch_by_name_with_hint` 与 `expected` 短路可构造高吞吐反序列化路径。
- **ORM 与数据持久化**：依托 `refl::alias`、自定义 `attr_tag`（如列名/主键/长度约束）与字段遍历，自动完成结构体与 SQL 列映射及 `INSERT` / `SELECT` 语句构建。
- **配置加载、CLI 参数与环境变量绑定**：用 `attr_tag` 标注 `--flag`、`EnvVar` 与帮助说明，通过 `for_each_meta<T>` 自动生成 `--help` 并通过 `dispatch_by_name` 直接填充配置结构体。
- **声明式数据校验与 Schema 生成**：结合 `refl::required`、范围/正则等属性标签与 `expected` 短路实现一次遍历校验；也可在无对象实例时由 `for_each_meta<T>` 生成 JSON Schema / OpenAPI / 数据字典。
- **调试打印、结构化日志、对象 Diff 与敏感字段脱敏**：参考 [`struct_printer.cpp`](examples/struct_printer.cpp)，一套泛型逻辑即可覆盖零手写格式化、日志键值展开、配置热更新字段对比及敏感字段（token/password）自动掩码。
- **泛型样板消除与局部补丁（Patch / Merge）**：通过 `tie_fields` / `for_each_field` 自动实现通用比较、哈希组合，或结合 `dispatch_by_name_with_hint` 按上游变更键做局部字段覆盖。
- **GUI 属性面板与游戏/实时仿真工具链**：按 `refl::concepts` 与 `for_each_enum` 自动驱动 Dear ImGui / Qt 编辑器控件生成；兼容 `-fno-exceptions -fno-rtti` 且 Zero-SIOF，适合 ECS 组件与引擎工具。
- **脚本绑定与 HTTP / RPC 参数映射**：用 `for_each_meta<T>` / `dispatch_by_name` 自动向 Lua / Python 注册字段读写接口，或将 HTTP Query / Form / Header 绑定到强类型请求体。
- **枚举驱动协议与自动化测试**：用 `enum_to_name` / `name_to_enum` / `for_each_enum` 管理错误码与协议状态表，或基于字段元信息为 Fuzzing / Property-based Testing 自动生成测试输入。

### 不太适合的场景（设计边界）

- **成员函数 / 虚函数动态反射与运行时多态工厂**：`refl` 专注**数据成员与枚举**的零开销编译期反射，不维护全局运行时类注册表与虚方法分发表；如需按类名字符串动态创建多态派生对象或反射调用任意成员方法，需搭配额外的运行时类型注册机制。

## 编译器基线

- **Linux**: GCC 11+ / Clang 15+
- **macOS**: Apple Clang 15+
- **Windows**: MSVC 2022 17.8+（需启用 `/std:c++20` 或更高；库自身检测 `_MSVC_LANG` 且 `refl::refl` 不向消费端注入全局编译选项；若反射大型结构体或使用非 ASCII 源码，建议按需在消费端自行启用 `/bigobj`、`/utf-8` 或 `/Zc:__cplusplus`）

## 文档与教程

详细使用教程、API 速查与常见避坑指南请查看 [`docs/`](docs/README.md)：

- [文档导航与 5 分钟快速上手](docs/README.md)
- [结构体反射与元数据定制教程](docs/struct-reflection.md)（聚合体、`meta_config`、`reflect_access`、可选宏 `refl/macros.hpp`、自定义属性）
- [遍历、转换与高性能分发教程](docs/traversal-dispatch.md)（`for_each_field`、`expected` 短路、`dispatch_by_name_with_hint`）
- [枚举反射教程](docs/enum-reflection.md)（自动探测、`enum_range`、稀疏 `enum_config`）
- [完整 API 速查手册](docs/api-reference.md)
- [生产注意事项与最佳实践](docs/pitfalls-and-tips.md)

## 快速上手

```cpp
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <string>
#include <type_traits>

#include "refl/refl.hpp"

struct Config {
  std::string host;
  std::uint16_t port;
  bool tls;
};

enum class Mode { Fast, Safe };

int main() {
  static_assert(refl::meta<Config>::count == 3);
  static_assert(refl::meta<Config>::names[1] == "port");
  static_assert(refl::enum_to_name(Mode::Safe) == "Safe");

  Config cfg{"127.0.0.1", 8443, true};
  refl::for_each_field(cfg, [](const auto& val, auto info) {
    std::cout << info.name << " = " << val << "\n";
  });

  std::size_t hint = 0;
  refl::dispatch_by_name_with_hint(cfg, "port", hint, [](auto& val) {
    if constexpr (std::same_as<std::remove_cvref_t<decltype(val)>,
                               std::uint16_t>) {
      val = 9000;
    }
  });
}
```

## 构建与测试

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DREFL_BUILD_BENCHMARKS=ON
cmake --build build
ctest --test-dir build --output-on-failure
./build/basic_usage
./build/struct_printer
./build/macro_private_members
./build/bench_dispatch
```

开启 ASan + UBSan（GCC / Clang）：

```bash
cmake -S . -B build-asan -G Ninja -DCMAKE_BUILD_TYPE=Debug -DREFL_ENABLE_SANITIZERS=ON
cmake --build build-asan
ctest --test-dir build-asan --output-on-failure
```

常用 CMake 选项：
- `REFL_BUILD_TESTS`：构建单元测试（顶层默认 `ON`，若显式 `-DBUILD_TESTING=OFF` 或作为子项目则默认 `OFF`）
- `REFL_BUILD_EXAMPLES`：构建示例程序（顶层默认 `ON`，子项目默认 `OFF`）
- `REFL_BUILD_BENCHMARKS`：构建基准测试（默认 `OFF`）
- `REFL_ENABLE_SANITIZERS`：开启 ASan + UBSan 与 `-fno-sanitize-recover=all`（默认 `OFF`，仅 GCC/Clang）
- `REFL_ENABLE_CXX26`：开启实验性 C++26 P2996 反射预览编译标志（默认 `OFF`）
- `REFL_WERROR`：在内部测试/示例/基准目标中将警告视为错误（默认 `OFF`）

## CMake 集成

方式一 — Git Submodule：

```cmake
add_subdirectory(third_party/refl)
target_link_libraries(your_app PRIVATE refl::refl)
```

方式二 — `FetchContent`：

```cmake
include(FetchContent)
FetchContent_Declare(
  refl
  GIT_REPOSITORY https://github.com/GreyRaphael/refl.git
  GIT_TAG v1.1.0 # 建议固定到发布标签或 commit SHA
)
FetchContent_MakeAvailable(refl)
target_link_libraries(your_app PRIVATE refl::refl)
```

方式三 — 安装后使用 `find_package`：

```bash
cmake -S . -B build -DREFL_BUILD_TESTS=OFF -DREFL_BUILD_EXAMPLES=OFF
cmake --install build --prefix /your/install/prefix
```

```cmake
find_package(refl CONFIG REQUIRED)
target_link_libraries(your_app PRIVATE refl::refl)
```

作为子项目引入时，`REFL_BUILD_TESTS`、`REFL_BUILD_EXAMPLES` 与 `REFL_INSTALL` 自动默认为 `OFF`；也可以直接把 `include` 加入头文件搜索路径零 CMake 引入 `#include "refl/refl.hpp"`。
