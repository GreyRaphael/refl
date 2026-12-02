#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

#include "refl/refl.hpp"

namespace {

template <typename T>
inline void do_not_optimize(const T& val) noexcept {
#if REFL_COMPILER_CLANG || REFL_COMPILER_GCC
  asm volatile("" : : "r,m"(val) : "memory");
#else
  volatile const T* sink = &val;
  (void)sink;
#endif
}

template <typename T>
inline void escape_mut(T* ptr) noexcept {
#if REFL_COMPILER_CLANG || REFL_COMPILER_GCC
  asm volatile("" : : "g"(ptr) : "memory");
#else
  volatile T* sink = ptr;
  (void)sink;
#endif
}

struct Record8 {
  int64_t order_id{1}, user_id{2}, status_code{3}, currency_code{4};
  int64_t subtotal_cents{5}, tax_cents{6}, shipping_cents{7}, total_cents{8};
};

struct Record12 {
  int64_t order_id{1}, customer_id{2}, status_code{3}, currency_code{4};
  int64_t subtotal_cents{5}, tax_cents{6}, discount_cents{7}, shipping_cents{8};
  int64_t total_cents{9}, created_ts{10}, updated_ts{11}, payment_ref{12};
};

struct Record20 {
  int64_t f00{}, f01{}, f02{}, f03{}, f04{}, f05{}, f06{}, f07{}, f08{}, f09{};
  int64_t f10{}, f11{}, f12{}, f13{}, f14{}, f15{}, f16{}, f17{}, f18{}, f19{};
};

struct Mixed40 {
  int32_t order_id{1}, tenant_id{2}, region_id{3}, retry_count{4};
  int64_t account_id{5}, session_id{6}, created_ns{7}, updated_ns{8};
  double subtotal_amount{9.0}, tax_amount{10.0}, discount_amount{11.0}, total_amount{12.0};
  uint32_t flags{13}, schema_ver{14}, crc32{15}, shard_id{16};
  bool is_paid{true}, is_shipped{false}, is_Priority{true}, is_archived{false};
  uint64_t trace_hi{21}, trace_lo{22}, seq_no{23}, epoch_ms{24};
  float weight_kg{25.0f}, volume_l{26.0f}, lat{27.0f}, lon{28.0f};
  int16_t item_count{29}, box_count{30}, warehouse_id{31}, carrier_id{32};
  int64_t audit_user{33}, coupon_id{34}, invoice_no{35}, batch_no{36};
  uint32_t color_rgba{37}, priority_rank{38}, ttl_sec{39}, revision{40};
};

struct Record64 {
  int64_t m00{}, m01{}, m02{}, m03{}, m04{}, m05{}, m06{}, m07{};
  int64_t m08{}, m09{}, m10{}, m11{}, m12{}, m13{}, m14{}, m15{};
  int64_t m16{}, m17{}, m18{}, m19{}, m20{}, m21{}, m22{}, m23{};
  int64_t m24{}, m25{}, m26{}, m27{}, m28{}, m29{}, m30{}, m31{};
  int64_t m32{}, m33{}, m34{}, m35{}, m36{}, m37{}, m38{}, m39{};
  int64_t m40{}, m41{}, m42{}, m43{}, m44{}, m45{}, m46{}, m47{};
  int64_t m48{}, m49{}, m50{}, m51{}, m52{}, m53{}, m54{}, m55{};
  int64_t m56{}, m57{}, m58{}, m59{}, m60{}, m61{}, m62{}, m63{};
};

enum class DenseStatus : int {
  Pending = 0,
  Queued,
  Running,
  Paused,
  Retrying,
  Committed,
  Settled,
  Cancelled,
  Failed,
  TimedOut,
  Expired,
  Archived,
  Deleted,
  Locked,
  Verified,
  Closed
};

}  // namespace

enum class SparseCode : int32_t {
  E0 = -10000,
  E1 = -5000,
  E2 = -1200,
  E3 = -300,
  E4 = -40,
  E5 = -3,
  E6 = 1,
  E7 = 17,
  E8 = 99,
  E9 = 250,
  E10 = 1024,
  E11 = 4096,
  E12 = 12000,
  E13 = 50000,
  E14 = 100000,
  E15 = 999999
};

