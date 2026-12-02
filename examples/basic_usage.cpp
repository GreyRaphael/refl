#include <concepts>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>

#include "refl/refl.hpp"

// 1. 零宏聚合体：开箱即用
struct ServerConfig {
  std::string host;
  std::uint16_t port;
  bool tls;
};

// 2. 非侵入式 meta_config<T>：支持非聚合体、alias、skip、required 与自定义属性
struct DbTag : refl::attr_tag {
  int column_id;
};

class Account {
 public:
  Account() = default;
  Account(int id, std::string name) : id_(id), name_(std::move(name)) {}

  int id() const noexcept { return id_; }
  const std::string& name() const noexcept { return name_; }

 private:
  friend struct refl::meta_config<Account>;
  int id_{0};
  std::string name_{};
  bool dirty_{false};
};

template <>
struct refl::meta_config<Account> {
  static constexpr std::string_view name = "account";
  static constexpr auto fields = std::make_tuple(
      refl::field<&Account::id_>(refl::alias<"user_id">, refl::required,
                                 DbTag{{}, 1}),
      refl::field<&Account::name_>(refl::alias<"username">, DbTag{{}, 2}),
      refl::field<&Account::dirty_>(refl::skip));
};

// 3. 侵入式私有成员扩展口（100% 无宏）
class SecretBox {
 public:
  int code() const noexcept { return code_; }

 private:
  friend struct refl::reflect_access;
  static constexpr auto refl_fields() noexcept {
    return std::make_tuple(refl::field<&SecretBox::code_>(refl::alias<"code">));
  }
  int code_{200};
};

enum class LogLevel { Trace = 0, Info = 1, Warn = 2, Error = 3 };

namespace {

bool check(bool condition, const char* message) {
  if (!condition) {
    std::cerr << "Check failed: " << message << '\n';
    return false;
  }
  return true;
}

}  // namespace

int main() {
  ServerConfig cfg{"127.0.0.1", 8443, true};
  std::cout << "Struct name: " << refl::meta<ServerConfig>::struct_name()
            << " (fields=" << refl::field_count_v<ServerConfig> << ")\n";

  refl::for_each_field(cfg, [](const auto& field, auto info) {
    std::cout << "  [" << info.index << "] " << info.name << " = " << field
              << "\n";
  });

  Account acc{1001, "alice"};
  std::size_t hint = 0;
  refl::dispatch_by_name_with_hint(acc, "user_id", hint, [](auto& f) {
    if constexpr (std::same_as<std::remove_cvref_t<decltype(f)>, int>) {
      f = 2002;
    }
  });
  if (!check(acc.id() == 2002, "acc.id() == 2002") ||
      !check(refl::get<"username">(acc) == "alice",
             "refl::get<\"username\">(acc) == \"alice\"")) {
    return 1;
  }

  SecretBox box{};
  refl::dispatch_by_name(box, "code", [](auto& f) { f = 204; });
  if (!check(box.code() == 204, "box.code() == 204")) {
    return 1;
  }

  auto lv = refl::name_to_enum<LogLevel>("Warn");
  if (!check(lv == LogLevel::Warn, "lv == LogLevel::Warn") ||
      !check(refl::enum_to_name(*lv) == "Warn",
             "refl::enum_to_name(*lv) == \"Warn\"")) {
    return 1;
  }
  std::cout << "Enum Warn = " << static_cast<int>(*lv) << "\n";
  return 0;
}
