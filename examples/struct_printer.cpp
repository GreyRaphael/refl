#include <array>
#include <charconv>
#include <cmath>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <iostream>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

#include "refl/refl.hpp"

namespace {

// Custom attribute tag consumed by our printer via field_info::has_attr.
struct MaskSecret : refl::attr_tag {};

template <typename Int>
void append_int(std::string& out, Int v, int base = 10) {
  char buf[64];
  auto [ptr, ec] = std::to_chars(buf, buf + sizeof(buf), v, base);
  if (ec == std::errc{}) {
    out.append(buf, static_cast<std::size_t>(ptr - buf));
  }
}

template <typename Float>
void append_float(std::string& out, Float v) {
  if (std::isnan(v)) {
    out.append("nan");
    return;
  }
  if (std::isinf(v)) {
    out.append(v < 0 ? "-inf" : "inf");
    return;
  }
  char buf[64];
  if constexpr (requires { std::to_chars(buf, buf + sizeof(buf), v); }) {
    auto [ptr, ec] = std::to_chars(buf, buf + sizeof(buf), v);
    if (ec == std::errc{}) {
      out.append(buf, static_cast<std::size_t>(ptr - buf));
      return;
    }
  }
  const int n = std::snprintf(buf, sizeof(buf),
                              sizeof(Float) <= 4 ? "%.9g" : "%.17g",
                              static_cast<double>(v));
  if (n > 0) {
    const std::size_t len = static_cast<std::size_t>(n);
    out.append(buf, len < sizeof(buf) ? len : sizeof(buf) - 1);
  }
}

template <typename T>
void append_value(std::string& out, const T& val);

template <bool IncludeSize, refl::reflectable T>
void append_struct(std::string& out, const T& obj) {
  out.append(refl::meta<T>::struct_name());
  if constexpr (IncludeSize) {
    out.append("[size=");
    append_int(out, sizeof(T));
    out.push_back(']');
  }
  out.push_back('(');
  refl::for_each_field(obj, [&](const auto& field, auto info) {
    if constexpr (decltype(info)::index > 0) {
      out.append(", ");
    }
    out.append(info.name);
    out.push_back('=');
    if constexpr (decltype(info)::template has_attr<MaskSecret>) {
      out.append("\"***\"");
    }
    else {
      append_value(out, field);
    }
  });
  out.push_back(')');
}

template <typename T>
void append_value(std::string& out, const T& val) {
  using U = std::remove_cvref_t<T>;

  if constexpr (refl::bool_type<U>) {
    out.append(val ? "true" : "false");
  }
  else if constexpr (std::same_as<U, char>) {
    out.push_back('\'');
    out.push_back(val);
    out.push_back('\'');
  }
  else if constexpr (refl::integral_type<U>) {
    append_int(out, val);
  }
  else if constexpr (refl::floating_type<U>) {
    append_float(out, val);
  }
  else if constexpr (refl::enum_type<U>) {
    if (auto name = refl::enum_to_name(val)) {
      out.append(*name);
    }
    else {
      out.append(refl::short_type_name<U>());
      out.push_back('(');
      append_int(out, static_cast<std::underlying_type_t<U>>(val));
      out.push_back(')');
    }
  }
  else if constexpr (refl::c_array_type<U> &&
                     std::same_as<std::remove_extent_t<U>, char>) {
    std::string_view sv(val, std::extent_v<U>);
    if (auto nul = sv.find('\0'); nul != std::string_view::npos) {
      sv = sv.substr(0, nul);
    }
    out.push_back('"');
    out.append(sv);
    out.push_back('"');
  }
  else if constexpr (std::same_as<U, std::string> ||
                     std::same_as<U, std::string_view>) {
    out.push_back('"');
    out.append(val);
    out.push_back('"');
  }
  else if constexpr (std::same_as<U, std::u8string> ||
                     std::same_as<U, std::u8string_view>) {
    out.push_back('"');
    out.append(reinterpret_cast<const char*>(val.data()), val.size());
    out.push_back('"');
  }
  else if constexpr (std::same_as<U, const char*> || std::same_as<U, char*>) {
    if (val) {
      out.push_back('"');
      out.append(val);
      out.push_back('"');
    }
    else {
      out.append("nullptr");
    }
  }
  else if constexpr (refl::optional_type<U> || refl::smart_ptr_type<U>) {
    if (val) {
      append_value(out, *val);
    }
    else {
      out.append("null");
    }
  }
  else if constexpr (refl::variant_type<U>) {
    std::visit([&](const auto& alt) { append_value(out, alt); }, val);
  }
  else if constexpr (refl::pair_type<U>) {
    out.push_back('(');
    append_value(out, val.first);
    out.append(", ");
    append_value(out, val.second);
    out.push_back(')');
  }
  else if constexpr (refl::tuple_type<U>) {
    out.push_back('(');
    std::apply(
        [&](const auto&... elems) {
          std::size_t idx = 0;
          ((idx++ > 0 ? static_cast<void>(out.append(", ")) : static_cast<void>(0),
            append_value(out, elems)),
           ...);
        },
        val);
    out.push_back(')');
  }
  else if constexpr (refl::map_container<U>) {
    out.push_back('{');
    bool first = true;
    for (const auto& [k, v] : val) {
      if (!first) {
        out.append(", ");
      }
      first = false;
      append_value(out, k);
      out.append(": ");
      append_value(out, v);
    }
    out.push_back('}');
  }
  else if constexpr (refl::sequence_container<U> || refl::set_container<U> ||
                     refl::fixed_array_type<U>) {
    out.push_back('[');
    bool first = true;
    for (const auto& elem : val) {
      if (!first) {
        out.append(", ");
      }
      first = false;
      append_value(out, elem);
    }
    out.push_back(']');
  }
  else if constexpr (refl::reflectable<U>) {
    append_struct<false>(out, val);
  }
  else if constexpr (std::is_pointer_v<U> &&
                     std::is_function_v<std::remove_pointer_t<U>>) {
    if (!val) {
      out.append("nullptr");
    }
    else {
      out.push_back('<');
      out.append(refl::short_type_name<U>());
      out.push_back('>');
    }
  }
  else if constexpr (std::is_pointer_v<U>) {
    if (!val) {
      out.append("nullptr");
    }
    else {
      out.append("0x");
      append_int(
          out,
          reinterpret_cast<std::uintptr_t>(static_cast<const volatile void*>(val)),
          16);
    }
  }
  else {
    out.push_back('<');
    out.append(refl::short_type_name<U>());
    out.push_back('>');
  }
}

template <refl::reflectable T>
void struct2string_to(std::string& out, const T& obj) {
  append_struct<true>(out, obj);
}

template <refl::reflectable T>
std::string struct2string(const T* ptr) {
  if (!ptr) {
    return "nullptr";
  }
  std::string out;
  out.reserve(256);
  struct2string_to(out, *ptr);
  return out;
}

enum class Status { Ok = 0, Busy = 1 };

enum LegacyMode { ModeFast = 1, ModeSafe = 2 };

struct Endpoint {
  std::string host;
  std::uint16_t port;
};

void sample_callback(int) {}

struct Packet {
  std::uint32_t seq;
  Status status;
  Status unknown_status;
  LegacyMode mode;
  LegacyMode unknown_mode;
  char tag[8];
  std::string_view label;
  std::u8string_view utf8_note;
  std::optional<double> latency_ms;
  std::vector<int> hops;
  std::map<std::string, int> counters;
  std::array<int, 2> bounds;
  std::tuple<int, bool> flags;
  std::variant<int, std::string> payload;
  std::unique_ptr<Endpoint> target;
  const int* raw_ptr;
  volatile int* vol_ptr;
  void (*cb)(int);
};

class Session {
 public:
  Session(int id, std::string token, int internal_ver)
      : id_(id), token_(std::move(token)), internal_ver_(internal_ver) {}

