#include "refl/refl.hpp"

#include <cstddef>
#include <string>
#include <tuple>

#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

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

const void* tu_a_point_names();
const void* tu_a_point_map();
const void* tu_a_large_names();
const void* tu_a_large_map();
const void* tu_a_config_names();
const void* tu_a_enum_entries();
int tu_a_siof_ctors();
int tu_a_run();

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

const int g_tu_a_siof_ctors = [] {
  const auto nm = refl::field_name<SideEffect, 0>();
  const auto& names = refl::meta<SideEffect>::names;
  return (nm == "member" && names.size() == 2) ? SiofMember::ctors : -1;
}();

const void* tu_a_point_names() { return &refl::meta<SharedPoint>::names; }
const void* tu_a_point_map() { return &refl::meta<SharedPoint>::name_map; }
const void* tu_a_large_names() { return &refl::meta<Large20>::names; }
const void* tu_a_large_map() { return &refl::meta<Large20>::name_map; }
const void* tu_a_config_names() { return &refl::meta<ConfigItem>::names; }
const void* tu_a_enum_entries() { return &refl::enum_entries<SharedColor>(); }
int tu_a_siof_ctors() { return g_tu_a_siof_ctors; }

int tu_a_run() {
  SharedPoint p{3, 4};
  int sum = 0;
  refl::for_each_field(p, [&](const auto& f) { sum += f; });
  ConfigItem cfg{10, "ok"};
  refl::dispatch_by_name(cfg, "item_id", [&](auto& f) {
    if constexpr (std::same_as<std::remove_cvref_t<decltype(f)>, int>) {
      sum += f;
    }
  });
  return sum + (refl::enum_to_name(SharedColor::Red) == "Red" ? 1 : 0);
}

}  // namespace multi_tu_test

TEST_CASE("multi-TU ODR linkage and zero-SIOF identity") {
  CHECK(multi_tu_test::tu_a_siof_ctors() == 0);
  CHECK(multi_tu_test::tu_b_siof_ctors() == 0);
  CHECK(multi_tu_test::SiofMember::ctors == 0);
  CHECK(multi_tu_test::SiofMember::dtors == 0);

  CHECK(multi_tu_test::tu_a_point_names() == multi_tu_test::tu_b_point_names());
  CHECK(multi_tu_test::tu_a_point_map() == multi_tu_test::tu_b_point_map());
  CHECK(multi_tu_test::tu_a_large_names() == multi_tu_test::tu_b_large_names());
  CHECK(multi_tu_test::tu_a_large_map() == multi_tu_test::tu_b_large_map());
  CHECK(multi_tu_test::tu_a_config_names() ==
        multi_tu_test::tu_b_config_names());
  CHECK(multi_tu_test::tu_a_enum_entries() ==
        multi_tu_test::tu_b_enum_entries());

  CHECK(multi_tu_test::tu_a_run() == 18);
  CHECK(multi_tu_test::tu_b_run() == 53);
}
