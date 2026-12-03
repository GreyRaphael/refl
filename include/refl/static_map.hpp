#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <optional>
#include <string_view>
#include <tuple>
#include <type_traits>

#include "refl/config.hpp"

#if REFL_COMPILER_MSVC
#  define REFL_NO_UNIQUE_ADDRESS [[msvc::no_unique_address]]
#else
#  define REFL_NO_UNIQUE_ADDRESS [[no_unique_address]]
#endif

namespace refl {

[[nodiscard]] constexpr std::uint64_t fnv1a_64(std::string_view sv) noexcept {
  std::uint64_t hash = 14695981039346656037ULL;
  for (char c : sv) {
    const auto ch = static_cast<unsigned char>(c);
    hash ^= static_cast<std::uint64_t>(ch);
    hash *= 1099511628211ULL;
  }
  return hash;
}

[[nodiscard]] consteval std::size_t next_pow2(std::size_t n) noexcept {
  std::size_t p = 1;
  while (p < n) {
    p <<= 1;
  }
  return p;
}

namespace detail {

struct empty_map_storage {};

[[nodiscard]] constexpr std::uint64_t fmix64(std::uint64_t k) noexcept {
  k ^= k >> 33;
  k *= 0xff51afd7ed558ccdULL;
  k ^= k >> 33;
  k *= 0xc4ceb9fe1a85ec53ULL;
  k ^= k >> 33;
  return k;
}

[[nodiscard]] constexpr std::uint64_t hash_string_key(
    std::string_view sv) noexcept {
  return fmix64(fnv1a_64(sv));
}

[[nodiscard]] REFL_FORCE_INLINE constexpr bool sv_eq_same_len(
    const char* a, const char* b, std::size_t len) noexcept {
  if (std::is_constant_evaluated()) {
    for (std::size_t i = 0; i < len; ++i) {
      if (a[i] != b[i]) {
        return false;
      }
    }
    return true;
  }
  if (len <= 8) {
    if (len >= 4) {
      std::uint32_t a0 = 0;
      std::uint32_t b0 = 0;
      std::uint32_t a1 = 0;
      std::uint32_t b1 = 0;
      std::memcpy(&a0, a, 4);
      std::memcpy(&b0, b, 4);
      std::memcpy(&a1, a + len - 4, 4);
      std::memcpy(&b1, b + len - 4, 4);
      return ((a0 ^ b0) | (a1 ^ b1)) == 0;
    }
    if (len >= 2) {
      std::uint16_t a0 = 0;
      std::uint16_t b0 = 0;
      std::memcpy(&a0, a, 2);
      std::memcpy(&b0, b, 2);
      return a0 == b0 && a[len - 1] == b[len - 1];
    }
    return len == 0 || a[0] == b[0];
  }
  if (len <= 16) {
    std::uint64_t a0 = 0;
    std::uint64_t b0 = 0;
    std::uint64_t a1 = 0;
    std::uint64_t b1 = 0;
    std::memcpy(&a0, a, 8);
    std::memcpy(&b0, b, 8);
    std::memcpy(&a1, a + len - 8, 8);
    std::memcpy(&b1, b + len - 8, 8);
    return ((a0 ^ b0) | (a1 ^ b1)) == 0;
  }
  return std::char_traits<char>::compare(a, b, len) == 0;
}

template <bool Wide>
struct string_hash_slot;

template <>
struct string_hash_slot<false> {
  using index_t = std::uint16_t;
  using len_t = std::uint16_t;
  static constexpr index_t empty_idx = 0xFFFFu;
  std::uint32_t hash_tag{0};
  std::uint16_t len{0};
  std::uint16_t entry_idx{empty_idx};
};

template <>
struct string_hash_slot<true> {
  using index_t = std::uint32_t;
  using len_t = std::uint32_t;
  static constexpr index_t empty_idx = 0xFFFFFFFFu;
  std::uint32_t hash_tag{0};
  std::uint32_t len{0};
  std::uint32_t entry_idx{empty_idx};
};

}  // namespace detail

struct string_map_entry {
  std::string_view key{};
  std::size_t value{0};
  constexpr bool operator==(const string_map_entry&) const noexcept = default;
};

template <std::size_t N>
class static_string_map {
 public:
  static constexpr std::size_t linear_threshold = 4;
  static constexpr bool use_hash = (N > linear_threshold);
  static constexpr std::size_t table_cap = use_hash ? next_pow2(N * 2) : 1;
  static constexpr bool use_wide_slot = (N > 65534);
  using slot_t = detail::string_hash_slot<use_wide_slot>;