 private:
  friend struct refl::meta_config<Session>;
  int id_;
  std::string token_;
  int internal_ver_;
};

}  // namespace

template <>
struct refl::meta_config<Session> {
  static constexpr std::string_view name = "Session";
  static constexpr auto fields = std::make_tuple(
      refl::field<&Session::id_>(refl::alias<"session_id">),
      refl::field<&Session::token_>(refl::alias<"token">, MaskSecret{}),
      refl::field<&Session::internal_ver_>(refl::skip));
};

int main() {
  const int sample_val = 7;
  volatile int vol_val = 11;
  Packet pkt{
      .seq = 42,
      .status = Status::Busy,
      .unknown_status = static_cast<Status>(99),
      .mode = ModeFast,
      .unknown_mode = static_cast<LegacyMode>(3),
      .tag = {'r', 'e', 'f', 'l', '\0', 'x', 'y', 'z'},
      .label = "fast",
      .utf8_note = u8"ok",
      .latency_ms = 1.25,
      .hops = {10, 20, 30},
      .counters = {{"rx", 5}, {"tx", 9}},
      .bounds = {1, 8},
      .flags = {3, true},
      .payload = std::string("ping"),
      .target = std::make_unique<Endpoint>(Endpoint{"127.0.0.1", 8080}),
      .raw_ptr = &sample_val,
      .vol_ptr = &vol_val,
      .cb = sample_callback,
  };

  std::string buf;
  buf.reserve(256);
  struct2string_to(buf, pkt);
  std::cout << buf << '\n';

  const Packet* null_pkt = nullptr;
  if (struct2string(null_pkt) != "nullptr") {
    return 1;
  }
  if (buf.find("Packet[size=") == std::string::npos ||
      buf.find("status=Busy") == std::string::npos ||
      buf.find("unknown_status=Status(99)") == std::string::npos ||
      buf.find("mode=ModeFast") == std::string::npos ||
      buf.find("unknown_mode=LegacyMode(3)") == std::string::npos ||
      buf.find("tag=\"refl\"") == std::string::npos ||
      buf.find("utf8_note=\"ok\"") == std::string::npos ||
      buf.find("vol_ptr=0x") == std::string::npos ||
      buf.find("cb=<") == std::string::npos ||
      buf.find("target=Endpoint(host=\"127.0.0.1\", port=8080)") ==
          std::string::npos) {
    return 2;
  }

  Session s{101, "super-secret-token", 9};
  const std::string session_str = struct2string(&s);
  std::cout << session_str << '\n';
  if (session_str.find("session_id=101") == std::string::npos ||
      session_str.find("token=\"***\"") == std::string::npos ||
      session_str.find("super-secret-token") != std::string::npos ||
      session_str.find("internal_ver") != std::string::npos) {
    return 3;
  }

  return 0;
}
