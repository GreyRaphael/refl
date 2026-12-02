#include "refl/refl.hpp"

#include <cstddef>
#include <string>
#include <tuple>

namespace multi_tu_test {

struct SharedPoint {
  int x;
  int y;
};

struct SiofMember {
  inline static int ctors = 0;
  inline static int dtors = 0;
  SiofMember() noexcept { ++ctors; }
  SiofMember(const SiofMember&) noexcept { ++ctors; }
  ~SiofMember() noexcept { ++dtors; }
};

struct SideEffect {
  SiofMember member;
  int value;
};

struct Large20 {
  int k00, k01, k02, k03, k04, k05, k06, k07, k08, k09;
  int k10, k11, k12, k13, k14, k15, k16, k17, k18, k19;
};

struct ConfigItem {
  int id{};
  std::string tag{};
};

enum class SharedColor { Red, Green, Blue };

const void* tu_b_point_names();
const void* tu_b_point_map();
const void* tu_b_large_names();
const void* tu_b_large_map();
const void* tu_b_config_names();
const void* tu_b_enum_entries();
int tu_b_siof_ctors();
int tu_b_run();

}  // namespace multi_tu_test

template <>
struct refl::meta_config<multi_tu_test::ConfigItem> {
  static constexpr std::string_view name = "Item";
  static constexpr auto fields = std::make_tuple(
      refl::field<&multi_tu_test::ConfigItem::id>(refl::alias<"item_id">),
      refl::field<&multi_tu_test::ConfigItem::tag>());
};

namespace multi_tu_test {

const int g_tu_b_siof_ctors = [] {
  const auto nm = refl::field_name<SideEffect, 0>();
  const auto& names = refl::meta<SideEffect>::names;
  return (nm == "member" && names.size() == 2) ? SiofMember::ctors : -1;
}();

const void* tu_b_point_names() { return &refl::meta<SharedPoint>::names; }
const void* tu_b_point_map() { return &refl::meta<SharedPoint>::name_map; }
const void* tu_b_large_names() { return &refl::meta<Large20>::names; }
const void* tu_b_large_map() { return &refl::meta<Large20>::name_map; }
const void* tu_b_config_names() { return &refl::meta<ConfigItem>::names; }
const void* tu_b_enum_entries() { return &refl::enum_entries<SharedColor>(); }
int tu_b_siof_ctors() { return g_tu_b_siof_ctors; }

int tu_b_run() {
  SharedPoint p{10, 20};
  int out = 0;
  refl::dispatch_by_name(p, "y", [&](const auto& f) { out += f; });
  Large20 lg{};
  lg.k17 = 30;
  refl::dispatch_by_name(lg, "k17", [&](const auto& f) { out += f; });
  auto c = refl::name_to_enum<SharedColor>("Blue");
  return out + (c == SharedColor::Blue ? 3 : 0);
}

}  // namespace multi_tu_test
