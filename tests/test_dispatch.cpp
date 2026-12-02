#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

#include <string>
#include <string_view>

#include "refl/meta.hpp"

namespace {

template <typename E>
struct mini_unexpected {
  E err;
};

template <typename T, typename E>
struct mini_expected {
  using value_type = T;
  using error_type = E;
  using unexpected_type = mini_unexpected<E>;

  bool ok{true};
  T val{};
  E err{};

  constexpr mini_expected() = default;
  constexpr mini_expected(T v) : ok(true), val(v) {}
  constexpr mini_expected(unexpected_type u) : ok(false), err(u.err) {}

  explicit constexpr operator bool() const noexcept { return ok; }
  constexpr const T& operator*() const noexcept { return val; }
  constexpr const E& error() const noexcept { return err; }
  constexpr E& error() noexcept { return err; }
};

template <typename E>
struct mini_expected<void, E> {
  using value_type = void;
  using error_type = E;
  using unexpected_type = mini_unexpected<E>;

  bool ok{true};
  E err{};

  constexpr mini_expected() = default;
  constexpr mini_expected(unexpected_type u) : ok(false), err(u.err) {}

  explicit constexpr operator bool() const noexcept { return ok; }
  constexpr const E& error() const noexcept { return err; }
  constexpr E& error() noexcept { return err; }
};

struct Empty {};

struct Sample {
  int a{1};
  double b{2.5};
  std::string c{"hi"};
};

struct NonGenericExpVisitor {
  mini_expected<void, int> operator()(int&) const { return {}; }
};

}  // namespace

TEST_CASE("for_each_field supports all visitor signatures and short-circuiting") {
  Sample s{10, 20.5, "ok"};

  // 1. (field&)
  double sum = 0.0;
  refl::for_each_field(s, [&](const auto& f) {
    if constexpr (std::is_arithmetic_v<std::remove_cvref_t<decltype(f)>>) {
      sum += static_cast<double>(f);
    }
  });
  CHECK(sum == doctest::Approx(30.5));

  // 2. (field&, string_view)
  std::string names;
  refl::for_each_field(s, [&](auto&, std::string_view n) {
    names.append(n).push_back(',');
  });
  CHECK(names == "a,b,c,");

  // 3. (field&, string_view, size_t)
  size_t idx_sum = 0;
  refl::for_each_field(s, [&](auto&, std::string_view, size_t i) {
    idx_sum += i;
  });
  CHECK(idx_sum == 3);

  // 4. (field&, field_info) + bool short-circuit
  size_t visited = 0;
  bool done = refl::for_each_field(s, [&](auto&, auto info) -> bool {
    ++visited;
    return decltype(info)::index < 1;
  });
  CHECK(!done);
  CHECK(visited == 2);

  // 5. expected<void, E> short-circuit
  size_t exp_visited = 0;
  auto exp_res = refl::for_each_field(
      s, [&](auto&, auto info) -> mini_expected<void, int> {
        ++exp_visited;
        if (decltype(info)::index == 1) {
          return mini_unexpected<int>{404};
        }
        return {};
      });
  CHECK(!exp_res);
  CHECK(exp_res.error() == 404);
  CHECK(exp_visited == 2);
}

TEST_CASE("for_each_meta works without object instance") {
  size_t count = 0;
  std::string joined;
  refl::for_each_meta<Sample>([&](auto info) {
    ++count;
    joined.append(info.name).push_back(':');
  });
  CHECK(count == 3);
  CHECK(joined == "a:b:c:");

  size_t stopped_at = 0;
  bool all = refl::for_each_meta<Sample>([&](auto info) -> bool {
    stopped_at = decltype(info)::index;
    return decltype(info)::index == 0;
  });
  CHECK(!all);
  CHECK(stopped_at == 1);
}

TEST_CASE("dispatch_by_index, dispatch_by_name, and hint fast path") {
  Sample s{};
  size_t hint = 0;

  auto r1 = refl::dispatch_by_name_with_hint(
      s, "a", hint, [](auto& f, auto) -> mini_expected<void, int> {
        if constexpr (std::same_as<std::remove_cvref_t<decltype(f)>, int>) {
          f = 77;
        }
        return {};
      });
  REQUIRE(r1);
  CHECK(*r1 == true);
  CHECK(hint == 1);
  CHECK(s.a == 77);

  auto r2 = refl::dispatch_by_name_with_hint(
      s, "b", hint, [](auto& f, auto) -> mini_expected<void, int> {
        if constexpr (std::same_as<std::remove_cvref_t<decltype(f)>, double>) {
          f = 9.5;
        }
        return {};
      });
  REQUIRE(r2);
  CHECK(*r2 == true);
  CHECK(hint == 2);
  CHECK(s.b == doctest::Approx(9.5));

  // Hint mismatch falls back to name_map cleanly
  hint = 0;
  auto r3 = refl::dispatch_by_name_with_hint(
      s, "c", hint, [](auto&, auto) -> mini_expected<void, int> {
        return mini_unexpected<int>{777};
      });
  CHECK(!r3);
  CHECK(r3.error() == 777);

  auto r4 = refl::dispatch_by_name(
      s, "missing",
      [](auto&, auto) -> mini_expected<void, int> { return {}; });
  REQUIRE(r4);
  CHECK(*r4 == false);

  auto r5 = refl::dispatch_by_index(
      s, 5, [](auto&, auto) -> mini_expected<void, int> { return {}; });
  REQUIRE(r5);
  CHECK(*r5 == false);

  CHECK(refl::dispatch_by_index(s, 0, [](auto& f) {
    if constexpr (std::same_as<std::remove_cvref_t<decltype(f)>, int>) {
      f = 123;
    }
  }));
  CHECK(s.a == 123);
}

TEST_CASE("empty struct dispatch and generic visitor safety") {
  Empty e{};
  // Generic lambda touching nonexistent field must NOT be instantiated for Empty
  CHECK(!refl::dispatch_by_name(e, "x", [](auto& f) { f.not_there(); }));
  CHECK(!refl::dispatch_by_index(e, 0, [](auto& f) { f.not_there(); }));
  refl::for_each_field(e, [](auto& f) { f.not_there(); });

  NonGenericExpVisitor ngv;
  auto ngr = refl::dispatch_by_name(e, "x", ngv);
  static_assert(std::same_as<decltype(ngr), mini_expected<bool, int>>);
  REQUIRE(ngr);
  CHECK(*ngr == false);

  auto fgr = refl::for_each_field(e, ngv);
  static_assert(std::same_as<decltype(fgr), mini_expected<void, int>>);
  CHECK(bool(fgr));

  auto expl = refl::dispatch_by_name<mini_expected<void, int>>(
      e, "x", [](auto& f, auto) -> mini_expected<void, int> {
        f.not_there();
        return {};
      });
  static_assert(std::same_as<decltype(expl), mini_expected<bool, int>>);
  REQUIRE(expl);
  CHECK(*expl == false);
}
