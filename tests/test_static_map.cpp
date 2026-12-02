#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

#include <array>
#include <cstdint>
#include <string_view>

#include "refl/static_map.hpp"

namespace {

enum class SparseCode : int32_t {
  Alpha = -100,
  Beta = 0,
  Gamma = 500,
  Delta = 10000,
};

}  // namespace

TEST_CASE("static_string_map empty, linear small, and hash large") {
  static constexpr refl::static_string_map<0> empty_map{};
  static_assert(empty_map.empty());
  static_assert(empty_map.size() == 0);
  static_assert(!empty_map.find("anything").has_value());
  CHECK(empty_map.empty());

  static constexpr std::array<std::string_view, 4> small_keys{
      "id", "name", "active", "score"};
  static constexpr refl::static_string_map<4> small_map(small_keys);
  static_assert(!decltype(small_map)::use_hash);
  static_assert(small_map.size() == 4);
  static_assert(small_map.find("id") == 0);
  static_assert(small_map.find("score") == 3);
  static_assert(!small_map.find("missing").has_value());
  CHECK(small_map.find("active") == 2);

  static constexpr std::array<refl::string_map_entry, 3> custom_entries{{
      {"ten", 10},
      {"twenty", 20},
      {"thirty", 30},
  }};
  static constexpr refl::static_string_map<3> custom_map(custom_entries);
  static_assert(custom_map.find("twenty") == 20);
  CHECK(custom_map.find("thirty") == 30);

  static constexpr std::array<std::string_view, 20> big_keys{
      "k00", "k01", "k02", "k03", "k04", "k05", "k06", "k07", "k08", "k09",
      "k10", "k11", "k12", "k13", "k14", "k15", "k16", "k17", "k18", "k19"};
  static constexpr refl::static_string_map<20> big_map(big_keys);
  static_assert(decltype(big_map)::use_hash);
  static_assert(big_map.find("k00") == 0);
  static_assert(big_map.find("k13") == 13);
  static_assert(big_map.find("k19") == 19);
  static_assert(!big_map.find("k20").has_value());
  for (size_t i = 0; i < big_keys.size(); ++i) {
    CHECK(big_map.find(big_keys[i]) == i);
  }
}

TEST_CASE("static_int_map empty, dense O(1), signed, enum, and sparse binary") {
  static constexpr std::array<refl::int_map_entry<int>, 0> empty_entries{};
  static constexpr auto empty_int_map =
      refl::make_static_int_map<empty_entries>();
  static_assert(empty_int_map.empty());
  static_assert(!empty_int_map.find(1).has_value());

  static constexpr std::array<refl::int_map_entry<int>, 4> dense_entries{{
      {5, 0},
      {-3, 1},
      {0, 2},
      {12, 3},
  }};
  static constexpr auto dense_map = refl::make_static_int_map<dense_entries>();
  static_assert(decltype(dense_map)::is_dense);
  static_assert(dense_map.find(-3) == 1);
  static_assert(dense_map.find(0) == 2);
  static_assert(dense_map.find(5) == 0);
  static_assert(dense_map.find(12) == 3);
  static_assert(!dense_map.find(1).has_value());
  static_assert(!dense_map.find(-4).has_value());
  CHECK(dense_map.find(12) == 3);

  static constexpr std::array<refl::int_map_entry<SparseCode>, 4> sparse_entries{
      {
          {SparseCode::Delta, 3},
          {SparseCode::Alpha, 0},
          {SparseCode::Gamma, 2},
          {SparseCode::Beta, 1},
      }};
  static constexpr auto sparse_map =
      refl::make_static_int_map<sparse_entries>();
  static_assert(!decltype(sparse_map)::is_dense);
  static_assert(sparse_map.find(SparseCode::Alpha) == 0);
  static_assert(sparse_map.find(SparseCode::Beta) == 1);
  static_assert(sparse_map.find(SparseCode::Gamma) == 2);
  static_assert(sparse_map.find(SparseCode::Delta) == 3);
  static_assert(!sparse_map.find(static_cast<SparseCode>(42)).has_value());
  CHECK(sparse_map.find(SparseCode::Gamma) == 2);
}
