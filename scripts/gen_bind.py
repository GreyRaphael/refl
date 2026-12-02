#!/usr/bin/env python3
"""Generate include/refl/detail/bind_gen.hpp for aggregate structured bindings."""

import argparse
from pathlib import Path


def generate(max_fields: int) -> str:
    lines = [
        "#pragma once",
        "",
        "#include <cstddef>",
        "#include <memory>",
        "#include <tuple>",
        "#include <utility>",
        "",
        '#include "refl/config.hpp"',
        "",
        "namespace refl::detail {",
        "",
        "template <typename T, size_t N>",
        "struct object_binder;",
        "",
        "template <typename T>",
        "struct object_binder<T, 0> {",
        "  static constexpr auto to_ptr_tuple(T&) noexcept { return std::tuple<>{}; }",
        "  static constexpr auto to_ref_tuple(T&) noexcept { return std::tuple<>{}; }",
        "  template <typename Visitor>",
        "  REFL_FORCE_INLINE static constexpr decltype(auto) visit(",
        "      T&, Visitor&& visitor) {",
        "    return std::forward<Visitor>(visitor)();",
        "  }",
        "};",
        "",
        "#define REFL_DEFINE_OBJECT_BINDER(N, ...)                                  \\",
        "  template <typename T>                                                      \\",
        "  struct object_binder<T, N> {                                               \\",
        "    static constexpr auto to_ptr_tuple(T& obj) noexcept {                    \\",
        "      auto& [__VA_ARGS__] = obj;                                             \\",
        "      return std::apply(                                                     \\",
        "          [](auto&... refs) { return std::tuple{std::addressof(refs)...}; }, \\",
        "          std::tie(__VA_ARGS__));                                            \\",
        "    }                                                                        \\",
        "    static constexpr auto to_ref_tuple(T& obj) noexcept {                    \\",
        "      auto& [__VA_ARGS__] = obj;                                             \\",
        "      return std::tie(__VA_ARGS__);                                          \\",
        "    }                                                                        \\",
        "    template <typename Visitor>                                              \\",
        "    REFL_FORCE_INLINE static constexpr decltype(auto) visit(               \\",
        "        T& obj, Visitor&& visitor) {                                         \\",
        "      auto& [__VA_ARGS__] = obj;                                             \\",
        "      return std::forward<Visitor>(visitor)(__VA_ARGS__);                    \\",
        "    }                                                                        \\",
        "  }",
        "",
    ]

    for n in range(1, max_fields + 1):
        fields = ", ".join(f"f{i}" for i in range(n))
        lines.append(f"REFL_DEFINE_OBJECT_BINDER({n}, {fields});")

    lines.extend([
        "",
        "#undef REFL_DEFINE_OBJECT_BINDER",
        "",
        f"inline constexpr size_t max_aggregate_fields = {max_fields};",
        "",
        "}  // namespace refl::detail",
        "",
    ])
    return "\n".join(lines)


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--max-fields", type=int, default=128)
    parser.add_argument(
        "--output",
        type=Path,
        default=Path(__file__).resolve().parent.parent
        / "include"
        / "refl"
        / "detail"
        / "bind_gen.hpp",
    )
    args = parser.parse_args()
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(generate(args.max_fields), encoding="utf-8")


if __name__ == "__main__":
    main()
