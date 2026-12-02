# refl (C++20+ Header-Only Reflection)

纯 C++20+、零第三方运行时依赖、100% 无宏风格的 Header-Only 编译期反射库，跨平台支持 **Linux / macOS / Windows**，面向高性能序列化与元编程基础设施设计，并为 C++26 P2996 静态反射提供平滑后端扩展。

## 核心特性

- **纯 C++20+ Header-Only & 零外部依赖**：仅依赖 C++20 标准库（兼容 `-fno-exceptions`），不依赖 `frozen` 或任何第三方头文件。
- **100% 无宏 & 统一 IR (`refl::meta<T>`)**：
  - 聚合体结构体（默认支持最多 `128` 字段，可通过 `scripts/gen_bind.py` 重新生成）开箱即用，支持 `___` 前缀关键字转义（如 `___class` 映射为 `"class"`，同时保留 `raw_name == "___class"`）。
  - 非聚合体、字段别名（`refl::alias<"name">`）、跳过字段（`refl::skip`）、必填标记（`refl::required`）、类型别名（`meta_config<T>::name`）及自定义属性标签（继承 `refl::attr_tag`）均通过非侵入式 `refl::meta_config<T>` 声明。
  - 为私有成员反射预留无宏侵入式扩展口 `refl::reflect_access`（友元 + `static constexpr auto refl_fields()`），并在 C++26 后端提供 `refl::allow_private_reflection_v<T>` 显式 opt-in 开关（默认 `false` 遵守 `access_context::current()`）。
- **Zero-UB & 极速分发**：
  - 彻底杜绝假对象地址偏移算术与未对齐强转，使用结构化绑定单次访问与安全指针比较。
  - 编译器自研 `consteval` 查找表：`refl::static_string_map`（`<= 12` 线性扫描，`> 12` FNV-1a 开放寻址哈希表）与 `refl::static_int_map`（跨度 `<= 256` O(1) 稠密表，否则二分查找）。
  - `dispatch_by_index_unchecked` 在 `N <= 32` 时采用分治 8 路 `switch`，`N > 32` 时采用编译期函数指针跳表；`dispatch_by_name_with_hint` 支持顺序字段预测快路径。
- **泛型 `expected`-like 短路协议**：
  - `for_each_field`、`dispatch_by_index`、`dispatch_by_name`、`dispatch_by_name_with_hint` 原生支持返回 `bool` 或任意 `expected<void, E>`（如 `std::expected`、`iguana::expected`、`tl::expected`）并自动短路传播错误，零耦合任何特定错误库。
- **完整枚举反射**：
  - 支持 `refl::enum_to_name`、`refl::name_to_enum`、`refl::enum_count`、`refl::enum_entries`、`refl::enum_values`、`refl::enum_names`、`refl::for_each_enum`。
  - 支持自动范围探测（`refl::enum_range<E>`）、稀疏值列表（`enum_config<E>::values`）与自定义名值映射（`enum_config<E>::entries`）；C++26 下自动使用 `std::meta::enumerators_of`。
- **C++26 P2996 就绪**：
  - `include/refl/backend_cxx26.hpp` 支持继承体系基类递归收集、`refl::skip_base` / `refl::skip_base_v`、`[[= ...]]` 注解与 `attr_tag` 统一桥接。

## 编译器基线

- **Linux**: GCC 11+ / Clang 15+
- **macOS**: Apple Clang 15+
- **Windows**: MSVC 2022 17.8+（CMake INTERFACE target 自动附加 `/Zc:__cplusplus /utf-8 /bigobj`）

## 快速上手

```cpp
#include "refl/refl.hpp"
#include <iostream>

struct Config {
  std::string host;
  uint16_t port;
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

  size_t hint = 0;
  refl::dispatch_by_name_with_hint(cfg, "port", hint, [](auto& val) {
    if constexpr (std::same_as<std::remove_cvref_t<decltype(val)>, uint16_t>) {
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
./build/bench_dispatch
```

开启 ASan + UBSan：

```bash
cmake -S . -B build-asan -G Ninja -DCMAKE_BUILD_TYPE=Debug -DREFL_ENABLE_SANITIZERS=ON
cmake --build build-asan
ctest --test-dir build-asan --output-on-failure
```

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
  GIT_TAG main
)
FetchContent_MakeAvailable(refl)
target_link_libraries(your_app PRIVATE refl::refl)
```

作为子项目引入时，`REFL_BUILD_TESTS` 与 `REFL_BUILD_EXAMPLES` 自动默认为 `OFF`；也可以直接把 `include/refl` 加入头文件搜索路径零 CMake 引入 `#include "refl/refl.hpp"`。