  consteval explicit static_string_map(
      const std::array<std::string_view, N>& keys) {
    for (std::size_t i = 0; i < N; ++i) {
      entries_[i] = string_map_entry{keys[i], i};
    }
    init_lookup();
  }

  consteval explicit static_string_map(
      const std::array<string_map_entry, N>& entries)
      : entries_(entries) {
    init_lookup();
  }

  [[nodiscard]] REFL_FORCE_INLINE constexpr std::optional<std::size_t> find(
      std::string_view key) const noexcept {
    const std::size_t klen = key.size();
    if (klen < min_len_ || klen > max_len_) {
      return std::nullopt;
    }
    if (klen < 64 && ((len_mask_ >> klen) & std::uint64_t{1}) == 0) {
      return std::nullopt;
    }
    if constexpr (!use_hash) {
      for (std::size_t i = 0; i < N; ++i) {
        if (entries_[i].key.size() == klen &&
            detail::sv_eq_same_len(entries_[i].key.data(), key.data(), klen)) {
          return entries_[i].value;
        }
      }
      return std::nullopt;
    }
    else {
      const std::uint64_t h = detail::hash_string_key(key);
      const std::uint32_t tag = static_cast<std::uint32_t>(h >> 32);
      const std::size_t mask = table_cap - 1;
      std::size_t idx = static_cast<std::size_t>(h) & mask;
      while (true) {
        const slot_t s = slots_[idx];
        if (s.entry_idx == slot_t::empty_idx) {
          return std::nullopt;
        }
        if (s.hash_tag == tag && static_cast<std::size_t>(s.len) == klen) {
          const auto& e = entries_[s.entry_idx];
          if (detail::sv_eq_same_len(e.key.data(), key.data(), klen)) {
            return e.value;
          }
        }
        idx = (idx + 1) & mask;
      }
    }
  }

  [[nodiscard]] constexpr std::size_t size() const noexcept { return N; }
  [[nodiscard]] constexpr bool empty() const noexcept { return false; }

 private:
  consteval void init_lookup() {
    for (std::size_t i = 0; i < N; ++i) {
      const std::size_t len = entries_[i].key.size();
      if (len < min_len_) {
        min_len_ = len;
      }
      if (len > max_len_) {
        max_len_ = len;
      }
      if (len < 64) {
        len_mask_ |= (std::uint64_t{1} << len);
      }
      if constexpr (!use_wide_slot) {
        if (len > static_cast<std::size_t>(
                      std::numeric_limits<std::uint16_t>::max())) {
          ::refl::detail::consteval_fail(
              "key length exceeds static_string_map 16-bit slot limit");
        }
      }
      else {
        if (len > static_cast<std::size_t>(
                      std::numeric_limits<std::uint32_t>::max())) {
          ::refl::detail::consteval_fail(
              "key length exceeds static_string_map 32-bit slot limit");
        }
      }
    }
    if constexpr (!use_hash) {
      for (std::size_t i = 0; i < N; ++i) {
        for (std::size_t j = i + 1; j < N; ++j) {
          if (entries_[i].key == entries_[j].key) {
            ::refl::detail::consteval_fail("duplicate key in static_string_map");
          }
        }
      }
    }
    else {
      slots_.fill(slot_t{});
      const std::size_t mask = table_cap - 1;
      for (std::size_t i = 0; i < N; ++i) {
        const std::uint64_t h = detail::hash_string_key(entries_[i].key);
        const std::uint32_t tag = static_cast<std::uint32_t>(h >> 32);
        std::size_t idx = static_cast<std::size_t>(h) & mask;
        while (slots_[idx].entry_idx != slot_t::empty_idx) {
          if (entries_[slots_[idx].entry_idx].key == entries_[i].key) {
            ::refl::detail::consteval_fail("duplicate key in static_string_map");
          }
          idx = (idx + 1) & mask;
        }
        slots_[idx] = slot_t{
            tag,
            static_cast<typename slot_t::len_t>(entries_[i].key.size()),
            static_cast<typename slot_t::index_t>(i)};
      }
    }
  }

