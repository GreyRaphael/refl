# `refl` 使用文档导航

欢迎使用 `refl` —— 一个纯 C++20+、零第三方运行时依赖、100% 无宏风格的 Header-Only 编译期反射库（支持 Linux / macOS / Windows）。

本目录面向团队日常开发，提供从入门到进阶的教程、完整 API 速查、实战代码片段及常见避坑指南。

## 阅读路径推荐

| 你想做什么 | 推荐阅读 |
| :--- | :--- |
| 刚接触 `refl`，5 分钟跑通第一个例子 | 本页下方 **5 分钟快速上手** + [basic_usage.cpp](../examples/basic_usage.cpp) |
| 反射聚合体、非聚合体、私有成员（无宏 / 可选宏 `refl/macros.hpp`）与自定义属性 | [结构体反射与元数据定制](struct-reflection.md) + [macro_private_members.cpp](../examples/macro_private_members.cpp) |
| 遍历字段、自定义验证/反序列化分发、接入 `expected` 错误传播 | [遍历、转换与高性能分发](traversal-dispatch.md) |
| 枚举转字符串、字符串转枚举、稀疏枚举与范围配置 | [枚举反射教程](enum-reflection.md) |
| 查阅某个函数/类型/宏的精确签名与行为 | [完整 API 速查手册](api-reference.md) |
| 了解 C++20 反射硬边界、多 TU ODR、编译器选项与常见坑 | [生产注意事项与最佳实践](pitfalls-and-tips.md) |
| 看一个贴近生产的零依赖结构体调试打印器实现 | [struct_printer.cpp](../examples/struct_printer.cpp) |

## 环境与集成方式

- **最低标准**：C++20（自动适配 C++23 `std::expected`；C++26 P2996 后端为实验性预览，默认关闭）
- **编译器基线**：Linux GCC 11+ / Clang 15+，macOS Apple Clang 15+，Windows MSVC 2022 17.8+（或 `clang-cl`）
- **三种接入方式**：
  1. **零 CMake**：直接将仓库 `include/` 加入头文件搜索路径，`#include "refl/refl.hpp"`。
  2. **CMake 子目录 / `FetchContent`**：`target_link_libraries(your_app PRIVATE refl::refl)`。
  3. **系统安装**：`cmake --install` 后使用 `find_package(refl CONFIG REQUIRED)` 并链接 `refl::refl`。

## 5 分钟快速上手

下面这个完整可编译示例涵盖了日常最常用的 4 项能力：聚合体零配置反射、结构化字段遍历、带顺序预测的按名赋值分发、以及枚举名值互转。

```cpp
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <string>
#include <type_traits>

#include "refl/refl.hpp"

enum class Protocol { Tcp = 1, Udp = 2, Quic = 3 };

struct EndpointConfig {
  std::string host;
  std::uint16_t port;
  Protocol proto;
  bool tls;
};

int main() {
  // 1. 编译期即可获取结构元信息
  static_assert(refl::reflectable<EndpointConfig>);
  static_assert(refl::field_count_v<EndpointConfig> == 4);
  static_assert(refl::field_name<EndpointConfig, 1>() == "port");
  static_assert(refl::index_of<EndpointConfig, "tls">() == 3);

  EndpointConfig cfg{"127.0.0.1", 8080, Protocol::Tcp, false};

  // 2. 运行期遍历全部字段（零堆分配、编译期展开）
  refl::for_each_field(cfg, [](const auto& val, auto info) {
    if constexpr (refl::enum_type<decltype(val)>) {
      std::cout << info.name << " = "
                << refl::enum_to_name(val).value_or("unknown") << '\n';
    }
    else {
      std::cout << info.name << " = " << val << '\n';
    }
  });

  // 3. 按运行时字段名分发修改（反序列化场景推荐用 with_hint）
  std::size_t hint = 0;
  refl::dispatch_by_name_with_hint(cfg, "port", hint, [](auto& val) {
    if constexpr (std::same_as<std::remove_cvref_t<decltype(val)>, std::uint16_t>) {
      val = 8443;
    }
  });

  // 4. 枚举名值互转
  if (auto p = refl::name_to_enum<Protocol>("Quic")) {
    cfg.proto = *p;
  }

  std::cout << "updated port=" << refl::get<"port">(cfg)
            << ", proto=" << refl::enum_to_name(cfg.proto).value_or("?") << '\n';
}
```

> **提示**：库内部也支持按模块单独包含头文件（如只需枚举反射可只 `#include "refl/enum_reflect.hpp"`，只需编译期查找表可只 `#include "refl/static_map.hpp"`），业务代码中一般直接 `#include "refl/refl.hpp"` 即可。
