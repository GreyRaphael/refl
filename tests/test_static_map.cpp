#include "refl/static_map.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>
#include <string_view>

#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

namespace {

enum class SparseCode : std::int32_t {
  Alpha = -100,
  Beta = 0,
  Gamma = 500,
  Delta = 10000,
};

enum class GapEnum2 : std::int32_t {
  Zero = 0,
  High = 255,
};

consteval auto make_reverse_int_entries_1024() noexcept {
  std::array<refl::int_map_entry<int>, 1024> arr{};
  for (std::size_t i = 0; i < 1024; ++i) {
    const int k = static_cast<int>(1023 - i) * 3;
    arr[i] = refl::int_map_entry<int>{k, i};
  }
  return arr;
}

consteval auto make_dense_boundary_entries_256() noexcept {
  std::array<refl::int_map_entry<int>, 256> arr{};
  for (std::size_t i = 0; i < 256; ++i) {
    arr[i] = refl::int_map_entry<int>{static_cast<int>(i * 4), i};
  }
  return arr;
}

}  // namespace

TEST_CASE("static_string_map empty, threshold boundaries, and hash mode") {
  static constexpr refl::static_string_map<0> empty_map{};
  static_assert(empty_map.empty());
  static_assert(empty_map.size() == 0);
  static_assert(!empty_map.find("anything").has_value());
  static_assert(!empty_map.find("").has_value());
  CHECK(empty_map.empty());
  CHECK(!empty_map.find(std::string("missing")).has_value());

  static constexpr std::array<std::string_view, 1> one_key{"only"};
  static constexpr refl::static_string_map<1> one_map(one_key);
  static_assert(!decltype(one_map)::use_hash);
  static_assert(one_map.find("only") == 0);
  static_assert(!one_map.find("other").has_value());
  CHECK(one_map.find(std::string("only")) == 0);
  CHECK(!one_map.find(std::string("onl")).has_value());

  static constexpr std::array<std::string_view, 2> two_keys{"x", "yy"};
  static constexpr refl::static_string_map<2> two_map(two_keys);
  static_assert(!decltype(two_map)::use_hash);
  static_assert(two_map.find("x") == 0);
  static_assert(two_map.find("yy") == 1);
  CHECK(two_map.find(std::string("yy")) == 1);

  static constexpr std::array<std::string_view, 4> thresh_keys{
      "id", "name", "active", "score"};
  static constexpr refl::static_string_map<4> thresh_map(thresh_keys);
  static_assert(refl::static_string_map<4>::linear_threshold == 4);
  static_assert(!decltype(thresh_map)::use_hash);
  static_assert(thresh_map.size() == 4);
  static_assert(thresh_map.find("id") == 0);
  static_assert(thresh_map.find("score") == 3);
  static_assert(!thresh_map.find("missing").has_value());
  CHECK(thresh_map.find(std::string("active")) == 2);
  CHECK(!thresh_map.find(std::string("none")).has_value());

  static constexpr std::array<std::string_view, 5> five_keys{
      "a", "bb", "ccc", "dddd", "eeeee"};
  static constexpr refl::static_string_map<5> five_map(five_keys);
  static_assert(decltype(five_map)::use_hash);
  static_assert(five_map.find("a") == 0);
  static_assert(five_map.find("eeeee") == 4);
  static_assert(!five_map.find("zzzzz").has_value());
  CHECK(five_map.find(std::string("ccc")) == 2);
  CHECK(!five_map.find(std::string("xxxxx")).has_value());

  static constexpr std::array<refl::string_map_entry, 3> custom_entries{{
      {"ten", 10},
      {"twenty", 20},
      {"thirty", 30},
  }};
  static constexpr refl::static_string_map<3> custom_map(custom_entries);
  static_assert(custom_map.find("twenty") == 20);
  CHECK(custom_map.find(std::string("thirty")) == 30);

  static constexpr std::array<std::string_view, 12> keys12{
      "f00", "f01", "f02", "f03", "f04", "f05",
      "f06", "f07", "f08", "f09", "f10", "f11"};
  static constexpr refl::static_string_map<12> map12(keys12);
  static_assert(decltype(map12)::use_hash);
  static_assert(map12.find("f00") == 0);
  static_assert(map12.find("f11") == 11);
  CHECK(!map12.find(std::string("f12")).has_value());

  static constexpr std::array<std::string_view, 13> keys13{
      "f00", "f01", "f02", "f03", "f04", "f05", "f06",
      "f07", "f08", "f09", "f10", "f11", "f12"};
  static constexpr refl::static_string_map<13> map13(keys13);
  static_assert(decltype(map13)::use_hash);
  static_assert(map13.find("f12") == 12);
  CHECK(map13.find(std::string("f12")) == 12);

  static constexpr std::array<std::string_view, 20> big_keys{
      "k00", "k01", "k02", "k03", "k04", "k05", "k06", "k07", "k08", "k09",
      "k10", "k11", "k12", "k13", "k14", "k15", "k16", "k17", "k18", "k19"};
  static constexpr refl::static_string_map<20> big_map(big_keys);
  static_assert(decltype(big_map)::use_hash);
  static_assert(big_map.find("k00") == 0);
  static_assert(big_map.find("k13") == 13);
  static_assert(big_map.find("k19") == 19);
  static_assert(!big_map.find("k20").has_value());
  for (std::size_t i = 0; i < big_keys.size(); ++i) {
    CHECK(big_map.find(std::string(big_keys[i])) == i);
  }
}