  std::uint64_t len_mask_{0};
  std::size_t min_len_{~std::size_t{0}};
  std::size_t max_len_{0};
  std::array<string_map_entry, N> entries_{};
  REFL_NO_UNIQUE_ADDRESS
  std::conditional_t<use_hash, std::array<slot_t, table_cap>,
                     detail::empty_map_storage>
      slots_{};
};

template <>
class static_string_map<0> {
 public:
  static constexpr bool use_hash = false;

  consteval static_string_map() noexcept = default;
  consteval explicit static_string_map(
      const std::array<std::string_view, 0>&) noexcept {}
  consteval explicit static_string_map(
      const std::array<string_map_entry, 0>&) noexcept {}

  [[nodiscard]] REFL_FORCE_INLINE constexpr std::optional<std::size_t> find(
      std::string_view) const noexcept {
    return std::nullopt;
  }

  [[nodiscard]] constexpr std::size_t size() const noexcept { return 0; }
  [[nodiscard]] constexpr bool empty() const noexcept { return true; }
};

template <typename KeyT>
struct int_map_entry {
  KeyT key{};
  std::size_t value{0};
  constexpr bool operator==(const int_map_entry&) const noexcept = default;
};

namespace detail {

template <typename KeyT>
constexpr std::uint64_t key_to_ordered_u64(KeyT k) noexcept {
  if constexpr (std::is_enum_v<KeyT>) {
    return key_to_ordered_u64(static_cast<std::underlying_type_t<KeyT>>(k));
  }
  else if constexpr (std::is_signed_v<KeyT>) {
    const std::uint64_t bits =
        static_cast<std::uint64_t>(static_cast<std::int64_t>(k));
    return bits ^ (std::uint64_t{1} << 63);
  }
  else {
    return static_cast<std::uint64_t>(k);
  }
}

template <typename KeyT>
consteval void sift_down_int_entries(int_map_entry<KeyT>* arr,
                                     std::size_t start,
                                     std::size_t count) noexcept {
  std::size_t root = start;
  while (root * 2 + 1 < count) {
    std::size_t child = root * 2 + 1;
    std::size_t swap_idx = root;
    if (key_to_ordered_u64(arr[swap_idx].key) <
        key_to_ordered_u64(arr[child].key)) {
      swap_idx = child;
    }
    if (child + 1 < count && key_to_ordered_u64(arr[swap_idx].key) <
                                 key_to_ordered_u64(arr[child + 1].key)) {
      swap_idx = child + 1;
    }
    if (swap_idx == root) {
      return;
    }
    auto tmp = arr[root];
    arr[root] = arr[swap_idx];
    arr[swap_idx] = tmp;
    root = swap_idx;
  }
}

template <typename KeyT, std::size_t N>
consteval void heapsort_int_entries(
    std::array<int_map_entry<KeyT>, N>& entries) noexcept {
  if constexpr (N <= 1) {
    return;
  }
  for (std::size_t i = N / 2; i > 0; --i) {
    sift_down_int_entries(entries.data(), i - 1, N);
  }
  for (std::size_t end = N - 1; end > 0; --end) {
    auto tmp = entries[0];
    entries[0] = entries[end];
    entries[end] = tmp;
    sift_down_int_entries(entries.data(), 0, end);
  }
}

template <typename KeyT, std::size_t N>
consteval std::size_t compute_max_value(
    const std::array<int_map_entry<KeyT>, N>& entries) noexcept {
  std::size_t mx = 0;
  for (std::size_t i = 0; i < N; ++i) {
    if (entries[i].value > mx) {
      mx = entries[i].value;
    }
  }
  return mx;
}

template <typename KeyT, std::size_t N>
consteval std::size_t compute_dense_size(
    const std::array<int_map_entry<KeyT>, N>& entries) noexcept {
  if constexpr (N == 0) {
    return 0;
  }
  else {
    if (compute_max_value(entries) ==
        std::numeric_limits<std::size_t>::max()) {
      return 0;
    }
    std::uint64_t min_ord = key_to_ordered_u64(entries[0].key);
    std::uint64_t max_ord = min_ord;
    for (std::size_t i = 1; i < N; ++i) {
      const std::uint64_t ord = key_to_ordered_u64(entries[i].key);
      if (ord < min_ord) min_ord = ord;
      if (ord > max_ord) max_ord = ord;
    }
    const std::uint64_t span = max_ord - min_ord;
    if (span < 1024 &&
        static_cast<std::uint64_t>(N) * 4 >= span + 1) {
      return static_cast<std::size_t>(span + 1);
    }
    return 0;
  }
}

template <std::size_t MaxVal>
consteval auto select_slot_type() noexcept {
  if constexpr (MaxVal < std::numeric_limits<std::uint8_t>::max()) {
    return std::type_identity<std::uint8_t>{};
  }
  else if constexpr (MaxVal < std::numeric_limits<std::uint16_t>::max()) {
    return std::type_identity<std::uint16_t>{};
  }
  else if constexpr (MaxVal < std::numeric_limits<std::uint32_t>::max()) {
    return std::type_identity<std::uint32_t>{};
  }
  else {
    return std::type_identity<std::size_t>{};
  }
}

template <typename KeyT>
struct int_storage_key_type {
  using type = KeyT;
};

template <typename KeyT>
  requires std::is_enum_v<KeyT>
struct int_storage_key_type<KeyT> {
  using type = std::underlying_type_t<KeyT>;
};

template <typename KeyT>
using int_storage_key_t = typename int_storage_key_type<KeyT>::type;

template <typename KeyT>
constexpr int_storage_key_t<KeyT> to_storage_key(KeyT k) noexcept {
  return static_cast<int_storage_key_t<KeyT>>(k);
}

template <typename KeyT>
constexpr std::uint64_t storage_key_diff_u64(
    int_storage_key_t<KeyT> hi, int_storage_key_t<KeyT> lo) noexcept {
  if constexpr (std::is_signed_v<int_storage_key_t<KeyT>>) {
    return static_cast<std::uint64_t>(static_cast<std::int64_t>(hi)) -
           static_cast<std::uint64_t>(static_cast<std::int64_t>(lo));
  }
  else {
    return static_cast<std::uint64_t>(hi) - static_cast<std::uint64_t>(lo);
  }
}

}  // namespace detail

template <typename KeyT, std::size_t N, std::size_t DenseSize,
          typename SlotT = std::uint32_t>
class static_int_map {
 public:
  static constexpr bool is_dense = (DenseSize > 0);
  static constexpr SlotT empty_slot = std::numeric_limits<SlotT>::max();
  using storage_key_t = detail::int_storage_key_t<KeyT>;
  static_assert(sizeof(storage_key_t) <= sizeof(std::uint64_t),
                "static_int_map key exceeds 64-bit limit");

