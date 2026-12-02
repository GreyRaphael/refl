#include <array>
#include <chrono>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <string_view>

#include "refl/refl.hpp"

namespace {

struct Record20 {
  int64_t f00{}, f01{}, f02{}, f03{}, f04{}, f05{}, f06{}, f07{}, f08{}, f09{};
  int64_t f10{}, f11{}, f12{}, f13{}, f14{}, f15{}, f16{}, f17{}, f18{}, f19{};
};

template <typename Fn>
void run_bench(std::string_view label, size_t iters, Fn&& fn) {
  for (size_t i = 0; i < 1000; ++i) {
    fn(i);
  }
  const auto t0 = std::chrono::steady_clock::now();
  uint64_t sink = 0;
  for (size_t i = 0; i < iters; ++i) {
    sink += fn(i);
  }
  const auto t1 = std::chrono::steady_clock::now();
  volatile uint64_t guard = sink;
  (void)guard;
  const double ns =
      std::chrono::duration<double, std::nano>(t1 - t0).count() /
      static_cast<double>(iters);
  std::cout << std::left << std::setw(40) << label << std::right
            << std::setw(10) << std::fixed << std::setprecision(2) << ns
            << " ns/iter\n";
}

}  // namespace

int main() {
  Record20 rec{1,  2,  3,  4,  5,  6,  7,  8,  9,  10,
               11, 12, 13, 14, 15, 16, 17, 18, 19, 20};
  constexpr size_t iters = 2'000'000;
  constexpr auto& names = refl::meta<Record20>::names;
  static constexpr std::array<size_t, 20> shuffled_indices{
      17, 3, 11, 0, 19, 8, 14, 5, 12, 2, 18, 6, 15, 1, 9, 13, 4, 16, 7, 10};

  run_bench("for_each_field (20 fields)", iters / 10, [&](size_t) -> uint64_t {
    uint64_t sum = 0;
    refl::for_each_field(rec, [&](const auto& f) {
      sum += static_cast<uint64_t>(f);
    });
    return sum;
  });

  run_bench("dispatch_by_index (20 fields)", iters, [&](size_t i) -> uint64_t {
    uint64_t out = 0;
    refl::dispatch_by_index(rec, i % 20, [&](const auto& f) {
      out = static_cast<uint64_t>(f);
    });
    return out;
  });

  size_t hint_seq = 0;
  run_bench("dispatch_by_name_with_hint (ordered)", iters,
            [&](size_t i) -> uint64_t {
              uint64_t out = 0;
              refl::dispatch_by_name_with_hint(
                  rec, names[i % 20], hint_seq, [&](const auto& f) {
                    out = static_cast<uint64_t>(f);
                  });
              return out;
            });

  run_bench("dispatch_by_name (hash map)", iters, [&](size_t i) -> uint64_t {
    uint64_t out = 0;
    refl::dispatch_by_name(
        rec, names[shuffled_indices[i % 20]], [&](const auto& f) {
          out = static_cast<uint64_t>(f);
        });
    return out;
  });

  size_t hint_miss = 0;
  run_bench("dispatch_by_name_with_hint (shuffled)", iters,
            [&](size_t i) -> uint64_t {
              uint64_t out = 0;
              refl::dispatch_by_name_with_hint(
                  rec, names[shuffled_indices[i % 20]], hint_miss,
                  [&](const auto& f) { out = static_cast<uint64_t>(f); });
              return out;
            });

  return 0;
}