template <>
struct refl::enum_config<SparseCode> {
  static constexpr std::array values = {
      SparseCode::E0,  SparseCode::E1,  SparseCode::E2,  SparseCode::E3,
      SparseCode::E4,  SparseCode::E5,  SparseCode::E6,  SparseCode::E7,
      SparseCode::E8,  SparseCode::E9,  SparseCode::E10, SparseCode::E11,
      SparseCode::E12, SparseCode::E13, SparseCode::E14, SparseCode::E15,
  };
};

namespace {

constexpr std::size_t kQueryRingSize = 4096;
constexpr std::size_t kQueryMask = kQueryRingSize - 1;

uint32_t next_rng(uint32_t& state) noexcept {
  state ^= state << 13;
  state ^= state >> 17;
  state ^= state << 5;
  return state;
}

std::vector<std::size_t> make_random_indices(std::size_t count,
                                             uint32_t seed) {
  std::vector<std::size_t> out(kQueryRingSize);
  uint32_t s = seed;
  for (std::size_t i = 0; i < out.size(); ++i) {
    out[i] = static_cast<std::size_t>(next_rng(s)) % count;
  }
  return out;
}

template <std::size_t N>
std::vector<std::string> make_random_keys(
    const std::array<std::string_view, N>& names, uint32_t seed) {
  std::vector<std::string> out(kQueryRingSize);
  uint32_t s = seed;
  for (std::size_t i = 0; i < out.size(); ++i) {
    out[i] = std::string(names[static_cast<std::size_t>(next_rng(s)) % N]);
  }
  return out;
}

template <std::size_t N>
std::vector<std::string> make_ordered_keys(
    const std::array<std::string_view, N>& names) {
  std::vector<std::string> out(kQueryRingSize);
  for (std::size_t i = 0; i < out.size(); ++i) {
    out[i] = std::string(names[i % N]);
  }
  return out;
}

template <typename Fn>
void run_bench(std::string_view label, std::size_t iters, Fn&& fn) {
  uint64_t warmup_sink = 0;
  for (std::size_t i = 0; i < 4096; ++i) {
    warmup_sink += fn(i);
  }
  do_not_optimize(warmup_sink);

  const auto t0 = std::chrono::steady_clock::now();
  uint64_t sink = 0;
  for (std::size_t i = 0; i < iters; ++i) {
    sink += fn(i);
  }
  do_not_optimize(sink);
  const auto t1 = std::chrono::steady_clock::now();

  const double ns =
      std::chrono::duration<double, std::nano>(t1 - t0).count() /
      static_cast<double>(iters);
  std::cout << std::left << std::setw(44) << label << std::right
            << std::setw(10) << std::fixed << std::setprecision(2) << ns
            << " ns/iter\n";
}

}  // namespace