  consteval explicit static_int_map(
      std::array<int_map_entry<KeyT>, N> entries) {
    detail::heapsort_int_entries(entries);
    for (std::size_t i = 1; i < N; ++i) {
      if (entries[i - 1].key == entries[i].key) {
        ::refl::detail::consteval_fail("duplicate key in static_int_map");
      }
    }
    min_key_ = detail::to_storage_key(entries[0].key);
    max_key_ = detail::to_storage_key(entries[N - 1].key);
    if constexpr (is_dense) {
      dense_table_.fill(empty_slot);
      for (std::size_t i = 0; i < N; ++i) {
        if (entries[i].value >= static_cast<std::size_t>(empty_slot)) {
          ::refl::detail::consteval_fail(
              "value overflows dense slot type in static_int_map");
        }
        const std::size_t offset = static_cast<std::size_t>(
            detail::storage_key_diff_u64<KeyT>(
                detail::to_storage_key(entries[i].key), min_key_));
        dense_table_[offset] = static_cast<SlotT>(entries[i].value);
      }
    }
    else {
      for (std::size_t i = 0; i < N; ++i) {
        if (entries[i].value >
            static_cast<std::size_t>(std::numeric_limits<SlotT>::max())) {
          ::refl::detail::consteval_fail(
              "value overflows sparse slot type in static_int_map");
        }
        sparse_keys_[i] = detail::to_storage_key(entries[i].key);
        sparse_values_[i] = static_cast<SlotT>(entries[i].value);
      }
    }
  }