TEST_CASE("static_string_map collisions, wrap-around, empty/NUL and long misses") {
  // All 10 keys share bucket 31 (table_cap == 32), forcing wrap-around probing.
  static constexpr std::array<std::string_view, 10> collided_keys{
      "k_aar", "k_ace", "k_afm", "k_aft", "k_ahk",
      "k_aiu", "k_ajl", "k_ajr", "k_akx", "k_anh"};
  static constexpr refl::static_string_map<10> collided_map(collided_keys);
  static_assert(decltype(collided_map)::table_cap == 32);
  for (std::size_t i = 0; i < collided_keys.size(); ++i) {
    CHECK(collided_map.find(std::string(collided_keys[i])) == i);
  }
  // k_aoz also hashes to bucket 31 with length 5; walks probe chain to miss.
  static_assert(!collided_map.find("k_aoz").has_value());
  CHECK(!collided_map.find(std::string("k_aoz")).has_value());
  CHECK(!collided_map.find(std::string("k_ash")).has_value());

  static constexpr std::string_view nul_a("a\0b", 3);
  static constexpr std::string_view nul_b("a\0c", 3);
  static constexpr std::string_view long_key(
      "long_key_exceeding_64_bytes_0123456789_abcdefghijklmnopqrstuvwxyz_"
      "ABCDEFGHIJKLMNOPQRSTUVWXYZ");
  static constexpr std::array<std::string_view, 6> edge_keys{
      "", "a", nul_a, nul_b, "exact_len_16_key", long_key};
  static constexpr refl::static_string_map<6> edge_map(edge_keys);
  static_assert(edge_map.find("") == 0);
  static_assert(edge_map.find("a") == 1);
  static_assert(edge_map.find(nul_a) == 2);
  static_assert(edge_map.find(nul_b) == 3);
  static_assert(edge_map.find("exact_len_16_key") == 4);
  static_assert(edge_map.find(long_key) == 5);
  static_assert(!edge_map.find(std::string_view("a\0d", 3)).has_value());

  CHECK(edge_map.find(std::string("")) == 0);
  CHECK(edge_map.find(std::string("a\0b", 3)) == 2);
  CHECK(edge_map.find(std::string("a\0c", 3)) == 3);
  CHECK(!edge_map.find(std::string("a\0d", 3)).has_value());
  CHECK(edge_map.find(std::string(long_key)) == 5);

  const std::string miss_130(130, 'z');
  CHECK(!edge_map.find(miss_130).has_value());
  CHECK(!collided_map.find(miss_130).has_value());
}