int main() {
  Record8 r8{};
  Record12 r12{};
  Record20 r20{1,  2,  3,  4,  5,  6,  7,  8,  9,  10,
               11, 12, 13, 14, 15, 16, 17, 18, 19, 20};
  Mixed40 m40{};
  Record64 r64{};
  for (std::size_t i = 0; i < 64; ++i) {
    refl::dispatch_by_index(r64, i, [i](auto& f) {
      f = static_cast<int64_t>(i + 1);
    });
  }

  constexpr std::size_t iters = 400'000;

  const auto idx8 = make_random_indices(8, 0x11111111u);
  const auto idx20 = make_random_indices(20, 0x22222222u);
  const auto idx32 = make_random_indices(32, 0x33333333u);
  const auto idx40 = make_random_indices(40, 0x44444444u);
  const auto idx64 = make_random_indices(64, 0x55555555u);

  const auto keys8 = make_random_keys(refl::meta<Record8>::names, 0x66666666u);
  const auto keys12 = make_random_keys(refl::meta<Record12>::names, 0x77777777u);
  const auto keys20_rand =
      make_random_keys(refl::meta<Record20>::names, 0x88888888u);
  const auto keys20_ord = make_ordered_keys(refl::meta<Record20>::names);
  const auto keys40 = make_random_keys(refl::meta<Mixed40>::names, 0x99999999u);
  const auto keys64 = make_random_keys(refl::meta<Record64>::names, 0xaaaaaaaau);

  std::vector<std::string> miss_short(kQueryRingSize, "not_found");
  std::vector<std::string> miss_long(kQueryRingSize, std::string(130, 'z'));

  // 1. for_each_field (protected against loop hoisting)
  run_bench("for_each_field (20 fields)", iters / 4, [&](std::size_t) -> uint64_t {
    escape_mut(&r20);
    uint64_t sum = 0;
    refl::for_each_field(r20, [&](const auto& f) {
      sum += static_cast<uint64_t>(f);
    });
    return sum;
  });

  run_bench("for_each_field (64 fields)", iters / 8, [&](std::size_t) -> uint64_t {
    escape_mut(&r64);
    uint64_t sum = 0;
    refl::for_each_field(r64, [&](const auto& f) {
      sum += static_cast<uint64_t>(f);
    });
    return sum;
  });

  // 2. dispatch_by_index (randomized runtime index)
  run_bench("dispatch_by_index (8 fields, rand)", iters,
            [&](std::size_t i) -> uint64_t {
              uint64_t out = 0;
              refl::dispatch_by_index(r8, idx8[i & kQueryMask], [&](const auto& f) {
                out = static_cast<uint64_t>(f);
              });
              return out;
            });

  run_bench("dispatch_by_index (20 fields, rand)", iters,
            [&](std::size_t i) -> uint64_t {
              uint64_t out = 0;
              refl::dispatch_by_index(r20, idx20[i & kQueryMask], [&](const auto& f) {
                out = static_cast<uint64_t>(f);
              });
              return out;
            });

  run_bench("dispatch_by_index (32 fields, rand)", iters,
            [&](std::size_t i) -> uint64_t {
              uint64_t out = 0;
              refl::dispatch_by_index(r64, idx32[i & kQueryMask], [&](const auto& f) {
                out = static_cast<uint64_t>(f);
              });
              return out;
            });

  run_bench("dispatch_by_index (Mixed40, rand)", iters,
            [&](std::size_t i) -> uint64_t {
              uint64_t out = 0;
              refl::dispatch_by_index(m40, idx40[i & kQueryMask], [&](const auto& f) {
                out = static_cast<uint64_t>(f);
              });
              return out;
            });

  run_bench("dispatch_by_index (64 fields, rand)", iters,
            [&](std::size_t i) -> uint64_t {
              uint64_t out = 0;
              refl::dispatch_by_index(r64, idx64[i & kQueryMask], [&](const auto& f) {
                out = static_cast<uint64_t>(f);
              });
              return out;
            });

  // 3. dispatch_by_name (runtime string keys + misses)
  run_bench("dispatch_by_name (8 fields, hit)", iters,
            [&](std::size_t i) -> uint64_t {
              uint64_t out = 0;
              refl::dispatch_by_name(r8, keys8[i & kQueryMask], [&](const auto& f) {
                out = static_cast<uint64_t>(f);
              });
              return out;
            });

  run_bench("dispatch_by_name (12 fields, hit)", iters,
            [&](std::size_t i) -> uint64_t {
              uint64_t out = 0;
              refl::dispatch_by_name(r12, keys12[i & kQueryMask], [&](const auto& f) {
                out = static_cast<uint64_t>(f);
              });
              return out;
            });

  run_bench("dispatch_by_name (20 fields, hit)", iters,
            [&](std::size_t i) -> uint64_t {
              uint64_t out = 0;
              refl::dispatch_by_name(r20, keys20_rand[i & kQueryMask],
                                     [&](const auto& f) {
                                       out = static_cast<uint64_t>(f);
                                     });
              return out;
            });

  run_bench("dispatch_by_name (Mixed40, hit)", iters,
            [&](std::size_t i) -> uint64_t {
              uint64_t out = 0;
              refl::dispatch_by_name(m40, keys40[i & kQueryMask], [&](const auto& f) {
                out = static_cast<uint64_t>(f);
              });
              return out;
            });

  run_bench("dispatch_by_name (64 fields, hit)", iters,
            [&](std::size_t i) -> uint64_t {
              uint64_t out = 0;
              refl::dispatch_by_name(r64, keys64[i & kQueryMask], [&](const auto& f) {
                out = static_cast<uint64_t>(f);
              });
              return out;
            });

  run_bench("dispatch_by_name (Mixed40, miss short)", iters,
            [&](std::size_t i) -> uint64_t {
              uint64_t out = 1;
              refl::dispatch_by_name(m40, miss_short[i & kQueryMask],
                                     [&](const auto& f) {
                                       out = static_cast<uint64_t>(f);
                                     });
              return out;
            });

  run_bench("dispatch_by_name (64 fields, miss 130B)", iters,
            [&](std::size_t i) -> uint64_t {
              uint64_t out = 1;
              refl::dispatch_by_name(r64, miss_long[i & kQueryMask],
                                     [&](const auto& f) {
                                       out = static_cast<uint64_t>(f);
                                     });
              return out;
            });

  // 4. dispatch_by_name_with_hint (ordered wrap vs shuffled fallback)
  std::size_t hint_seq = 0;
  run_bench("dispatch_by_name_with_hint (ordered wrap)", iters,
            [&](std::size_t i) -> uint64_t {
              uint64_t out = 0;
              refl::dispatch_by_name_with_hint(
                  r20, keys20_ord[i & kQueryMask], hint_seq,
                  [&](const auto& f) { out = static_cast<uint64_t>(f); });
              return out;
            });

  std::size_t hint_miss = 0;
  run_bench("dispatch_by_name_with_hint (shuffled)", iters,
            [&](std::size_t i) -> uint64_t {
              uint64_t out = 0;
              refl::dispatch_by_name_with_hint(
                  r20, keys20_rand[i & kQueryMask], hint_miss,
                  [&](const auto& f) { out = static_cast<uint64_t>(f); });
              return out;
            });

  // 5. Enum reflection lookup (dense + sparse)
  const auto dense_vals = [&] {
    std::vector<DenseStatus> v(kQueryRingSize);
    constexpr auto es = refl::enum_values<DenseStatus>();
    uint32_t s = 0xbbbbbbbbu;
    for (std::size_t i = 0; i < v.size(); ++i) {
      v[i] = es[static_cast<std::size_t>(next_rng(s)) % es.size()];
    }
    return v;
  }();
  const auto dense_names =
      make_random_keys(refl::enum_names<DenseStatus>(), 0xccccccccu);

  const auto sparse_vals = [&] {
    std::vector<SparseCode> v(kQueryRingSize);
    constexpr auto es = refl::enum_values<SparseCode>();
    uint32_t s = 0xddddddddu;
    for (std::size_t i = 0; i < v.size(); ++i) {
      v[i] = es[static_cast<std::size_t>(next_rng(s)) % es.size()];
    }
    return v;
  }();
  const auto sparse_names =
      make_random_keys(refl::enum_names<SparseCode>(), 0xeeeeeeeeu);

  run_bench("enum_to_name (dense 16)", iters, [&](std::size_t i) -> uint64_t {
    const auto sv = refl::enum_to_name(dense_vals[i & kQueryMask]);
    return sv ? sv->size() : 0ULL;
  });

  run_bench("name_to_enum (dense 16)", iters, [&](std::size_t i) -> uint64_t {
    const auto e = refl::name_to_enum<DenseStatus>(dense_names[i & kQueryMask]);
    return e ? static_cast<uint64_t>(*e) : 99ULL;
  });

  run_bench("enum_to_name (sparse 16)", iters, [&](std::size_t i) -> uint64_t {
    const auto sv = refl::enum_to_name(sparse_vals[i & kQueryMask]);
    return sv ? sv->size() : 0ULL;
  });

  run_bench("name_to_enum (sparse 16)", iters, [&](std::size_t i) -> uint64_t {
    const auto e = refl::name_to_enum<SparseCode>(sparse_names[i & kQueryMask]);
    return e ? static_cast<uint64_t>(static_cast<int32_t>(*e)) : 99ULL;
  });

  return 0;
}