  [[nodiscard]] REFL_FORCE_INLINE constexpr std::optional<std::size_t> find(
      KeyT key) const noexcept {
    const storage_key_t k = detail::to_storage_key(key);
    if (k < min_key_ || k > max_key_) {
      return std::nullopt;
    }
    if constexpr (is_dense) {
      const std::size_t offset = static_cast<std::size_t>(
          detail::storage_key_diff_u64<KeyT>(k, min_key_));
      const SlotT v = dense_table_[offset];
      if (v == empty_slot) {
        return std::nullopt;
      }
      return static_cast<std::size_t>(v);
    }
    else {
      const storage_key_t* base = sparse_keys_.data();
      std::size_t len = N;
      while (len > 1) {
        const std::size_t half = len >> 1;
        base = (base[half] <= k) ? (base + half) : base;
        len -= half;
      }
      if (*base == k) {
        return static_cast<std::size_t>(
            sparse_values_[static_cast<std::size_t>(base - sparse_keys_.data())]);
      }
      return std::nullopt;
    }
  }

  [[nodiscard]] constexpr std::size_t size() const noexcept { return N; }
  [[nodiscard]] constexpr bool empty() const noexcept { return false; }

 private:
  storage_key_t min_key_{};
  storage_key_t max_key_{};
  REFL_NO_UNIQUE_ADDRESS
  std::conditional_t<is_dense, detail::empty_map_storage,
                     std::array<storage_key_t, N>>
      sparse_keys_{};
  REFL_NO_UNIQUE_ADDRESS
  std::conditional_t<is_dense, detail::empty_map_storage,
                     std::array<SlotT, N>>
      sparse_values_{};
  REFL_NO_UNIQUE_ADDRESS
  std::conditional_t<is_dense, std::array<SlotT, DenseSize>,
                     detail::empty_map_storage>
      dense_table_{};
};

template <typename KeyT, typename SlotT>
class static_int_map<KeyT, 0, 0, SlotT> {
 public:
  static constexpr bool is_dense = false;

  consteval static_int_map() noexcept = default;
  consteval explicit static_int_map(
      const std::array<int_map_entry<KeyT>, 0>&) noexcept {}

  [[nodiscard]] REFL_FORCE_INLINE constexpr std::optional<std::size_t> find(
      KeyT) const noexcept {
    return std::nullopt;
  }
  [[nodiscard]] constexpr std::size_t size() const noexcept { return 0; }
  [[nodiscard]] constexpr bool empty() const noexcept { return true; }
};

template <auto Entries>
[[nodiscard]] consteval auto make_static_int_map() {
  using array_t = std::remove_cvref_t<decltype(Entries)>;
  using entry_t = typename array_t::value_type;
  using key_t = decltype(entry_t::key);
  constexpr std::size_t N = std::tuple_size_v<array_t>;
  if constexpr (N == 0) {
    return static_int_map<key_t, 0, 0>{};
  }
  else {
    constexpr std::size_t dense_size = detail::compute_dense_size(Entries);
    constexpr std::size_t max_val = detail::compute_max_value(Entries);
    using slot_t = typename decltype(detail::select_slot_type<max_val>())::type;
    return static_int_map<key_t, N, dense_size, slot_t>(Entries);
  }
}

}  // namespace refl

#undef REFL_NO_UNIQUE_ADDRESS