TEST_CASE("static_int_map dense, sparse, density threshold, extremes and sort") {
  static constexpr std::array<refl::int_map_entry<int>, 0> empty_entries{};
  static constexpr auto empty_int_map =
      refl::make_static_int_map<empty_entries>();
  static_assert(empty_int_map.empty());
  static_assert(!empty_int_map.find(1).has_value());

  static constexpr refl::static_int_map<int, 0, 0, std::uint8_t> empty_u8{};
  static_assert(empty_u8.empty());
  static_assert(empty_u8.size() == 0);
  static_assert(!empty_u8.find(0).has_value());
  static constexpr refl::static_int_map<int, 0, 0, std::uint16_t> empty_u16{};
  static_assert(empty_u16.empty());
  static_assert(!empty_u16.find(42).has_value());

  static constexpr std::array<refl::int_map_entry<int>, 1> single_entries{{
      {42, 7},
  }};
  static constexpr auto single_map = refl::make_static_int_map<single_entries>();
  static_assert(decltype(single_map)::is_dense);
  static_assert(single_map.find(42) == 7);
  static_assert(!single_map.find(41).has_value());
  CHECK(single_map.find(42) == 7);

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
  CHECK(!dense_map.find(13).has_value());

  // GapEnum2 {0, 255}: span == 255, N*4 == 8 < 256 -> sparse fallback.
  static constexpr std::array<refl::int_map_entry<GapEnum2>, 2> gap_entries{{
      {GapEnum2::High, 1},
      {GapEnum2::Zero, 0},
  }};
  static constexpr auto gap_map = refl::make_static_int_map<gap_entries>();
  static_assert(!decltype(gap_map)::is_dense);
  static_assert(gap_map.find(GapEnum2::Zero) == 0);
  static_assert(gap_map.find(GapEnum2::High) == 1);
  static_assert(!gap_map.find(static_cast<GapEnum2>(128)).has_value());
  CHECK(sizeof(gap_map) < 64);

  // Density boundary: span = 15 (16 slots), N = 4 -> dense; N = 3 -> sparse.
  static constexpr std::array<refl::int_map_entry<int>, 4> dense_thresh_ok{{
      {0, 0}, {1, 1}, {2, 2}, {15, 3}}};
  static constexpr auto dense_ok_map =
      refl::make_static_int_map<dense_thresh_ok>();
  static_assert(decltype(dense_ok_map)::is_dense);

  static constexpr std::array<refl::int_map_entry<int>, 3> dense_thresh_low{{
      {0, 0}, {1, 1}, {15, 2}}};
  static constexpr auto sparse_low_map =
      refl::make_static_int_map<dense_thresh_low>();
  static_assert(!decltype(sparse_low_map)::is_dense);
  static_assert(sparse_low_map.find(15) == 2);

  // Dense span boundary around 1024.
  static constexpr auto dense_256_entries = make_dense_boundary_entries_256();
  static constexpr auto dense_256_map =
      refl::make_static_int_map<dense_256_entries>();
  static_assert(decltype(dense_256_map)::is_dense);
  static_assert(dense_256_map.find(1020) == 255);

  static constexpr std::array<refl::int_map_entry<int>, 2> span_256_sparse{{
      {0, 0}, {256, 1}}};
  static constexpr auto span_256_map =
      refl::make_static_int_map<span_256_sparse>();
  static_assert(!decltype(span_256_map)::is_dense);
  static_assert(span_256_map.find(256) == 1);

  static constexpr std::array<refl::int_map_entry<int>, 2> span_257_sparse{{
      {0, 0}, {257, 1}}};
  static constexpr auto span_257_map =
      refl::make_static_int_map<span_257_sparse>();
  static_assert(!decltype(span_257_map)::is_dense);
  static_assert(span_257_map.find(257) == 1);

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

  // 1024 reverse-sorted entries compile under default constexpr step limits.
  static constexpr auto rev_1024 = make_reverse_int_entries_1024();
  static constexpr auto rev_1024_map = refl::make_static_int_map<rev_1024>();
  static_assert(!decltype(rev_1024_map)::is_dense);
  static_assert(rev_1024_map.find(0) == 1023);
  static_assert(rev_1024_map.find(3069) == 0);
  static_assert(!rev_1024_map.find(1).has_value());
  CHECK(rev_1024_map.find(1536) == 511);

  // 64-bit signed & unsigned extremes.
  static constexpr std::array<refl::int_map_entry<std::int64_t>, 4> i64_entries{{
      {std::numeric_limits<std::int64_t>::max(), 3},
      {-1, 1},
      {std::numeric_limits<std::int64_t>::min(), 0},
      {0, 2},
  }};
  static constexpr auto i64_map = refl::make_static_int_map<i64_entries>();
  static_assert(!decltype(i64_map)::is_dense);
  static_assert(i64_map.find(std::numeric_limits<std::int64_t>::min()) == 0);
  static_assert(i64_map.find(-1) == 1);
  static_assert(i64_map.find(0) == 2);
  static_assert(i64_map.find(std::numeric_limits<std::int64_t>::max()) == 3);
  static_assert(!i64_map.find(1).has_value());

  static constexpr std::array<refl::int_map_entry<std::uint64_t>, 3> u64_entries{
      {
          {std::numeric_limits<std::uint64_t>::max(), 2},
          {std::uint64_t{1} << 63, 1},
          {0, 0},
      }};
  static constexpr auto u64_map = refl::make_static_int_map<u64_entries>();
  static_assert(u64_map.find(0) == 0);
  static_assert(u64_map.find(std::uint64_t{1} << 63) == 1);
  static_assert(u64_map.find(std::numeric_limits<std::uint64_t>::max()) == 2);
  static_assert(!u64_map.find(42).has_value());

  static constexpr std::array<refl::int_map_entry<bool>, 2> bool_entries{{
      {true, 1}, {false, 0}}};
  static constexpr auto bool_map = refl::make_static_int_map<bool_entries>();
  static_assert(bool_map.find(false) == 0);
  static_assert(bool_map.find(true) == 1);
}
